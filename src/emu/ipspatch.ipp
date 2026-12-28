// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    ipspatch.ipp - see ipspatch.h; part of romload.cpp

***************************************************************************/

#include "ipspatch.h"

#include "drivenum.h"
#include "emuopts.h"
#include "fileio.h"
#include "main.h"
#include "romcompat.h"

#include "corestr.h"
#include "hashing.h"
#include "language.h"
#include "osdfile.h"
#include "path.h"
#include "unzip.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>


namespace ipspatch {

namespace {

constexpr char SETTINGS_FILE[] = "ips.ini";
constexpr std::size_t LARGEST_FILE = 64 * 1024 * 1024;

std::string lower(std::string_view text)
{
	std::string result(text);
	for (char &ch : result)
		ch = ('\\' == ch) ? '/' : char(tolower(u8(ch)));
	return result;
}

util::archive_file::ptr open_archive(std::string const &path)
{
	util::archive_file::ptr result;
	if (core_filename_ends_with(path, ".zip"))
		util::archive_file::open_zip(path, result);
	else if (core_filename_ends_with(path, ".7z"))
		util::archive_file::open_7z(path, result);
	return result;
}

std::vector<u8> read(location const &file)
{
	std::vector<u8> result;
	if (!file.archive.empty())
	{
		util::archive_file::ptr const archive(open_archive(file.archive));
		if (archive && (0 <= archive->search(file.name, false)) && (archive->current_uncompressed_length() <= LARGEST_FILE))
		{
			result.resize(archive->current_uncompressed_length());
			if (archive->decompress(result.data(), result.size()))
				result.clear();
		}
	}
	else
	{
		osd_file::ptr handle;
		std::uint64_t size;
		if (!osd_file::open(file.name, OPEN_FLAG_READ, handle, size) && (size <= LARGEST_FILE))
		{
			result.resize(size);
			std::size_t done(0);
			while (result.size() > done)
			{
				std::uint32_t actual(0);
				if (handle->read(&result[done], done, result.size() - done, actual) || !actual)
					break;
				done += actual;
			}
			result.resize(done);
		}
	}
	return result;
}


// a folder of sets, on its own or in an archive
class root
{
public:
	root(std::string &&path) : m_path(std::move(path)) { }
	root(std::string const &archive, std::string const &prefix, std::map<std::string, std::string> const &names)
		: m_path(prefix), m_archive(archive), m_names(names)
	{ }

	location locate(std::string const &name) const // folders separated by /
	{
		if (m_archive.empty())
		{
			std::string path(m_path);
			std::string_view rest(name);
			while (true)
			{
				auto const length((std::min)(rest.find('/'), rest.length()));
				auto const &names(contents(path));
				auto const found(names.find(lower(rest.substr(0, length))));
				if (names.end() == found)
					return location();
				path = util::path_concat(path, found->second);
				if (rest.length() == length)
					return location{ std::string(), std::move(path) };
				rest.remove_prefix(length + 1);
			}
		}
		else
		{
			auto const found(m_names.find(lower(m_path + name)));
			if (m_names.end() != found)
				return location{ m_archive, found->second };
		}
		return location();
	}

private:
	using name_map = std::map<std::string, std::string>; // in small letters, and as they are

	name_map const &contents(std::string const &path) const
	{
		auto const [found, added] = m_folders.try_emplace(path);
		if (added)
		{
			osd::directory::ptr const folder(osd::directory::open(path));
			for (osd::directory::entry const *entry = folder ? folder->read() : nullptr; entry; entry = folder->read())
				found->second.emplace(lower(entry->name), entry->name);
		}
		return found->second;
	}

	std::string                                 m_path;
	std::string                                 m_archive;
	name_map                                    m_names;    // what is in the archive
	mutable std::map<std::string, name_map>     m_folders;  // what is in folders looked at
};

struct listing
{
	std::size_t root;
	std::string set;    // the name of the folder
	std::string name;   // without .dat
	location    file;
};


// the versions of a system, the one asked for first
std::vector<game_driver const *> versions(game_driver const &driver)
{
	std::vector<game_driver const *> result{ &driver };
	int const parent(driver_list::non_bios_clone(driver));
	char const *const main((0 <= parent) ? driver_list::driver(parent).name : driver.name);
	for (std::size_t i = 0; driver_list::total() > i; ++i)
	{
		game_driver const &other(driver_list::driver(i));
		if ((&other != &driver) && (!std::strcmp(other.name, main) || !std::strcmp(other.parent, main)))
			result.emplace_back(&other);
	}
	return result;
}


class library
{
public:
	library(emu_options const &options, std::vector<game_driver const *> const &wanted)
	{
		for (game_driver const *driver : wanted)
			m_sets.emplace(driver->name);

		if (!*options.value(OPTION_IPSPATH))
			return; // netplay turns it off like that
		path_iterator paths(options.value(OPTION_IPSPATH));
		std::string path;
		while (paths.next(path))
			add_folder(path, true);
	}

	std::vector<listing> const &files() const { return m_files; }

	// folders may come in any order, but some patches belong to the one before
	void sort()
	{
		std::stable_sort(m_files.begin(), m_files.end(), [] (listing const &a, listing const &b) { return lower(a.set + '/' + a.name) < lower(b.set + '/' + b.name); });
	}

	location locate(listing const &from, std::string const &name) const
	{
		// names with a folder start at the top, others are next to the .dat
		std::string wanted(name);
		std::replace(wanted.begin(), wanted.end(), '\\', '/');
		if (std::string::npos == wanted.find('/'))
			wanted = from.set + '/' + wanted;
		if (!core_filename_ends_with(wanted, ".ips"))
			wanted.append(".ips");
		location result(m_roots[from.root].locate(wanted));
		for (std::size_t i = 0; result.name.empty() && (m_roots.size() > i); ++i)
		{
			if (from.root != i)
				result = m_roots[i].locate(wanted);
		}
		return result;
	}

private:
	bool is_wanted(std::string const &set) const // in small letters
	{
		if (m_sets.end() != m_sets.find(set))
			return true;

		// it may be named after what an older MAME called it
		bool found(false);
		romcompat::for_each_machine_in(set, [this, &found] (char const *name) { found = found || (m_sets.end() != m_sets.find(name)); });
		return found;
	}

	void add_folder(std::string const &path, bool top)
	{
		osd::directory::ptr const folder(osd::directory::open(path));
		if (!folder)
			return;

		std::vector<std::string> folders, archives, wanted;
		for (osd::directory::entry const *entry = folder->read(); entry; entry = folder->read())
		{
			std::string const name(entry->name);
			if (osd::directory::entry::entry_type::DIR == entry->type)
			{
				if (("." != name) && (".." != name))
					(is_wanted(lower(name)) ? wanted : folders).emplace_back(name);
			}
			else if (core_filename_ends_with(name, ".zip") || core_filename_ends_with(name, ".7z"))
			{
				archives.emplace_back(name);
			}
		}

		if (!wanted.empty() || top)
		{
			std::size_t const index(m_roots.size());
			m_roots.emplace_back(std::string(path));
			for (std::string const &set : wanted)
			{
				std::string const subfolder(util::path_concat(path, set));
				osd::directory::ptr const files(osd::directory::open(subfolder));
				if (!files)
					continue;
				for (osd::directory::entry const *entry = files->read(); entry; entry = files->read())
				{
					std::string const name(entry->name);
					if (core_filename_ends_with(name, ".dat"))
						m_files.emplace_back(listing{ index, set, name.substr(0, name.length() - 4), location{ std::string(), util::path_concat(subfolder, name) } });
				}
			}
		}

		// an archive may have been unpacked to a folder of its own
		if (top && (folders.size() <= 8))
		{
			for (std::string const &name : folders)
				add_folder(util::path_concat(path, name), false);
		}

		std::sort(archives.begin(), archives.end());
		for (std::string const &name : archives)
			add_archive(util::path_concat(path, name));
	}

	void add_archive(std::string const &path)
	{
		util::archive_file::ptr const archive(open_archive(path));
		if (!archive)
			return;

		std::map<std::string, std::string> names;
		for (int i = archive->first_file(); 0 <= i; i = archive->next_file())
		{
			if (!archive->current_is_directory())
				names.emplace(lower(archive->current_name()), archive->current_name());
		}

		std::map<std::string, std::size_t> prefixes;
		for (auto const &[small, name] : names)
		{
			// <prefix>/<set>/<name>.dat
			auto const file(small.rfind('/'));
			if ((std::string::npos == file) || !file || !core_filename_ends_with(small, ".dat"))
				continue;
			auto const separator(small.rfind('/', file - 1));
			auto const set((std::string::npos == separator) ? 0 : (separator + 1));
			if (!is_wanted(small.substr(set, file - set)))
				continue;
			std::string const prefix(small.substr(0, set));
			auto const [found, added] = prefixes.emplace(prefix, m_roots.size());
			if (added)
				m_roots.emplace_back(path, prefix, names);
			m_files.emplace_back(listing{
					found->second,
					name.substr(set, file - set),
					name.substr(file + 1, name.length() - file - 5),
					location{ path, name } });
		}
	}

	std::set<std::string>   m_sets;
	std::vector<root>       m_roots;
	std::vector<listing>    m_files;
};


std::string_view trim(std::string_view text)
{
	auto const space = [] (char ch) { return (' ' == ch) || ('\t' == ch) || ('\r' == ch); };
	while (!text.empty() && space(text.front()))
		text.remove_prefix(1);
	while (!text.empty() && space(text.back()))
		text.remove_suffix(1);
	return text;
}

bool is_utf8(std::string_view text)
{
	for (std::size_t i = 0; text.length() > i; )
	{
		u8 const ch(text[i++]);
		int more((0x80 > ch) ? 0 : (0xc0 == (ch & 0xe0)) ? 1 : (0xe0 == (ch & 0xf0)) ? 2 : (0xf0 == (ch & 0xf8)) ? 3 : -1);
		if (0 > more)
			return false;
		for ( ; more; --more)
		{
			if ((text.length() <= i) || (0x80 != (u8(text[i++]) & 0xc0)))
				return false;
		}
	}
	return true;
}


patch parse(library const &files, listing const &source)
{
	patch result;
	result.id = source.set + '/' + source.name;

	std::vector<u8> const contents(read(source.file));
	std::string_view text(reinterpret_cast<char const *>(contents.data()), contents.size());
	if (text.starts_with("\xef\xbb\xbf"))
		text.remove_prefix(3);

	std::map<std::string, std::vector<std::string_view> > languages;
	std::vector<std::string_view> *lines(nullptr);
	while (!text.empty())
	{
		auto const length((std::min)(text.find('\n'), text.length()));
		std::string_view const line(trim(text.substr(0, length)));
		text.remove_prefix((std::min)(length + 1, text.length()));

		if ((2 < line.length()) && (7 >= line.length()) && ('[' == line.front()) && (']' == line.back()))
		{
			lines = &languages[lower(line.substr(1, line.length() - 2))];
		}
		else if (lines)
		{
			lines->emplace_back(line);
		}
		else if (!line.empty() && ('#' != line.front()) && (';' != line.front()))
		{
			// ROM, patch, and maybe CRC(xxxxxxxx)
			change item;
			std::string_view rest(line);
			auto const crc(rest.rfind("CRC("));
			if (std::string_view::npos != crc)
			{
				item.crc = u32(std::strtoul(std::string(rest.substr(crc + 4)).c_str(), nullptr, 16));
				rest = trim(rest.substr(0, crc));
			}
			auto separator(rest.find('\t'));
			if (std::string_view::npos == separator)
				separator = rest.find(' ');
			if (std::string_view::npos == separator)
				continue;
			item.rom = trim(rest.substr(0, separator));
			item.wanted = trim(rest.substr(separator));
			item.file = files.locate(source, item.wanted);
			result.changes.emplace_back(std::move(item));
		}
	}

	// the language of the menus is known by what they are translated to
	std::vector<char const *> order{ "en_us", "zh_cn", "zh_tw", "ja_jp" };
	if (std::string_view(util::lang_translate("system-names", "names")) == "names_zh")
		order = { "zh_cn", "zh_tw", "en_us", "ja_jp" };
	for (auto const &language : languages)
		order.emplace_back(language.first.c_str());
	for (char const *name : order)
	{
		auto const found(languages.find(name));
		if (languages.end() == found)
			continue;
		std::string title, description;
		for (std::string_view line : found->second)
		{
			if (title.empty())
			{
				title = line;
			}
			else if (!line.empty() || !description.empty())
			{
				if (!description.empty())
					description.append(1, '\n');
				description.append(line);
			}
		}
		while (!description.empty() && ('\n' == description.back()))
			description.pop_back();
		if (!title.empty() && is_utf8(title) && is_utf8(description))
		{
			result.title = std::move(title);
			result.description = std::move(description);
			break;
		}
	}
	if (result.title.empty())
		result.title = source.name;
	return result;
}


// whether a change is for a ROM
bool matches(change const &item, bool by_position, std::string const &name, u32 crc)
{
	if (item.crc && (item.crc == crc))
		return true;
	if (core_stricmp(item.rom.c_str(), name.c_str()))
	{
		// a new revision may be called srb-03.m3 instead of sr-03.m3, it's
		// still the chip at m3
		if (!by_position)
			return false;
		auto const a(item.rom.rfind('.')), b(name.rfind('.'));
		return
				(std::string::npos != a) && (std::string::npos != b) && (2 <= a) && (2 <= b) &&
				!core_strnicmp(item.rom.c_str(), name.c_str(), 2) &&
				!core_stricmp(item.rom.c_str() + a, name.c_str() + b);
	}
	return by_position || !item.crc;
}

u32 crc_of(util::hash_collection const &hashes)
{
	u32 result(0);
	return hashes.crc(result) ? result : 0;
}

bool is_own(patch const &source, game_driver const &driver)
{
	return !core_strnicmp(source.id.c_str(), driver.name, std::strlen(driver.name)) && ('/' == source.id[std::strlen(driver.name)]);
}

// whether a version has every ROM that is changed
bool fits(patch const &source, game_driver const &driver, bool by_position)
{
	std::vector<std::pair<std::string, u32> > roms;
	for (tiny_rom_entry const *rom = driver.rom; rom && !ROMENTRY_ISEND(rom); ++rom)
	{
		if (ROMENTRY_ISFILE(rom))
			roms.emplace_back(rom->name, crc_of(util::hash_collection(rom->hashdata ? rom->hashdata : "")));
	}
	return
			!source.changes.empty() &&
			std::all_of(
				source.changes.begin(),
				source.changes.end(),
				[&roms, by_position] (change const &item)
				{
					return std::any_of(roms.begin(), roms.end(), [&item, by_position] (auto const &rom) { return matches(item, by_position, rom.first, rom.second); });
				});
}


// calls back with offset, length and data (or a single byte to repeat)
template <typename T>
bool for_each_record(std::vector<u8> const &ips, T &&callback)
{
	if ((8 > ips.size()) || std::memcmp(ips.data(), "PATCH", 5))
		return false;
	std::size_t pos(5);
	while (ips.size() >= (pos + 3))
	{
		// the end may be followed by the length of the file
		if (!std::memcmp(&ips[pos], "EOF", 3) && ((ips.size() == (pos + 3)) || (ips.size() == (pos + 6))))
			return true;
		if (ips.size() < (pos + 5))
			return false;
		u32 const offset((u32(ips[pos]) << 16) | (u32(ips[pos + 1]) << 8) | ips[pos + 2]);
		u32 length((u32(ips[pos + 3]) << 8) | ips[pos + 4]);
		pos += 5;
		if (length)
		{
			if (ips.size() < (pos + length))
				return false;
			callback(offset, length, &ips[pos], false);
			pos += length;
		}
		else
		{
			if (ips.size() < (pos + 3))
				return false;
			length = (u32(ips[pos]) << 8) | ips[pos + 1];
			callback(offset, length, &ips[pos + 2], true);
			pos += 3;
		}
	}
	return false;
}

} // anonymous namespace


std::vector<patch> find(emu_options const &options, game_driver const &driver)
{
	std::vector<patch> result;
	std::vector<game_driver const *> const systems(versions(driver));
	library files(options, systems);
	files.sort();
	for (listing const &source : files.files())
	{
		patch item(parse(files, source));
		if (item.changes.empty())
			continue;
		if (std::any_of(result.begin(), result.end(), [&item] (patch const &other) { return other.id == item.id; }))
			continue;
		for (game_driver const *system : systems)
		{
			if (!item.fits && fits(item, *system, false))
				item.fits = system;
		}
		for (game_driver const *system : systems)
		{
			// lists get the checksums wrong, but the folder says what it's for
			if (!item.fits && is_own(item, *system) && fits(item, *system, true))
			{
				item.fits = system;
				item.by_position = true;
			}
		}
		if (&driver != item.fits)
			item.state = patch::OTHER_VERSION;
		else if (!complete(item))
			item.state = patch::INCOMPLETE;
		result.emplace_back(std::move(item));
	}
	// translations are what most people look for
	auto const other =
			[] (patch const &item)
			{
				for (char const *word : { "中文", "汉化", "漢化", "翻译", "翻譯", "Translation", "Chinese" })
				{
					if (std::string::npos != item.title.find(word))
						return false;
				}
				return true;
			};
	std::stable_sort(result.begin(), result.end(), [&other] (patch const &a, patch const &b) { return std::make_pair(a.state, other(a)) < std::make_pair(b.state, other(b)); });
	return result;
}


bool complete(patch const &item)
{
	return std::none_of(item.changes.begin(), item.changes.end(), [] (change const &c) { return c.file.name.empty(); });
}


std::vector<std::string> enabled(emu_options const &options, game_driver const &driver)
{
	std::vector<std::string> result;
	emu_file file(options.cfg_directory(), OPEN_FLAG_READ);
	if (!file.open(SETTINGS_FILE))
	{
		char buffer[4096];
		while (file.gets(buffer, std::size(buffer)))
		{
			// <system>=<patch>|<patch>...
			std::string_view line(buffer);
			line = line.substr(0, line.find_first_of("\r\n"));
			auto const separator(line.find('='));
			if ((std::string_view::npos == separator) || (line.substr(0, separator) != driver.name))
				continue;
			line.remove_prefix(separator + 1);
			while (!line.empty())
			{
				auto const length((std::min)(line.find('|'), line.length()));
				if (length)
					result.emplace_back(line.substr(0, length));
				line.remove_prefix((std::min)(length + 1, line.length()));
			}
		}
	}
	return result;
}


void set_enabled(emu_options const &options, game_driver const &driver, std::vector<std::string> const &ids)
{
	// (while it is still known what the last one was)
	sort_states(options, driver.name, driver.name + patcher(options, driver).key());

	std::string contents;
	{
		emu_file file(options.cfg_directory(), OPEN_FLAG_READ);
		if (!file.open(SETTINGS_FILE))
		{
			char buffer[4096];
			while (file.gets(buffer, std::size(buffer)))
			{
				std::string_view const line(buffer);
				if (line.substr(0, line.find('=')) != driver.name)
					contents.append(line.substr(0, line.find_first_of("\r\n"))).append(1, '\n');
			}
		}
	}
	if (!ids.empty())
	{
		contents.append(driver.name);
		for (std::size_t i = 0; ids.size() > i; ++i)
			contents.append(1, i ? '|' : '=').append(ids[i]);
		contents.append(1, '\n');
	}
	emu_file file(options.cfg_directory(), OPEN_FLAG_WRITE | OPEN_FLAG_CREATE | OPEN_FLAG_CREATE_PATHS);
	if (!file.open(SETTINGS_FILE))
		file.puts(contents);
}


bool conflict(patch const &a, patch const &b)
{
	for (change const &x : a.changes)
	{
		for (change const &y : b.changes)
		{
			if (core_stricmp(x.rom.c_str(), y.rom.c_str()) || x.file.name.empty() || y.file.name.empty())
				continue;
			std::vector<std::pair<u32, u32> > ranges;
			for_each_record(read(x.file), [&ranges] (u32 offset, u32 length, u8 const *, bool) { ranges.emplace_back(offset, offset + length); });
			bool found(false);
			for_each_record(
					read(y.file),
					[&ranges, &found] (u32 offset, u32 length, u8 const *, bool)
					{
						found = found || std::any_of(ranges.begin(), ranges.end(), [offset, length] (auto const &r) { return (r.first < (offset + length)) && (offset < r.second); });
					});
			if (found)
				return true;
		}
	}
	return false;
}


// states say so if they are known to go with the ROMs of their folder
static bool is_marked(std::vector<u8> const &state)
{
	return (32 > state.size()) || (state[9] & 0x40);
}


void sort_states(emu_options const &options, std::string const &from, std::string const &to)
{
	path_iterator paths(options.state_directory());
	std::string path;
	if (!paths.next(path))
		return;

	auto const write =
			[&path] (std::string const &name, std::vector<u8> const &contents)
			{
				emu_file file(path, OPEN_FLAG_WRITE | OPEN_FLAG_CREATE | OPEN_FLAG_CREATE_PATHS);
				if (file.open(name))
					return false;
				bool const good(file.write(contents.data(), contents.size()) == contents.size());
				if (!good)
					file.remove_on_close();
				return good;
			};

	std::string const folder(util::path_concat(path, from));
	bool const first((from != to) && !osd::directory::open(util::path_concat(path, to)));
	osd::directory::ptr const states(osd::directory::open(folder));
	std::vector<std::string> names;
	for (osd::directory::entry const *entry = states ? states->read() : nullptr; entry; entry = states->read())
	{
		if (core_filename_ends_with(entry->name, ".sta"))
			names.emplace_back(entry->name);
	}
	for (std::string const &name : names)
	{
		// the one that is saved automatically is from what ran last, others may be from any
		bool const automatic(name == "auto.sta");
		if (!automatic && !first)
			continue;
		std::string const file(util::path_concat(folder, name));
		std::vector<u8> contents(read(location{ std::string(), file }));
		if (is_marked(contents))
			continue;
		if (automatic)
			contents[9] |= 0x40;
		if (write(util::path_concat(to, name), contents) && automatic && (from != to))
			osd_file::remove(file);
	}
}


patcher::patcher(emu_options const &options, game_driver const &driver)
{
	std::vector<std::string> const ids(enabled(options, driver));
	if (ids.empty())
		return;
	for (patch &item : find(options, driver))
	{
		if ((patch::USABLE == item.state) && (ids.end() != std::find(ids.begin(), ids.end(), item.id)))
			m_patches.emplace_back(std::move(item));
	}
}


std::string patcher::key() const
{
	if (m_patches.empty())
		return std::string();
	std::string ids;
	for (patch const &item : m_patches)
		ids.append(item.id).append(1, '|');
	return util::string_format("_ips%08x", u32(util::crc32_creator::simple(ids.data(), ids.length())));
}


bool patcher::wants(std::string const &name, util::hash_collection const &hashes) const
{
	u32 const crc(crc_of(hashes));
	for (patch const &item : m_patches)
	{
		if (std::any_of(item.changes.begin(), item.changes.end(), [&item, &name, crc] (change const &c) { return matches(c, item.by_position, name, crc); }))
			return true;
	}
	return false;
}


bool patcher::apply(std::string const &name, util::hash_collection const &hashes, std::vector<u8> &data) const
{
	bool result(false);
	u32 const crc(crc_of(hashes));
	for (patch const &item : m_patches)
	{
		for (change const &c : item.changes)
		{
			if (!matches(c, item.by_position, name, crc))
				continue;
			std::vector<u8> changed(data); // all of it or nothing
			bool const good(for_each_record(
					read(c.file),
					[&changed] (u32 offset, u32 length, u8 const *source, bool repeat)
					{
						if (changed.size() < (std::size_t(offset) + length))
							changed.resize(std::size_t(offset) + length);
						if (repeat)
							std::fill_n(changed.begin() + offset, length, *source);
						else
							std::copy_n(source, length, changed.begin() + offset);
					}));
			if (good)
			{
				data = std::move(changed);
				osd_printf_verbose("%s: patched with %s\n", name, c.wanted);
			}
			else
				osd_printf_error("%s: %s is not a good IPS file\n", name, c.wanted);
			result = true;
		}
	}
	return result;
}

} // namespace ipspatch
