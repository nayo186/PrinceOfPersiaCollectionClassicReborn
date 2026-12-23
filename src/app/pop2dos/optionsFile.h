#pragma once

// The player's options in UserData/pop2dos/options.ini: one "name=value" a
// line. What is missing or not understood keeps its default.

#include "core/pop2dos/settings.h"

// Reads the options; the defaults if there is no file.
pop2dos::Settings loadOptions();

// Writes the options. False if the file cannot be written.
bool saveOptions(const pop2dos::Settings& settings);
