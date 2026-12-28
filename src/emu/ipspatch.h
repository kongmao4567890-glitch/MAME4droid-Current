// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    ipspatch.h

    Changes ROMs while they are loaded, with IPS patches in the form that
    MAMEPlus and FinalBurn Neo use:

        ips/<set>/<name>.dat    which patch goes with which ROM, and a title
                                and description in several languages
        ips/<set>/<name>.ips    the patches

    The same tree may be inside a .zip or .7z in the ips folder.  The files
    of the ROM set are never written to.

***************************************************************************/
#ifndef MAME_EMU_IPSPATCH_H
#define MAME_EMU_IPSPATCH_H

#pragma once

#include "romentry.h"

#include "hash.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


#define OPTION_IPSPATH              "ipspath"

namespace ipspatch {

// a file in the ips folder, or in an archive there
struct location
{
	std::string     archive;    // empty if it is a file of its own
	std::string     name;
};

// one patch as listed in a .dat
struct change
{
	std::string     rom;
	u32             crc = 0;    // of the ROM it is made for, or 0
	location        file;       // name is empty if it isn't there
	std::string     wanted;     // what it is called
};

// a .dat
struct patch
{
	enum : int
	{
		USABLE,
		INCOMPLETE,             // files are missing
		OTHER_VERSION           // made for another version of the system
	};

	std::string                 id;             // <set>/<name>
	std::string                 title;
	std::string                 description;
	std::vector<change>         changes;
	int                         state = USABLE;
	game_driver const *         fits = nullptr; // the version it is made for, if known
	bool                        by_position = false; // it lists other ROMs, but for the same chips
};

// what there is for a system and its other versions
std::vector<patch> find(emu_options const &options, game_driver const &driver);

// the ones that are turned on
std::vector<std::string> enabled(emu_options const &options, game_driver const &driver);
void set_enabled(emu_options const &options, game_driver const &driver, std::vector<std::string> const &ids);

// whether all of its files are there
bool complete(patch const &item);

// whether both change the same bytes
bool conflict(patch const &a, patch const &b);

// NVRAM, high scores and states of patched ROMs are kept apart from the ones of the
// originals, but earlier versions mixed them: whether that can't have happened
bool saves_known(emu_options const &options, game_driver const &driver);
void set_saves_known(emu_options const &options, game_driver const &driver);

// whether there is a state, and it is one that can be loaded
bool can_load_state(emu_options const &options, std::string const &name, bool known);

// copies states from that time
void adopt_states(emu_options const &options, std::string const &from, std::string const &to);

// changes the ROMs of a system with what is turned on
class patcher
{
public:
	patcher(emu_options const &options, game_driver const &driver);

	bool active() const { return !m_patches.empty(); }
	std::vector<patch> const &patches() const { return m_patches; }
	bool wants(std::string const &name, util::hash_collection const &hashes) const;
	bool apply(std::string const &name, util::hash_collection const &hashes, std::vector<u8> &data) const;

private:
	std::vector<patch>  m_patches;
};

} // namespace ipspatch

#endif // MAME_EMU_IPSPATCH_H
