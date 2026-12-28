// A thumbstick read as a D-pad.
//
// Testing each axis against the dead zone by itself makes a stick unusable
// for walking: at a 20% dead zone a push to the right that is 12 degrees off
// already adds up or down, the smallest tremble switches that extra direction
// on and off, and a stick springing back past its centre gives a short step
// the other way. Here the stick is one direction instead: its distance from
// the centre decides whether it is pushed, its angle decides where to.
#pragma once

#include <cmath>

namespace gbarecomp {

enum StickDpad : unsigned { kStickRight = 1, kStickLeft = 2, kStickUp = 4, kStickDown = 8 };

// x: right positive, y: down positive (SDL), -32768..32767. `deadzone` is the
// player's setting on the same scale. `held` is the previous result.
// `four_way` is for games whose characters cannot walk diagonally: given two
// directions such a game picks one by its own rule, so a stick held near a
// diagonal would make it zigzag.
inline unsigned stick_to_dpad(int x, int y, int deadzone, unsigned held,
                              bool four_way = false) {
    constexpr double kFull = 32767.0;
    // Straight directions cover 60 degrees each, diagonals the 30 between:
    // people push straight far more often than exactly diagonally. A held
    // direction reaches a little further, so its edge cannot flicker.
    constexpr double kStraightHalf = 30.0, kDiagonalHalf = 15.0, kHold = 7.0;
    const double distance = std::hypot(static_cast<double>(x), static_cast<double>(y));
    const double push = deadzone + (kFull - deadzone) * 0.15;
    const double release = deadzone + (push - deadzone) * 0.4;
    if (distance < (held ? release : push)) return 0;

    static constexpr unsigned kSector[8] = {
        kStickRight, kStickRight | kStickUp, kStickUp, kStickUp | kStickLeft,
        kStickLeft, kStickLeft | kStickDown, kStickDown, kStickDown | kStickRight};
    double angle = std::atan2(-static_cast<double>(y), static_cast<double>(x)) *
        (180.0 / 3.14159265358979323846);
    if (angle < 0) angle += 360.0;
    const auto off = [angle](int sector) {
        const double d = std::fabs(angle - sector * 45.0);
        return d > 180.0 ? 360.0 - d : d;
    };
    const auto half = [four_way](int sector) {
        return four_way ? 45.0 : sector % 2 ? kDiagonalHalf : kStraightHalf;
    };
    int best = 0;
    for (int sector = 0; sector < 8; sector += four_way ? 2 : 1) {
        if (kSector[sector] == held && off(sector) <= half(sector) + kHold) return held;
        if (off(sector) - half(sector) < off(best) - half(best)) best = sector;
    }
    // Springing back past the centre is not a push the other way.
    const unsigned turned = kSector[best];
    const unsigned opposite = ((held & 5u) << 1) | ((held & 10u) >> 1);
    if ((turned & opposite) && distance < push) return 0;
    return turned;
}

}  // namespace gbarecomp
