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

## Building for the web (WebAssembly)

EarTrainer also runs in a browser, built with [Emscripten](https://emscripten.org).
The build makes `EarTrainer.html`, `.js`, `.wasm` and `.data` (the SoundFont)
in `build-web/`.

### 1. Install the Emscripten SDK (once)

```
git clone https://github.com/emscripten-core/emsdk.git C:\emsdk
cd C:\emsdk
emsdk install latest
emsdk activate latest
```

(`.\emsdk` in PowerShell, `./emsdk` on Linux.) Don't skip `activate`: without
it the compiler isn't set up. It needs about 4 GB of disk space.

### 2a. Build from the command line

In a **Developer Command Prompt for VS 2026** (it has Ninja on the PATH; the
Visual Studio generator can't build WebAssembly), from the repository root:

```
C:\emsdk\emsdk_env.bat
emcmake cmake -S . -B build-web -G Ninja
cmake --build build-web --parallel
```

`emsdk_env.bat` puts Emscripten on the PATH for that terminal only, so run it
in each new terminal. On Linux, use `source ./emsdk_env.sh` and leave out
`-G Ninja`. The web build is Release by default: unoptimized WebAssembly is
too slow for clean sound.

### 2b. Build from Visual Studio 2026

Visual Studio can build the web version through `CMakePresets.json`, in its
"Open Folder" mode (the generated `.sln` can only build the desktop app).

1. Once: tell Visual Studio where the SDK is, by setting the `EMSDK`
   environment variable to the emsdk folder. In a terminal:

   ```
   setx EMSDK C:\emsdk
   ```

   Then restart Visual Studio (it only reads environment variables at start).
2. **File > Open > Folder...** and pick the repository folder.
3. In the configuration dropdown on the toolbar, pick **Web (WebAssembly)**.
   Visual Studio configures the project; wait for "CMake generation finished"
   in the Output window.
4. **Build > Build All** builds the page into `build-web/`.
5. To run it, pick the **Web: serve on localhost:8080** build preset in the
   toolbar's build preset dropdown and build again (or, in Solution Explorer,
   switch to **CMake Targets View**, right-click **serve** and choose
   **Build**). That builds the website (see below) and starts a web server;
   open <http://localhost:8080/app/> in a browser for the app, or
   <http://localhost:8080/> for the project page. The server keeps
   running (the build looks busy) until you stop it with **Build > Cancel**
   (Ctrl+Break).

The **Windows Debug** and **Windows Release** entries in the same dropdown
build the desktop app in Open Folder mode, into `out/build/`. You can't
start the web build with F5 or the Start button: the browser runs it, not
Visual Studio.

### 3. Run it

Browsers don't run WebAssembly from `file://` URLs, so double-clicking
`EarTrainer.html` doesn't work: the page has to come from a web server. From
the repository root:

```
python -m http.server -d build-web 8080
```

then open <http://localhost:8080/EarTrainer.html>. Or serve the whole website
(project page plus app, as on GitHub Pages; this also rebuilds first):

```
cmake --build build-web --target serve
```

then open <http://localhost:8080/> (the app is at
<http://localhost:8080/app/>). Stop the server with Ctrl+C.

- Browsers keep sound off until you interact with the page: click anywhere
  (opening a menu is enough) before the first note.
- Settings and game history are saved in the browser's storage (IndexedDB)
  for that site, so they survive reloads but not clearing site data.
- To publish it, put the four files on any static web host, or use the
  website below.

### The website (GitHub Pages)

The project has a website: a page about Ear Trainer (from `site/`) with the
web build of the app under `app/`. Build it with:

```
cmake --build build-web --target site
```

This puts it in `build-web/site/`: `index.html` and `style.css` from
`site/`, and the app in `app/` (`EarTrainer.html` renamed to `index.html`).
`--target serve` serves it locally, as above.

`.github/workflows/pages.yml` builds it (with the trimmed SoundFont) and
publishes it on GitHub Pages on every push to `main`, at
<https://potato-giovanni-mascetti.github.io/ear-trainer/>. To turn this on,
once: in the repository on GitHub, go to **Settings > Pages**, and under
**Build and deployment** set **Source** to **GitHub Actions**. Runs can also be
started by hand from the **Actions** tab (**Website > Run workflow**).
GitHub Pages on a private repository needs a paid GitHub plan.

To change the project page, edit `site/index.html` and `site/style.css`
(plain HTML and CSS, no build step).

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
build. (The web build always works this way: the SoundFont is downloaded as
`EarTrainer.data`.) Either way, its licence is copied to `soundfonts/LICENSE.txt`.

### Trimming the SoundFont

The full SoundFont is about 30 MB. To build with a smaller copy that holds only
the presets you need, configure with:

```
cmake ... -DEARTRAINER_TRIM_SOUNDFONT=ON
cmake ... -DEARTRAINER_TRIM_SOUNDFONT=ON -DEARTRAINER_SOUNDFONT_KEEP_FILE=path/to/keep.txt
```

The build then runs `scripts/sf2tool.py` (needs Python 3) to write a copy with
only the presets listed in the keep file, plus the instruments and samples they
use, and uses that copy wherever the SoundFont would go: embedded in the
executable, copied next to it, or in `EarTrainer.data`. The copy is remade when
the SoundFont, the keep file or the script changes.

The default keep file, `assets/soundfonts/GeneralUser-keep.txt` (next to the
SoundFont), lists the 128 bank-0 presets, the only ones EarTrainer can select.
Delete or comment out lines to drop sounds. To see every preset in the
SoundFont:

```
python scripts/sf2tool.py list assets/soundfonts/GeneralUser.sf2
```

To make a trimmed copy by hand, outside the build (with no presets named, the
script uses the same keep file):

```
python scripts/sf2tool.py subset assets/soundfonts/GeneralUser.sf2 trimmed.sf2
```
