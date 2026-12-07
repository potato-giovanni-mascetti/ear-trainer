# EarTrainer

An ear-training app built with Dear ImGui (GLFW + OpenGL 3) and FluidSynth.

## Requirements

- Windows 10 or 11 (64-bit)
- Visual Studio 2026 with the **Desktop development with C++** workload
- CMake 4.2 or newer (the first version with the Visual Studio 2026 generator)
- Git

All other dependencies are git submodules in `external/` and are built from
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
`build/Release/EarTrainer.exe`). After each build, the contents of `assets/`
(including the SoundFont) are copied next to it.
