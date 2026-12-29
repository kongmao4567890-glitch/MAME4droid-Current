// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    gamerate.ipp

    Lets a game run faster or slower than usual.  Part of machine.cpp.

***************************************************************************/

bool myosd_netplay_is_active(void);

game_rate *game_rate::s_instance = nullptr;


game_rate::game_rate(running_machine &machine) : m_machine(machine)
{
	s_instance = this;
}


game_rate::~game_rate()
{
	if (this == s_instance)
		s_instance = nullptr;
}


int game_rate::next(int percent, int direction)
{
	int const from((0 > direction) ? percent - 1 : percent);
	int const step((100 > from) ? 5 : (200 > from) ? 10 : (400 > from) ? 25 : 50);
	return std::clamp(((from / step) + ((0 > direction) ? 0 : 1)) * step, SLOWEST, FASTEST);
}


void game_rate::set(int percent, bool whole)
{
	m_percent = std::clamp(percent, SLOWEST, FASTEST);
	m_whole = whole;
	m_limit = double(FASTEST) / 100.0;
	m_since = 0;
	m_slow = m_good = 0;
	m_patience = 4;
}


// the processors that make the sound, by their names or as they are on a board for that
bool game_rate::is_for_sound(device_t &device)
{
	for (device_t *board = device.owner(); board && board->owner(); board = board->owner())
	{
		device_sound_interface *sound;
		if (board->interface(sound))
			return true;
	}
	std::string_view const name(device.tag());
	for (char const *const part : { "audio", "sound", "snd", "music", "adpcm" })
	{
		if (std::string_view::npos != name.find(part))
			return true;
	}
	return false;
}


void game_rate::apply(double game, double whole)
{
	if (whole != m_whole_now)
	{
		m_whole_now = whole;
		m_machine.video().set_speed_factor(int((double(m_machine.options().speed()) * whole * 1000.0) + 0.5));
	}
	if (game != m_applied)
	{
		for (device_execute_interface &processor : execute_interface_enumerator(m_machine.root_device()))
		{
			if (is_for_sound(processor.device()))
			{
				processor.set_interrupt_rate(1.0, game);
			}
			else
			{
				// it may have a speed of its own (rounded so that it is the same as before in the end)
				double const own(std::round(processor.device().clock_scale() / m_applied * 10000.0) / 10000.0);
				processor.device().set_clock_scale(own * game);
				processor.set_interrupt_rate(game, 1.0);
			}
		}
		for (screen_device &screen : screen_device_enumerator(m_machine.root_device()))
			screen.set_rate(game);
		m_applied = game;
	}

	// no more pictures than usual have to be drawn
	double const rate(game * whole);
	if (1.25 < rate)
	{
		if (!std::exchange(m_skipping, true))
			m_frameskip = m_machine.video().frameskip();
		m_machine.video().set_frameskip((std::max)(12 - int(std::ceil(12.0 / rate)), m_frameskip));
	}
	else if (std::exchange(m_skipping, false))
	{
		m_machine.video().set_frameskip(m_frameskip);
	}
	m_since = 0;
}


void game_rate::work()
{
	double wanted(double(m_percent) / 100.0);
	if (m_machine.ui().is_menu_active() || myosd_netplay_is_active())
		wanted = 1.0;
	if (m_limit < wanted)
		wanted = m_limit;
	double const game(m_whole ? 1.0 : wanted), whole(m_whole ? wanted : 1.0);
	if ((game != m_applied) || (whole != m_whole_now))
		apply(game, whole);
	else if ((1.0 < wanted) || (1.0 > m_limit))
		watch();
}


void game_rate::watch()
{
	osd_ticks_t const now(osd_ticks());
	attotime const time(m_machine.time());
	if (m_machine.paused() || !m_machine.video().throttled())
	{
		m_since = 0;
		return;
	}
	if (!m_since)
	{
		m_since = now;
		m_since_time = time;
		return;
	}
	double const seconds(double(now - m_since) / double(osd_ticks_per_second()));
	if (0.5 > seconds)
		return;
	double const part((time - m_since_time).as_double() / (seconds * m_whole_now));
	m_since = now;
	m_since_time = time;
	if ((2.0 < seconds) || (0.05 > part))
		return; // the app was away
	if (0.97 > part)
	{
		m_good = 0;
		if (2 > ++m_slow)
			return;
		m_slow = 0;
		m_limit = (std::max)(m_applied * m_whole_now * part * 0.96, 1.0);
		m_patience = (std::min)(m_patience * 2, 64);
	}
	else
	{
		m_slow = 0;
		if (((double(m_percent) / 100.0) > m_limit) && (m_patience <= ++m_good))
		{
			// perhaps that was only for a moment
			m_good = 0;
			m_limit *= 1.15;
		}
	}
}
