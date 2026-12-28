// The in-game menu carries out clicks made in it, and none made in the game
// before it opened. Needs no display: SDL's dummy driver, software renderer.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "host_window.h"
#include "recomp_runtime_ui.h"
#include <cstdint>
#include <cstdio>
#include <vector>

static int failures = 0;
static int actions = 0;
static void check(bool yes, const char* what) {
    if (!yes) { std::fprintf(stderr, "FAIL: %s\n", what); ++failures; }
}
static gbarecomp::HostWindow* resize_window = nullptr;   // a click then changes its scale, as the menu's row does
static int resize_by = 0;
static char last_action = 0;   // the key of the row that was used last
static int run_action(void*, const RecompRuntimeUiItem* item) {
    ++actions;
    last_action = item && item->key ? item->key[0] : 0;
    if (resize_window) resize_window->adjust_scale(resize_by);
    return 0;
}

int main(int, char**) {
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0xfeed/0xbeef");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetMainReady();
    // One page full of rows that count their clicks.
    static const char* const keys[] = {"a", "b", "c", "d", "e", "f", "g", "h"};
    RecompRuntimeUiItem items[8]{};
    for (int i = 0; i < 8; ++i) {
        items[i].key = items[i].label = keys[i];
        items[i].section = "Page";
        items[i].type = RECOMP_RUNTIME_UI_ACTION;
    }
    RecompRuntimeUiConfig config{};
    config.title = "Menu input";
    config.items = items;
    config.item_count = 8;
    config.callbacks.run_action = run_action;
    RecompRuntimeUi* ui = recomp_runtime_ui_create(&config);
    check(ui != nullptr, "menu created");
    if (!ui) return 1;
    {
        gbarecomp::HostWindow window;
        check(window.open(4), "window without a display");
        window.set_runtime_ui(ui);
        SDL_Window* sdl = nullptr;
        for (Uint32 id = 1; id < 16 && !sdl; ++id) sdl = SDL_GetWindowFromID(id);
        check(sdl != nullptr, "SDL window found");
        const std::vector<std::uint8_t> rgb(240 * 160 * 3);
        auto frames = [&](int n) {
            for (int i = 0; i < n; ++i) { window.pump(); window.present(rgb.data()); SDL_Delay(2); }
        };
        auto button = [&](bool down) {
            SDL_Event e{};
            e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
            e.button.windowID = SDL_GetWindowID(sdl);
            e.button.button = SDL_BUTTON_LEFT;
            e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
            check(SDL_PushEvent(&e) == 1, "button event sent");
        };
        auto key = [&](SDL_Scancode code, bool down) {
            SDL_Event e{};
            e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            e.key.windowID = SDL_GetWindowID(sdl);
            e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
            e.key.keysym.scancode = code;
            e.key.keysym.sym = SDL_GetKeyFromScancode(code);
            check(SDL_PushEvent(&e) == 1, "key event sent");
        };
        auto tap = [&](SDL_Scancode code) { key(code, true); frames(1); key(code, false); frames(1); };
        int w = 0, h = 0;
        SDL_GetWindowSize(sdl, &w, &h);
        auto point_at_row = [&] { SDL_WarpMouseInWindow(sdl, w / 5, h * 2 / 5); frames(2); };
        auto point_away = [&] { SDL_WarpMouseInWindow(sdl, w * 3 / 4, h * 3 / 5); frames(2); };
        auto click = [&] { button(true); frames(3); button(false); frames(3); };
        auto toggle = [&] { tap(SDL_SCANCODE_ESCAPE); frames(150); };

        // The spot is a row: a click there counts once the menu is open.
        toggle();
        check(recomp_runtime_ui_is_open(ui), "Esc opens the menu");
        point_at_row(); click();
        check(actions == 1, "a click on a row in the menu counts");
        point_away(); toggle();
        check(!recomp_runtime_ui_is_open(ui), "Esc closes the menu");

        actions = 0;
        for (int i = 0; i < 5; ++i) tap(SDL_SCANCODE_X);
        point_at_row(); click();
        for (int i = 0; i < 5; ++i) tap(SDL_SCANCODE_LEFT);
        point_away(); toggle();
        check(recomp_runtime_ui_is_open(ui) && actions == 0, "a click made in the game isn't carried out in the menu");
        toggle();

        // A stall: a click and the key that opens the menu arrive together.
        actions = 0;
        SDL_WarpMouseInWindow(sdl, w / 5, h * 2 / 5); button(true); button(false);
        key(SDL_SCANCODE_ESCAPE, true); key(SDL_SCANCODE_ESCAPE, false);
        frames(150);
        check(recomp_runtime_ui_is_open(ui) && actions == 0, "nor one that arrives with the opening key");
        point_away(); toggle();

        actions = 0;
        point_at_row(); button(true); frames(2); toggle(); button(false); frames(20);
        check(recomp_runtime_ui_is_open(ui) && actions == 0, "a button held while the menu opens clicks nothing");
        click();
        check(actions == 1, "and the next click counts");
        button(true); frames(2); toggle(); button(false); frames(2);
        check(!recomp_runtime_ui_is_open(ui) && actions == 1, "a button held while the menu closes clicks nothing");

        // Long keyboard play must not hold up the first click.
        actions = 0;
        for (int i = 0; i < 1000; ++i) { key(SDL_SCANCODE_X, true); window.pump(); key(SDL_SCANCODE_X, false); window.pump(); }
        frames(1);
        point_away(); toggle(); point_at_row();
        check(recomp_runtime_ui_is_open(ui) && actions == 0, "nothing is clicked before the first click");
        click();
        check(actions == 1, "the first click counts at once after long keyboard play");
        toggle();

        // A click that resizes the window: the game must fill the new size, in
        // the menu and after it. Asks the renderer and takes no picture: reading
        // pixels sets the viewport again and would repair what this looks for.
        SDL_Renderer* renderer = SDL_GetRenderer(sdl);
        auto fills = [&] {
            int out_w = 0, out_h = 0;
            float sx = 0, sy = 0;
            SDL_Rect view{};
            SDL_GetRendererOutputSize(renderer, &out_w, &out_h);
            SDL_RenderGetScale(renderer, &sx, &sy);
            SDL_RenderGetViewport(renderer, &view);
            return sx * 240 == out_w && sy * 160 == out_h && view.x == 0 && view.y == 0 && view.w == 240 && view.h == 160;
        };
        check(renderer && fills(), "the game fills the window");
        resize_window = &window;
        for (int by : {1, -1}) {
            resize_by = by; actions = 0;
            const int before = w;
            toggle(); point_at_row(); click();
            SDL_GetWindowSize(sdl, &w, &h);
            check(actions == 1 && w == before + by * 240, "a click changes the window scale");
            check(fills(), "the game fills the window after a click changed its size");
            point_away(); toggle();
            check(!recomp_runtime_ui_is_open(ui) && fills(), "and still does when the menu is closed");
        }
        resize_window = nullptr;

#if SDL_VERSION_ATLEAST(2, 24, 0)
        // The same with a controller: buttons from the game stay in the game.
        SDL_VirtualJoystickDesc desc{};
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes = SDL_CONTROLLER_AXIS_MAX;
        desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
        desc.vendor_id = 0xfeed;
        desc.product_id = 0xbeef;
        desc.name = "Virtual pad for the menu input test";
        desc.button_mask = (1u << SDL_CONTROLLER_BUTTON_MAX) - 1u;
        desc.axis_mask = (1u << SDL_CONTROLLER_AXIS_MAX) - 1u;
        const int device = SDL_JoystickAttachVirtualEx(&desc);
        SDL_Joystick* pad = device >= 0 ? SDL_JoystickOpen(device) : nullptr;
        check(pad != nullptr, "virtual controller");
        frames(5);
        auto set = [&](int b, int down) {
            check(SDL_JoystickSetVirtualButton(pad, b, down) == 0, "virtual button");
            SDL_JoystickUpdate();
            frames(2);
        };
        auto press = [&](int b) { set(b, 1); set(b, 0); };
        if (pad) {
            point_away();
            actions = 0;
            for (int i = 0; i < 5; ++i) press(SDL_CONTROLLER_BUTTON_A);
            press(SDL_CONTROLLER_BUTTON_LEFTSTICK); frames(150);
            check(recomp_runtime_ui_is_open(ui) && actions == 0, "L3 opens the menu, A presses from the game do nothing in it");
            press(SDL_CONTROLLER_BUTTON_A);
            check(actions == 1, "A in the menu counts");
            // The mouse rests on a row, as it easily does in fullscreen: the
            // D-pad must still get away from that row, both ways.
            point_at_row(); press(SDL_CONTROLLER_BUTTON_A);
            const char resting = last_action;
            press(SDL_CONTROLLER_BUTTON_DPAD_DOWN); frames(10); press(SDL_CONTROLLER_BUTTON_A);
            check(resting && last_action == resting + 1, "D-pad down leaves the row under a resting mouse");
            press(SDL_CONTROLLER_BUTTON_DPAD_UP); press(SDL_CONTROLLER_BUTTON_DPAD_UP);
            frames(10); press(SDL_CONTROLLER_BUTTON_A);
            check(last_action == resting - 1, "D-pad up passes the row under a resting mouse");
            point_away(); point_at_row(); press(SDL_CONTROLLER_BUTTON_A);
            check(last_action == resting, "a mouse that is moved still chooses a row");
            point_away();
            press(SDL_CONTROLLER_BUTTON_LEFTSTICK);
            check(!recomp_runtime_ui_is_open(ui), "L3 closes the menu");
            actions = 0;
            set(SDL_CONTROLLER_BUTTON_A, 1); press(SDL_CONTROLLER_BUTTON_LEFTSTICK); frames(20);
            set(SDL_CONTROLLER_BUTTON_A, 0); frames(20);
            check(recomp_runtime_ui_is_open(ui) && actions == 0, "A held while the menu opens does nothing in it");
            SDL_JoystickClose(pad);
        }
#endif
        window.set_runtime_ui(nullptr);
    }
    recomp_runtime_ui_destroy(ui);
    SDL_Quit();
    if (!failures) std::puts("menu_input_contract: ok");
    return failures ? 1 : 0;
}
