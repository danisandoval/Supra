add_library(spe_cd STATIC
  sha1.cpp
  chd_disc.cpp
  iso9660.cpp)
spe_target(spe_cd)
target_link_libraries(spe_cd PRIVATE chdr-static)
