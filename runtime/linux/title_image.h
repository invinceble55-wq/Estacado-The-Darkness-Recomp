#pragma once
#include "title.h"
#include <filesystem>
#include <memory>

// Bind the title before creating guest threads. Destroy only after joining.
class LinuxTitleImage {
public:
    LinuxTitleImage(uint8_t* memory, uint32_t header, uint32_t language,
                    const std::filesystem::path& executable);
    LinuxTitleImage(const LinuxTitleImage&) = delete;
    LinuxTitleImage& operator=(const LinuxTitleImage&) = delete;
    ~LinuxTitleImage();
    uint32_t Entry() const { return title_->Field(0x10100); }
private:
    uint8_t* memory_;
    std::unique_ptr<LinuxTitle> title_;
};
