# Warning and language rules for Stratos's own targets (not for fetched dependencies).
# spe_target(<target>) applies them.

function(spe_target target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus /EHsc)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
  endif()
  target_include_directories(${target} PUBLIC ${CMAKE_SOURCE_DIR}/src)
  # Link-time code generation in Release (the performance survey, 2026-12-13): the game's memory accessors, machine()
  # and the call thunks inline across files.
  # (C4702, unreachable code, is off: the ported code's `return` after a call that never returns (unported(), sat::fatal)
  # is reported by Debug builds and, once those calls inline, at Release link time. Not a defect.)
  set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  if(MSVC)
    target_compile_options(${target} PRIVATE /wd4702)
  endif()
endfunction()
