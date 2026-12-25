#pragma once

#include <span>

// GeneralUser.sf2 as built into the executable when the CMake option
// EARTRAINER_EMBED_SOUNDFONT is ON. How it gets there depends on the platform
// (see src/audio/EmbeddedSoundFont.cpp):
//   Windows: a resource-file (.rc) RCDATA resource.
//   Others:  the assembler's .incbin directive (GCC/Clang).
// Returns an empty span if the data can't be found.
std::span<const unsigned char> getEmbeddedSoundFont();
