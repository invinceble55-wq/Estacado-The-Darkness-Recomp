#pragma once
#include "xma_bridge.h"

// Install one decoder for the lifetime of the active title.
class LinuxXmaImports {
public:
    explicit LinuxXmaImports(LinuxXmaBridge& decoder);
    ~LinuxXmaImports();
    LinuxXmaImports(const LinuxXmaImports&) = delete;
    LinuxXmaImports& operator=(const LinuxXmaImports&) = delete;
};
