// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    loudness.h

    Makes all systems about as loud as each other.

    How loud a system is gets measured while it runs, over minutes and
    without the silence, so its gain hardly moves once it's known: quiet
    passages stay quieter than loud ones.  Whatever would then be too loud
    for the output is turned down for a moment instead of being cut off.

***************************************************************************/
#ifndef MAME_EMU_LOUDNESS_H
#define MAME_EMU_LOUDNESS_H

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <utility>
#include <vector>


class sound_leveler
{
public:
	/// What reaches one channel of the output: samples of speakers, and how much of each.
	using output = std::vector<std::pair<float const *, float> >;

	static constexpr float TARGET = -20.0F;             // dB of full scale, as an effective value
	static constexpr float LOUDER = 24.0F, SOFTER = 12.0F; // (some boards need more than 20)

	void set_enabled(bool enabled)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_enabled = enabled;
	}

	bool enabled() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_enabled;
	}

	/// How loud it is, and for how many seconds that was measured.
	std::pair<float, float> learned() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return std::make_pair(level(), m_seconds);
	}

	/// The same from an earlier time.  It starts with the gain for that.
	void set_learned(float level, float seconds)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (!std::isfinite(level) || !std::isfinite(seconds) || (GATE > level) || (0.0F < level) || (0.0F >= seconds))
			return;
		m_bins.fill(0.0F);
		m_seconds = (std::min)(seconds, 90.0F);
		m_bins[bin(level)] = m_seconds;
		m_start = true;
	}

	/// The gain now, in dB.
	float gain() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_gain;
	}

	/// Gives what to multiply each sample of all speakers with, or nullptr if they stay as they are.
	/// The volume comes after that.
	float const *process(std::vector<output> const &outputs, int samples, float rate, float volume)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (outputs.empty() || (0 >= samples) || (!m_enabled && (1.0F >= volume) && (0.0F == m_gain) && (0.999F < m_limit)))
			return nullptr;

		// the peaks, and how loud it is without the lowest tones (they are hardly heard) and any offset
		m_peaks.assign(samples, 0.0F);
		m_gains.resize(samples);
		m_mix.resize(samples);
		m_filters.resize(outputs.size());
		float const keep(1.0F / (1.0F + (2.0F * PI * 120.0F / rate)));
		double energy(0.0);
		for (std::size_t i = 0; outputs.size() > i; ++i)
		{
			std::fill(m_mix.begin(), m_mix.end(), 0.0F);
			for (auto const &[source, gain] : outputs[i])
			{
				for (int s = 0; samples > s; ++s)
					m_mix[s] += source[s] * gain;
			}
			auto [last, high] = m_filters[i];
			for (int s = 0; samples > s; ++s)
			{
				float const x(m_mix[s]);
				m_peaks[s] = (std::max)(m_peaks[s], std::abs(x));
				high = keep * (high + x - last);
				last = x;
				energy += double(high) * high;
			}
			if (!std::isfinite(high) || !std::isfinite(last) || (1.0e-15F > std::abs(high)))
				high = 0.0F;
			m_filters[i] = std::make_pair(std::isfinite(last) ? last : 0.0F, high);
		}
		if (m_enabled && std::isfinite(energy))
			measure(energy / double(outputs.size()), samples, rate);

		// towards the right gain, fast only as long as little is known, and careful with what was heard for a moment only
		float const from(m_gain);
		float wanted(m_enabled ? m_gain : 0.0F), up(!m_enabled ? 12.0F : (15.0F > m_seconds) ? 4.0F : (60.0F > m_seconds) ? 1.5F : 0.5F), down(2.0F * up);
		if (m_enabled && (1.0F <= m_seconds))
		{
			wanted = std::clamp(TARGET - level(), -SOFTER, (std::min)(6.0F + (0.5F * m_seconds), LOUDER));

			// it became much louder than it used to be
			float const most(TARGET + 6.0F - (10.0F * std::log10((std::max)(m_recent, 1.0e-12F))));
			if (most < wanted)
			{
				wanted = (std::max)(most, -SOFTER);
				down = 12.0F;
			}
		}
		if (m_start && m_enabled)
			m_gain = wanted;
		else
			m_gain += std::clamp(wanted - m_gain, -down * float(samples) / rate, up * float(samples) / rate);
		float const first(std::pow(10.0F, (m_start ? m_gain : from) / 20.0F)), last(std::pow(10.0F, m_gain / 20.0F));
		m_start = m_start && !m_enabled;

		// what is too loud with that is turned down a moment before it comes, and slowly up again
		float const attack(1.0F / (0.0015F * rate)), release(1.0F - std::exp(-1.0F / (0.15F * rate)));
		float next(1.0F);
		for (int s = samples - 1; 0 <= s; --s)
		{
			m_gains[s] = first + ((last - first) * float(s + 1) / float(samples));
			float const peak(m_peaks[s] * m_gains[s] * volume);
			next = (std::min)(next + attack, (CEILING < peak) ? (CEILING / peak) : 1.0F);
			m_peaks[s] = next;
		}
		for (int s = 0; samples > s; ++s)
		{
			m_limit = (std::min)(m_peaks[s], m_limit + ((1.0F - m_limit) * release));
			m_gains[s] *= m_limit;
		}
		if (0.9999F < m_limit)
			m_limit = 1.0F;
		return &m_gains[0];
	}

private:
	static constexpr float PI = 3.14159265F, CEILING = 0.97F, GATE = -58.0F, BIN = 0.5F;
	static constexpr int BINS = int(-GATE / BIN) + 1;

	static int bin(float level) { return std::clamp(int((level - GATE) / BIN), 0, BINS - 1); }

	// (in parts of a fifth of a second)
	void measure(double energy, int samples, float rate)
	{
		m_energy += energy;
		m_samples += samples;
		if (m_samples < (0.2F * rate))
			return;
		float const seconds(float(m_samples) / rate);
		m_recent += (float(m_energy / double(m_samples)) - m_recent) * 0.15F;
		float const level(10.0F * std::log10((std::max)(float(m_energy / double(m_samples)), 1.0e-12F)));
		m_energy = 0.0;
		m_samples = 0;
		if (GATE > level)
			return;
		if (MEMORY < (m_seconds + seconds))
		{
			float const part(MEMORY / (m_seconds + seconds));
			for (float &old : m_bins)
				old *= part;
			m_seconds *= part;
		}
		m_bins[bin(level)] += seconds;
		m_seconds += seconds;
	}

	// a quarter of the time it is louder than that
	float level() const
	{
		float left(0.25F * m_seconds);
		for (int i = BINS - 1; 0 <= i; --i)
		{
			if (m_bins[i] && (m_bins[i] >= left))
				return (std::min)(GATE + (BIN * (float(i) + 1.0F - (left / m_bins[i]))), 0.0F);
			left -= m_bins[i];
		}
		return TARGET;
	}

	static constexpr float MEMORY = 300.0F;

	mutable std::mutex m_mutex;
	bool m_enabled = false, m_start = false;
	std::array<float, BINS> m_bins{ };
	float m_seconds = 0.0F;
	float m_gain = 0.0F, m_limit = 1.0F, m_recent = 0.0F;
	double m_energy = 0.0;
	int m_samples = 0;
	std::vector<float> m_peaks, m_gains, m_mix;
	std::vector<std::pair<float, float> > m_filters;    // last sample in and out, for each channel
};

#endif // MAME_EMU_LOUDNESS_H
