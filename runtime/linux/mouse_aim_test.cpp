#include "guest_memory.h"
#include "input.h"
#include "mouse_aim.h"
#include "ppc_recomp_shared.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <limits>
#include <thread>
#include <cstdlib>
#include <string_view>

#define CHECK(condition) do { if (!(condition)) { \
  std::fprintf(stderr, "Mouse check failed at %d: %s (%s)\n", __LINE__, #condition, SDL_GetError()); return 1; \
} } while (false)

int main(int argc, char** argv) {
    linux_mouse::Aim aim;
    aim.Move(0.25f, 0, 100);
    CHECK(!aim.Read(100).x);
    aim.Move(.75f, 0, 101);
    CHECK(aim.Read(101).x == 9820);
    aim.Button(false, true);
    aim.Move(0, 2.f, 103);
    CHECK(aim.Read(112).x == 9820 && aim.Read(112).left);
    CHECK(aim.Read(113).y == -10640 && !aim.Read(113).x);
    aim.Move(15.f, 30.f, 116);
    CHECK(!aim.Read(180).x && !aim.Read(180).y);
    aim.Reset();
    aim.Move(std::numeric_limits<float>::infinity(), 5, 181);
    CHECK(!aim.Read(181).y && !aim.Read(181).left);
    aim.Move(1e9f, -1e9f, 200);
    auto s = aim.Read(200);
    CHECK(s.x == 23170 && s.y == 23170);
    for (int i = 1; i <= 1000; ++i) {
        aim.Reset();
        aim.Move(float(i), -float(i)/2.f, 200);
        s = aim.Read(200);
        CHECK(s.x > 9000/2 && std::abs(s.x-2*s.y) <= 1 &&
              std::hypot(double(s.x),double(s.y)) < 32768.);
    }
    std::puts("Mouse accumulation, finite deltas, expiry and 1000 input magnitudes passed");
    if (argc==1) return 0;
    CHECK(argc==2 && std::string_view(argv[1])=="--window");
    const auto* isolated=std::getenv("ESTACADO_TEST_PRIVATE_X11");
    if (!isolated || std::string_view(isolated)!="1") return 77;
    CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"x11",SDL_HINT_OVERRIDE));
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    CHECK(SDL_strcmp(SDL_GetCurrentVideoDriver(),"x11")==0);
    int count=0;
    auto* ids=SDL_GetGamepads(&count);
    CHECK(ids);
    SDL_free(ids);
    if (count) {
        std::puts("Aim math passed. Controller attached, skipping keyboard fallback.");
        SDL_Quit();
        return 77;
    }
    LinuxGuestMemory memory;
    auto* base=memory.data();
    auto poll=[&] {
        PPCContext ctx{};
        ctx.r5.u64=0x1200;
        __imp__XamInputGetState(ctx,base);
        return !ctx.r3.u32;
    };
    for (bool enabled : {false,true}) {
        LinuxInput input(0,LinuxInput::Keyboard::Fallback,enabled);
        auto* window=SDL_CreateWindow("private test",100,100,0);
        CHECK(window);
        for (int i=0;i<50 && window!=SDL_GetKeyboardFocus();++i) {
            SDL_PumpEvents();
            SDL_Delay(5);
        }
        CHECK(window==SDL_GetKeyboardFocus());
        const auto id=SDL_GetWindowID(window);
        auto button=[&](Uint8 which, bool down) {
            SDL_Event e{};
            e.type=down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            e.button.windowID=id;
            e.button.button=which;
            e.button.down=down;
            return SDL_PushEvent(&e);
        };
        auto move=[&](SDL_WindowID target) {
            SDL_Event e{};
            e.type=SDL_EVENT_MOUSE_MOTION;
            e.motion.windowID=target;
            e.motion.xrel=4;
            e.motion.yrel=-3;
            return SDL_PushEvent(&e);
        };
        auto focus=[&](bool on) {
            SDL_Event e{};
            e.type=on ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
            e.window.windowID=id;
            return SDL_PushEvent(&e);
        };
        CHECK(focus(true) && move(id) && poll() && !PPC_LOAD_U32(0x120c));
        CHECK(button(SDL_BUTTON_LEFT,true));
        bool polled=false;
        std::thread guest([&]{polled=poll();});
        guest.join();
        CHECK(polled);
        SDL_PumpEvents();
        CHECK(SDL_GetWindowRelativeMouseMode(window)==enabled);
        CHECK(!PPC_LOAD_U16(0x1206));
        CHECK(button(SDL_BUTTON_LEFT,false) && move(id+1) && poll() && !PPC_LOAD_U32(0x120c));
        CHECK(move(id) && button(SDL_BUTTON_LEFT,true) && poll());
        if (enabled) {
            CHECK(PPC_LOAD_U8(0x1206)==0 && PPC_LOAD_U8(0x1207)==255);
            CHECK(PPC_LOAD_U16(0x120c)==10480 && PPC_LOAD_U16(0x120e)==7860);
            CHECK(button(SDL_BUTTON_RIGHT,true) && poll() && PPC_LOAD_U16(0x1206)==65535);
            CHECK(focus(false) && poll() && !PPC_LOAD_U16(0x1206) && !PPC_LOAD_U32(0x120c));
            CHECK(!SDL_GetWindowRelativeMouseMode(window));
            CHECK(focus(true) && move(id) && poll() && !PPC_LOAD_U32(0x120c));
            CHECK(button(SDL_BUTTON_LEFT,true) && poll() && SDL_GetWindowRelativeMouseMode(window));
            SDL_Event esc{};
            esc.type=SDL_EVENT_KEY_DOWN;
            esc.key.windowID=id;
            esc.key.scancode=SDL_SCANCODE_ESCAPE;
            CHECK(SDL_PushEvent(&esc) && poll() && PPC_LOAD_U16(0x1204)==0x2000);
            CHECK(!SDL_GetWindowRelativeMouseMode(window));
            // A click racing focus loss must not lock the cursor later.
            CHECK(button(SDL_BUTTON_LEFT,true));
            std::thread delayed([&]{polled=poll();});
            delayed.join();
            CHECK(polled && focus(false));
            SDL_PumpEvents();
            CHECK(!SDL_GetWindowRelativeMouseMode(window));
            CHECK(focus(true) && button(SDL_BUTTON_LEFT,true) && poll());
            CHECK(SDL_GetWindowRelativeMouseMode(window));
            CHECK(button(SDL_BUTTON_RIGHT,true) && poll() && PPC_LOAD_U8(0x1206)==255);
            SDL_VirtualJoystickDesc desc{};
            SDL_INIT_INTERFACE(&desc);
            desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
            desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
            desc.name="Private mouse priority test";
            auto replacement=SDL_AttachVirtualJoystick(&desc);
            CHECK(replacement);
            SDL_Delay(260);
            CHECK(poll() && !SDL_GetWindowRelativeMouseMode(window));
            CHECK(button(SDL_BUTTON_LEFT,true) && poll() && !SDL_GetWindowRelativeMouseMode(window));
            CHECK(SDL_DetachVirtualJoystick(replacement));
            SDL_Delay(8);
            CHECK(poll() && !PPC_LOAD_U16(0x1206) && !PPC_LOAD_U32(0x120c));
            CHECK(!SDL_GetWindowRelativeMouseMode(window));
        } else {
            CHECK(!PPC_LOAD_U16(0x1206) && !PPC_LOAD_U32(0x120c));
        }
        SDL_DestroyWindow(window);
    }
    SDL_Quit();
    std::puts("Relative mouse, main-thread capture, opt-in, buttons, focus, Escape and controller priority passed");
}
