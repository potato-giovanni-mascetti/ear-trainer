# Top-level CMake project file for EarTrainer.
#
# Layout:
#   src/       - application sources (.cpp)
#   include/   - application headers (.h)
#   assets/    - runtime data (soundfonts etc.), copied next to the exe
#   external/  - git submodules (glfw, imgui, fluidsynth)
#
cmake_minimum_required(VERSION 3.13)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project(EarTrainer LANGUAGES C CXX)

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
target_link_libraries(imgui PUBLIC glfw opengl32)

# --- FluidSynth (git submodule in external/fluidsynth) ---
# Build it as a static library, using C++11 threads instead of glib.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(osal "cpp11" CACHE STRING "" FORCE)

# Use only Windows' built-in audio/MIDI; skip optional third-party deps
# so the build doesn't depend on what happens to be installed.
foreach(opt
    enable-jack enable-pulseaudio enable-pipewire enable-sdl3 enable-portaudio
    enable-libsndfile enable-readline enable-dbus enable-ladspa enable-midishare
    enable-openmp enable-network)
  set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()

# FluidSynth looks for this under the top-level source dir; point it at the nested submodule.
set(SIGNALSMITH_AUDIO_BASICS_PATH ${CMAKE_CURRENT_SOURCE_DIR}/external/fluidsynth/signalsmith-audio-basics)

# EXCLUDE_FROM_ALL: only build the library we link, not FluidSynth's CLI/tests/docs.
add_subdirectory(external/fluidsynth EXCLUDE_FROM_ALL)

# FluidSynth only defines DEBUG (which turns on its debug log messages) when
# CMAKE_BUILD_TYPE is Debug. Multi-config generators like Visual Studio leave
# CMAKE_BUILD_TYPE empty and pick the config at build time, so define it
# per-config instead: Debug builds get FluidSynth's debug logging.
foreach(fs_target libfluidsynth-OBJ fluid_limiter_impl-OBJ libfluidsynth)
  if (TARGET ${fs_target})
    target_compile_definitions(${fs_target} PRIVATE $<$<CONFIG:Debug>:DEBUG>)
  endif()
endforeach()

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

add_executable(EarTrainer ${EARTRAINER_SOURCES})

target_include_directories(EarTrainer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(EarTrainer PRIVATE imgui libfluidsynth)
set_target_properties(EarTrainer PROPERTIES
  CXX_STANDARD 20
  CXX_STANDARD_REQUIRED ON
  # Run from the exe's folder (where assets/ is copied) when debugging in a .sln
  VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:EarTrainer>
)

# Make EarTrainer the startup project in generated Visual Studio solutions.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT EarTrainer)

# Copy assets/ (soundfonts etc.) next to the exe after each build,
# so relative paths work when running from Visual Studio.
add_custom_command(TARGET EarTrainer POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:EarTrainer>
)
