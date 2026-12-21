add_library(spe_core STATIC crash.cpp profile.cpp)
spe_target(spe_core)
target_link_libraries(spe_core PUBLIC dbghelp)
