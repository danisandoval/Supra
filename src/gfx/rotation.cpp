#include "gfx/rotation.h"

namespace spe::gfx {

namespace {
std::uint32_t be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}
std::uint16_t be16(const std::uint8_t* p) { return std::uint16_t(p[0] << 8 | p[1]); }

// A field of `width` bits at bit `lo` of `v`, sign-extended.
std::int64_t field(std::uint32_t v, int lo, int width) {
    const std::uint32_t f = (v >> lo) & ((1u << width) - 1u);
    return (f & (1u << (width - 1))) ? std::int64_t(f) - (std::int64_t(1) << width) : std::int64_t(f);
}
}  // namespace

void rotation_lines(const std::uint8_t* regs, const std::uint8_t* vram,
                    std::array<RotationLine, kRotationLines>& out, int param) {
    std::uint32_t rpta = ((std::uint32_t(be16(regs + 0xBC)) & 7u) << 16 | (be16(regs + 0xBE) & 0xFFFEu)) * 2u;
    rpta = (rpta & ~0x80u) | (param != 0 ? 0x80u : 0u);
    auto L = [&](std::uint32_t off) { return be32(vram + ((rpta + off) & 0x7FFFCu)); };
    auto W = [&](std::uint32_t off) { return be16(vram + ((rpta + off) & 0x7FFFEu)); };
    // Formats (fraction bits): screen start S12.10, deltas S2.10, matrix S3.10 (all in bits ..6 of a long), view
    // point and centre S13 integers (words), move S13.10, scale S7.16.
    const std::int64_t xst = field(L(0x00), 6, 23), yst = field(L(0x04), 6, 23), zst = field(L(0x08), 6, 23);
    const std::int64_t dxst = field(L(0x0C), 6, 13), dyst = field(L(0x10), 6, 13);
    const std::int64_t dx = field(L(0x14), 6, 13), dy = field(L(0x18), 6, 13);
    const std::int64_t a = field(L(0x1C), 6, 14), b = field(L(0x20), 6, 14), c = field(L(0x24), 6, 14);
    const std::int64_t d = field(L(0x28), 6, 14), e = field(L(0x2C), 6, 14), f = field(L(0x30), 6, 14);
    const std::int64_t px = field(W(0x34), 0, 14) << 10, py = field(W(0x36), 0, 14) << 10,
                       pz = field(W(0x38), 0, 14) << 10;
    const std::int64_t cx = field(W(0x3C), 0, 14) << 10, cy = field(W(0x3E), 0, 14) << 10,
                       cz = field(W(0x40), 0, 14) << 10;
    const std::int64_t mx = field(L(0x44), 6, 24), my = field(L(0x48), 6, 24);
    const std::int64_t kx = field(L(0x4C), 0, 24), ky = field(L(0x50), 0, 24);

    // View point terms (10 fraction bits): Xp = A(Px - Cx) + B(Py - Cy) + C(Pz - Cz) + Cx + Mx.
    const std::int64_t xp = ((a * (px - cx) + b * (py - cy) + c * (pz - cz)) >> 10) + cx + mx;
    const std::int64_t yp = ((d * (px - cx) + e * (py - cy) + f * (pz - cz)) >> 10) + cy + my;
    // Per dot (10 fraction bits): dX = A*dx + B*dy, dY = D*dx + E*dy.
    const std::int64_t ddx = (a * dx + b * dy) >> 10, ddy = (d * dx + e * dy) >> 10;
    for (int v = 0; v < kRotationLines; ++v) {
        const std::int64_t sx = xst + dxst * v - px, sy = yst + dyst * v - py, sz = zst - pz;
        const std::int64_t xsp = (a * sx + b * sy + c * sz) >> 10;
        const std::int64_t ysp = (d * sx + e * sy + f * sz) >> 10;
        RotationLine& r = out[std::size_t(v)];
        // kx (16 fraction bits) times a 10-fraction value: >> 10 leaves 16; Xp moves from 10 to 16 bits.
        r.x0 = std::int32_t(((kx * xsp) >> 10) + (xp << 6));
        r.y0 = std::int32_t(((ky * ysp) >> 10) + (yp << 6));
        r.dx = std::int32_t((kx * ddx) >> 10);
        r.dy = std::int32_t((ky * ddy) >> 10);
    }
}

}  // namespace spe::gfx
