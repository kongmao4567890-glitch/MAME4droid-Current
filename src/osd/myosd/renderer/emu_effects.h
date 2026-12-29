// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    emu_effects.h

    The display filters of the EX emulators in the version of the same
    translator, for the native renderer: up to five passes, pictures, and
    patterns that are laid over the result.

***************************************************************************/

#pragma once

#ifndef MAME4DROID_EMU_EFFECTS
#define MAME4DROID_EMU_EFFECTS

#include <GLES3/gl3.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

class emu_effects
{
public:
	struct settings
	{
		int effect = 0, overlay = 0;                // numbers as in EmuFramework, 0 for none
		float level = 0.75f;                        // of what is laid over
		float glow = 1.0f, pattern = 1.0f, curve = 1.0f;
		bool active() const { return effect || overlay; }
		bool operator==(const settings&) const = default;
	};

	// what was chosen in the menus, from any thread
	static settings chosen();

	emu_effects();
	~emu_effects();

	// for every frame, before the first screen
	void begin_frame();

	// draws a screen through the filter; returns the texture to show instead, and its size. The
	// display size is that of the screen on the display, not turned. Leaves the program, the vertex
	// array, texture units and blending changed, but not the frame buffer and the viewport.
	GLuint apply(const settings& s, GLuint source, int width, int height, int display_width, int display_height, int& out_width, int& out_height);

	// the context is gone, and everything in it
	void abandon();

private:
	struct chain;
	struct shared;

	std::unique_ptr<shared> m_shared;
	std::vector<std::unique_ptr<chain>> m_chains;   // one for each screen of a system
	size_t m_next = 0;
	uint32_t m_frame = 0;
};

// PNG to RGBA bytes, first row at the top
bool emu_effects_decode(const unsigned char* data, size_t size, std::vector<uint32_t>& pixels, int& width, int& height);

// levels in percent
void myosd_set_effect(int effect, int overlay, int level, int glow, int pattern, int curve);

#endif // MAME4DROID_EMU_EFFECTS
