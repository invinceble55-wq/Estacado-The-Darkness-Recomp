#pragma once
#include <cstdint>

// Initialize on the SDL owner thread before starting guest workers. Keep
// polling the shared SDL event queue from the presenter's event loop.
class LinuxInput {
public:
    enum class Keyboard { Off, Fallback };
    explicit LinuxInput(uint32_t preferredJoystick = 0, Keyboard keyboard = Keyboard::Off,
                        bool relativeMouse = false);
    ~LinuxInput();
    LinuxInput(const LinuxInput&) = delete;
    LinuxInput& operator=(const LinuxInput&) = delete;
};
