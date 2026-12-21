# Top-level CMake project file for EarTrainer.
#
# Layout:
#   src/       - application sources (.cpp)
#   include/   - application headers (.h)
#   assets/    - runtime data (soundfonts etc.), copied next to the exe
#   external/  - git submodules (glfw, imgui, fluidsynth, spdlog, SQLiteCpp,
#                nlohmann/json)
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
get_property(EARTRAINER_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if (NOT EARTRAINER_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

# --- GLFW (git submodule in external/glfw), built from source ---
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glfw EXCLUDE_FROM_ALL)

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
# OpenGL::GL is opengl32 on Windows and libGL on Linux.
find_package(OpenGL REQUIRED)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

# --- FluidSynth (git submodule in external/fluidsynth) ---
# Build it as a static library, using C++11 threads instead of glib.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(osal "cpp11" CACHE STRING "" FORCE)

# Skip optional third-party deps so the build doesn't depend on what happens
# to be installed. Audio output:
#   Windows: the OS's built-in audio (DirectSound/WASAPI/WaveOut), always there.
#   Linux:   ALSA and PulseAudio (which also covers PipeWire systems and WSLg),
#            each used if its development package is installed.
foreach(opt
    enable-jack enable-pipewire enable-sdl3 enable-portaudio
    enable-libsndfile enable-readline enable-dbus enable-ladspa enable-midishare
    enable-openmp enable-network enable-systemd)
  set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
if (WIN32)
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
if (UNIX AND NOT APPLE)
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
# ON:  the SoundFont is built into the exe (see src/EmbeddedSoundFont.cpp):
#        Windows:   through a generated resource file (.rc), compiled by rc.exe.
#        GCC/Clang: through the assembler's .incbin directive.
# OFF: the SoundFont is copied next to the exe and read from there at runtime.
#      Faster builds and a smaller exe.
# Choose at configure time, e.g. cmake -S . -B build -DEARTRAINER_EMBED_SOUNDFONT=OFF
option(EARTRAINER_EMBED_SOUNDFONT "Embed the SoundFont in the executable" ON)

set(EARTRAINER_SOUNDFONT ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/GeneralUser.sf2)
set(EARTRAINER_EXTRA_SOURCES "")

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
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/EmbeddedSoundFont.cpp
      PROPERTIES OBJECT_DEPENDS ${EARTRAINER_SOUNDFONT})
  else()
    message(FATAL_ERROR
      "Embedding the SoundFont is not supported with ${CMAKE_CXX_COMPILER_ID} "
      "on this platform; configure with -DEARTRAINER_EMBED_SOUNDFONT=OFF.")
  endif()
endif()

add_executable(EarTrainer ${EARTRAINER_SOURCES} ${EARTRAINER_EXTRA_SOURCES})
target_compile_definitions(EarTrainer PRIVATE
  EARTRAINER_EMBED_SOUNDFONT=$<BOOL:${EARTRAINER_EMBED_SOUNDFONT}>
  # Used by .incbin (GCC/Clang) in src/EmbeddedSoundFont.cpp.
  EARTRAINER_SOUNDFONT_PATH="${EARTRAINER_SOUNDFONT}"
  # Developer tools (Tools menu, Database Viewer): Debug builds only.
  EARTRAINER_DEV_TOOLS=$<CONFIG:Debug>
)

target_include_directories(EarTrainer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(EarTrainer PRIVATE imgui libfluidsynth spdlog::spdlog SQLiteCpp
  nlohmann_json::nlohmann_json)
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

# Make EarTrainer the startup project in generated Visual Studio solutions.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT EarTrainer)

# Copy what the exe needs at runtime next to it after each build, so relative
# paths work when running from Visual Studio.
if (EARTRAINER_EMBED_SOUNDFONT)
  # The SoundFont is inside the exe; only its licence still ships alongside it.
  add_custom_command(TARGET EarTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:EarTrainer>/soundfonts
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/soundfonts/LICENSE.txt
            $<TARGET_FILE_DIR:EarTrainer>/soundfonts/LICENSE.txt
  )
else()
  # The SoundFont is read at runtime from soundfonts/ next to the exe.
  add_custom_command(TARGET EarTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:EarTrainer>
  )
endif()
