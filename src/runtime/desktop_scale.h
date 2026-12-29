// desktop_scale.h: the scale the player's desktop asks X11 programs for.
//
// On X11 a window's size is in pixels, and nothing enlarges it on a desktop set
// to 200%: a window sized for a 100% desktop opens at half its size there. Under
// XWayland it also happens on a normal monitor, when another screen is scaled.
// The desktop publishes its scale as Xft.dpi (96 is 100%), with GDK_SCALE as the
// manual override: the order recomp-ui's launcher and SDL3 use.
//
// 1 everywhere else: Windows and macOS scale the windows themselves, and SDL's
// Wayland driver works in points. Ask after SDL's video is up.
#pragma once

#include <SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace gbarecomp {

inline float x11_desktop_scale() {
#if defined(__linux__) && !defined(__ANDROID__)
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver || std::strcmp(driver, "x11") != 0) return 1.0f;
    static float known = 0.0f;   // SDL2 reports no change of it on X11
    if (known > 0.0f) return known;
    double dpi = 0.0;
    // libX11 is the one SDL loaded for its own driver, so nothing links to it.
    if (void* x11 = SDL_LoadObject("libX11.so.6")) {
        using Open = void* (*)(const char*);
        using GetDefault = char* (*)(void*, const char*, const char*);
        using Close = int (*)(void*);
        const auto open = reinterpret_cast<Open>(SDL_LoadFunction(x11, "XOpenDisplay"));
        const auto get = reinterpret_cast<GetDefault>(SDL_LoadFunction(x11, "XGetDefault"));
        const auto close = reinterpret_cast<Close>(SDL_LoadFunction(x11, "XCloseDisplay"));
        if (void* display = open && get && close ? open(nullptr) : nullptr) {
            if (const char* value = get(display, "Xft", "dpi")) dpi = std::strtod(value, nullptr);
            close(display);
        }
        SDL_UnloadObject(x11);
    }
    float scale = static_cast<float>(dpi / 96.0);
    if (dpi <= 0.0) {
        const char* gdk = std::getenv("GDK_SCALE");
        scale = gdk ? static_cast<float>(std::atoi(gdk)) : 1.0f;
    }
    known = std::clamp(scale, 1.0f, 4.0f);
    return known;
#else
    return 1.0f;
#endif
}

// The same, but never so large that a w x h window would not fit the main screen.
// The whole screen, less a tenth: KWin reports the work area in other units than
// the screens when XWayland is scaled.
inline float x11_window_scale(int w, int h) {
    float scale = x11_desktop_scale();
    SDL_Rect screen{};
    if (scale > 1.0f && w > 0 && h > 0 && SDL_GetDisplayBounds(0, &screen) == 0)
        scale = std::min({scale, screen.w * 0.9f / w, screen.h * 0.9f / h});
    return std::max(scale, 1.0f);
}

// The whole-number picture scale that gives a w x h picture at `scale` its size
// on this desktop. Whole, so every game pixel stays equally large; rounded down,
// so it fits the screen. Never smaller than asked for.
inline int x11_picture_scale(int w, int h, int scale) {
    const float shown = scale * x11_window_scale(w * scale, h * scale);
    return std::max(scale, static_cast<int>(shown + 0.01f));
}

}  // namespace gbarecomp
