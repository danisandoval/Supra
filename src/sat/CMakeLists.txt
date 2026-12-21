add_library(spe_sat STATIC
  memory.cpp
  machine.cpp
  devices.cpp
  scu.cpp
  bios.cpp
  snapshot.cpp
  fatal.cpp)
spe_target(spe_sat)
target_link_libraries(spe_sat PUBLIC spe_cd spe_core spe_snd)
