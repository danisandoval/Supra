// VDP2 rotation scroll screen (RBG0): the rotation parameter table in VRAM gives, for each display line, where the
// line starts in the rotation screen's plane field and how far one dot moves it. The VDP2 user's manual defines it
// per dot as
//   X = kx * (Xsp + dX * h) + Xp,  Y = ky * (Ysp + dY * h) + Yp
// with Xsp/Ysp from the screen start (moved by the per-line deltas) and the rotation matrix, Xp/Yp from the view
// point, the centre and the move. This file reduces it to a start and a step per line (16.16 fixed point) on the
// CPU, in the table's own fixed-point formats; the shader adds the step per dot.
// Parameter tables A and B sit 0x80 bytes apart (A where byte address bit 7 of RPTA is clear, B where it is set);
// the shader picks one per dot by RPMD (vdp2.hlsl). Both count lines from the top of the display.
// Not yet: coefficient tables (KTCTL; the game does not enable them), per-line table reload conditions beyond
// "the table as it is when the frame is drawn".
#pragma once

#include <array>
#include <cstdint>

namespace spe::gfx {

struct RotationLine {
    std::int32_t x0, y0;  // plane field position of dot 0, 16 fraction bits
    std::int32_t dx, dy;  // added per dot, 16 fraction bits
};

constexpr int kRotationLines = 256;

// Lines 0..kRotationLines-1 from rotation parameter table `param` (0 = A, 1 = B) at RPTA (registers 0xBC/0xBE),
// read from `vram` (big-endian, 512 KiB) with `regs` the VDP2 register file.
void rotation_lines(const std::uint8_t* regs, const std::uint8_t* vram,
                    std::array<RotationLine, kRotationLines>& out, int param = 0);

}  // namespace spe::gfx
