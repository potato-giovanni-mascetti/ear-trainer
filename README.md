# EarTrainer

An ear-training app built with Dear ImGui (GLFW + OpenGL 3) and FluidSynth.

## Requirements

**Windows**

- Windows 10 or 11 (64-bit)
- Visual Studio 2026 with the **Desktop development with C++** workload
- CMake 4.2 or newer (the first version with the Visual Studio 2026 generator)
- Git

**Linux** (including WSL 2 on Windows 11, which shows the window through WSLg)

- GCC or Clang, CMake 3.13 or newer, and Git
- Development packages for X11, Wayland, OpenGL and audio (ALSA and/or
  PulseAudio). On Debian/Ubuntu:

  ```
  sudo apt install build-essential cmake git pkg-config xorg-dev \
      libwayland-dev libxkbcommon-dev wayland-protocols libgl-dev \
      libasound2-dev libpulse-dev
  ```

All other app dependencies are git submodules in `external/` and are built from
source along with the app, so nothing else needs to be installed:

| Submodule            | Used for                         |
|----------------------|----------------------------------|
| `external/glfw`      | Window, input and OpenGL context |
| `external/imgui`     | User interface                   |
| `external/fluidsynth`| SoundFont synthesizer (audio)    |

## Getting the source

If you already cloned without `--recursive`, fetch the submodules with:

```
git submodule update --init --recursive
```

## Building with Visual Studio 2026

### 1. Generate the Visual Studio solution

From the repository root:

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
```

This creates `build/EarTrainer.slnx`.

### 2. Build

Either open `build/EarTrainer.slnx` in Visual Studio 2026 and build it
(`EarTrainer` is already the startup project), or build from the command line:

```
cmake --build build --config Debug
```

For an optimized build, use `--config Release` instead.

### 3. Run

The executable is written to `build/Debug/EarTrainer.exe` (or
`build/Release/EarTrainer.exe`).

## Building on Linux (and WSL)

From the repository root:

```
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Debug
cmake --build build-linux --parallel
./build-linux/EarTrainer
```

Use `-DCMAKE_BUILD_TYPE=Release` for an optimized build (Debug is the default).

Under WSL, building is much faster from a clone inside the Linux file system
(e.g. `~/EarTrainer`) than from `/mnt/c/...`.

Audio goes through PulseAudio when it is available (Linux desktops, including
PipeWire ones, and WSLg), with ALSA as a fallback. If CMake warns that it found
neither, install `libasound2-dev` and `libpulse-dev`, delete the build folder
and configure again.

## The SoundFont: embedded or loaded at runtime

By default the SoundFont (`assets/soundfonts/GeneralUser.sf2`) is built into
the executable, so the executable runs on its own:

- Windows: through a resource file (`.rc`) that CMake generates.
- Linux: through the assembler's `.incbin` directive.

To load it from disk at runtime instead, which gives a smaller executable and a
faster build, configure with:

```
cmake ... -DEARTRAINER_EMBED_SOUNDFONT=OFF
```

The SoundFont is then copied to `soundfonts/` next to the executable after each
build. Either way, its licence is copied to `soundfonts/LICENSE.txt`.
