// Minimal test helpers (no framework to fetch). A test is an exe: 0 = pass, 1 = fail, 77 = skipped
// (ctest SKIP_RETURN_CODE).
#pragma once

#include <cstdio>
#include <string>

namespace spe::test {
inline int failures = 0;
}

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++spe::test::failures;                                                 \
        }                                                                              \
    } while (0)

#define CHECK_EQ(a, b)                                                                              \
    do {                                                                                            \
        const auto va_ = (a); /* copies: `a` may name an element of a temporary */                   \
        const auto vb_ = (b);                                                                       \
        if (!(va_ == vb_)) {                                                                        \
            std::fprintf(stderr, "%s:%d: CHECK_EQ failed: %s == %s\n  left:  %s\n  right: %s\n", __FILE__, \
                         __LINE__, #a, #b, spe::test::show(va_).c_str(), spe::test::show(vb_).c_str()); \
            ++spe::test::failures;                                                              \
        }                                                                                           \
    } while (0)

namespace spe::test {
inline std::string show(const std::string& s) { return '"' + s + '"'; }
inline std::string show(const char* s) { return show(std::string(s)); }
template <class T>
std::string show(const T& v) { return std::to_string(v); }

inline int result() {
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
}  // namespace spe::test
