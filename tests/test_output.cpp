// Question: does the renderer's output fit (D0004: output size and aspect as parameters) place the picture as the
// window path did, the largest centred rectangle of the aspect, and fill the output when asked?
#include "check.h"
#include "gfx/renderer.h"

using spe::gfx::fit_viewport;

int main() {
    // 4:3 in a 4:3 window: the whole output.
    auto v = fit_viewport({960, 720, 4.0 / 3.0});
    CHECK(v.x == 0 && v.y == 0 && v.width == 960 && v.height == 720);
    // 4:3 in 16:9: pillarbox, 1440 x 1080 centred.
    v = fit_viewport({1920, 1080, 4.0 / 3.0});
    CHECK(v.x == 240 && v.y == 0 && v.width == 1440 && v.height == 1080);
    // 4:3 in a tall window: letterbox.
    v = fit_viewport({800, 1000, 4.0 / 3.0});
    CHECK(v.x == 0 && v.y == 200 && v.width == 800 && v.height == 600);
    // Fill.
    v = fit_viewport({1920, 1080, 0});
    CHECK(v.x == 0 && v.y == 0 && v.width == 1920 && v.height == 1080);
    // A minimised window (0 x 0) gives an empty rectangle, not a division by zero.
    v = fit_viewport({0, 0, 4.0 / 3.0});
    CHECK(v.width == 0 && v.height == 0);
    return spe::test::result();
}
