#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

namespace darkness::lighting {

// The renderer copies the words during this call. A null pointer retires
// the previous scene immediately. No STL objects cross the plugin boundary.
using Publish = uint32_t (*)(const uint32_t* words, uint32_t sizeInWords);
class Stream {
public:
    Stream() = default;
    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;
    ~Stream();
    void Start(const std::filesystem::path& game, Publish publish);
    void Opened(const std::string& path) noexcept;
    void Stop() noexcept;

private:
    void Work();
    std::mutex mutex_;
    std::condition_variable changed_;
    std::thread worker_;
    std::atomic<uint64_t> generation_{0};
    std::atomic<bool> enabled_{false};
    std::string key_;
    std::filesystem::path root_;
    Publish publish_ = nullptr;
};
}  // namespace darkness::lighting
