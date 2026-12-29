#include "pad_stall.h"

#include <cstdio>

using gbarecomp::PadStall;
namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
}  // namespace

int main() {
    PadStall s;
    check(!s.update(true, 1000) && !s.released(), "an answering controller is not stalled");
    check(!s.update(false, 1010) && !s.update(false, 1609) && !s.released(),
          "a re-scan keeps the held buttons");
    check(!s.update(true, 1610) && !s.update(false, 1700) && !s.update(false, 2299),
          "the time starts again after an answer");
    check(s.update(false, 2300) && s.released(), "the buttons are let go after 600 ms");
    check(!s.update(false, 2316) && !s.update(false, 21000) && s.released(),
          "said once, and it stays that way until the controller answers");
    check(!s.update(true, 21016) && !s.released(), "back as soon as it answers");
    check(!s.update(false, 0xFFFFFF80u) && !s.update(false, 0x00000010u) &&
          s.update(false, 0x000001D8u), "the clock may wrap around");
    if (!failures) std::printf("pad_stall: ok\n");
    return failures ? 1 : 0;
}
