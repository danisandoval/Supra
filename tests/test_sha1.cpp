// Question: does Sha1 match the FIPS 180 vectors, including inputs fed in pieces across block edges?
#include <string>
#include <vector>

#include "cd/sha1.h"
#include "check.h"

using spe::cd::Sha1;

static std::string sha(const std::string& s) {
    return Sha1::hex_of({reinterpret_cast<const std::uint8_t*>(s.data()), s.size()});
}

int main() {
    CHECK_EQ(sha(""), "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK_EQ(sha("abc"), "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK_EQ(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
             "84983e441c3bd26ebaae4aa1f95129e5e54670f1");

    // One million 'a', fed in uneven pieces.
    Sha1 h;
    const std::vector<std::uint8_t> chunk(997, 'a');
    std::size_t left = 1000000;
    while (left) {
        const std::size_t n = left < chunk.size() ? left : chunk.size();
        h.update({chunk.data(), n});
        left -= n;
    }
    CHECK_EQ(h.finish_hex(), "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    return spe::test::result();
}
