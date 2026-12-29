#pragma once

#include "runtime_update_check.h"

#include <atomic>
#include <filesystem>
#include <thread>

namespace darkness::update_check {

void FinishRestart(const std::filesystem::path& root, const std::wstring& args);

struct Installation {
    enum class Phase { Checking, Downloading, Verifying, Installing, Failed, Restarted };
    std::atomic<Phase> phase{Phase::Checking};
    std::atomic<int> percent{0};
    std::atomic<bool> cancel{false};
    std::string error;
    std::thread worker;

    ~Installation() {
        cancel = true;
        if (worker.joinable()) worker.join();
    }
    void Start(std::filesystem::path root, std::string current, Release release);
};

}  // namespace darkness::update_check
