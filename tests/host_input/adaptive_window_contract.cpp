// The window's shape while a game's wide view is on (RunOptions::
// adaptive_view_window_width): 16:9 at the same height, 3:2 again without it.
// SDL's dummy driver has one screen of 1024x768.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "host_window.h"
#include <cstdio>
#include <vector>

static int failures;

static SDL_Window* native() {
    for (Uint32 id = 1; id < 64; ++id)
        if (SDL_Window* window = SDL_GetWindowFromID(id)) return window;
    return nullptr;
}
static void size(int want_w, int want_h, const char* what) {
    int w = 0, h = 0;
    SDL_GetWindowSize(native(), &w, &h);
    if (w == want_w && h == want_h) return;
    std::fprintf(stderr, "FAIL: %s: %dx%d, not %dx%d\n", what, w, h, want_w, want_h);
    ++failures;
}
static void centre(int want_x, int want_y, const char* what) {
    int x = 0, y = 0, w = 0, h = 0;
    SDL_GetWindowPosition(native(), &x, &y);
    SDL_GetWindowSize(native(), &w, &h);
    if (x + w / 2 == want_x && y + h / 2 == want_y) return;
    std::fprintf(stderr, "FAIL: %s: centre %d,%d, not %d,%d\n", what, x + w / 2, y + h / 2, want_x, want_y);
    ++failures;
}
static void open(gbarecomp::HostWindow& window, int scale, int wide, bool on) {
    window.set_adaptive_window_width(wide);
    if (!window.open(scale, 240, 160, "Window shape", "raw", false, false, on, true)) {
        std::fprintf(stderr, "FAIL: no window\n");
        ++failures;
    }
}

int main() {
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    constexpr int kWide = 284;
    {
        gbarecomp::HostWindow w;   // a game that does not ask for it
        open(w, 3, 0, false);
        size(720, 480, "no wide window: start");
        w.set_resize_driven_view(true);
        size(720, 480, "no wide window: view on");
        w.adjust_scale(-1);
        size(480, 320, "no wide window: scale");
        w.set_resize_driven_view(false);
        size(480, 320, "no wide window: view off");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 3, kWide, false);
        size(720, 480, "off: start");
        centre(512, 384, "off: start");
        w.set_resize_driven_view(true);
        size(852, 480, "on: 16:9 at the same height");
        centre(512, 384, "on: stays centred");
        w.set_resize_driven_view(true);
        size(852, 480, "on again: no change");
        w.set_surface_size(284, 160);
        w.adjust_scale(-1);
        size(568, 320, "on: a smaller scale stays wide");
        w.set_surface_size(240, 160);   // the title screen has no wide picture
        w.adjust_scale(1);
        size(852, 480, "on: a larger scale stays wide, whatever the scene");
        w.set_resize_driven_view(false);
        size(720, 480, "off: 3:2 at the same height");
        centre(512, 384, "off: stays centred");
        w.adjust_scale(-1);
        size(480, 320, "off: scale as before");
        SDL_SetWindowPosition(native(), 30, 200);
        w.set_resize_driven_view(true);
        size(568, 320, "on: moved window");
        centre(284, 360, "on: moved to the edge, but not over it");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 3, kWide, true);
        size(852, 480, "on: start");
        centre(512, 384, "on: start");
        w.set_resize_driven_view(false);
        size(720, 480, "started on, then off");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 6, kWide, true);
        size(852, 480, "on: start, larger than the screen: whole steps that fit");
        w.set_resize_driven_view(false);
        size(1440, 960, "off: the height the scale stands for");
        w.adjust_scale(-2);
        size(960, 640, "off: 4x");
        w.set_resize_driven_view(true);
        size(852, 480, "on: too wide for the screen at this height");
        w.set_resize_driven_view(false);
        size(960, 640, "off: the height from before");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 3, kWide, false);
        SDL_SetWindowSize(native(), 900, 500);
        w.set_resize_driven_view(true);
        size(900, 500, "on: a window the player made wider stays");
        w.set_resize_driven_view(false);
        size(900, 500, "off: and is not made narrower");
        SDL_SetWindowSize(native(), 751, 501);
        w.set_resize_driven_view(true);
        size(889, 501, "on: 3:2 at a height of the player's own");
        SDL_SetWindowSize(native(), 1000, 700);
        w.set_resize_driven_view(false);
        size(1050, 700, "off: resized since, 3:2 at that height");
        w.set_resize_driven_view(true);
        size(1022, 576, "on: the largest that fits, no whole step to keep");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 3, kWide, false);
        w.set_fullscreen(1);
        w.set_resize_driven_view(true);
        size(1024, 768, "on in full screen: full screen stays");
        w.set_fullscreen(0);
        size(852, 480, "on in full screen, then a window: wide");
        w.set_fullscreen(1);
        size(1024, 768, "full screen from the wide window");
        w.set_resize_driven_view(false);
        w.set_fullscreen(0);
        size(720, 480, "off in full screen, then a window: 3:2");
    }
    {
        gbarecomp::HostWindow w;
        open(w, 3, kWide, true);
        w.set_fullscreen(1);
        w.set_fullscreen(0);
        size(852, 480, "started on in full screen, then a window: wide");
    }
    SDL_Quit();
    std::printf("adaptive window contract: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
