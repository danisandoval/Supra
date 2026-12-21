// Question: does the port's Saturn behave as the game expects at the level ported code sees it: big-endian
// images, the cache-through mirror, typed Ptr/Ref arithmetic, the port stack, SCU DMA (direct and indirect), the
// BIOS vector/mask routines and calls through code addresses, and the field's picture phase (VDP2 latch and VDP1
// frame change at vblank-out)?
#include "check.h"
#include "game/port.h"
#include "sat/devices.h"
#include "sat/scu.h"

using namespace spe;
using namespace spe::game;

namespace {
std::uint32_t g_seen = 0;
std::uint32_t probe(std::uint32_t r4, std::uint32_t r5, std::uint32_t, std::uint32_t) {
    g_seen = r4 + r5;
    return 7;
}
// Interrupt handlers for the presentation-phase check: a frame change request and VDP2 writes.
std::uint32_t vblank_out_handler(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::machine().mem.w16(0x25d00002, 3);  // FBCR: manual change
    sat::machine().mem.vdp2_vram[0x100] = 0xa1;
    return 0;
}
std::uint32_t vblank_in_handler(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::machine().mem.vdp2_vram[0x100] = 0xb2;
    return 0;
}
}  // namespace

int main() {
    auto& m = sat::machine();
    sat::map_default_devices(m.mem);

    // Big-endian image and the 0x2xxxxxxx cache-through mirror.
    m.mem.w32(0x06001000, 0x11223344);
    CHECK_EQ(m.mem.wram_h[0x1000], std::uint8_t(0x11));
    CHECK_EQ(m.mem.r16(0x26001002), std::uint16_t(0x3344));
    CHECK_EQ(m.mem.r8(0x06001003), std::uint8_t(0x44));

    // Ref/Ptr: typed access, pointer arithmetic scaled by the element size, signed loads.
    G<short>(0x06002000) = -2;
    CHECK_EQ(int(G<short>(0x06002000)), -2);
    CHECK_EQ(int(G<std::uint8_t>(0x06002000)), 0xff);
    Ptr<int> p(0x06003000u);
    p[2] = 5;
    CHECK_EQ(m.mem.r32(0x06003008), 5u);
    CHECK_EQ((p + 3).addr, 0x0600300cu);
    G<char>(0x06003010) += 3;
    CHECK_EQ(int(G<char>(0x06003010)), 3);
    G<Ptr<short>>(0x06003020) = P<short>(0x06004000);
    CHECK_EQ(G<Ptr<short>>(0x06003020).get().addr, 0x06004000u);

    // The port stack lives outside the compared images and is released with its frame.
    const std::uint32_t sp = m.port_sp;
    {
        SatStack frame;
        Ptr<int> local = frame.alloc<int>(2);
        local[1] = 9;
        CHECK(local.addr >= sat::kPortStackBase && local.addr < sat::kPortStackBase + sat::kPortStackSize);
        CHECK_EQ(int(local[1]), 9);
    }
    CHECK_EQ(m.port_sp, sp);

    // SCU DMA level 0, direct: 16 bytes from WRAM-H to VDP1 VRAM (B bus, 16-bit units, write add 2).
    for (std::uint32_t i = 0; i < 16; ++i) m.mem.w8(0x06005000 + i, std::uint8_t(i + 1));
    m.mem.w32(0x25fe0000, 0x06005000);  // D0R
    m.mem.w32(0x25fe0004, 0x25c00100);  // D0W
    m.mem.w32(0x25fe0008, 16);          // D0C
    m.mem.w32(0x25fe000c, 0x101);       // D0AD: read add, write add 2
    m.mem.w32(0x25fe0014, 7);           // D0MD: direct, start factor GO
    m.mem.w32(0x25fe0010, 0x101);       // enable + go
    CHECK_EQ(m.mem.r32(0x25c00100), 0x01020304u);
    CHECK_EQ(m.mem.r32(0x25c0010c), 0x0d0e0f10u);
    CHECK_EQ(m.mem.r32(0x25fe007c), 0u);

    // Indirect: one table entry (count, write, read | end flag) at 0x06006000.
    m.mem.w32(0x06006000, 8);
    m.mem.w32(0x06006004, 0x25e00000);
    m.mem.w32(0x06006008, 0x86005000);
    m.mem.w32(0x25fe0004, 0x06006000);
    m.mem.w32(0x25fe0014, 0x01000007);
    m.mem.w32(0x25fe0010, 0x101);
    CHECK_EQ(m.mem.r32(0x25e00004), 0x05060708u);

    // Calls through code addresses reach registered code with r4..r7.
    // VDP1 frame timing: with PTMR = 2 a requested frame change (FBCR = 3) happens at the next vblank, shows what
    // was drawn and starts drawing from the VRAM of that moment; PTMR = 1 draws at once.
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        CHECK(vdp1 != nullptr);
        m.mem.w16(0x25d00004, 2);   // PTMR: draw at frame change
        m.mem.w16(0x25d00006, 0x8000);  // EWDR
        m.mem.vdp1_vram[0] = 0x11;
        m.mem.w16(0x25d00002, 3);   // FBCR: manual change
        CHECK(vdp1->shown().vram.empty());
        vdp1->vblank();             // change: drawing starts with VRAM byte 0x11
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x11));
        CHECK_EQ(vdp1->drawn().erase_word, std::uint16_t(0x8000));
        m.mem.vdp1_vram[0] = 0x22;
        vdp1->vblank();             // no change requested: nothing moves
        CHECK(vdp1->shown().vram.empty());
        m.mem.w16(0x25d00002, 3);
        vdp1->vblank();             // the 0x11 list is shown, the 0x22 one drawn
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x11));
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x22));
        m.mem.vdp1_vram[0] = 0x33;
        m.mem.w16(0x25d00004, 1);   // PTMR = 1: draw now
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x33));
        m.mem.w16(0x25d00004, 0);
    }

    m.register_code(0x06007000, &probe, "probe");
    CHECK_EQ((*Ptr<code>(0x06007000u))(3, 4), 7u);
    CHECK_EQ(g_seen, 7u);

    // Presentation phase (D0002): a field's picture is the VDP2 state at its vblank-out over the VDP1 buffer shown
    // from then; a frame change requested in the vblank-out handler shows in the same field, and the vblank-in
    // handler's VDP2 writes show from the next field.
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        m.register_code(0x06007100, &vblank_out_handler, "vblank-out");
        m.register_code(0x06007200, &vblank_in_handler, "vblank-in");
        m.vectors[0x41] = 0x06007100;
        m.vectors[0x40] = 0x06007200;
        const std::uint32_t mask = m.scu_mask;
        m.scu_mask = ~3u;
        m.mem.vdp1_vram[0] = 0x44;
        m.mem.w16(0x25d00004, 1);  // PTMR = 1: the 0x44 list drawn now; shown is still 0x11
        m.mem.w16(0x25d00004, 0);
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x11));
        m.vblank();
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x44));
        CHECK_EQ(m.display.vram.size(), m.mem.vdp2_vram.size());
        CHECK_EQ(m.display.vram[0x100], std::uint8_t(0xa1));
        CHECK_EQ(m.mem.vdp2_vram[0x100], std::uint8_t(0xb2));
        CHECK_EQ(m.display.regs.size(), m.mem.device_at(0x05F80000)->regs().size());
        m.vectors[0x41] = m.vectors[0x40] = 0;
        m.scu_mask = mask;
    }
    return spe::test::result();
}
