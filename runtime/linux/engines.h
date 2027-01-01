#pragma once
#include <filesystem>
#include <cstdint>
struct PPCContext;
void LinuxFrameEntry(PPCContext& ctx, uint8_t* base, uint32_t address);
void LinuxSetEngineDirectory(const std::filesystem::path& bin);
void LinuxStopEngines();
void LinuxSetPhotoDirectory(const std::filesystem::path& path);
void LinuxSetMenuState(uint32_t menu);
uint32_t LinuxPhotoInput(uint16_t buttons,uint64_t sticks);
void LinuxGuestSwap();
using LinuxSwapHook = void (*)(unsigned);
void LinuxSetSwapHook(LinuxSwapHook hook);
