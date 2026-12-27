// Gives access to the SoundFont built into the executable.
// Compiled to nothing unless the CMake option EARTRAINER_EMBED_SOUNDFONT is ON.

#if EARTRAINER_EMBED_SOUNDFONT

#include "audio/EmbeddedSoundFont.h"

#if defined(_WIN32)

// Windows: CMake generates EmbeddedSoundFont.rc, which the resource compiler
// builds into the exe as an RCDATA resource named GENERALUSER_SF2.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

std::span<const unsigned char> getEmbeddedSoundFont()
{
    // nullptr module: look in the exe itself.
    HRSRC info = FindResourceW(nullptr, L"GENERALUSER_SF2", MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (info == nullptr)
        return {};
    HGLOBAL res = LoadResource(nullptr, info);
    if (res == nullptr)
        return {};
    // Resources stay mapped for the life of the process; nothing to free.
    const void* data = LockResource(res);
    DWORD size = SizeofResource(nullptr, info);
    if (data == nullptr || size == 0)
        return {};
    return { static_cast<const unsigned char*>(data), size };
}

#elif defined(__GNUC__) // GCC and Clang

// Linux and other GCC/Clang targets: .incbin copies the file's bytes straight
// into the object file at assembly time. EARTRAINER_SOUNDFONT_PATH is set by
// CMake, which also rebuilds this file when the SoundFont changes.
#ifndef EARTRAINER_SOUNDFONT_PATH
#error "EARTRAINER_SOUNDFONT_PATH must be defined by the build"
#endif

#define EARTRAINER_RODATA_SECTION ".section .rodata\n"
#define EARTRAINER_PREVIOUS_SECTION ".previous\n"
#define EARTRAINER_SYM(name) #name


__asm__(
    EARTRAINER_RODATA_SECTION
    ".global " EARTRAINER_SYM(eartrainer_soundfont_begin) "\n"
    ".global " EARTRAINER_SYM(eartrainer_soundfont_end) "\n"
    ".balign 16\n"
    EARTRAINER_SYM(eartrainer_soundfont_begin) ":\n"
    ".incbin \"" EARTRAINER_SOUNDFONT_PATH "\"\n"
    EARTRAINER_SYM(eartrainer_soundfont_end) ":\n"
    EARTRAINER_PREVIOUS_SECTION
);

extern "C" const unsigned char eartrainer_soundfont_begin[];
extern "C" const unsigned char eartrainer_soundfont_end[];

std::span<const unsigned char> getEmbeddedSoundFont()
{
    return { eartrainer_soundfont_begin, eartrainer_soundfont_end };
}

#else
#error "Embedding the SoundFont is not supported with this compiler; configure with -DEARTRAINER_EMBED_SOUNDFONT=OFF"
#endif

#endif // EARTRAINER_EMBED_SOUNDFONT
