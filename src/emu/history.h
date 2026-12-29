// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    history.h

    Goes back a few seconds in a game.

    While it is on, the state of the machine is put into memory about once
    a second, over the oldest one when the space for that is used up.  This
    is only done between two time slices, as for the states in files.

***************************************************************************/
#ifndef MAME_EMU_HISTORY_H
#define MAME_EMU_HISTORY_H

#pragma once

#include "save.h"

#include <deque>
#include <memory>


class state_history
{
public:
	static constexpr std::size_t SPACE = 64U << 20;         // for all of them
	static constexpr std::size_t LARGEST = 8U << 20;        // more than that would take too long each time
	static constexpr double LONGEST = 90.0;                 // seconds

	state_history(running_machine &machine);
	~state_history();

	/// The one of the machine that runs, or nullptr.
	static state_history *instance() { return s_instance; }

	/// Off, it needs no memory.
	void set_enabled(bool enabled);

	/// If it can be done for this system.
	bool possible();

	/// Goes back that far, or as far as it can, as soon as there is a time slice between.
	void back(double seconds) { m_back = seconds; }

	/// How many seconds it could go back.
	double available() const;

	/// After every time slice.
	void update()
	{
		if (m_enabled)
			work();
	}

private:
	void work();

	static state_history *s_instance;

	running_machine &m_machine;
	bool m_enabled = false;
	int m_possible = -1;
	std::size_t m_count = 0;
	double m_interval = 1.0, m_back = 0.0;
	attotime m_last, m_tried = attotime::never;
	std::deque<std::unique_ptr<ram_state> > m_states;       // the oldest first
	std::unique_ptr<ram_state> m_spare;
};

#endif // MAME_EMU_HISTORY_H
