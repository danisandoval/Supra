# SDL3, from its own upstream and pinned by commit (third_party/PROVENANCE.md): the window, the keyboard and the
# gamepads of `spe play` (D0004). Same release, pin and hash as Kamata (owner-approved dependency, 2026-12-02).
# Static library only, no tests, no install, no SDL_gpu (the port draws with its own renderer). Settings are cache
# variables, as SDL's options read them.
include(FetchContent)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
# SDL names its revision from `git describe` of the folder it sits in; the pinned commit names it instead, so the
# same source gives the same binary wherever it is built.
set(SDL_REVISION "SDL-3.4.8-d9d5536704d5" CACHE STRING "" FORCE)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/archive/d9d5536704d585616d4db3c8ba3c4ff6fc2757e1.tar.gz
  URL_HASH SHA256=44b617821ea70cb6515a05f962d4133a5e32c1011c98a2f1daea01a187279a43
  # Sources are shared between build trees (gitignored); binaries stay in each build tree.
  SOURCE_DIR ${CMAKE_SOURCE_DIR}/local/deps/sdl3-src
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(SDL3)
