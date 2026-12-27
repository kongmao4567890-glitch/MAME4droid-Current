// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    romcompat.h

    Runs ROM sets that were made for an older MAME.

    ROM files carry their checksums, so a file that merely changed hands
    (set renamed, clone re-parented, ROM moved into a device) can be found
    without guessing.  For files that really are new there is a table of
    what the older sets had instead, generated from MAME's own listings by
    tools/romcompat/gen_romcompat.py.

***************************************************************************/
#ifndef MAME_EMU_ROMCOMPAT_H
#define MAME_EMU_ROMCOMPAT_H

#pragma once

#include "romentry.h"

#include "hash.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>


#define OPTION_ROMCOMPAT            "romcompat"

namespace romcompat {

enum : int
{
	OFF,    // only what this MAME expects, where it expects it
	EXACT,  // also look where older sets kept the very same file
	FULL    // also use the older dump, and do without what did not exist yet
};

struct rom_file
{
	std::unique_ptr<emu_file>   file;               // null if not found
	bool                        older = false;      // not the expected contents, but known to do
	bool                        expendable = false; // older sets did not have it and ran without
	bool                        selectable = false; // ... because it is for a BIOS that only newer ones offer
};

struct disk_file
{
	std::string folder;
	std::string name;
};

// open a ROM; searchpath is what device_t::searchpath returns, so its first element names the set
rom_file open_rom(emu_options const &options, std::vector<std::string> const &searchpath, u32 openflags, std::string const &name, util::hash_collection const &hashes);

// zips to look in besides the search path
std::vector<std::string> older_zips(emu_options const &options, std::string_view set);

// where older sets had this disk, or its predecessor
std::vector<disk_file> older_disks(emu_options const &options, std::string_view set, util::hash_collection const &hashes);

// is found the predecessor of wanted?
bool is_older_disk(emu_options const &options, util::hash_collection const &wanted, util::hash_collection const &found);

// default BIOS, or if that is too new for the set another one that is there
u8 usable_bios(emu_options const &options, device_t const &device);

// what to fill a region with when its file is one older sets do not have
u8 blank(std::string_view region);

// what a machine that has been renamed is called today, or nullptr
char const *current_name(std::string_view old);

// machines that an older zip of this name holds
void for_each_machine_in(std::string_view zip, std::function<void (char const *)> const &callback);

} // namespace romcompat

#endif // MAME_EMU_ROMCOMPAT_H
