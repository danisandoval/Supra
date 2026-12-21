# The game's sound driver, reimplemented natively (docs/decisions/0003-sound-driver.md). No dependencies: it works
# on a sound RAM image the caller owns.
add_library(spe_snd STATIC driver.cpp music.cpp sequencer.cpp engine.cpp scsp.cpp effects.cpp dsp.cpp
            stckssd.cpp stckssd_note.cpp stckssd_cmd.cpp)
spe_target(spe_snd)
