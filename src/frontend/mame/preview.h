// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    preview.h

    Shows the system selected in the list running, instead of a picture.

    A second process runs the systems, so that neither the time it takes to
    load one nor a crash can be felt in the list.  Both sides map the same
    file: the list writes the name of a system, the other process runs that,
    hurries past the self test, and leaves pictures.

    One picture of each system is also kept in a folder, to have something to
    show at once the next time.  A third process, with a file of its own, makes
    them for the systems in the list that haven't been selected yet.

***************************************************************************/
#ifndef MAME_FRONTEND_PREVIEW_H
#define MAME_FRONTEND_PREVIEW_H

#pragma once

#include "bitmap.h"

#include <string>


namespace preview {

constexpr int LARGEST_PICTURE = 384;


// --- the list ---

// is there a file to share?
bool available();

// call this for every frame while a system should be shown
void show(char const *name, int speed, bool sound);

// at once, not only when nobody has called for a while
void stop();

// the picture if there is a new one; returns its size, or 0 for no change
bool fetch(bitmap_rgb32 &bitmap, int &width, int &height);

// true if the system can't be shown
bool failed();

// has show been called lately?
bool wanted();

// the picture that was kept, if any
bool kept_picture(char const *name, bitmap_rgb32 &bitmap, int &width, int &height);
bool has_picture(char const *name);

// call this for every frame while pictures may be made; returns true if there is
// nothing to do, then call make_picture with a system that has none
bool ready_for_picture();
void make_picture(char const *name);

// has ready_for_picture been called lately?
bool pictures_wanted();


// --- the process that runs systems ---

// waits for something to do; returns false if this can't work
bool wait_request(std::string &name, bool &sound);

// what became of it
void finished();

// is this that process?
bool serving();

// is it too fast to be heard?
bool hurrying();

// called for every frame of a system
void frame(running_machine &machine);

} // namespace preview

#endif // MAME_FRONTEND_PREVIEW_H
