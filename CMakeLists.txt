# Top-level CMake project file for EarTrainer.
#
# Layout:
#   src/       - application sources (.cpp)
#   include/   - application headers (.h)
#   assets/    - runtime data (soundfonts etc.), copied next to the exe
#   external/  - git submodules (glfw, imgui, fluidsynth, spdlog, SQLiteCpp,
#                nlohmann/json, sfizz, miniaudio)
#   web/       - page template and script for the WebAssembly build
#   site/      - project website for GitHub Pages (the app goes under app/)
#
# WebAssembly: configure with Emscripten's emcmake (see README.md):
#   emcmake cmake -S . -B build-web && cmake --build build-web
#
cmake_minimum_required(VERSION 3.13)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project(EarTrainer LANGUAGES C CXX)

# Single-config generators (Makefiles/Ninja, the default on Linux) build with
# no optimization and no debug info when no build type is given; default to
# Debug, like Visual Studio. Pass -DCMAKE_BUILD_TYPE=Release for a release build.
# The web build defaults to Release instead: unoptimized WebAssembly is too
# slow for FluidSynth to keep up, so the sound breaks up.
get_property(EARTRAINER_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if (NOT EARTRAINER_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  if (EMSCRIPTEN)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
  else()
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
  endif()
endif()

if (EMSCRIPTEN)
  # Emscripten builds C++ with exception catching off by default (a throw
  # aborts), but SQLiteCpp and nlohmann/json report errors with exceptions
  # that the app catches. Must apply to every library, so set it here.
  add_compile_options(-fexceptions)
  add_link_options(-fexceptions)
endif()

# --- GLFW ---
# Desktop: the git submodule in external/glfw, built from source.
# Web: Emscripten's own GLFW implementation (on top of the HTML canvas),
# behind a target of the same name so the rest of this file doesn't change.
if (EMSCRIPTEN)
  add_library(glfw INTERFACE)
  target_link_options(glfw INTERFACE -sUSE_GLFW=3)
else()
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glfw EXCLUDE_FROM_ALL)
endif()

# --- Dear ImGui (git submodule in external/imgui) ---
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui)

add_library(imgui STATIC
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_demo.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  # Backends: GLFW platform + OpenGL 3 renderer
  ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui PUBLIC
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
)
# The glfw target brings its own include directory along with it.
# OpenGL::GL is opengl32 on Windows and libGL on Linux. In the browser it's
# WebGL 2, which ImGui's OpenGL3 backend uses as OpenGL ES 3.0.
if (EMSCRIPTEN)
  target_link_libraries(imgui PUBLIC glfw)
  target_link_options(imgui PUBLIC -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2)
else()
  find_package(OpenGL REQUIRED)
  target_link_libraries(imgui PUBLIC glfw OpenGL::GL)
endif()

# --- FluidSynth (git submodule in external/fluidsynth) ---
# Build it as a static library, using C++11 threads instead of glib.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(osal "cpp11" CACHE STRING "" FORCE)

# Skip optional third-party deps so the build doesn't depend on what happens
# to be installed. Audio output:
#   Windows: the OS's built-in audio (DirectSound/WASAPI/WaveOut), always there.
#   Linux:   ALSA and PulseAudio (which also covers PipeWire systems and WSLg),
#            each used if its development package is installed.
#   Web:     none; src/audio/AudioManager.cpp plays the synth through Web Audio.
foreach(opt
    enable-jack enable-pipewire enable-sdl3 enable-portaudio
    enable-libsndfile enable-readline enable-dbus enable-ladspa enable-midishare
    enable-openmp enable-network enable-systemd)
  set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
if (WIN32)
  set(enable-pulseaudio OFF CACHE BOOL "" FORCE)
elseif (EMSCRIPTEN)
  set(enable-alsa       OFF CACHE BOOL "" FORCE)
  set(enable-pulseaudio OFF CACHE BOOL "" FORCE)
else()
  set(enable-alsa       ON CACHE BOOL "" FORCE)
  set(enable-pulseaudio ON CACHE BOOL "" FORCE)
endif()

# FluidSynth looks for this under the top-level source dir; point it at the nested submodule.
set(SIGNALSMITH_AUDIO_BASICS_PATH ${CMAKE_CURRENT_SOURCE_DIR}/external/fluidsynth/signalsmith-audio-basics)

# EXCLUDE_FROM_ALL: only build the library we link, not FluidSynth's CLI/tests/docs.
add_subdirectory(external/fluidsynth EXCLUDE_FROM_ALL)

# On Linux, FluidSynth silently builds without a backend whose development
# package is missing; with neither, the app would run but play no sound.
if (UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
  get_directory_property(EARTRAINER_HAVE_ALSA  DIRECTORY external/fluidsynth DEFINITION ALSA_SUPPORT)
  get_directory_property(EARTRAINER_HAVE_PULSE DIRECTORY external/fluidsynth DEFINITION PULSE_SUPPORT)
  if (NOT EARTRAINER_HAVE_ALSA AND NOT EARTRAINER_HAVE_PULSE)
    message(WARNING
      "FluidSynth found neither ALSA nor PulseAudio, so EarTrainer will have no "
      "sound. Install their development packages (e.g. on Debian/Ubuntu: "
      "sudo apt install libasound2-dev libpulse-dev), delete the build folder "
      "and configure again.")
  endif()
endif()

# FluidSynth only defines DEBUG (which turns on its debug log messages) when
# CMAKE_BUILD_TYPE is Debug. Multi-config generators like Visual Studio leave
# CMAKE_BUILD_TYPE empty and pick the config at build time, so define it
# per-config instead: Debug builds get FluidSynth's debug logging.
foreach(fs_target libfluidsynth-OBJ fluid_limiter_impl-OBJ libfluidsynth)
  if (TARGET ${fs_target})
    target_compile_definitions(${fs_target} PRIVATE $<$<CONFIG:Debug>:DEBUG>)
  endif()
endforeach()

# --- spdlog (git submodule in external/spdlog) ---
# Built as a static library (faster to compile than header-only), using its
# bundled copy of fmt. Examples, tests and install rules are off by default.
add_subdirectory(external/spdlog EXCLUDE_FROM_ALL)


# --- SQLiteCpp (git submodule in external/sqlite) ---
# C++ wrapper around SQLite. Builds the SQLite copy it bundles
# (external/sqlite/sqlite3), so no system SQLite is needed. Static, like the
# other libraries (BUILD_SHARED_LIBS is OFF above). Turn off its lint and
# static-analysis steps (they'd need Python and cppcheck at build time) and
# its install rules.
set(SQLITECPP_INTERNAL_SQLITE ON  CACHE BOOL "" FORCE)
set(SQLITECPP_RUN_CPPLINT     OFF CACHE BOOL "" FORCE)
set(SQLITECPP_RUN_CPPCHECK    OFF CACHE BOOL "" FORCE)
set(SQLITECPP_INSTALL         OFF CACHE BOOL "" FORCE)
set(SQLITECPP_INCLUDE_SCRIPT  OFF CACHE BOOL "" FORCE)
add_subdirectory(external/sqlite EXCLUDE_FROM_ALL)

# --- nlohmann/json (git submodule in external/json) ---
# Header-only JSON library (an INTERFACE target, so nothing is compiled).
# Its tests and install rules are already off when it isn't the top-level
# project.
add_subdirectory(external/json EXCLUDE_FROM_ALL)

# --- miniz (git submodule in external/miniz) ---
# Reads .zip files (MIT), for importing sounds. Static library; its examples,
# tests and install rules are already off when it isn't the top-level project.
add_subdirectory(external/miniz EXCLUDE_FROM_ALL)

# --- sfizz (git submodule in external/sfizz) ---
# SFZ sample player (BSD-2-Clause), for higher-quality sampled instruments
# than the SoundFont (see docs/sound-quality-research.md). Static library
# only: its stand-alone clients, tools, tests and install rules are off.
#
# At configure time sfizz downloads some of its dependencies with CPM
# (abseil, simde, pugixml, dr_libs, libaiff, WavPack), so the first
# configure needs internet access. To keep the downloads across build
# folders, set CPM_SOURCE_CACHE (e.g. -DCPM_SOURCE_CACHE=C:/cpm-cache or
# the environment variable of the same name).
#
# Desktop only for now: sfizz needs threads, which the web build doesn't
# have (it's built without pthreads).
#   cmake -S . -B build -DEARTRAINER_USE_SFIZZ=OFF   to build without it
if (EMSCRIPTEN)
  set(EARTRAINER_USE_SFIZZ OFF CACHE BOOL "Build with the sfizz SFZ player" FORCE)
else()
  option(EARTRAINER_USE_SFIZZ "Build with the sfizz SFZ player" ON)
endif()

if (EARTRAINER_USE_SFIZZ)
  foreach(opt
      SFIZZ_JACK SFIZZ_RENDER SFIZZ_UNRANDOMIZE SFIZZ_BENCHMARKS SFIZZ_TESTS
      SFIZZ_DEMOS SFIZZ_DEVTOOLS SFIZZ_DEBUG_UI SFIZZ_SHARED SFIZZ_INSTALL
      SFIZZ_USE_SNDFILE)
    set(${opt} OFF CACHE BOOL "" FORCE)
  endforeach()
  set(SFIZZ_STATIC ON CACHE BOOL "" FORCE)
  # Link-time optimization would make Release links of the exe much slower;
  # sfizz turns it on by default.
  set(ENABLE_LTO OFF CACHE BOOL "" FORCE)
  add_subdirectory(external/sfizz EXCLUDE_FROM_ALL)
endif()

# --- miniaudio (git submodule in external/miniaudio) ---
# Audio output (public domain / MIT-0). Gives the app its own audio callback,
# which renders the synths (FluidSynth, sfizz) and schedules notes with
# sample accuracy. Backends: WASAPI/DirectSound/WinMM on Windows,
# PulseAudio/ALSA/JACK on Linux (loaded at runtime, so no development
# packages are needed), Web Audio in the browser.
#
# Built from its single source file, like ImGui, rather than with its own
# CMakeLists.txt, which adds Vorbis/Opus decoders, extra nodes and install
# rules. Only device I/O is compiled in: the definitions below drop the
# decoders, encoders, node graph, engine and resource manager. They're PUBLIC
# so code that includes miniaudio.h sees the same configuration.
set(MINIAUDIO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio)
add_library(miniaudio STATIC ${MINIAUDIO_DIR}/miniaudio.c)
target_include_directories(miniaudio PUBLIC ${MINIAUDIO_DIR})
target_compile_definitions(miniaudio PUBLIC
  MA_NO_DECODING
  MA_NO_ENCODING
  MA_NO_GENERATION
  MA_NO_RESOURCE_MANAGER
  MA_NO_NODE_GRAPH
  MA_NO_ENGINE
)
if (UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
  # Linux: threads for the audio thread, dl for loading the audio backends at
  # runtime, m for the math library.
  find_package(Threads REQUIRED)
  target_link_libraries(miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

# --- EarTrainer executable ---
# Pick up every source/header in src/ and include/ automatically.
# CONFIGURE_DEPENDS makes the build re-check the globs, so newly added
# files are found without manually re-running CMake.
file(GLOB_RECURSE EARTRAINER_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c
  ${CMAKE_CURRENT_SOURCE_DIR}/include/*.h
  ${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp
)

# --- SoundFont: embedded in the exe, or loaded from disk at runtime ---
# ON:  the SoundFont is built into the exe (see src/audio/EmbeddedSoundFont.cpp):
#        Windows:   through a generated resource file (.rc), compiled by rc.exe.
#        GCC/Clang: through the assembler's .incbin directive.
# OFF: the SoundFont is copied next to the exe and read from there at runtime.
#      Faster builds and a smaller exe.
# Choose at configure time, e.g. cmake -S . -B build -DEARTRAINER_EMBED_SOUNDFONT=OFF
option(EARTRAINER_EMBED_SOUNDFONT "Embed the SoundFont in the executable" ON)

# Web: the SoundFont is downloaded next to the code instead (EarTrainer.data,
# see the link options below), which the browser can cache separately.
if (EMSCRIPTEN AND EARTRAINER_EMBED_SOUNDFONT)
  message(STATUS "Web build: the SoundFont is preloaded from EarTrainer.data, not embedded")
  set(EARTRAINER_EMBED_SOUNDFONT OFF CACHE BOOL "Embed the SoundFont in the executable" FORCE)
endif()

set(EARTRAINER_SOUNDFONT_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/GeneralUser.sf2)
set(EARTRAINER_EXTRA_SOURCES "")

# --- SoundFont trimming (optional) ---
# ON: the build makes a smaller copy of the SoundFont that holds only the
#     presets listed in EARTRAINER_SOUNDFONT_KEEP_FILE (plus the instruments
#     and samples they use), with scripts/sf2tool.py, and uses that copy
#     everywhere: embedded, copied next to the exe, or in EarTrainer.data.
#     Needs Python 3 at build time. The copy is remade when the SoundFont,
#     the keep file or the script changes.
# e.g. cmake -S . -B build -DEARTRAINER_TRIM_SOUNDFONT=ON
#      cmake -S . -B build -DEARTRAINER_TRIM_SOUNDFONT=ON -DEARTRAINER_SOUNDFONT_KEEP_FILE=C:/path/keep.txt
# The default keep file sits next to the SoundFont it trims.
option(EARTRAINER_TRIM_SOUNDFONT "Build with a copy of the SoundFont trimmed to the presets in EARTRAINER_SOUNDFONT_KEEP_FILE" OFF)
set(EARTRAINER_DEFAULT_KEEP_FILE ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/GeneralUser-keep.txt)
set(EARTRAINER_SOUNDFONT_KEEP_FILE ${EARTRAINER_DEFAULT_KEEP_FILE}
    CACHE FILEPATH "Presets to keep when EARTRAINER_TRIM_SOUNDFONT is ON (format: see scripts/sf2tool.py)")
# Build folders configured before the keep file moved still remember its old
# default location; point them at the new one.
if (EARTRAINER_SOUNDFONT_KEEP_FILE STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/scripts/soundfont-keep.txt")
  set(EARTRAINER_SOUNDFONT_KEEP_FILE ${EARTRAINER_DEFAULT_KEEP_FILE} CACHE FILEPATH
      "Presets to keep when EARTRAINER_TRIM_SOUNDFONT is ON (format: see scripts/sf2tool.py)" FORCE)
endif()

if (EARTRAINER_TRIM_SOUNDFONT)
  find_package(Python3 COMPONENTS Interpreter)
  if (NOT Python3_Interpreter_FOUND)
    message(FATAL_ERROR
      "EARTRAINER_TRIM_SOUNDFONT is ON but no Python 3 interpreter was found. "
      "Install Python 3, or configure with -DEARTRAINER_TRIM_SOUNDFONT=OFF.")
  endif()
  if (NOT EXISTS ${EARTRAINER_SOUNDFONT_KEEP_FILE})
    message(FATAL_ERROR "SoundFont keep file not found: ${EARTRAINER_SOUNDFONT_KEEP_FILE}")
  endif()

  # Same file name as the original: the app looks for GeneralUser.sf2. Under
  # generated/, so it can't clash with the copy next to the exe.
  set(EARTRAINER_SOUNDFONT ${CMAKE_CURRENT_BINARY_DIR}/generated/soundfonts/GeneralUser.sf2)
  set(EARTRAINER_SF2TOOL ${CMAKE_CURRENT_SOURCE_DIR}/scripts/sf2tool.py)
  add_custom_command(
    OUTPUT ${EARTRAINER_SOUNDFONT}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated/soundfonts
    COMMAND ${Python3_EXECUTABLE} ${EARTRAINER_SF2TOOL} subset
            ${EARTRAINER_SOUNDFONT_SOURCE} ${EARTRAINER_SOUNDFONT}
            --keep-file ${EARTRAINER_SOUNDFONT_KEEP_FILE}
    DEPENDS ${EARTRAINER_SOUNDFONT_SOURCE} ${EARTRAINER_SOUNDFONT_KEEP_FILE} ${EARTRAINER_SF2TOOL}
    COMMENT "Trimming SoundFont to the presets in ${EARTRAINER_SOUNDFONT_KEEP_FILE}"
    VERBATIM)
  add_custom_target(EarTrainerSoundFont DEPENDS ${EARTRAINER_SOUNDFONT})
  message(STATUS "SoundFont: trimmed to the presets in ${EARTRAINER_SOUNDFONT_KEEP_FILE}")
else()
  set(EARTRAINER_SOUNDFONT ${EARTRAINER_SOUNDFONT_SOURCE})
endif()

if (EARTRAINER_EMBED_SOUNDFONT)
  if (WIN32)
    # A small .rc file pointing at the .sf2 by absolute path; rc.exe copies
    # the file's bytes into the exe. Forward slashes need no escaping in .rc.
    set(EARTRAINER_SOUNDFONT_RC ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedSoundFont.rc)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbeddedSoundFont.rc.in
                   ${EARTRAINER_SOUNDFONT_RC} @ONLY)
    list(APPEND EARTRAINER_EXTRA_SOURCES ${EARTRAINER_SOUNDFONT_RC})
    # Recompile the resource when the SoundFont changes.
    set_source_files_properties(${EARTRAINER_SOUNDFONT_RC}
      PROPERTIES OBJECT_DEPENDS ${EARTRAINER_SOUNDFONT})
  elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # .incbin reads the file at assembly time; the compiler doesn't know about
    # it, so tell CMake to recompile when the SoundFont changes.
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/audio/EmbeddedSoundFont.cpp
      PROPERTIES OBJECT_DEPENDS ${EARTRAINER_SOUNDFONT})
  else()
    message(FATAL_ERROR
      "Embedding the SoundFont is not supported with ${CMAKE_CXX_COMPILER_ID} "
      "on this platform; configure with -DEARTRAINER_EMBED_SOUNDFONT=OFF.")
  endif()
endif()

add_executable(EarTrainer ${EARTRAINER_SOURCES} ${EARTRAINER_EXTRA_SOURCES})
if (EARTRAINER_TRIM_SOUNDFONT)
  # Make the trimmed SoundFont before anything that embeds, links or copies it.
  add_dependencies(EarTrainer EarTrainerSoundFont)
endif()
target_compile_definitions(EarTrainer PRIVATE
  EARTRAINER_EMBED_SOUNDFONT=$<BOOL:${EARTRAINER_EMBED_SOUNDFONT}>
  # Used by .incbin (GCC/Clang) in src/audio/EmbeddedSoundFont.cpp.
  EARTRAINER_SOUNDFONT_PATH="${EARTRAINER_SOUNDFONT}"
  # Developer tools (Tools menu, Database Viewer): Debug builds only.
  EARTRAINER_DEV_TOOLS=$<CONFIG:Debug>
)

target_include_directories(EarTrainer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(EarTrainer PRIVATE imgui libfluidsynth spdlog::spdlog SQLiteCpp
  nlohmann_json::nlohmann_json miniaudio miniz)
# Code that uses sfizz checks EARTRAINER_HAVE_SFIZZ, so builds without it
# (the web build, or EARTRAINER_USE_SFIZZ=OFF) still compile.
target_compile_definitions(EarTrainer PRIVATE
  EARTRAINER_HAVE_SFIZZ=$<BOOL:${EARTRAINER_USE_SFIZZ}>)
if (EARTRAINER_USE_SFIZZ)
  target_link_libraries(EarTrainer PRIVATE sfizz::sfizz)
endif()
if (WIN32)
  # shell32: SHGetKnownFolderPath, ole32: CoTaskMemFree (used by src/Paths.cpp).
  target_link_libraries(EarTrainer PRIVATE shell32 ole32)
endif()
set_target_properties(EarTrainer PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
  # Run from the exe's folder (where assets/ is copied) when debugging in a .sln
  VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:EarTrainer>
)

# --- Web build: page, SoundFont and saved data ---
# Produces EarTrainer.html (the page, from web/shell.html), EarTrainer.js,
# EarTrainer.wasm and EarTrainer.data (the SoundFont, at /soundfonts in the
# virtual file system, where Paths::executableDir() "/" leads AudioManager).
if (EMSCRIPTEN)
  set(EARTRAINER_WEB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/web)
  set_target_properties(EarTrainer PROPERTIES SUFFIX ".html")
  target_link_options(EarTrainer PRIVATE
    -sALLOW_MEMORY_GROWTH=1
    # FluidSynth and ImGui need more than Emscripten's default 64 KB stack.
    -sSTACK_SIZE=1048576
    # IndexedDB-backed folder for settings and history (web/persist.js).
    -lidbfs.js
    "SHELL:--preload-file ${EARTRAINER_SOUNDFONT}@/soundfonts/GeneralUser.sf2"
    "SHELL:--pre-js ${EARTRAINER_WEB_DIR}/persist.js"
    "SHELL:--shell-file ${EARTRAINER_WEB_DIR}/shell.html"
  )
  # Relink when these change.
  set_property(TARGET EarTrainer APPEND PROPERTY LINK_DEPENDS
    ${EARTRAINER_SOUNDFONT} ${EARTRAINER_WEB_DIR}/persist.js ${EARTRAINER_WEB_DIR}/shell.html)

  # "site": the website for GitHub Pages, in build-web/site/: the project
  # page from site/ at the top, and the app under app/ (EarTrainer.html
  # renamed to index.html, so its address is just .../app/). Remade from
  # scratch each time, so files deleted from site/ don't linger.
  # .github/workflows/pages.yml builds this target and publishes the folder.
  #   cmake --build build-web --target site
  set(EARTRAINER_SITE_DIR ${CMAKE_CURRENT_BINARY_DIR}/site)
  add_custom_target(site
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${EARTRAINER_SITE_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/site ${EARTRAINER_SITE_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${EARTRAINER_SITE_DIR}/app
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_BINARY_DIR}/EarTrainer.html ${EARTRAINER_SITE_DIR}/app/index.html
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_BINARY_DIR}/EarTrainer.js
            ${CMAKE_CURRENT_BINARY_DIR}/EarTrainer.wasm
            ${CMAKE_CURRENT_BINARY_DIR}/EarTrainer.data
            ${EARTRAINER_SITE_DIR}/app
    # The SoundFont's licence, linked from the project page's credits.
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/LICENSE.txt
            ${EARTRAINER_SITE_DIR}/app/soundfont-LICENSE.txt
    DEPENDS EarTrainer
    COMMENT "Assembling the website in ${EARTRAINER_SITE_DIR}"
    VERBATIM)

  # "serve": builds the website, then serves it at http://localhost:8080/
  # (project page; the app is at /app/) until stopped (Ctrl+C, or Build >
  # Cancel in Visual Studio). Browsers won't run the app from a file:// URL.
  #   cmake --build build-web --target serve
  find_package(Python3 COMPONENTS Interpreter)
  if (Python3_Interpreter_FOUND)
    add_custom_target(serve
      COMMAND ${CMAKE_COMMAND} -E echo "Serving at http://localhost:8080/ (the app is at /app/; stop with Ctrl+C)"
      COMMAND ${Python3_EXECUTABLE} -m http.server 8080 --bind 127.0.0.1 --directory ${EARTRAINER_SITE_DIR}
      DEPENDS site
      USES_TERMINAL
      VERBATIM)
  endif()
endif()

# Make EarTrainer the startup project in generated Visual Studio solutions.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT EarTrainer)

# Copy what the exe needs at runtime next to it after each build, so relative
# paths work when running from Visual Studio.
if (EARTRAINER_EMBED_SOUNDFONT OR EMSCRIPTEN)
  # The SoundFont is inside the exe (or, on the web, in EarTrainer.data); only
  # its licence still ships alongside it.
  add_custom_command(TARGET EarTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:EarTrainer>/soundfonts
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/LICENSE.txt
            $<TARGET_FILE_DIR:EarTrainer>/soundfonts/LICENSE.txt
  )
else()
  # The SoundFont (trimmed or not) is read at runtime from soundfonts/ next to
  # the exe. Only it and its licence are copied, not the rest of
  # assets/soundfonts (such as the keep file).
  add_custom_command(TARGET EarTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:EarTrainer>/soundfonts
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${EARTRAINER_SOUNDFONT}
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/LICENSE.txt
            $<TARGET_FILE_DIR:EarTrainer>/soundfonts
  )
endif()
