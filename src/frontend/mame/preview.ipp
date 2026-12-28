// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    preview.ipp - see preview.h; part of mame.cpp

***************************************************************************/

#include "preview.h"

#include "render.h"
#include "rendlay.h"
#include "rendersw.hxx"

#include "png.h"

#include <algorithm>
#include <atomic>
#include <bitset>
#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_set>

#if !defined(_WIN32)
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif


// the file both processes use, from the OSD, and the folder for pictures after a |
std::string myosd_preview_file();


namespace preview {

namespace {

constexpr u32 VERSION = 0x50563033;
constexpr int PICTURES = 3;
constexpr std::size_t LONGEST_NAME = 64;

constexpr u32 STALE = 1500;             // the list is gone if it hasn't been drawn for this long (ms)
constexpr u32 STUCK = 3000;             // what doesn't let go of a system for this long is stopped (ms)
constexpr u32 PICTURE_TIME = 33;        // between pictures (ms)
constexpr double HURRIED = 8.0;         // self test and the like, as fast as it can (emulated seconds)
constexpr u32 LONGEST_HURRY = 1500;     // but no longer than this (ms)
constexpr u32 LONGEST_SHOW = 90000;     // a phone runs on a battery (ms)

// looking for a picture to keep
constexpr double FIRST_LOOK = 3.0;      // (emulated seconds)
constexpr double LAST_LOOK = 25.0;
constexpr u32 LOOK_TIME = 2000;         // is enough if there is one (ms)
constexpr u32 LONGEST_LOOK = 8000;      // otherwise (ms)
constexpr u32 LONGEST_MAKE = 25000;     // from start to end, stopped after that (ms)
constexpr int ATTEMPTS = 3;             // it may be the system that makes it crash

enum : u32
{
	SHOW,
	KEEP            // only make a picture of it to keep
};

struct picture
{
	std::atomic<u32>    request;
	u32                 width;
	u32                 height;
	u32                 pixels[LARGEST_PICTURE * LARGEST_PICTURE];
};

struct shared_area
{
	std::atomic<u32>    version;

	// written by the list
	std::atomic<u32>    request;        // changes with the name
	std::atomic<u32>    alive;          // when it was drawn last
	std::atomic<u32>    speed;
	std::atomic<u32>    sound;
	std::atomic<u32>    purpose;
	char                name[LONGEST_NAME];

	// written by the other process
	std::atomic<u32>    process;
	std::atomic<u32>    serving;        // the request it has seen
	std::atomic<u32>    done;           // the request it has finished with
	std::atomic<u32>    busy;           // still set if it crashed
	std::atomic<u32>    count;          // of pictures
	picture             pictures[PICTURES];
};

static_assert(std::atomic<u32>::is_always_lock_free);

bool f_serving = false;


u32 now()
{
	// this clock is the same for all processes
	return u32(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

u32 since(u32 time)
{
	s32 const result(now() - time);
	return (0 < result) ? result : 0;
}

std::string shared_file()
{
	std::string const both(myosd_preview_file());
	return both.substr(0, both.find('|'));
}

std::string const &picture_folder()
{
	static std::string const result(
			[] ()
			{
				std::string const both(myosd_preview_file());
				auto const separator(both.find('|'));
				return (std::string::npos == separator) ? std::string() : both.substr(separator + 1);
			}());
	return result;
}

std::string picture_file(std::string_view name)
{
	return picture_folder() + '/' + std::string(name) + ".png";
}

bool exists(std::string const &path)
{
#if defined(_WIN32)
	return false;
#else
	return !::access(path.c_str(), F_OK);
#endif
}


shared_area *map(std::string const &path)
{
	shared_area *result(nullptr);
#if !defined(_WIN32)
	int const file(path.empty() ? -1 : ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600));
	if (0 <= file)
	{
		if (!::ftruncate(file, sizeof(shared_area)))
		{
			void *const memory(::mmap(nullptr, sizeof(shared_area), PROT_READ | PROT_WRITE, MAP_SHARED, file, 0));
			if (MAP_FAILED != memory)
				result = reinterpret_cast<shared_area *>(memory);
		}
		::close(file);
	}
	if (result && (VERSION != result->version))
	{
		// (all zero is fine for a start)
		result->serving = u32(result->request);
		result->done = u32(result->request);
		result->busy = 0;
		result->version = VERSION;
	}
#endif
	return result;
}


// the end of the list for one of the other processes
class line
{
public:
	line(char const *suffix) : m_suffix(suffix) { }

	shared_area *shared()
	{
		if (!m_shared && !m_tried && !f_serving)
		{
			m_tried = true;
			std::string const path(shared_file());
			if (!path.empty())
				m_shared = map(path + m_suffix);
			if (m_shared)
				m_shared->process = 0; // that was another time
		}
		return m_shared;
	}

	bool open() const { return m_shared && m_started; }
	bool recent() const { return m_started && (STALE > since(m_shown)); }
	bool taken() const { return m_shared->serving == m_shared->request; }
	bool done() const { return m_shared->done == m_shared->request; }
	bool is(std::string_view name) const { return m_started && (m_name == name); }

	// returns true if it has been away
	bool stay()
	{
		bool const result(m_started && (STALE <= since(m_shown)));
		m_shown = now();
		m_shared->alive = m_shown;
		return result;
	}

	void ask(char const *name, u32 purpose)
	{
		m_started = true;
		m_name = name;
		m_asked = m_shown;
		std::strncpy(m_shared->name, name, std::size(m_shared->name) - 1);
		m_shared->purpose = purpose;
		m_shared->request.fetch_add(1, std::memory_order_release);
	}

	void stop()
	{
		if (m_shared && m_started)
		{
			m_started = false;
			m_name.clear();
			m_shared->name[0] = 0;
			m_shared->request.fetch_add(1, std::memory_order_release);
		}
	}

	// it is busy with something it can't be called away from
	void kill_after(u32 time)
	{
#if !defined(_WIN32)
		if (!m_shared->process || (time >= since(m_asked)))
			return;
		u32 const process(m_shared->process.exchange(0));
		if (process && (u32(::getpid()) != process))
			::kill(process, SIGKILL);
		m_shared->busy = taken() ? 1 : 0; // not the fault of what is wanted now if that hasn't been tried yet
		m_asked = m_shown;
#endif
	}

private:
	char const *const   m_suffix;
	shared_area *       m_shared = nullptr;
	bool                m_tried = false;
	std::string         m_name;
	bool                m_started = false;
	u32                 m_shown = 0;
	u32                 m_asked = 0;
};

line f_show("");
line f_make("2");
bool f_sound = false;
u32 f_fetched = 0;
std::unordered_set<std::string> f_made; // or tried


// the other processes
shared_area *f_shared = nullptr;
std::string f_name;
u32 f_request = 0;
u32 f_begin = 0;
u32 f_show_begin = 0;
u32 f_last_picture = 0;
u32 f_speed = 0;
bool f_visible = false;

bool f_look = false;                    // for a picture to keep
double f_next_look = 0.0;
unsigned f_best = 0;
int f_best_width = 0, f_best_height = 0;
std::unique_ptr<u32 []> f_best_pixels;


bool abandoned()
{
	return (f_shared->request != f_request) || (STALE < since(f_shared->alive));
}


// names of systems that crashed or had nothing to show have a mark for each attempt
std::string attempt_file(int attempt)
{
	return picture_folder() + '/' + f_name + ".t" + char('0' + attempt);
}

bool mark_attempt()
{
	for (int i = 1; ATTEMPTS >= i; ++i)
	{
		if (exists(attempt_file(i)))
			continue;
		if (std::FILE *const file = std::fopen(attempt_file(i).c_str(), "wb"))
			std::fclose(file);
		return true;
	}
	return false;
}

void unmark_attempts()
{
	for (int i = 1; ATTEMPTS >= i; ++i)
		std::remove(attempt_file(i).c_str());
}


// how much there is to see: colours, if they aren't all in one corner
unsigned judge(u32 const *pixels, int width, int height)
{
	std::bitset<32768> seen;
	unsigned different(0), total(0);
	for (int i = 0; (width * height) > i; i += 3)
	{
		u32 const pixel(pixels[i]);
		seen.set(((pixel >> 9) & 0x7c00) | ((pixel >> 6) & 0x03e0) | ((pixel >> 3) & 0x001f));
		++total;
		if (pixel != pixels[0])
			++different;
	}
	unsigned const covered((std::min)((different * 100) / total, 50U)); // half of it is as good as all
	return (3 > covered) ? 0 : ((1 + (std::min<unsigned>)(seen.count(), 400)) * covered);
}


bool draw(running_machine &machine, picture &destination, int &width, int &height)
{
	// as large as fits, in the shape it has on a real screen
	render_target &target(machine.video().snapshot_target());
	float const aspect(std::clamp(target.current_view().effective_aspect(), 0.25F, 4.0F));
	width = (1.0F <= aspect) ? LARGEST_PICTURE : int(LARGEST_PICTURE * aspect);
	height = (1.0F <= aspect) ? int(LARGEST_PICTURE / aspect) : LARGEST_PICTURE;

	target.set_bounds(width, height, 1.0F);
	render_primitive_list &primitives(target.get_primitives());
	primitives.acquire_lock();
	software_renderer<u32, 0,0,0, 16,8,0, false, true>::draw_primitives(primitives, destination.pixels, width, height, width);
	primitives.release_lock();
	return true;
}


void look(u32 const *pixels, int width, int height)
{
	unsigned const value(judge(pixels, width, height));
	if (value <= f_best)
		return;
	f_best = value;
	f_best_width = width;
	f_best_height = height;
	if (!f_best_pixels)
		f_best_pixels = std::make_unique<u32 []>(LARGEST_PICTURE * LARGEST_PICTURE);
	std::copy_n(pixels, width * height, f_best_pixels.get());
}


void keep_best()
{
	if (!f_look)
		return;
	f_look = false;
	if (!f_best || !f_best_pixels)
		return;

	// complete or not at all, there may be no time to finish it
	std::string const path(picture_file(f_name)), unfinished(path + ((KEEP == f_shared->purpose) ? ".new2" : ".new"));
	util::core_file::ptr file;
	if (util::core_file::open(unfinished, OPEN_FLAG_WRITE | OPEN_FLAG_CREATE, file))
		return;
	bitmap_rgb32 bitmap(f_best_pixels.get(), f_best_width, f_best_height, f_best_width);
	util::png_info info;
	bool const good(!util::png_write_bitmap(*file, &info, bitmap, 0, nullptr));
	file.reset();
	if (!good || std::rename(unfinished.c_str(), path.c_str()))
		std::remove(unfinished.c_str());
	else
		unmark_attempts();
}


void take_picture(running_machine &machine, bool publish)
{
	u32 const count(f_shared->count + 1);
	picture &destination(f_shared->pictures[count % PICTURES]);
	int width, height;
	draw(machine, destination, width, height);

	double const time(machine.time().as_double());
	if (f_look && (f_next_look <= time))
	{
		f_next_look = time + 1.0;
		look(destination.pixels, width, height);
	}
	if (!publish)
		return;

	// nothing as long as the screen is blank
	if (!f_visible)
	{
		unsigned different(0);
		u32 const first(destination.pixels[0]);
		for (int i = 0; (width * height) > i; i += 7)
		{
			if (destination.pixels[i] != first)
				++different;
		}
		if ((width * height / 7 / 100) > different)
			return;
		f_visible = true;
	}

	destination.width = width;
	destination.height = height;
	destination.request = f_request;
	f_shared->count.store(count, std::memory_order_release);
}

} // anonymous namespace


//-------------------------------------------------
//  the list
//-------------------------------------------------

bool available()
{
	return f_show.shared() != nullptr;
}


void show(char const *name, int speed, bool sound)
{
	shared_area *const shared(f_show.shared());
	if (!shared)
		return;

	bool const back(f_show.stay()); // it has been stopped then
	shared->speed = speed;
	if (back || !f_show.is(name) || (f_sound != sound))
	{
		f_sound = sound;
		shared->sound = sound ? 1 : 0;
		f_show.ask(name, SHOW);
	}
	else if (!f_show.taken())
	{
		f_show.kill_after(STUCK);
	}
}


void stop()
{
	f_show.stop();
	f_make.stop();
}


bool fetch(bitmap_rgb32 &bitmap, int &width, int &height)
{
	if (!f_show.open())
		return false;
	shared_area const &shared(*f_show.shared());
	u32 const count(shared.count.load(std::memory_order_acquire));
	if (count == f_fetched)
		return false;
	picture const &source(shared.pictures[count % PICTURES]);
	if (source.request != shared.request)
		return false;
	f_fetched = count;
	width = std::clamp<int>(source.width, 1, LARGEST_PICTURE);
	height = std::clamp<int>(source.height, 1, LARGEST_PICTURE);
	if ((bitmap.width() < LARGEST_PICTURE) || (bitmap.height() < LARGEST_PICTURE))
		bitmap.allocate(LARGEST_PICTURE, LARGEST_PICTURE);
	for (int y = 0; height > y; ++y)
		std::copy_n(&source.pixels[y * width], width, &bitmap.pix(y));
	return true;
}


bool failed()
{
	return f_show.open() && f_show.done();
}


bool wanted()
{
	return f_show.recent();
}


bool has_picture(char const *name)
{
	return !picture_folder().empty() && exists(picture_file(name));
}


bool kept_picture(char const *name, bitmap_rgb32 &bitmap, int &width, int &height)
{
	if (picture_folder().empty())
		return false;
	util::core_file::ptr file;
	if (util::core_file::open(picture_file(name), OPEN_FLAG_READ, file))
		return false;
	util::png_info info;
	if (info.read_file(*file) || (LARGEST_PICTURE < info.width) || (LARGEST_PICTURE < info.height) || (8 != info.bit_depth) || (2 != info.color_type) || info.expand_buffer_8bit())
		return false;
	width = info.width;
	height = info.height;
	if ((bitmap.width() < LARGEST_PICTURE) || (bitmap.height() < LARGEST_PICTURE))
		bitmap.allocate(LARGEST_PICTURE, LARGEST_PICTURE);
	u8 const *source(info.image.get());
	for (int y = 0; height > y; ++y)
	{
		u32 *destination(&bitmap.pix(y));
		for (int x = 0; width > x; ++x, source += 3)
			*destination++ = rgb_t(source[0], source[1], source[2]);
	}
	return true;
}


bool ready_for_picture()
{
	if (picture_folder().empty() || !f_make.shared())
		return false;
	bool const back(f_make.stay());
	if (!f_make.open() || back || f_make.done())
		return true;
	f_make.kill_after(LONGEST_MAKE);
	return false;
}


void make_picture(char const *name)
{
	// once is enough
	if (f_make.shared() && f_made.emplace(name).second && !has_picture(name))
		f_make.ask(name, KEEP);
}


bool pictures_wanted()
{
	return f_make.recent();
}


//-------------------------------------------------
//  the processes that run systems
//-------------------------------------------------

bool serving()
{
	return f_serving;
}


bool hurrying()
{
	return f_serving && !f_show_begin;
}


bool wait_request(std::string &name, bool &sound)
{
	if (!f_serving)
	{
		f_shared = map(shared_file());
		if (!f_shared)
			return false;
		f_serving = true;
#if !defined(_WIN32)
		if (!picture_folder().empty())
			::mkdir(picture_folder().c_str(), 0700);
#endif
		// don't try what made the last one crash again
		if (f_shared->busy)
		{
			f_request = f_shared->serving;
			f_shared->done = f_request;
		}
		else
		{
			f_request = f_shared->request - 1;
		}
		f_shared->busy = 0;
	}
	while (true)
	{
#if !defined(_WIN32)
		f_shared->process = ::getpid();
#endif
		u32 const request(f_shared->request.load(std::memory_order_acquire));
		if ((request != f_request) && (STALE > since(f_shared->alive)))
		{
			char buffer[LONGEST_NAME];
			std::copy(std::begin(f_shared->name), std::end(f_shared->name), std::begin(buffer));
			buffer[std::size(buffer) - 1] = 0;
			sound = f_shared->sound != 0;
			bool const keep(KEEP == f_shared->purpose);
			if (request == f_shared->request.load(std::memory_order_acquire))
			{
				f_request = request;
				f_shared->serving = request;
				f_name = buffer;
				f_look = !f_name.empty() && !picture_folder().empty() && !exists(picture_file(f_name));
				if (f_name.empty() || (keep && (!f_look || !mark_attempt())))
				{
					// nothing at the moment
					f_shared->done = request;
				}
				else
				{
					f_shared->busy = 1;
					f_begin = now();
					f_show_begin = 0;
					f_last_picture = 0;
					f_speed = 0;
					f_visible = false;
					f_next_look = FIRST_LOOK;
					f_best = 0;
					name = f_name;
					sound = sound && !keep;
					return true;
				}
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
}


void finished()
{
	bool const left(abandoned());
	keep_best();
	if (left && (KEEP == f_shared->purpose))
		unmark_attempts(); // not its fault
	f_shared->done = f_request;
	f_shared->busy = 0;
}


void frame(running_machine &machine)
{
	if (machine_phase::RUNNING != machine.phase())
	{
		// this is how to leave while it's loading
		if ((machine_phase::INIT == machine.phase()) && abandoned())
			throw emu_fatalerror("preview: not wanted any more");
		return;
	}
	if (machine.scheduled_event_pending())
		return;
	bool const keep(KEEP == f_shared->purpose);
	if (abandoned() || (f_show_begin && (LONGEST_SHOW < since(f_show_begin))))
	{
		machine.schedule_exit();
		return;
	}

	video_manager &video(machine.video());
	double const time(machine.time().as_double());
	if (!f_show_begin)
	{
		// as fast as it can
		if (!f_speed)
		{
			f_speed = 1;
			f_begin = now();
			video.set_throttled(false);
			video.set_frameskip(10);
		}
		if (keep)
		{
			if ((f_next_look <= time) && !video.skip_this_frame())
				take_picture(machine, false);
			if ((LAST_LOOK <= time) || ((f_best ? LOOK_TIME : LONGEST_LOOK) <= since(f_begin)))
				machine.schedule_exit();
			return;
		}
		if ((HURRIED <= time) || (LONGEST_HURRY <= since(f_begin)))
		{
			f_show_begin = (std::max)(now(), 1U);
			f_speed = 0;
			video.set_throttled(true);
		}
		else if (!f_look)
		{
			return; // the picture that was kept is there until it's worth looking at
		}
	}
	if (f_look && (LAST_LOOK <= time))
		keep_best();

	u32 const speed(std::clamp<u32>(f_shared->speed, 1, 10));
	if (f_show_begin && (speed != f_speed))
	{
		// draw no more than what is shown
		f_speed = speed;
		video.set_speed_factor(speed * 1000);
		video.set_frameskip(std::clamp(12 - int(6 / speed), 0, 10));
	}
	if (!video.skip_this_frame() && (PICTURE_TIME <= (since(f_last_picture) + 3)))
	{
		f_last_picture = now();
		take_picture(machine, true);
	}
}

} // namespace preview


// 1 while the list shows a system running, 2 while it wants pictures to keep
extern "C" int myosd_preview_wanted()
{
	return (preview::wanted() ? 1 : 0) | (preview::pictures_wanted() ? 2 : 0);
}
