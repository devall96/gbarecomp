// How long a controller may go unanswered before its buttons are let go.
//
// While SDL's joystick update runs long, the game thread cannot read the
// controller and keeps what it read last, so a device re-scan (130 to 460 ms
// measured) does not interrupt a held direction. An update can also hang
// for many seconds. A button kept down that long looks like a frozen game: a
// text box waits for a new press, and the same key on the keyboard cannot make
// one either.
#pragma once

#include <cstdint>

namespace gbarecomp {

class PadStall {
public:
    static constexpr uint32_t kReleaseMs = 600;

    // Once per input read. `answered`: the controller could be read this time.
    // `now_ms` may wrap. Returns true once per stall, when the time is up.
    bool update(bool answered, uint32_t now_ms) {
        if (answered) {
            stalled_ = released_ = false;
            return false;
        }
        if (!stalled_) {
            stalled_ = true;
            since_ms_ = now_ms;
        }
        if (released_ || now_ms - since_ms_ < kReleaseMs) return false;
        released_ = true;
        return true;
    }
    // The controller counts as untouched until it answers again.
    bool released() const { return released_; }

private:
    bool stalled_ = false;
    bool released_ = false;
    uint32_t since_ms_ = 0;
};

}  // namespace gbarecomp
