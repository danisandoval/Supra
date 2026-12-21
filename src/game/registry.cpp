// Registers every function of the main program with the machine, so a call through a code address reaches its port
// (or its generated stub, which stops the run). Arguments arrive as SH-2 registers r4..r7 and are converted to the
// port's parameter types. From Stratos's src/game/registry.cpp; the list is registry.inc, generated at build time by
// tools/port/draft.py gen from functions.h (src/game/CMakeLists.txt). The port calls register_ported(machine) once,
// when it sets the machine up, before the game's entry runs.
#include <cstddef>
#include <type_traits>
#include <utility>

#include "game/functions.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

template <class T>
T from_reg(std::uint32_t v) {
    if constexpr (IsPtr<T>::value) return T(v);
    else return static_cast<T>(v);
}

template <class R>
std::uint32_t to_reg(R v) {
    if constexpr (IsPtr<R>::value) return v.addr;
    // Results the SH-2 code leaves in r1-r3 (port.h's multi-register results) are not r0: a call through a code
    // address gets 0.
    else if constexpr (std::is_class_v<R>) return 0;
    else return static_cast<std::uint32_t>(v);
}

template <class R, class... A, std::size_t... I>
std::uint32_t invoke(R (*f)(A...), const std::uint32_t* r, std::index_sequence<I...>) {
    // Parameters past r7 come from the SH-2 stack; a call through a code address passes 0 for them.
    if constexpr (std::is_void_v<R>) {
        f(from_reg<A>(r[I])...);
        return 0;
    } else {
        return to_reg(f(from_reg<A>(r[I])...));
    }
}

template <class R, class... A>
constexpr std::size_t arity(R (*)(A...)) { return sizeof...(A); }

template <auto F>
std::uint32_t thunk(std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7) {
    const std::uint32_t r[8] = {r4, r5, r6, r7, 0, 0, 0, 0};
    return invoke(F, r, std::make_index_sequence<arity(F)>{});
}

}  // namespace

void register_ported(sat::Machine& m) {
    (void)m;  // the kit's functions.h declares no function yet
#define SPE_CODE(address, fn) m.register_code(address, &thunk<&fn>, #fn);
#include "registry.inc"  // generated into the build tree (src/game/CMakeLists.txt)
#undef SPE_CODE
}

}  // namespace spe::game
