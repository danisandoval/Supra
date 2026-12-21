# The PC platform's host code that needs no window or device (D0004): settings ini, atomic files, the field pacer,
# the frame log, the updater's decisions and requests (D0008). No SDL, so the tests link it.
add_library(spe_host STATIC ini.cpp settings.cpp settings_rows.cpp atomic_file.cpp frame_log.cpp disc_locate.cpp
                                update_check.cpp update_net.cpp update_install.cpp)
spe_target(spe_host)
# The updater's zip reader inflates with libchdr's own miniz (tinfl, mz_crc32: D0008), which exports no include path.
target_include_directories(spe_host PRIVATE $<TARGET_PROPERTY:miniz,SOURCE_DIR>)
target_link_libraries(spe_host PRIVATE miniz)
if(WIN32)
  target_link_libraries(spe_host PRIVATE winhttp bcrypt)
endif()
