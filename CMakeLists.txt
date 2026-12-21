cmake_minimum_required(VERSION 3.25)
# Supra: a native PC port of Sega Touring Car Championship, from the Saturn Port Engine kit (supra.exe in src/app).
project(Supra LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
  message(FATAL_ERROR "The kit targets Windows PC for now (Direct3D 12 through src/rhi; a Vulkan backend comes later).")
endif()

# Static C/C++ runtime (/MT), set before any target so fetched dependencies build with it too: the exe runs without
# the Visual C++ redistributable (the owner's one-click portable build).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Debug information in every build, so crash reports (src/core/crash.cpp) name functions and lines.
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/Zi>)
  add_link_options(/DEBUG /OPT:REF /OPT:ICF)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(SpeCompilerRules)
include(Libchdr)
include(Sdl3)

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/cd)
add_subdirectory(src/snd)
add_subdirectory(src/sat)
add_subdirectory(src/game)
add_subdirectory(src/rhi)
add_subdirectory(src/gfx)
add_subdirectory(src/host)
add_subdirectory(src/app)
add_subdirectory(tests)
