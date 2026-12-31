#include "guest_memory.h"
#include "input.h"
#include "ppc_recomp_shared.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <initializer_list>

int main() {
    if (!SDL_Init(SDL_INIT_GAMEPAD)) return 1;
    SDL_VirtualJoystickDesc desc{};
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Estacado test pad";
    uint32_t motors{};
    desc.userdata = &motors;
    desc.Rumble = [](void* context, Uint16 low, Uint16 high) {
        *static_cast<uint32_t*>(context) = (uint32_t(low) << 16) | high;
        return true;
    };
    const auto id = SDL_AttachVirtualJoystick(&desc);
    if (!id) return 2;
    auto* joy = SDL_OpenJoystick(id);
    if (!joy) return 3;
    {
        LinuxInput input(id);
        LinuxGuestMemory memory;
        uint8_t* base = memory.data();
        PPCContext ctx{};
        ctx.r5.u64 = 0x1000;
        __imp__XamInputGetCapabilities(ctx, base);
        if (ctx.r3.u32 || !(PPC_LOAD_U16(0x1004) & 0x1000)) return 4;
        if (!SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_SOUTH, true) ||
            !SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTY, -32768) ||
            !SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767)) return 5;
        SDL_UpdateGamepads();
        __imp__XamInputGetState(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U16(0x1004) != 0x1000 || PPC_LOAD_U8(0x1007) != 255 ||
            PPC_LOAD_U16(0x100a) != 32767) return 6;
        const auto number = PPC_LOAD_U32(0x1000);
        PPC_STORE_U32(0x1100, 0xff);
        ctx.r3.u64 = 0x1100;
        __imp__XamInputGetKeystrokeEx(ctx, base);
        if (ctx.r3.u64 != 0x10d2 || PPC_LOAD_U32(0x1100) != 0xff ||
            PPC_LOAD_U32(0x1000) != number || PPC_LOAD_U16(0x1004) != 0x1000) return 13;
        ctx.r3.u64 = 0;
        __imp__XamInputGetState(ctx, base);
        if (PPC_LOAD_U32(0x1000) != number || PPC_LOAD_U16(0x1004) != 0x1000) return 7;
        if (!SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_SOUTH, false)) return 14;
        // No scripted swap or SDL presenter pump in this interval. A release
        // still needs to reach the title, even while the display thread waits.
        SDL_Delay(8);
        __imp__XamInputGetState(ctx, base);
        if (PPC_LOAD_U16(0x1004) || PPC_LOAD_U32(0x1000) != number + 1) return 8;
        PPC_STORE_U32(0x1000, 0x1234abcd);
        __imp__XamInputSetState(ctx, base);
        if (ctx.r3.u32 || motors != 0x1234abcd) return 9;
        ctx.r3.u64 = 1;
        __imp__XamInputGetState(ctx, base);
        if (ctx.r3.u32 != 0x48f) return 10;
        SDL_CloseJoystick(joy);
        if (!SDL_DetachVirtualJoystick(id)) return 11;
        SDL_UpdateGamepads();
        ctx.r3.u64 = 0;
        __imp__XamInputGetState(ctx, base);
        if (ctx.r3.u32 != 0x48f) return 12;
    }
    // Exercise the normal player selection path without selecting a real
    // controller or sending rumble outside the virtual device test above.
    int attached = 0;
    auto* ids = SDL_GetGamepads(&attached);
    if (!ids) return 15;
    SDL_free(ids);
    if (!attached) {
        LinuxInput input;
        LinuxGuestMemory memory;
        uint8_t* base = memory.data();
        PPCContext ctx{};
        auto poll = [&] {
            ctx.r3.u64 = 0;
            ctx.r4.u64 = 0;
            ctx.r5.u64 = 0x1200;
            __imp__XamInputGetState(ctx, base);
            return ctx.r3.u32;
        };
        PPC_STORE_U32(0x1200, 0xdeadbeef);
        if (poll() != 0x48f || PPC_LOAD_U32(0x1200) != 0xdeadbeef) return 16;
        uint32_t previous = 0;
        for (int i = 0; i < 2; ++i) {
            const auto replacement = SDL_AttachVirtualJoystick(&desc);
            auto* handle = replacement ? SDL_OpenJoystick(replacement) : nullptr;
            if (!handle || !SDL_SetJoystickVirtualButton(handle, SDL_GAMEPAD_BUTTON_EAST, true))
                return 17;
            const auto limit = SDL_GetTicks() + 1000;
            while (poll() == 0x48f && SDL_GetTicks() < limit) SDL_Delay(10);
            if (ctx.r3.u32 || PPC_LOAD_U16(0x1204) != 0x2000 ||
                PPC_LOAD_U32(0x1200) <= previous) return 18;
            previous = PPC_LOAD_U32(0x1200);
            SDL_CloseJoystick(handle);
            if (!SDL_DetachVirtualJoystick(replacement)) return 19;
            SDL_Delay(8);
            if (poll() != 0x48f || PPC_LOAD_U32(0x1200) != previous) return 20;
        }
        std::puts("Empty slot, hotplug and identical replacement state passed");
    }
    if (!attached) {
        LinuxInput input(0, LinuxInput::Keyboard::Fallback);
        LinuxGuestMemory memory;
        uint8_t* base = memory.data();
        PPCContext ctx{};
        ctx.r5.u64 = 0x1200;
        auto poll = [&] {
            ctx.r3.u64 = 0;
            __imp__XamInputGetState(ctx, base);
            return ctx.r3.u32;
        };
        // Synthetic SDL events stay in this test process. No desktop input.
        auto event = [](Uint32 type, SDL_Scancode key = SDL_SCANCODE_UNKNOWN,
                        SDL_WindowID window = 5, bool repeat = false) {
            SDL_Event ev{};
            ev.type = type;
            if (key == SDL_SCANCODE_UNKNOWN) ev.window.windowID = window;
            else {
                ev.key.windowID = window;
                ev.key.scancode = key;
                ev.key.repeat = repeat;
                ev.key.down = type == SDL_EVENT_KEY_DOWN;
            }
            return SDL_PushEvent(&ev);
        };
        __imp__XamInputGetCapabilities(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U16(0x1202) || PPC_LOAD_U16(0x1204) != 0xf3ff ||
            PPC_LOAD_U8(0x1206) != 255 || PPC_LOAD_U16(0x1210)) return 21;
        __imp__XamInputSetState(ctx, base);
        if (ctx.r3.u32 || poll() || PPC_LOAD_U32(0x1200) != 1) return 22;
        if (!event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE) ||
            !event(SDL_EVENT_WINDOW_FOCUS_GAINED) ||
            !event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_RETURN, 6) ||
            !event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_R, 5, true) ||
            poll() || PPC_LOAD_U16(0x1204) || PPC_LOAD_U32(0x1200) != 1) return 23;
        for (auto key : {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE, SDL_SCANCODE_W,
                         SDL_SCANCODE_A, SDL_SCANCODE_J, SDL_SCANCODE_I,
                         SDL_SCANCODE_U, SDL_SCANCODE_O})
            if (!event(SDL_EVENT_KEY_DOWN, key)) return 24;
        if (poll() || PPC_LOAD_U16(0x1204) != 0x1010 || PPC_LOAD_U16(0x1206) != 65535 ||
            PPC_LOAD_U16(0x1208) != uint16_t(-32767) || PPC_LOAD_U16(0x120a) != 32767 ||
            PPC_LOAD_U16(0x120c) != uint16_t(-16000) || PPC_LOAD_U16(0x120e) != 16000 ||
            PPC_LOAD_U32(0x1200) != 2) return 25;
        SDL_Delay(260); // An empty hotplug scan must not change the packet.
        if (poll() || PPC_LOAD_U32(0x1200) != 2) return 26;
        if (!event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_S) ||
            !event(SDL_EVENT_KEY_UP, SDL_SCANCODE_O) || poll() ||
            PPC_LOAD_U16(0x120a) || PPC_LOAD_U16(0x1206) != 0xff00) return 27;
        if (!event(SDL_EVENT_WINDOW_FOCUS_LOST) || poll() || PPC_LOAD_U32(0x1204) ||
            PPC_LOAD_U32(0x1208) || PPC_LOAD_U32(0x120c)) return 28;
        if (!event(SDL_EVENT_WINDOW_FOCUS_GAINED) ||
            !event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_SPACE)) return 29;
        const auto replacement = SDL_AttachVirtualJoystick(&desc);
        if (!replacement) return 30;
        SDL_Delay(260);
        if (poll() || PPC_LOAD_U16(0x1204)) return 31;
        if (!SDL_DetachVirtualJoystick(replacement)) return 32;
        SDL_Delay(8);
        if (poll() || PPC_LOAD_U16(0x1204)) return 33;
        if (!event(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_ESCAPE) ||
            poll() || PPC_LOAD_U16(0x1204) != 0x2000) return 34;
        if (!event(SDL_EVENT_KEY_UP, SDL_SCANCODE_ESCAPE)) return 35;
        for (auto key : {SDL_SCANCODE_SPACE, SDL_SCANCODE_W, SDL_SCANCODE_U})
            if (!event(SDL_EVENT_KEY_DOWN, key)) return 35;
        if (poll() || PPC_LOAD_U16(0x1204) != 0x1000 || PPC_LOAD_U8(0x1206) != 255 ||
            PPC_LOAD_U16(0x120a) != 32767) return 35;
        for (auto key : {SDL_SCANCODE_SPACE, SDL_SCANCODE_W, SDL_SCANCODE_U})
            if (!event(SDL_EVENT_KEY_UP, key)) return 36;
        if (poll() || PPC_LOAD_U32(0x1204) || PPC_LOAD_U32(0x1208)) return 36;
        std::puts("Keyboard fallback, focus, packet changes and gamepad priority passed");
    }
    SDL_Quit();
    std::puts("Virtual gamepad buttons, Y axis, trigger, packet changes, rumble and disconnect passed");
}
