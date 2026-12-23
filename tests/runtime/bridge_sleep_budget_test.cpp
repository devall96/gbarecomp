// The bridge's runaway cap counts instructions since the guest last woke from
// HALT. A missed callback that sleeps every frame (a cutscene) may stay on the
// bridge as long as it likes, but must let go when the host quits or a state is
// loaded. Code that never sleeps aborts without a window; with one it goes on,
// because the player sees every frame and can save, load or quit. Where no frame
// can be presented (SVC, IRQ and Undefined mode) it aborts with a window too.
//
//   bridge_sleep_budget_tests                everything but the two below
//   bridge_sleep_budget_tests svc|irq|und    a hang in that mode, with a window
//   bridge_sleep_budget_tests report         a hang with a window is reported once
#include "gba_bus.h"
#include "gba_ppu.h"
#include "runtime_arm.h"
#include "runtime_bus_bridge.h"
#include "runtime_context.h"
#include "self_heal.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>

void runtime_set_frame_present_hook(std::function<bool()>);  // runtime_bus_bridge.cpp
void runtime_set_vblank_input_hook(std::function<void()>);   // runtime_bus_bridge.cpp

namespace {
constexpr uint32_t kFrames = 12;
constexpr std::uint64_t kCap = 200'000;  // more than one frame, far below twelve
extern "C" void aborted_as_expected(int) { std::_Exit(0); }

int count_in(const std::filesystem::path& file, const std::string& what) {
    std::ifstream in(file, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    int n = 0;
    for (std::size_t at = 0; (at = text.find(what, at)) != std::string::npos; ++at) ++n;
    return n;
}

// The window is there and wants to close, but the guest hangs in a mode in which
// no frame may be presented: only the cap is left to end it.
int hang_in_mode(std::uint32_t mode) {
    int presents = 0, vblanks = 0;
    runtime_set_frame_present_hook([&presents] { ++presents; return true; });
    runtime_set_vblank_input_hook([&] {
        if (++vblanks < 100) return;
        std::printf("a hang in mode 0x%02X went on: %d frames, %d presented\n", mode, vblanks, presents);
        std::fflush(stdout);
        std::_Exit(1);
    });
    g_cpu.cpsr = 0x80u | mode;
    g_cpu.R[14] = 0x03000100u;
    std::signal(SIGABRT, aborted_as_expected);
    runtime_bridge_interpret(0x03000020u, false, 0x03000100u, 0);
    std::printf("a hang in mode 0x%02X returned\n", mode);
    return 1;
}

// Many caps in one hang: one line on stderr, one entry in crash.log.
int hang_reports_once(const std::filesystem::path& program) {
    const std::string line = "SELF-HEAL bridge for 0x03000030 ran ";
    const std::filesystem::path err = program.string() + ".stderr.txt";
#if defined(__APPLE__)
    const std::filesystem::path log = std::filesystem::current_path() / "crash.log";
#else
    const std::filesystem::path log = program.parent_path() / "crash.log";
#endif
    const int before = count_in(log, line);
    if (!std::freopen(err.string().c_str(), "w", stderr)) return 1;
    int presents = 0;
    runtime_set_frame_present_hook([&presents] { return ++presents == 60; });
    g_cpu.R[14] = 0x03000100u;
    const std::uint64_t start = gbarecomp::self_heal_interpreted_insns();
    const int result = runtime_bridge_interpret(0x03000030u, false, 0x03000100u, 0);
    const std::uint64_t caps = (gbarecomp::self_heal_interpreted_insns() - start) / kCap;
    std::fflush(stderr);
    const int lines = count_in(err, line), entries = count_in(log, line) - before;
    std::printf("report: result=%d presented=%d caps=%llu lines=%d crash.log entries=%d\n",
                result, presents, static_cast<unsigned long long>(caps), lines, entries);
    return result == 1 && presents == 60 && caps >= 3 && lines == 1 && entries == 1 ? 0 : 1;
}
}

int main(int argc, char** argv) {
    const std::string part = argc > 1 ? argv[1] : "";
    auto bus = std::make_unique<gba::GbaBus>();
    auto ppu = std::make_unique<gba::GbaPpu>();
    bus->io().set_bus(bus.get()); bus->io().set_ppu(ppu.get());
    const uint32_t program[] = {
        0xE5C21001u,  // sleep: strb r1, [r2, #1]   ; HALTCNT
        0xE1D360B2u,  // wait:  ldrh r6, [r3, #2]   ; IF
        0xE3560000u,  //        cmp  r6, #0
        0x0AFFFFFCu,  //        beq  wait
        0xE1C360B2u,  //        strh r6, [r3, #2]   ; acknowledge
        0xE2544001u,  //        subs r4, r4, #1
        0x1AFFFFF8u,  //        bne  sleep
        0xE12FFF1Eu,  //        bx   lr
        0xEAFFFFFEu,  // spin:  b    spin
        0xE2544001u,  // busy:  subs r4, r4, #1
        0x1AFFFFFDu,  //        bne  busy
        0xE12FFF1Eu,  //        bx   lr
        0xEAFFFFFEu,  // spin2: b    spin2       ; its own address, for the report
    };
    for (uint32_t i = 0; i < sizeof(program) / sizeof(program[0]); ++i)
        bus->write32(0x03000000u + i * 4u, program[i]);
    gbarecomp::set_active_bus(bus.get());
    gbarecomp::set_active_ppu(ppu.get());
    runtime_init(bus.get());
    bus->write16(0x04000004u, 0x0008u);  // DISPSTAT: VBlank IRQ
    bus->write16(0x04000200u, 0x0001u);  // IE: VBlank
    gbarecomp::self_heal_set_bridge_cap_for_test(kCap);

    g_cpu = {};
    g_cpu.cpsr = 0x9Fu;                  // System, IRQs masked: wake, no vector
    g_cpu.R[2] = 0x04000300u;
    g_cpu.R[3] = 0x04000200u;
    g_cpu.R[4] = kFrames;
    g_cpu.R[14] = 0x03000100u;
    if (part == "svc") return hang_in_mode(0x13u);
    if (part == "irq") return hang_in_mode(0x12u);
    if (part == "und") return hang_in_mode(0x1Bu);
    if (part == "report") return hang_reports_once(std::filesystem::absolute(argv[0]));
    const std::uint64_t before = gbarecomp::self_heal_interpreted_insns();
    const int result = runtime_bridge_interpret(0x03000000u, false, 0x03000100u, 0);
    const std::uint64_t insns = gbarecomp::self_heal_interpreted_insns() - before;
    std::printf("sleeping callback: result=%d frames left=%u insns=%llu cap=%llu\n",
                result, g_cpu.R[4], static_cast<unsigned long long>(insns),
                static_cast<unsigned long long>(kCap));
    if (result != 1 || g_cpu.R[4] != 0u || insns <= 2u * kCap) return 1;

    // A bounded (gate) pass keeps its hard budget even when the guest sleeps.
    g_cpu.R[4] = kFrames;
    if (runtime_bridge_interpret(0x03000000u, false, 0x03000100u, kCap) != 0) {
        std::printf("bounded pass ignored its budget\n");
        return 1;
    }

    // Many short misses, together far over the cap: each has its own budget.
    for (int i = 0; i < 40; ++i) {
        g_cpu.R[4] = 5000;
        if (runtime_bridge_interpret(0x03000024u, false, 0x03000100u, 0) != 1 ||
            g_cpu.R[4] != 0u) {
            std::printf("short bridge %d did not finish\n", i);
            return 1;
        }
    }

    // A scene that waits by looping, never by HALT, past the cap: every frame is
    // presented and the scene ends by itself.
    int presents = 0;
    runtime_set_frame_present_hook([&presents] { ++presents; return false; });
    unsigned long long frames = g_runtime_vblank_starts;
    g_cpu.R[4] = 4 * kCap;
    const int busy = runtime_bridge_interpret(0x03000024u, false, 0x03000100u, 0);
    frames = g_runtime_vblank_starts - frames;
    std::printf("busy scene: result=%d frames=%llu presented=%d\n", busy, frames, presents);
    if (busy != 1 || g_cpu.R[4] != 0u || frames < 4 ||
        static_cast<unsigned long long>(presents) + 1 < frames) return 1;

    // The same loop without an end: closing the window ends it.
    presents = 0;
    runtime_set_frame_present_hook([&presents] { return ++presents == 20; });
    if (runtime_bridge_interpret(0x03000020u, false, 0x03000100u, 0) != 1 || presents != 20) {
        std::printf("a hang could not be closed\n");
        return 1;
    }
    runtime_set_frame_present_hook(nullptr);

    // Loading a state mid-scene: the restored moment has its own call chain and
    // never returns to this bridge's stop address, so the bridge must end there.
    // (Kept on, it would interpret the spin below until the cap aborts.)
    int vblanks = 0;
    runtime_set_vblank_input_hook([&vblanks] {
        if (++vblanks != 3) return;
        g_cpu.R[15] = 0x03000020u;
        ++g_runtime_state_epoch;
    });
    g_cpu.R[4] = kFrames;
    g_cpu.R[14] = 0x03000100u;
    const int loaded = runtime_bridge_interpret(0x03000000u, false, 0x03000100u, 0);
    runtime_set_vblank_input_hook(nullptr);
    if (loaded != 1 || vblanks != 3 || g_cpu.R[15] != 0x03000020u) {
        std::printf("bridge ran on after a state load\n");
        return 1;
    }

    // The same when the loaded moment stands exactly at the stop address, during an
    // instruction's own tick: that is no return, so the loaded call stack stays.
    const std::uint32_t loaded_stack[] = {0x03000200u, 0x03000300u, 0x03000400u};
    vblanks = 0;
    runtime_set_vblank_input_hook([&] {
        if (++vblanks != 3) return;
        g_cpu.R[15] = 0x03000100u;
        runtime_call_stack_restore(loaded_stack, 3u);
        ++g_runtime_state_epoch;
    });
    const std::uint32_t caller_stack[] = {0x03000100u};
    runtime_call_stack_restore(caller_stack, 1u);
    g_cpu.R[15] = 0x03000000u;
    g_cpu.R[4] = kFrames;
    g_cpu.R[14] = 0x03000100u;
    const int at_stop = runtime_bridge_interpret(0x03000000u, false, 0x03000100u, 0);
    runtime_set_vblank_input_hook(nullptr);
    if (at_stop != 1 || vblanks != 3 || runtime_call_stack_depth() != 3u ||
        runtime_call_stack_data()[2] != loaded_stack[2]) {
        std::printf("a loaded state at the stop address lost its call stack (depth %u)\n",
                    runtime_call_stack_depth());
        return 1;
    }
    runtime_call_stack_restore(loaded_stack, 0u);

    // Closing the window mid-scene must end the bridge, not wait for the scene.
    runtime_set_frame_present_hook([] { return true; });
    const bool quit = runtime_should_yield() != 0;
    g_cpu.R[14] = 0x03000100u;
    if (!quit || runtime_bridge_interpret(0x03000020u, false, 0x03000100u, 0) != 1 ||
        g_cpu.R[15] != 0x03000020u) {
        std::printf("bridge ignored a quit request\n");
        return 1;
    }
    runtime_set_frame_present_hook(nullptr);

    std::fflush(stdout);
    std::signal(SIGABRT, aborted_as_expected);
    runtime_bridge_interpret(0x03000020u, false, 0x03000100u, 0);
    std::printf("runaway was not stopped\n");
    return 1;
}
