# libchdr, from its own upstream and pinned by commit (third_party/PROVENANCE.md). Its own tree brings LZMA,
# miniz (its replacement for zlib), zstd and dr_flac, which cover this CHD's codecs (cdlz, cdzl, cdfl); nothing
# else is fetched. Settings live in a block so they do not leak into later targets; the policy default makes
# libchdr's option() calls honour them. Same pin and hash as Kamata.
include(FetchContent)

# libchdr's assembly LZMA decoder (MASM, x64): Kamata measured it 1.6 times faster on its CHD.
option(SPE_CHDR_LZMA_ASM "libchdr: use its assembly LZMA decoder (needs MASM)" ON)

block()
  set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
  set(BUILD_SHARED_LIBS OFF)
  set(CHDR_WANT_TESTS OFF)
  set(CHDR_FLAC_BACKEND drflac)
  set(WITH_SYSTEM_ZLIB OFF)
  set(WITH_SYSTEM_ZSTD OFF)
  set(WITH_LZMA_ASM ${SPE_CHDR_LZMA_ASM})
  FetchContent_Declare(libchdr
    URL https://github.com/rtissera/libchdr/archive/47d794151b2b64f6aba60304e6480f4f5a2bc24b.tar.gz
    URL_HASH SHA256=ee1131e748a2c7d7559b7054540ebe49637433901f92071560df52e369f7c7af
    # Sources are shared between build trees (gitignored); binaries stay in each build tree.
    SOURCE_DIR ${CMAKE_SOURCE_DIR}/local/deps/libchdr-src
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(libchdr)
endblock()
