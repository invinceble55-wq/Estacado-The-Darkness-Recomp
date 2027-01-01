#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// Called on the guest thread. Never access the disk or invoke the window
// system here. The existing validated settings service owns persistence.
void RuntimeSelectNativeOption(size_t setting, size_t choice);
std::optional<std::u16string> RuntimeNativeMenuText(std::string_view key);
