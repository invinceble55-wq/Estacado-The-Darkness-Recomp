#include "input.h"
#include "engines.h"
#include "runtime_overlay_chord.h"
#include "mouse_aim.h"
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <mutex>
#include <stdexcept>

namespace {
struct Pad {
    uint16_t buttons{};
    uint8_t left{}, right{};
    int16_t lx{}, ly{}, rx{}, ry{};
    bool operator==(const Pad&) const = default;
};

std::mutex inputMutex;
SDL_Gamepad* pad{};
uint32_t preferred{}, packet{};
uint64_t nextScan{}, nextUpdate{};
Pad last{};
RuntimePhotoChordFilter photoChord;
bool ready{}, initial{};
LinuxInput::Keyboard keyboard{};

// The presenter owns SDL event delivery. A watch observes only this
// process's focused window. It never pumps events or touches a window.
// Its lock must stay independent of inputMutex (gamepad polls can pump SDL).
std::mutex keyMutex;
SDL_WindowID focusedWindow{};
linux_mouse::Aim mouse;
bool mouseEnabled{}, pendingMode{};
SDL_WindowID requested{}, captured{};

void ReleasePointer() {
    requested = 0;
    mouse.Reset();
}

// SDL window operations belong on the presenter's thread. Never pass a
// window pointer across threads or call SDL with the event watch lock held.
void SDLCALL ChangeMouseMode(void*) {
    SDL_WindowID oldID, nextID;
    {
        std::lock_guard lock(keyMutex);
        oldID = captured;
        nextID = requested;
    }
    const auto setMode = [](SDL_WindowID id, bool enabled) {
        auto* window = SDL_GetWindowFromID(id);
        return window && (!enabled || window == SDL_GetKeyboardFocus()) &&
               SDL_SetWindowRelativeMouseMode(window, enabled);
    };
    if (oldID && oldID != nextID) setMode(oldID, false);
    const bool active = nextID && (nextID == oldID || setMode(nextID, true));
    bool undo = false;
    {
        std::lock_guard lock(keyMutex);
        pendingMode = false;
        captured = 0;
        if (active && nextID == requested && nextID == focusedWindow && mouseEnabled)
            captured = nextID;
        else {
            undo = active;
            if (nextID == requested) ReleasePointer();
        }
    }
    if (undo) setMode(nextID, false);
}

void RefreshPointer(bool controller) {
    {
        std::lock_guard lock(keyMutex);
        if (controller && requested) ReleasePointer();
        if (pendingMode || requested == captured) return;
        pendingMode = true;
    }
    if (!SDL_RunOnMainThread(ChangeMouseMode, nullptr, false)) {
        std::lock_guard lock(keyMutex);
        pendingMode = false;
        ReleasePointer();
    }
}

std::array<bool, SDL_SCANCODE_COUNT> held{};
constexpr std::pair<SDL_Scancode, uint16_t> keyButtons[] = {
    {SDL_SCANCODE_UP, 1}, {SDL_SCANCODE_DOWN, 2},
    {SDL_SCANCODE_LEFT, 4}, {SDL_SCANCODE_RIGHT, 8},
    {SDL_SCANCODE_RETURN, 16}, {SDL_SCANCODE_TAB, 32},
    {SDL_SCANCODE_LSHIFT, 64}, {SDL_SCANCODE_LCTRL, 128},
    {SDL_SCANCODE_Q, 256}, {SDL_SCANCODE_E, 512},
    {SDL_SCANCODE_SPACE, 0x1000}, {SDL_SCANCODE_ESCAPE, 0x2000},
    {SDL_SCANCODE_R, 0x4000}, {SDL_SCANCODE_F, 0x8000},
};

bool SDLCALL ObserveKeys(void*, SDL_Event* event) {
    switch (event->type) {
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_DESTROYED: {
        std::lock_guard lock(keyMutex);
        if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED || focusedWindow == event->window.windowID) {
            ReleasePointer();
            focusedWindow = event->type == SDL_EVENT_WINDOW_FOCUS_GAINED ? event->window.windowID : 0;
            held.fill(false);
        }
        break;
    }
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        std::lock_guard lock(keyMutex);
        const auto& key = event->key;
        if (focusedWindow && key.windowID == focusedWindow && !key.repeat &&
            static_cast<unsigned>(key.scancode) < held.size()) {
            held[key.scancode] = event->type == SDL_EVENT_KEY_DOWN;
            if (key.scancode == SDL_SCANCODE_ESCAPE && held[key.scancode]) ReleasePointer();
        }
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const auto& b = event->button;
        std::lock_guard lock(keyMutex);
        if (!mouseEnabled || !focusedWindow || b.windowID != focusedWindow ||
            b.which == SDL_TOUCH_MOUSEID ||
            (b.button != SDL_BUTTON_LEFT && b.button != SDL_BUTTON_RIGHT)) break;
        const bool down = event->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        if (!requested) {
            // Never fire on the activation click.
            if (down && b.button == SDL_BUTTON_LEFT) requested = focusedWindow;
        } else if (captured == focusedWindow) {
            mouse.Button(b.button == SDL_BUTTON_LEFT, down);
        }
        break;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        const auto& m = event->motion;
        std::lock_guard lock(keyMutex);
        if (mouseEnabled && requested && captured == requested && captured == m.windowID &&
            m.which != SDL_TOUCH_MOUSEID) mouse.Move(m.xrel, m.yrel, SDL_GetTicks());
        break;
    }
    }
    return true;
}

Pad ReadKeys() {
    std::lock_guard lock(keyMutex);
    Pad state{};
    for (const auto& [key, mask] : keyButtons)
        if (held[key]) state.buttons |= mask;
    state.lx = (held[SDL_SCANCODE_D] - held[SDL_SCANCODE_A]) * 32767;
    state.ly = (held[SDL_SCANCODE_W] - held[SDL_SCANCODE_S]) * 32767;
    state.rx = (held[SDL_SCANCODE_L] - held[SDL_SCANCODE_J]) * 16000;
    state.ry = (held[SDL_SCANCODE_I] - held[SDL_SCANCODE_K]) * 16000;
    state.left = held[SDL_SCANCODE_U] ? 255 : 0;
    state.right = held[SDL_SCANCODE_O] ? 255 : 0;
    if (mouseEnabled && requested && captured == requested) {
        const auto aim = mouse.Read(SDL_GetTicks());
        if (aim.x || aim.y) {
            state.rx = aim.x;
            state.ry = aim.y;
        }
        if (aim.left) state.left = 255;
        if (aim.right) state.right = 255;
    }
    return state;
}

constexpr uint32_t disconnected = 0x48f;
constexpr uint32_t invalid = 0xa0;
constexpr std::pair<SDL_GamepadButton, uint16_t> bindings[] = {
    {SDL_GAMEPAD_BUTTON_DPAD_UP, 1}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 2},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 4}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 8},
    {SDL_GAMEPAD_BUTTON_START, 16}, {SDL_GAMEPAD_BUTTON_BACK, 32},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, 64}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, 128},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 256}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 512},
    {SDL_GAMEPAD_BUTTON_SOUTH, 0x1000}, {SDL_GAMEPAD_BUTTON_EAST, 0x2000},
    {SDL_GAMEPAD_BUTTON_WEST, 0x4000}, {SDL_GAMEPAD_BUTTON_NORTH, 0x8000},
};

bool Connected() {
    if (!ready) return false;
    // SDL normally refreshes input from the presenter event loop. Never
    // hold a stale button while presentation stalls. Bound connected polls
    // to 250 Hz and use the slower device scan cadence when disconnected.
    const auto now = SDL_GetTicks();
    if ((pad && now >= nextUpdate) || (!pad && now >= nextScan)) {
        SDL_UpdateGamepads();
        nextUpdate = now + 4;
    }
    if (pad && SDL_GamepadConnected(pad)) return true;
    if (pad) {
        SDL_CloseGamepad(pad);
        pad = nullptr;
        nextScan = 0;
        initial = true;
        if (keyboard == LinuxInput::Keyboard::Fallback) {
            std::lock_guard lock(keyMutex);
            held.fill(false);
            ReleasePointer();
        }
    }
    // Polling empty slots on every guest poll consumes CPU on handhelds.
    if (now < nextScan) return false;
    nextScan = now + 250;
    int count{};
    auto* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count && !pad; ++i) {
        if (!preferred || ids[i] == preferred) pad = SDL_OpenGamepad(ids[i]);
    }
    SDL_free(ids);
    if (pad) initial = true;
    return pad != nullptr;
}

uint32_t Check(const PPCContext& ctx, uint32_t size) {
    const auto out = ctx.r5.u32;
    if (!out || (out & (size == 4 ? 1 : 3)) || out > 0xffd00000u - size ||
        IsRuntimeMmioAddress(out) || IsRuntimeMmioAddress(out + size - 1)) return invalid;
    const auto flags = ctx.r4.u32;
    if (size != 4 && (flags & 255) && !(flags & 1)) return disconnected;
    if (ctx.r3.u32 && (ctx.r3.u32 & 255) != 255 &&
        (size == 4 || !(flags & 0x40000000u))) return disconnected;
    return (Connected() || keyboard != LinuxInput::Keyboard::Off) ? 0 : disconnected;
}
uint8_t Trigger(SDL_GamepadAxis axis) {
    const int value = std::max<int>(0, SDL_GetGamepadAxis(pad, axis));
    return uint8_t((value * 255 + 16383) / 32767);
}
int16_t Up(SDL_GamepadAxis axis) {
    return int16_t(std::min(32767, -int(SDL_GetGamepadAxis(pad, axis))));
}
}

LinuxInput::LinuxInput(uint32_t preferredJoystick, Keyboard mode, bool relativeMouse) {
    std::lock_guard lock(inputMutex);
    if (ready) throw std::logic_error("Gamepad service already active");
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) throw std::runtime_error(SDL_GetError());
    preferred = preferredJoystick;
    if (preferred) mode = Keyboard::Off;
    if (mode == Keyboard::Fallback) {
        if (!SDL_AddEventWatch(ObserveKeys, nullptr)) {
            const std::runtime_error error(SDL_GetError());
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
            throw error;
        }
    }
    {
        std::lock_guard keyLock(keyMutex);
        mouseEnabled = relativeMouse && mode == Keyboard::Fallback;
    }
    keyboard = mode;
    initial = true;
    last = {};
    nextUpdate = nextScan = packet = 0;
    photoChord = {};
    ready = true;
}
LinuxInput::~LinuxInput() {
    std::lock_guard lock(inputMutex);
    if (pad) SDL_CloseGamepad(pad);
    pad = nullptr;
    if (keyboard == Keyboard::Fallback) {
        SDL_RemoveEventWatch(ObserveKeys, nullptr);
        std::lock_guard keyLock(keyMutex);
        held.fill(false);
        ReleasePointer();
        mouseEnabled = false;
        focusedWindow = 0;
        keyboard = Keyboard::Off;
    }
    RefreshPointer(false);
    ready = false;
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

// As on Windows, the pad is polled via GetState. There is no chatpad
// or text-input queue, so leave the caller's keystroke and user index intact.
PPC_FUNC(__imp__XamInputGetKeystrokeEx) {
    constexpr uint32_t errorEmpty = 0x10d2;
    ctx.r3.u64 = errorEmpty;
}

PPC_FUNC(__imp__XamInputGetState) {
    std::lock_guard lock(inputMutex);
    ctx.r3.u64 = Check(ctx, 16);
    if (ctx.r3.u32) return;
    const auto out = ctx.r5.u32;
    if (mouseEnabled) RefreshPointer(pad != nullptr);
    Pad state{};
    if (!pad) {
        state = ReadKeys();
    } else {
        for (const auto& [button, mask] : bindings)
            if (SDL_GetGamepadButton(pad, button)) state.buttons |= mask;
        state.left = Trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        state.right = Trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        state.lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
        state.ly = Up(SDL_GAMEPAD_AXIS_LEFTY);
        state.rx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
        state.ry = Up(SDL_GAMEPAD_AXIS_RIGHTY);
    }
    // Keyboard is already delivered by SDL to the photo UI. Only publish
    // a real pad here, otherwise WASD would move the camera twice.
    const uint64_t sticks=uint64_t(uint16_t(state.lx)) | (uint64_t(uint16_t(state.ly))<<16)
        | (uint64_t(uint16_t(state.rx))<<32) | (uint64_t(uint16_t(state.ry))<<48);
    const auto overlay=LinuxPhotoInput(pad ? state.buttons : 0,pad ? sticks : 0);
    if (pad && (overlay&2)) state.buttons=photoChord.Filter(state.buttons,SDL_GetTicks());
    else photoChord={};
    if (overlay&1) state={};
    if (initial || !(last == state)) {
        ++packet;
        last = state;
        initial = false;
    }
    PPC_STORE_U32(out, packet);
    PPC_STORE_U16(out + 4, state.buttons);
    PPC_STORE_U8(out + 6, state.left);
    PPC_STORE_U8(out + 7, state.right);
    PPC_STORE_U16(out + 8, uint16_t(state.lx));
    PPC_STORE_U16(out + 10, uint16_t(state.ly));
    PPC_STORE_U16(out + 12, uint16_t(state.rx));
    PPC_STORE_U16(out + 14, uint16_t(state.ry));
}

PPC_FUNC(__imp__XamInputGetCapabilities) {
    std::lock_guard lock(inputMutex);
    ctx.r3.u64 = Check(ctx, 20);
    if (ctx.r3.u32) return;
    const auto out = ctx.r5.u32;
    const bool rumble = pad && SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad),
        SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
    uint16_t buttons{};
    for (const auto& [button, mask] : bindings)
        if (!pad || SDL_GamepadHasButton(pad, button)) buttons |= mask;
    PPC_STORE_U8(out, 1);
    PPC_STORE_U8(out + 1, 1);
    PPC_STORE_U16(out + 2, rumble ? 2 : 0);
    PPC_STORE_U16(out + 4, buttons);
    PPC_STORE_U8(out + 6, (!pad || SDL_GamepadHasAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) ? 255 : 0);
    PPC_STORE_U8(out + 7, (!pad || SDL_GamepadHasAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) ? 255 : 0);
    for (uint32_t i = 0; i < 4; ++i)
        PPC_STORE_U16(out + 8 + 2*i, (!pad || SDL_GamepadHasAxis(pad, SDL_GamepadAxis(i))) ? 32767 : 0);
    PPC_STORE_U16(out + 16, rumble ? 65535 : 0);
    PPC_STORE_U16(out + 18, rumble ? 65535 : 0);
}

PPC_FUNC(__imp__XamInputSetState) {
    std::lock_guard lock(inputMutex);
    ctx.r3.u64 = Check(ctx, 4);
    if (ctx.r3.u32) return;
    const auto in = ctx.r5.u32;
    // A missing motor is a valid controller, never a disconnect.
    if (pad) SDL_RumbleGamepad(pad, PPC_LOAD_U16(in), PPC_LOAD_U16(in + 2), 1000);
}
