// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    history.ipp

    Goes back a few seconds in a game.  Part of machine.cpp.

***************************************************************************/

state_history *state_history::s_instance = nullptr;


state_history::state_history(running_machine &machine) : m_machine(machine)
{
	s_instance = this;
}


state_history::~state_history()
{
	if (this == s_instance)
		s_instance = nullptr;
}


bool state_history::possible()
{
	if (0 > m_possible)
	{
		std::size_t const size(m_machine.save().supported() ? ram_state::get_size(m_machine.save()) : 0);
		m_possible = (size && (LARGEST >= size)) ? 1 : 0;
		if (m_possible)
		{
			m_count = std::clamp<std::size_t>(SPACE / size, 2, std::size_t(LONGEST));
			m_interval = (std::max)(1.0, 40.0 / double(m_count)); // (seldom for large ones, for at least 40 seconds)
		}
	}
	return 0 < m_possible;
}


void state_history::set_enabled(bool enabled)
{
	enabled = enabled && possible();
	if (enabled == m_enabled)
		return;
	m_enabled = enabled;
	m_states.clear();
	m_spare.reset();
	m_back = 0.0;
}


double state_history::available() const
{
	return (!m_enabled || m_states.empty()) ? 0.0 : (std::max)((m_machine.time() - m_states.front()->m_time).as_double(), 0.0);
}


void state_history::work()
{
	attotime const now(m_machine.time());
	double const since(m_states.empty() ? m_interval : (now - m_last).as_double());
	if ((0.0 >= m_back) && (0.0 <= since) && (m_interval > since))
		return;
	if ((now >= m_tried) && ((now - m_tried).as_double() < 0.005))
		return;
	m_tried = now;
	if (!m_machine.scheduler().can_save())
		return; // a little later

	if (game_rate::instance())
		game_rate::instance()->normal();
	if (0.0 < m_back)
	{
		attotime const wanted(now - attotime::from_double((std::min)(m_back, now.as_double())));
		m_back = 0.0;
		while ((1 < m_states.size()) && (m_states.back()->m_time > wanted))
		{
			m_spare = std::move(m_states.back());
			m_states.pop_back();
		}
		if (m_states.empty())
			return;
		if (STATERR_NONE != m_states.back()->load())
		{
			m_states.clear();
			return;
		}
		m_last = m_machine.time();
		return;
	}

	// another state was loaded: what was before belongs to another game
	if ((0.0 > since) || ((2.0 * m_interval + 1.0) < since))
		m_states.clear();

	std::unique_ptr<ram_state> state(std::move(m_spare));
	if (!state && (m_states.size() >= m_count))
	{
		state = std::move(m_states.front());
		m_states.pop_front();
	}
	if (!state)
		state = std::make_unique<ram_state>(m_machine.save());
	if (STATERR_NONE != state->save())
	{
		m_enabled = false;
		m_states.clear();
		return;
	}
	m_last = now;
	m_states.emplace_back(std::move(state));
}
