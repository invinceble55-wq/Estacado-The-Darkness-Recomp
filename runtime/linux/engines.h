#pragma once
#include <filesystem>
#include <cstdint>
struct PPCContext;
void LinuxFrameEntry(PPCContext& ctx, uint8_t* base, uint32_t address);
void LinuxSetEngineDirectory(const std::filesystem::path& bin);
void LinuxStopEngines();
void LinuxGuestSwap();
using LinuxSwapHook = void (*)(unsigned);
void LinuxSetSwapHook(LinuxSwapHook hook);
