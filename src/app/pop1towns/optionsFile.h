#pragma once

// The FM Towns version's options (volumes, full screen, soft filter, FPS, keys, pad's buttons), in UserData/pop1towns/options.ini (apart
// from the other versions'): one "name=value" a line. What is missing or
// not understood keeps its default.

#include "core/pop1towns/menus.h"

// Reads the options; the defaults if there is no file.
pop1towns::Menus::Options loadTownsOptions();

// Writes the options. False if the file cannot be written.
bool saveTownsOptions(const pop1towns::Menus::Options& options);
