// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    romcompat.ipp

    Runs ROM sets that were made for an older MAME.  Part of romload.cpp.

***************************************************************************/

#include "romcompat.h"

namespace romcompat {

namespace {

struct search_entry { char const *set; char const *zip; bool machine; };
struct renamed_entry { char const *old; char const *current; };
struct changed_entry { char const *set; u32 crc; u32 older; };
struct disk_entry { char const *set; char const *sha1; char const *folder; char const *name; char const *older; };

#include "romcompat_data.ipp"


int level(emu_options const &options)
{
	return options.int_value(OPTION_ROMCOMPAT);
}


// the tables are sorted by their first member
template <typename T, std::size_t N>
std::span<T const> rows(T const (&table)[N], char const *T::*key, std::string_view value)
{
	auto const first(std::lower_bound(std::begin(table), std::end(table), value, [key] (T const &a, std::string_view b) { return a.*key < b; }));
	auto const last(std::find_if(first, std::end(table), [key, value] (T const &a) { return a.*key != value; }));
	return std::span<T const>(first, last);
}


std::unique_ptr<emu_file> open_file(emu_options const &options, std::vector<std::string> const &paths, u32 openflags, std::string const &name, u32 crc, bool strict, bool &mismatch)
{
	auto file(std::make_unique<emu_file>(options.media_path(), paths, openflags));
	file->set_restrict_to_mediapath(1);
	std::error_condition err(file->open(name, crc));
	while (!err)
	{
		// opening falls back to the name if no checksum matches
		u32 actual;
		if (!strict || (file->hashes(std::string_view(&util::hash_collection::HASH_CRC, 1)).crc(actual) && (actual == crc)))
			return file;
		mismatch = true;
		err = file->open_next();
	}
	return nullptr;
}


std::string sha1_string(util::hash_collection const &hashes)
{
	util::sha1_t sha1;
	return hashes.sha1(sha1) ? sha1.as_string() : std::string();
}

} // anonymous namespace


rom_file open_rom(emu_options const &options, std::vector<std::string> const &searchpath, u32 openflags, std::string const &name, util::hash_collection const &hashes)
{
	rom_file result;
	int const compat(level(options));
	u32 crc;
	if (!hashes.crc(crc))
	{
		auto file(std::make_unique<emu_file>(options.media_path(), searchpath, openflags));
		file->set_restrict_to_mediapath(1);
		if (!file->open(name))
			result.file = std::move(file);
		return result;
	}

	bool mismatch(OFF == compat);
	if ((OFF < compat) && !searchpath.empty())
	{
		// the right contents in the usual places, then where older sets had them
		result.file = open_file(options, searchpath, openflags, name, crc, true, mismatch);
		if (result.file)
			return result;
		std::vector<std::string> const zips(older_zips(options, searchpath.front()));
		if (!zips.empty())
		{
			result.file = open_file(options, zips, openflags, name, crc, true, mismatch);
			if (result.file)
				return result;
		}

		// what they had instead
		if (FULL <= compat)
		{
			for (changed_entry const &entry : rows(f_changed, &changed_entry::set, searchpath.front()))
			{
				if (entry.crc == crc)
				{
					if (entry.older <= 1)
					{
						result.expendable = true;
						result.selectable = entry.older;
						continue;
					}
					result.file = open_file(options, searchpath, openflags, name, entry.older, true, mismatch);
					if (!result.file && !zips.empty())
						result.file = open_file(options, zips, openflags, name, entry.older, true, mismatch);
					if (result.file)
					{
						result.older = true;
						return result;
					}
				}
			}
		}
	}

	// anything with the right name, as reporting a bad checksum helps more than "not found"
	if (mismatch)
	{
		result.file = open_file(options, searchpath, openflags, name, crc, false, mismatch);
		result.older = result.file && result.expendable;
	}
	return result;
}


std::vector<std::string> older_zips(emu_options const &options, std::string_view set)
{
	std::vector<std::string> result;
	if (OFF < level(options))
	{
		for (search_entry const &entry : rows(f_search, &search_entry::set, set))
			result.emplace_back(entry.zip);
	}
	return result;
}


std::vector<disk_file> older_disks(emu_options const &options, std::string_view set, util::hash_collection const &hashes)
{
	std::vector<disk_file> result;
	int const compat(level(options));
	if (OFF < compat)
	{
		std::string const sha1(sha1_string(hashes));
		for (disk_entry const &entry : rows(f_disks, &disk_entry::set, set))
		{
			if ((sha1 == entry.sha1) && ((FULL <= compat) || (sha1 == entry.older)))
				result.emplace_back(disk_file{ entry.folder, entry.name });
		}
	}
	return result;
}


bool is_older_disk(emu_options const &options, util::hash_collection const &wanted, util::hash_collection const &found)
{
	if (FULL > level(options))
		return false;
	std::string const newer(sha1_string(wanted)), older(sha1_string(found));
	return std::any_of(
			std::begin(f_disks),
			std::end(f_disks),
			[&newer, &older] (disk_entry const &entry) { return (newer == entry.sha1) && (older == entry.older); });
}


u8 usable_bios(emu_options const &options, device_t const &device)
{
	u8 const current(device.system_bios());
	if (!current || (FULL > level(options)))
		return current;

	std::vector<std::string> const searchpath(device.searchpath());
	bool newer(false);
	auto const complete(
			[&options, &device, &searchpath, &newer] (u8 bios) -> bool
			{
				for (rom_entry const *region = rom_first_region(device); region; region = rom_next_region(region))
				{
					for (rom_entry const *rom = rom_first_file(region); rom; rom = rom_next_file(rom))
					{
						if ((ROM_GETBIOSFLAGS(rom) != bios) || ROM_ISOPTIONAL(rom))
							continue;
						util::hash_collection const hashes(rom->hashdata());
						if (hashes.flag(util::hash_collection::FLAG_NO_DUMP))
							continue;
						rom_file const found(open_rom(options, searchpath, OPEN_FLAG_READ | OPEN_FLAG_NO_PRELOAD, rom->name(), hashes));
						if (!found.file)
						{
							newer = newer || found.expendable;
							return false;
						}
					}
				}
				return true;
			});
	if (complete(current) || !newer)
		return current;
	for (rom_entry const &rom : device.rom_region_vector())
	{
		if (ROMENTRY_ISSYSTEM_BIOS(&rom) && (ROM_GETBIOSFLAGS(&rom) != current) && complete(ROM_GETBIOSFLAGS(&rom)))
			return ROM_GETBIOSFLAGS(&rom);
	}
	return current;
}


u8 blank(std::string_view region)
{
	// rewritable memory is all ones when new; anywhere else zeros do the least
	// harm, as most CPUs take them for no-ops
	for (char const *const kind : { "eeprom", "nvram", "flash", "tpm", "i2c" })
	{
		if (region.find(kind) != std::string_view::npos)
			return 0xff;
	}
	return 0x00;
}


char const *current_name(std::string_view old)
{
	auto const found(rows(f_renamed, &renamed_entry::old, old));
	return found.empty() ? nullptr : found.front().current;
}


void for_each_machine_in(std::string_view zip, std::function<void (char const *)> const &callback)
{
	static std::vector<search_entry const *> const by_zip(
			[] ()
			{
				std::vector<search_entry const *> result;
				for (search_entry const &entry : f_search)
				{
					if (entry.machine)
						result.emplace_back(&entry);
				}
				std::sort(result.begin(), result.end(), [] (search_entry const *a, search_entry const *b) { return std::string_view(a->zip) < b->zip; });
				return result;
			}());
	auto const first(std::lower_bound(by_zip.begin(), by_zip.end(), zip, [] (search_entry const *a, std::string_view b) { return a->zip < b; }));
	for (auto it = first; (by_zip.end() != it) && (zip == (*it)->zip); ++it)
		callback((*it)->set);
}

} // namespace romcompat
