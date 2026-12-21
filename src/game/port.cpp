// The two helpers of port.h that are not inline. The registration of every function is registry.cpp.
#include <cstdio>

#include "game/port.h"
#include "sat/machine.h"

namespace spe::game {

std::uint32_t call(std::uint32_t address, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7) {
    return sat::machine().call(address, r4, r5, r6, r7);
}

void unported(std::uint32_t address) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "reached unported function f_%08x (field %llu)", address,
                  static_cast<unsigned long long>(sat::machine().field));
    sat::fatal(buf);
}

}  // namespace spe::game
