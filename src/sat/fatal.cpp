#include "core/crash.h"
#include "sat/memory.h"

namespace spe::sat {

void fatal(const std::string& message) {
    if (fatal_throws) throw FatalError{message};
    core::crash(message);
}

}  // namespace spe::sat
