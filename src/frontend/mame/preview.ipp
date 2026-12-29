// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    preview.ipp - see preview.h; part of mame.cpp

***************************************************************************/

#include "preview.h"

#include "render.h"
#include "rendlay.h"
#include "rendersw.hxx"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>

#if !defined(_WIN32)
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif


// the file both processes use, from the OSD
std::string myosd_preview_file();


namespace preview {

namespace {

constexpr u32 VERSION = 0x50563034;
constexpr int PICTURES = 3;
constexpr std::size_t LONGEST_NAME = 64;

constexpr u32 STALE = 1500;             // the list is gone if it hasn't been drawn for this long (ms)
constexpr u32 STUCK = 3000;             // what doesn't let go of a system for this long is stopped (ms)
constexpr u32 PICTURE_TIME = 33;        // between pictures (ms)
constexpr double HURRIED = 8.0;         // self test and the like, as fast as it can (emulated seconds)
constexpr u32 LONGEST_HURRY = 4000;     // but no longer than this (ms)
constexpr u32 LONGEST_SHOW = 90000;     // a phone runs on a battery (ms)

struct picture
{
	std::atomic<u32>    request;
	u32                 time;           // of the system (ms)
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

shared_area *f_shared = nullptr;
bool f_tried = false;
bool f_serving = false;

// the list
std::string f_name;
bool f_sound = false;
u32 f_requested = 0;
u32 f_shown = 0;
bool f_started = false;
u32 f_fetched = 0;
u32 f_picture_time = 0;

// the other process
u32 f_request = 0;
u32 f_begin = 0;
u32 f_show_begin = 0;
u32 f_last_picture = 0;
u32 f_speed = 0;
bool f_visible = false;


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

bool map()
{
#if !defined(_WIN32)
	if (!f_shared && !f_tried)
	{
		f_tried = true;
		std::string const path(myosd_preview_file());
		int const file(path.empty() ? -1 : ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600));
		if (0 <= file)
		{
			if (!::ftruncate(file, sizeof(shared_area)))
			{
				void *const memory(::mmap(nullptr, sizeof(shared_area), PROT_READ | PROT_WRITE, MAP_SHARED, file, 0));
				if (MAP_FAILED != memory)
					f_shared = reinterpret_cast<shared_area *>(memory);
			}
			::close(file);
		}
		if (f_shared && (VERSION != f_shared->version))
		{
			// (all zero is fine for a start)
			f_shared->serving = u32(f_shared->request);
			f_shared->done = u32(f_shared->request);
			f_shared->busy = 0;
			f_shared->version = VERSION;
		}
	}
#endif
	return f_shared != nullptr;
}

bool abandoned()
{
	return (f_shared->request != f_request) || (STALE < since(f_shared->alive));
}

void take_picture(running_machine &machine)
{
	// as large as fits, in the shape it has on a real screen
	render_target &target(machine.video().snapshot_target());
	float const aspect(std::clamp(target.current_view().effective_aspect(), 0.25F, 4.0F));
	int const width((1.0F <= aspect) ? LARGEST_PICTURE : int(LARGEST_PICTURE * aspect));
	int const height((1.0F <= aspect) ? int(LARGEST_PICTURE / aspect) : LARGEST_PICTURE);

	u32 const count(f_shared->count + 1);
	picture &destination(f_shared->pictures[count % PICTURES]);
	target.set_bounds(width, height, 1.0F);
	render_primitive_list &primitives(target.get_primitives());
	primitives.acquire_lock();
	software_renderer<u32, 0,0,0, 16,8,0, false, true>::draw_primitives(primitives, destination.pixels, width, height, width);
	primitives.release_lock();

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

	destination.time = u32(machine.time().as_double() * 1000.0);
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
	return !f_serving && map();
}


void show(char const *name, int speed, bool sound)
{
	if (!available())
		return;

	bool const back(f_started && (STALE <= since(f_shown))); // it has been stopped then
	f_shown = now();
	f_shared->alive = f_shown;
	f_shared->speed = speed;
	if (!f_started || back || (f_name != name) || (f_sound != sound))
	{
		f_started = true;
		f_name = name;
		f_sound = sound;
		f_shared->sound = sound ? 1 : 0;
		f_requested = f_shown;
		std::strncpy(f_shared->name, name, std::size(f_shared->name) - 1);
		f_shared->request.fetch_add(1, std::memory_order_release);
	}
#if !defined(_WIN32)
	else if ((f_shared->serving != f_shared->request) && f_shared->process && (STUCK < since(f_requested)))
	{
		// it is busy with something it can't be called away from
		u32 const process(f_shared->process.exchange(0));
		if (process && (u32(::getpid()) != process))
			::kill(process, SIGKILL);
		f_shared->busy = 0; // not the fault of what is wanted now
		f_requested = f_shown;
	}
#endif
}


void stop()
{
	if (f_shared && f_started)
	{
		f_started = false;
		f_name.clear();
		f_shared->name[0] = 0;
		f_shared->request.fetch_add(1, std::memory_order_release);
	}
}


bool fetch(bitmap_rgb32 &bitmap, int &width, int &height)
{
	if (!f_shared || !f_started)
		return false;
	u32 const count(f_shared->count.load(std::memory_order_acquire));
	if (count == f_fetched)
		return false;
	picture const &source(f_shared->pictures[count % PICTURES]);
	if (source.request != f_shared->request)
		return false;
	f_fetched = count;
	f_picture_time = source.time;
	width = std::clamp<int>(source.width, 1, LARGEST_PICTURE);
	height = std::clamp<int>(source.height, 1, LARGEST_PICTURE);
	if ((bitmap.width() < LARGEST_PICTURE) || (bitmap.height() < LARGEST_PICTURE))
		bitmap.allocate(LARGEST_PICTURE, LARGEST_PICTURE);
	for (int y = 0; height > y; ++y)
		std::copy_n(&source.pixels[y * width], width, &bitmap.pix(y));
	return true;
}


double picture_time()
{
	return double(f_picture_time) / 1000.0;
}


bool failed()
{
	return f_shared && f_started && (f_shared->done == f_shared->request);
}


bool wanted()
{
	return f_started && (STALE > since(f_shown));
}


//-------------------------------------------------
//  the process that runs systems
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
	if (!map())
		return false;

	if (!f_serving)
	{
		f_serving = true;
#if !defined(_WIN32)
		f_shared->process = ::getpid();
#endif
		// don't try what made the last one crash again
		if (f_shared->busy)
			f_shared->done = u32(f_shared->serving);
		f_request = f_shared->busy ? u32(f_shared->serving) : (f_shared->request - 1);
		f_shared->busy = 0;
	}
	while (true)
	{
		u32 const request(f_shared->request.load(std::memory_order_acquire));
		if ((request != f_request) && (STALE > since(f_shared->alive)))
		{
			char buffer[LONGEST_NAME];
			std::copy(std::begin(f_shared->name), std::end(f_shared->name), std::begin(buffer));
			buffer[std::size(buffer) - 1] = 0;
			sound = f_shared->sound != 0;
			if ((request == f_shared->request.load(std::memory_order_acquire)) && !buffer[0])
			{
				// nothing at the moment
				f_request = request;
				f_shared->serving = request;
				f_shared->done = request;
			}
			else if (request == f_shared->request.load(std::memory_order_acquire))
			{
				f_request = request;
				f_shared->serving = request;
				f_shared->busy = 1;
				f_begin = now();
				f_show_begin = 0;
				f_last_picture = 0;
				f_speed = 0;
				f_visible = false;
				name = buffer;
				return true;
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(4));
	}
}


void finished()
{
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
	if (abandoned() || (f_show_begin && (LONGEST_SHOW < since(f_show_begin))))
	{
		machine.schedule_exit();
		return;
	}

	video_manager &video(machine.video());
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
		double const time(machine.time().as_double());
		if ((HURRIED <= time) || (LONGEST_HURRY <= since(f_begin)))
		{
			f_show_begin = (std::max)(now(), 1U);
			f_speed = 0;
			video.set_throttled(true);
		}
	}

	u32 const speed(std::clamp<u32>(f_shared->speed, 1, 11));
	if (f_show_begin && (speed != f_speed) && (10 < speed))
	{
		f_speed = speed;
		video.set_throttled(false);
		video.set_frameskip(10);
	}
	else if (f_show_begin && (speed != f_speed))
	{
		video.set_throttled(true);
		// draw no more than what is shown
		f_speed = speed;
		video.set_speed_factor(speed * 1000);
		video.set_frameskip(std::clamp(12 - int(6 / speed), 0, 10));
	}
	if (!video.skip_this_frame() && (PICTURE_TIME <= (since(f_last_picture) + 3)))
	{
		f_last_picture = now();
		take_picture(machine);
	}
}

} // namespace preview


extern "C" int myosd_preview_wanted()
{
	return preview::wanted() ? 1 : 0;
}
