// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    gamerate.h

    Lets a game run faster or slower than usual.

    Usually only what makes the game go on is changed: the screens and the
    processors, but not those for the sound, and not the sound chips.  Music
    keeps its pitch then, and also its tempo if the system has a processor
    for it, or a chip that gives the beat.

    The other way is to let time as a whole go by faster, with all that is
    heard, for systems that need their processors in step.

***************************************************************************/
#ifndef MAME_EMU_GAMERATE_H
#define MAME_EMU_GAMERATE_H

#pragma once


class game_rate
{
public:
	static constexpr int SLOWEST = 25, FASTEST = 800;       // in percent

	game_rate(running_machine &machine);
	~game_rate();

	/// The one of the machine that runs, or nullptr.
	static game_rate *instance() { return s_instance; }

	/// By how much the processors are faster at this moment.
	static double processors() { return s_instance ? s_instance->m_applied : 1.0; }

	/// The percentage above or below, in steps that get larger.
	static int next(int percent, int direction);

	/// How fast the game should be.  It is slower if the phone can't do that, so that the sound has no gaps.
	void set(int percent, bool whole);
	int percent() const { return m_percent; }
	bool whole() const { return m_whole; }

	/// How fast it is.
	int reached() const { return int((m_whole_now * m_applied * 100.0) + 0.5); }

	/// Back to normal for the moment, as nothing else belongs into a saved state.
	void normal() { apply(1.0, 1.0); }

	/// After every time slice.
	void update()
	{
		if ((100 != m_percent) || (1.0 != m_applied) || (1.0 != m_whole_now))
			work();
	}

private:
	void work();
	void apply(double game, double whole);
	void watch();

	static bool is_for_sound(device_t &device);

	static game_rate *s_instance;

	running_machine &m_machine;
	int m_percent = 100;
	bool m_whole = false;
	double m_applied = 1.0, m_whole_now = 1.0;
	double m_limit = double(FASTEST) / 100.0;               // what the phone can do
	int m_frameskip = 0;                                    // of the user
	bool m_skipping = false;

	// to see if it can be done
	osd_ticks_t m_since = 0;
	attotime m_since_time;
	int m_slow = 0, m_good = 0, m_patience = 4;
};

#endif // MAME_EMU_GAMERATE_H
