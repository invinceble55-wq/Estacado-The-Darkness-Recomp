#pragma once
#include "runtime_function_trace.h"
#include "ppc_recomp_shared.h"
#include <vector>
#include "virtual_memory.h"

#include "runtime_threads.h"

// A frontend close or normal title exit differs from a failed guest worker.
[[noreturn]] void LinuxRequestExit();
bool LinuxExitRequested() noexcept;

// Install before starting guest threads. Stop and join all of them before
// destruction. Guest memory never holds native function pointers.
class LinuxGuestDispatch {
public:
    using OnEntry = void (*)(PPCContext&, uint8_t*, uint32_t);
    using OnView = void (*)(PPCContext&, uint8_t*) noexcept;
    LinuxGuestDispatch(uint8_t* memory, const PPCFuncMapping* mappings, OnEntry entry,
                       OnView view = nullptr);
    ~LinuxGuestDispatch();
    LinuxGuestDispatch(const LinuxGuestDispatch&) = delete;
    LinuxGuestDispatch& operator=(const LinuxGuestDispatch&) = delete;
    void RequestStop();
    static LinuxVirtualMemory& VirtualMemory(uint8_t* memory);

private:
    friend void RuntimeIndirectDispatch(PPCContext&, uint8_t*, uint32_t);
    friend void RuntimeFunctionEnter(PPCContext&, uint8_t*, uint32_t);
    friend void RuntimeScaleClientViewFov(PPCContext&, uint8_t*) noexcept;
    std::vector<PPCFunc*> targets_;
    OnEntry entry_;
    OnView view_;
    uint8_t* memory_;
    LinuxVirtualMemory virtualMemory_;
};
