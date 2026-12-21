#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace spe::game::wide {

// Camera-space points and the course's local up column, all 16.16, before
// the aspect correction and Y shear. A camera roll must not turn a wall into
// a road. Use both diagonals so a repeated corner still gives a normal.
inline float road_contact(const std::int32_t (&x)[4], const std::int32_t (&y)[4], const std::int32_t (&z)[4],
                          double up_x, double up_y, double up_z) {
    const double ax = double(x[2]) - x[0], ay = double(y[2]) - y[0], az = double(z[2]) - z[0];
    const double bx = double(x[3]) - x[1], by = double(y[3]) - y[1], bz = double(z[3]) - z[1];
    const double nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
    const double n2 = nx * nx + ny * ny + nz * nz;
    const double up2 = up_x * up_x + up_y * up_y + up_z * up_z;
    const double dot = nx * up_x + ny * up_y + nz * up_z;
    if (2 * dot * dot <= n2 * up2) return 0;

    // At depth z a displacement dz along the viewing ray changes the
    // distance to this plane by dz * camera_height / z. Convert a 45 cm
    // contact allowance to a depth fraction. Bound grazing views.
    const double height = std::abs(nx * x[0] + ny * y[0] + nz * z[0]) / (65536.0 * std::sqrt(n2));
    return float(0.45 / std::max(height, 0.3));
}

}  // namespace spe::game::wide
