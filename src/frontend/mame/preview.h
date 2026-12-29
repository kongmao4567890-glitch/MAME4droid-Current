// license:BSD-3-Clause
// copyright-holders:MAMEdev Team
/***************************************************************************

    preview.h

    Shows the system selected in the list running, instead of a picture.

    A second process runs the systems, so that neither the time it takes to
    load one nor a crash can be felt in the list.  Both sides map the same
    file: the list writes the name of a system, the other process runs that,
    hurries past the self test, and leaves pictures.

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

// call this for every frame while a system should be shown; more than ten times the speed is as fast as it can
void show(char const *name, int speed, bool sound);

// at once, not only when nobody has called for a while
void stop();

// the picture if there is a new one; returns its size, or 0 for no change
bool fetch(bitmap_rgb32 &bitmap, int &width, int &height);

// how long the system had been running then, in its own seconds
double picture_time();

// true if the system can't be shown, or has been for long enough
bool failed();

// has show been called lately?
bool wanted();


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
