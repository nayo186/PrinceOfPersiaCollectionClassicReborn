#pragma once

// The player's options in UserData/options.ini: one "name=value" a line.
// What is missing or not understood keeps its default.

#include <string>

#include "core/pop1dos/settings.h"

// Reads the options; the defaults if there is no file.
pop1dos::Settings loadOptions();

// Writes the options. False if the file cannot be written.
bool saveOptions(const pop1dos::Settings& settings);

// The sound device by the name the file gives it (soundblaster, midi,
// tandy, gameblaster, speaker). False if there is none so named.
bool soundDeviceByName(const std::string& name, pop1dos::Sound::Device& device);

// The graphics mode by its name in the file (vga, ega, cga, tandy,
// hercules). False if
// there is none so named.
bool graphicsModeByName(const std::string& name, pop1dos::GraphicsMode& mode);
