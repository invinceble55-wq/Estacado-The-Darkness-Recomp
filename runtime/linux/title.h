#pragma once
#include <cstdint>
#include <span>

// The caller reserves a guest range for the module header and keeps this
// binding alive until all title threads have joined.
class LinuxTitle {
public:
    LinuxTitle(uint8_t* base, uint32_t address, std::span<const uint8_t> header,
               uint32_t language);
    LinuxTitle(const LinuxTitle&) = delete;
    LinuxTitle& operator=(const LinuxTitle&) = delete;
    ~LinuxTitle();
    static const LinuxTitle* Active(uint8_t* base);
    uint32_t Field(uint32_t key) const;
    uint32_t Address() const { return address_; }
    uint32_t Language() const { return language_; }
private:
    uint8_t* base_;
    uint32_t address_, size_, language_;
};
