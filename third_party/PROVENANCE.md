# Third-party code

The kit itself: the owner's code, taken from Stratos at commit 774a663 (2026-12-09); `src/rhi`,
`cmake/Dxc.cmake` and `third_party/notices` came into Stratos from Kamata (the owner's), as the rows below say. The
dates below are Stratos's fetch dates; a port's first configure fetches the same pins (owner's OK, 2026-12-09).
BizHawk 2.11.1 (the oracle, not linked) is fetched by `tools/setup_local.ps1` from its official release, SHA-256
DD7CBD5E205B09C5BCE6AFABC4F8AA525ACC0BBEB9753B198A8DB3FE6A5E5717.

Nothing third-party is committed. Each component is fetched at configure time into `local/deps/` (gitignored),
pinned by commit and checked by SHA-256. Fetching a new component or moving a pin needs the owner's OK.

| Component | Licence | Revision | Source | Fetched | Used by | How it gets here |
|---|---|---|---|---|---|---|
| libchdr | BSD-3-Clause | commit 47d794151b2b64f6aba60304e6480f4f5a2bc24b (SHA-256 of the archive ee1131e748a2c7d7559b7054540ebe49637433901f92071560df52e369f7c7af) | https://github.com/rtissera/libchdr | 2026-12-02 (owner OK) | src/cd (the disc image reader) | `cmake/Libchdr.cmake`, FetchContent into local/deps/libchdr-src |
| LZMA SDK 26.02 (bundled in libchdr) | public domain | as bundled | libchdr `deps/lzma-26.02` | with libchdr | libchdr: cdlz hunks | inside the libchdr archive |
| miniz 3.1.2 (bundled in libchdr) | MIT (the header of its miniz.c) | as bundled | libchdr `deps/miniz-3.1.2` | with libchdr | libchdr: cdzl hunks | inside the libchdr archive |
| zstd 1.5.7 decoder (bundled in libchdr) | BSD-3-Clause (dual BSD / GPLv2; BSD chosen) | as bundled | libchdr `deps/zstd-1.5.7` | with libchdr | libchdr: zstd hunks (not used by this disc) | inside the libchdr archive |
| SDL3 3.4.8 | zlib | commit d9d5536704d585616d4db3c8ba3c4ff6fc2757e1, tag release-3.4.8 (SHA-256 of the archive 44b617821ea70cb6515a05f962d4133a5e32c1011c98a2f1daea01a187279a43); same pin as Kamata | https://github.com/libsdl-org/SDL | 2026-12-02 (owner-approved dependency, D0004) | src/app/host_window.cpp (window, keyboard, gamepads) | `cmake/Sdl3.cmake`, FetchContent into local/deps/sdl3-src; static library, no SDL_gpu, no tests |
| DXC 1.8.2502.11 | Windows SDK terms for the binary (upstream DirectXShaderCompiler is LLVM-licensed). A build tool only, not shipped | `dxcompiler.dll` and `dxil.dll` 1.8.2502.11; SHA-256 dxc.exe 7c6918a0e2d4e437629fa8549f5ce800970494780f363bbbe1e3d3034f435aee, dxcompiler.dll 78b5e21a91707b4a567ef281a519c52a45b709561202f54c5ad79c5a315847ed, dxil.dll 77e039c905030a641e53658a008b74e90635a5ea9b6b79eabd0f2003bdfca59a; same release as Kamata | The Windows 10/11 SDK 10.0.26100.0, `Windows Kits/10/bin/10.0.26100.0/x64/` | 2026-12-02 (owner-approved dependency, D0004) | src/gfx (shaders baked to C arrays at build time) | Not downloaded, as in Kamata: `cmake/Dxc.cmake` finds it in the installed SDK and refuses any other binary by the SHA-256s (nothing goes to local/deps) |
| Direct3D 12 headers and runtime | Microsoft, part of the Windows SDK and the OS | Windows SDK 10.0.26100.0 | The installed SDK and Windows | 2026-12-02 (D0004) | src/rhi | The OS runtime only; no Agility SDK (as in Kamata) |
| dr_flac (bundled in libchdr) | public domain or MIT-0 | as bundled | libchdr `include/dr_libs/dr_flac.h` | with libchdr | libchdr: cdfl hunks (audio) | inside the libchdr archive |

The portable build carries THIRD_PARTY_NOTICES.txt beside the exe (scripts/package.py, docs/porting.md): every
component above that is linked into spe.exe, with its version, source URL and full licence text read from
local/deps, and SDL3's own third-party parts (hidapi, stb_image, miniz 1.15, its libm, dlmalloc, SDL_gfx rotation,
yuv2rgb). zstd's text is third_party/notices/zstd-LICENSE.txt: libchdr's copy of zstd names the BSD/GPLv2 dual licence
but holds no LICENSE file.

## Our own code

GPL-3.0 (`LICENSE`; Kamata's additional permission for NVIDIA Streamline / DLSS removed, owner 2026-12-21: Supra
has no DLSS). Owner, 2026-12-02: Kamata's code (the owner's own port) may be reused here, and so may the
dependencies Kamata's owner approved (SDL3, Direct3D 12, DXC, FSR 2.2.1, Streamline headers, Tracy,
WinPixEventRuntime); each gets its row above when Stratos first fetches it. Code imported from Kamata is listed
below with the Kamata revision it came from.

| What | Kamata revision | Where | Notes |
|---|---|---|---|
| SDL3 window and gamepad handling (gamepad places, Win32 handle) | b032b3ee | src/app/host_window.cpp | adapted from src/host/live/window.cpp; the pad mapping is Stratos's own |
| SDL3 fetch options and pin | b032b3ee | cmake/Sdl3.cmake | from src/host/CMakeLists.txt |
| Ini document (line-kept, case-blind names) | b032b3ee | src/host/ini.h, ini.cpp | reduced from src/host/ini_document.h/.cpp |
| Atomic file replacement (flush, MoveFileEx write-through, busy retry) | b032b3ee | src/host/atomic_file.cpp | reduced from src/host/file_bytes.cpp |
| Frame log idea (whole-nanosecond CSV rows, flushed every 60) | b032b3ee | src/host/frame_log.h, frame_log.cpp | after render/present/plan/frame_log.h and host/frame_log_sink.cpp; Stratos's own columns |
| The Direct3D 12 RHI (gpu.h, layout.h, error, retire_queue, the d3d12/ backend, present/swapchain, rhi_samplers.hlsli) | b032b3ee | src/rhi | Kamata's src/rhi, itself imported from the owner's GS-X RHI (each file's header keeps that history). Committed verbatim first (600e792), then adapted: no ray tracing, no FSR 2 / DLSS (the seam stays), R16Uint, the "warp" adapter. Not taken: d3d12_accel.cpp, fsr/, dlss/, caps_smoke/, the test hooks and tests. Namespace kept as kamata::rhi |
| First-fit range allocator | b032b3ee | src/rhi/freelist.h | Kamata's src/core/freelist.h, unchanged |
| Shader baking at build time with DXC | b032b3ee | cmake/Dxc.cmake | adapted from cmake/Shaders.cmake; Stratos adds the SHA-256 pin |
| Third-party notice sections (readers, version and pin checks) | 4c7fe936 | scripts/package.py (`notice_sections`) | from scripts/package_release.py; Stratos adds source URLs and reads the linked set from build.ninja |
| zstd BSD licence text | 4c7fe936 | third_party/notices/zstd-LICENSE.txt | third_party/notices/zstd-LICENSE.txt, "Kamata uses it" changed to "Stratos uses it"; zstd's standard three-clause BSD text with the copyright line zstd.h gives |
