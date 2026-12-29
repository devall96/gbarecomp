#include "stick_dpad.h"

#include <cstdio>
#include <initializer_list>

using namespace gbarecomp;
namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
constexpr int kDead = 6553;   // 20%
unsigned at(double degrees, double push, unsigned held = 0) {
    const double a = degrees * 3.14159265358979323846 / 180.0;
    return stick_to_dpad(static_cast<int>(std::cos(a) * push * 32767),
                         static_cast<int>(-std::sin(a) * push * 32767), kDead, held);
}
}  // namespace

int main() {
    check(at(0, 1) == kStickRight && at(90, 1) == kStickUp && at(180, 1) == kStickLeft &&
          at(270, 1) == kStickDown, "straight pushes");
    check(at(45, 1) == (kStickRight | kStickUp) && at(135, 1) == (kStickLeft | kStickUp) &&
          at(225, 1) == (kStickLeft | kStickDown) && at(315, 1) == (kStickRight | kStickDown),
          "diagonal pushes");
    for (int d = -28; d <= 28; ++d)
        check(at(d, 1) == kStickRight, "a push that is a bit off stays one direction");
    check(at(0, 0.05) == 0 && at(200, 0.25) == 0, "a light touch or springing back is nothing");
    check(at(0, 0.4) == kStickRight, "a gentle push counts");
    // Trembling around every edge, and around the push distance.
    for (int edge = 0; edge < 8; ++edge) {
        const double angle = edge * 45.0 + (edge % 2 ? 15.0 : 30.0);
        unsigned held = at(angle - 2, 1); int changes = 0;
        for (int i = 0; i < 200; ++i) {
            const unsigned now = at(angle + (i % 2 ? 4 : -4), 1, held);
            changes += now != held; held = now;
        }
        check(changes <= 1, "no flicker at an edge between directions");
    }
    unsigned held = 0; int changes = 0;
    for (int i = 0; i < 200; ++i) {
        const unsigned now = at(0, i % 2 ? 0.33 : 0.29, held);
        changes += now != held; held = now;
    }
    check(changes <= 1, "no flicker at the push distance");
    check(at(90, 1, kStickRight) == kStickUp && at(180, 1, kStickRight) == kStickLeft,
          "a real change of direction is taken at once");
    check(at(0, 0.1, kStickRight) == 0, "letting go stops");
    check(stick_to_dpad(-9000, 0, 6553, kStickRight) == 0 && stick_to_dpad(9000, 0, 6553, kStickRight) == kStickRight,
          "springing back past the centre gives no step the other way");
    // The same for every held direction, eight ways and four ways; a full push back still turns.
    for (int d = 0; d < 360; d += 45) for (bool four_way : {false, true}) {
        if (four_way && d % 90) continue;
        const double a = d * 3.14159265358979323846 / 180.0;
        const auto push = [&](double by, unsigned held) {
            return stick_to_dpad(static_cast<int>(std::cos(a) * by * 32767),
                                 static_cast<int>(-std::sin(a) * by * 32767), kDead, held, four_way);
        };
        const unsigned held = push(1, 0);
        check(push(-0.27, held) == 0, "springing back past the centre: nothing, whatever was held");
        check(push(-1, held) != 0 && push(-1, held) != held, "a full push the other way turns");
    }
    // Every angle gives something, and never two opposite directions.
    for (int d = 0; d < 360; ++d) for (unsigned h : {0u, 1u, 5u, 4u, 6u, 2u, 10u, 8u, 9u}) {
        const unsigned v = at(d, 1, h);
        check(v && (v & 3u) != 3u && (v & 12u) != 12u, "one clear direction at every angle");
    }
    // Four ways: always one direction, nearest first, and steady near 45 degrees.
    const auto four = [](double degrees, unsigned held) {
        const double a = degrees * 3.14159265358979323846 / 180.0;
        return stick_to_dpad(static_cast<int>(std::cos(a) * 32767),
                             static_cast<int>(-std::sin(a) * 32767), kDead, held, true);
    };
    for (int d = 0; d < 360; ++d) {
        const unsigned v = four(d, 0);
        check(v == 1 || v == 2 || v == 4 || v == 8, "four ways: one direction at every angle");
    }
    check(four(40, 0) == kStickRight && four(50, 0) == kStickUp && four(230, 0) == kStickDown,
          "four ways: the nearest direction");
    held = four(43, 0); changes = 0;
    for (int i = 0; i < 200; ++i) {
        const unsigned now = four(i % 2 ? 50 : 40, held);
        changes += now != held; held = now;
    }
    check(changes == 0, "four ways: no flicker on the diagonal");
    if (!failures) std::printf("stick_dpad_test: all passed\n");
    return failures ? 1 : 0;
}
