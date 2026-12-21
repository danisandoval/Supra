# DXC, the shader compiler of the Direct3D 12 renderer (D0004 item 5): shaders are baked into C arrays at build time, none is
# compiled at run time. Same release and pin as Kamata (owner-approved dependency, 2026-12-02): DXC 1.8.2502.11 as the Windows
# SDK 10.0.26100.0 installs it. Kamata does not download DXC and neither does Stratos; the SDK's three files are checked here by
# SHA-256 instead, so a different compiler is never used by accident (override with -DSPE_DXC=<dxc.exe> and
# -DSPE_DXC_UNPINNED=ON, for a one-off only). third_party/PROVENANCE.md has the row.
#
#   spe_shaders(<target>)                                            the target's output directory for baked shaders
#   spe_bake_shader(<target> <hlsl> <entry> <profile> <varname> [DXC_ARGS <arg>...] [DEPENDS <file>...])
#
# Adapted from Kamata's cmake/Shaders.cmake (b032b3ee): each entry point becomes <varname>.h (a `const unsigned char <varname>[]`)
# in the target's own output directory, which is on the target's include path.
include_guard(GLOBAL)

set(SPE_DXC_SDK "10.0.26100.0")
set(SPE_DXC_SHA256_dxc.exe "7c6918a0e2d4e437629fa8549f5ce800970494780f363bbbe1e3d3034f435aee")
set(SPE_DXC_SHA256_dxcompiler.dll "78b5e21a91707b4a567ef281a519c52a45b709561202f54c5ad79c5a315847ed")
set(SPE_DXC_SHA256_dxil.dll "77e039c905030a641e53658a008b74e90635a5ea9b6b79eabd0f2003bdfca59a")

if(NOT SPE_DXC)
  set(_spe_dxc_candidate "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/bin/${SPE_DXC_SDK}/x64/dxc.exe")
  if(EXISTS "${_spe_dxc_candidate}")
    set(SPE_DXC "${_spe_dxc_candidate}" CACHE FILEPATH "DXC shader compiler (Windows SDK ${SPE_DXC_SDK})")
  endif()
endif()
if(NOT SPE_DXC OR NOT EXISTS "${SPE_DXC}")
  message(FATAL_ERROR "dxc.exe of the Windows SDK ${SPE_DXC_SDK} not found. Install that SDK (Visual Studio Installer) or set -DSPE_DXC=<path>.")
endif()
if(NOT SPE_DXC_UNPINNED)
  get_filename_component(_spe_dxc_dir "${SPE_DXC}" DIRECTORY)
  foreach(_file dxc.exe dxcompiler.dll dxil.dll)
    file(SHA256 "${_spe_dxc_dir}/${_file}" _hash)
    if(NOT _hash STREQUAL SPE_DXC_SHA256_${_file})
      message(FATAL_ERROR "${_spe_dxc_dir}/${_file}: SHA-256 ${_hash}, the pin is ${SPE_DXC_SHA256_${_file}} (DXC 1.8.2502.11 of "
                          "the Windows SDK ${SPE_DXC_SDK}). A new compiler can change the faithful renderer's output: moving the pin "
                          "needs the owner's OK and a rerun of the renderer's proofs.")
    endif()
  endforeach()
endif()
message(STATUS "DXC: ${SPE_DXC}")

function(spe_shaders target)
  set(out_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders/${target}")
  file(MAKE_DIRECTORY "${out_dir}")
  set_target_properties(${target} PROPERTIES SPE_SHADER_OUT_DIR "${out_dir}")
  target_include_directories(${target} PRIVATE "${out_dir}")
endfunction()

function(spe_bake_shader target hlsl entry profile varname)
  cmake_parse_arguments(PARSE_ARGV 5 ARG "" "" "DXC_ARGS;DEPENDS")
  get_target_property(out_dir ${target} SPE_SHADER_OUT_DIR)
  if(NOT out_dir)
    message(FATAL_ERROR "spe_bake_shader: call spe_shaders(${target}) first")
  endif()
  set(output "${out_dir}/${varname}.h")
  add_custom_command(
    OUTPUT "${output}"
    COMMAND ${SPE_DXC} -nologo -HV 2021 -E ${entry} -T ${profile} ${ARG_DXC_ARGS} -I "${CMAKE_SOURCE_DIR}/src"
            -Fh "${output}" -Vn ${varname} "${hlsl}"
    DEPENDS "${hlsl}" ${ARG_DEPENDS}
    COMMENT "DXC ${varname} (${profile})"
    VERBATIM)
  target_sources(${target} PRIVATE "${output}")
endfunction()
