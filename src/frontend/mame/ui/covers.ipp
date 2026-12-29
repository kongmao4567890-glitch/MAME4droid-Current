// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    ui/covers.ipp

    Covers are read and drawn by a few threads, as the EX emulators do, so
    that the list goes on moving: those on the display first, those that
    were scrolled past not at all. What was drawn is kept for the way back
    from a game. This is a part of selmenu.cpp.

***************************************************************************/

namespace {

/// What is in the folders with pictures: asking for files that aren't there takes much longer.
class picture_folders
{
public:
	struct entry { std::string name; u64 size; bool folder; };
	using listing = std::unordered_map<std::string, entry>;

	std::shared_ptr<listing const> get(std::string const &path)
	{
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			auto const found(m_listings.find(path));
			if (m_listings.end() != found)
				return found->second;
		}
		auto const result(std::make_shared<listing>());
		if (osd::directory::ptr const directory = osd::directory::open(path))
		{
			while (osd::directory::entry const *const item = directory->read())
				result->emplace(strmakelower(item->name), entry{ item->name, item->size, osd::directory::entry::entry_type::DIR == item->type });
		}
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_listings.insert_or_assign(path, result).first->second;
	}

	void forget()
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_listings.clear();
	}

private:
	std::mutex m_mutex;
	std::map<std::string, std::shared_ptr<listing const> > m_listings;
};


bool load_picture(bitmap_argb32 &bitmap, std::string const &path, std::string const &name)
{
	emu_file file(path, OPEN_FLAG_READ);
	if (file.open(name))
		return false;
	std::string const lower(strmakelower(name));
	if (core_filename_ends_with(lower, ".jpg") || core_filename_ends_with(lower, ".jpeg"))
		render_load_jpeg(bitmap, file);
	else if (core_filename_ends_with(lower, ".bmp"))
		render_load_msdib(bitmap, file);
	else
		render_load_png(bitmap, file);
	return bitmap.valid();
}

// not larger than that
void shrink_picture(bitmap_argb32 &bitmap, int most)
{
	int const longer((std::max)(bitmap.width(), bitmap.height()));
	if (longer <= most)
		return;
	bitmap_argb32 small((std::max)(bitmap.width() * most / longer, 1), (std::max)(bitmap.height() * most / longer, 1));
	render_resample_argb_bitmap_hq(small, bitmap, render_color{ 1.0F, 1.0F, 1.0F, 1.0F }, true);
	bitmap = std::move(small);
}

} // anonymous namespace


class menu_select_launch::cover_loader
{
public:
	static cover_loader &instance()
	{
		static cover_loader result;
		return result;
	}

	/// All that is wanted now, the most important first: what was wanted before and isn't there is dropped.
	void submit(std::vector<cover_job> &&jobs)
	{
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_waiting.clear();
			for (cover_job &job : jobs)
			{
				if (m_working.end() == m_working.find(job.key))
					m_waiting.emplace_back(std::move(job));
			}
			if (m_waiting.empty())
				return;
			std::size_t const most(std::clamp(std::thread::hardware_concurrency() / 2, 2U, 4U));
			while (m_threads.size() < (std::min)(most, m_waiting.size()))
				m_threads.emplace_back([this] () { run(); });
		}
		m_condition.notify_all();
	}

	/// Some of what is done.
	std::vector<cover_done> take(std::size_t most)
	{
		std::vector<cover_done> result;
		std::lock_guard<std::mutex> lock(m_mutex);
		while (!m_done.empty() && (most > result.size()))
		{
			result.emplace_back(std::move(m_done.front()));
			m_done.pop_front();
		}
		return result;
	}

	/// Pictures were added or went.
	void forget_folders() { m_folders.forget(); }

	/// Where small copies of large pictures go.
	void set_small_folder(std::string &&path)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_small = std::move(path);
	}

	// drawn covers for the way back from a game (only for the thread with the menus)
	struct kept { std::shared_ptr<cover_pixels const> pixels; bool found = false; int style = 0, width = 0, height = 0; u64 used = 0; };
	kept const *recall(std::uintptr_t key)
	{
		auto const found(m_kept.find(key));
		if (m_kept.end() == found)
			return nullptr;
		found->second.used = ++m_uses;
		return &found->second;
	}
	void keep(std::uintptr_t key, kept &&cover)
	{
		constexpr std::size_t MOST(64 << 20);
		drop(key);
		cover.used = ++m_uses;
		m_kept_bytes += cover.pixels->bytes();
		m_kept.emplace(key, std::move(cover));
		while ((MOST < m_kept_bytes) && (1 < m_kept.size()))
			drop(std::min_element(m_kept.begin(), m_kept.end(), [] (auto const &a, auto const &b) { return a.second.used < b.second.used; })->first);
	}
	void drop(std::uintptr_t key)
	{
		auto const found(m_kept.find(key));
		if (m_kept.end() == found)
			return;
		m_kept_bytes -= found->second.pixels->bytes();
		m_kept.erase(found);
	}

private:
	cover_loader() { }
	~cover_loader()
	{
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_quit = true;
		}
		m_condition.notify_all();
		for (std::thread &thread : m_threads)
			thread.join();
	}

	void run()
	{
#if defined(__linux__)
		setpriority(PRIO_PROCESS, gettid(), 10); // (the preview goes first)
#endif
		while (true)
		{
			cover_job job;
			std::string small;
			{
				std::unique_lock<std::mutex> lock(m_mutex);
				m_condition.wait(lock, [this] () { return m_quit || !m_waiting.empty(); });
				if (m_quit)
					return;
				job = std::move(m_waiting.front());
				m_waiting.pop_front();
				m_working.emplace(job.key);
				small = m_small;
			}
			cover_done done;
			done.key = job.key;
			done.serial = job.serial;
			done.looked = job.look;
			done.style = job.design.look();
			done.width = job.width;
			done.height = job.height;
			bitmap_argb32 copy;
			std::string copy_name;
			if (job.look && job.driver)
				done.found = look(job, small, copy, copy_name);
			if (done.found || (!job.look && job.design.texts))
			{
				auto const pixels(std::make_shared<cover_pixels>());
				pixels->front.allocate(job.width, job.height);
				tall_render_front(pixels->front, job.design);
				if (TALL_BOX == job.design.style)
				{
					pixels->side.allocate((std::max)(job.side_width, 4), job.height);
					tall_render_side(pixels->side, job.design);
				}
				done.pixels = pixels;
			}
			{
				std::lock_guard<std::mutex> lock(m_mutex);
				m_working.erase(job.key);
				m_done.emplace_back(std::move(done));
			}
			if (copy.valid())
			{
				emu_file file(small, OPEN_FLAG_WRITE | OPEN_FLAG_CREATE | OPEN_FLAG_CREATE_PATHS);
				if (!file.open(copy_name))
					util::png_write_bitmap(file, nullptr, copy, 0, nullptr);
			}
		}
	}

	// true if there is a picture
	bool look(cover_job &job, std::string const &small, bitmap_argb32 &copy, std::string &copy_name)
	{
		static constexpr char const *EXTENSIONS[] = { ".png", ".jpg", ".jpeg", ".bmp" };
		char const *names[2] = { job.driver->name, nullptr };
		if (std::strcmp(job.driver->parent, "0"))
		{
			int const parent(driver_list::find(job.driver->parent));
			if ((0 <= parent) && !(driver_list::driver(parent).flags & machine_flags::IS_BIOS_ROOT))
				names[1] = driver_list::driver(parent).name;
		}
		bitmap_argb32 &picture(job.design.picture);
		for (tall_folder const &folder : job.folders)
		{
			auto const listing(m_folders.get(folder.path));
			picture.reset();
			for (char const *const name : names)
			{
				if (!name || picture.valid())
					break;

				// the last one taken while playing, or one of its name
				auto const own(listing->find(name));
				if ((listing->end() != own) && own->second.folder)
				{
					for (char const *const extension : EXTENSIONS)
					{
						if (load_picture(picture, folder.path, util::path_concat(own->second.name, std::string("0000") + extension)))
							break;
					}
				}
				for (char const *const extension : EXTENSIONS)
				{
					auto const file(picture.valid() ? listing->end() : listing->find(std::string(name) + extension));
					if (listing->end() == file)
						continue;

					// large ones take long: there may be a small copy
					std::string key;
					if ((400U << 10) < file->second.size)
					{
						u64 hash(1469598103934665603ULL);
						for (char const ch : util::string_format("%s/%s/%u", folder.path, file->second.name, file->second.size))
							hash = (hash ^ u8(ch)) * 1099511628211ULL;
						key = util::string_format("%016x.png", hash);
						if (load_picture(picture, small, key))
							continue;
					}
					if (load_picture(picture, folder.path, file->second.name) && !key.empty() && (1000 <= (std::max)(picture.width(), picture.height())))
					{
						shrink_picture(picture, 560);
						copy.allocate(picture.width(), picture.height());
						for (int y = 0; picture.height() > y; ++y)
							std::copy_n(&picture.pix(y), picture.width(), &copy.pix(y));
						copy_name = std::move(key);
					}
				}
			}
			if (picture.valid() && (folder.chosen || !(folder.screens && tall_nearly_one_color(picture))))
			{
				// (screens are shown in the shape of a display)
				job.design.aspect = !folder.screens ? (float(picture.width()) / float(picture.height())) : (picture.width() > picture.height()) ? (4.0F / 3.0F) : 0.75F;
				return true;
			}
			copy.reset();
		}
		return false;
	}

	std::mutex m_mutex;
	std::condition_variable m_condition;
	std::deque<cover_job> m_waiting;
	std::set<std::uintptr_t> m_working;
	std::deque<cover_done> m_done;
	std::vector<std::thread> m_threads;
	std::string m_small;
	bool m_quit = false;
	picture_folders m_folders;

	std::map<std::uintptr_t, kept> m_kept;
	std::size_t m_kept_bytes = 0;
	u64 m_uses = 0;
};
