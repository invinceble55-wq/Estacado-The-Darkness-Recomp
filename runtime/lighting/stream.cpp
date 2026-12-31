#include "stream.h"
#include "world.h"
#include "../runtime_world_cache.h"
#include <chrono>
#include <cstdio>

namespace darkness::lighting {
Stream::~Stream() { Stop(); }

void Stream::Start(const std::filesystem::path& game, Publish publish) {
    Stop();
    if (!publish || game.empty()) return;
    std::lock_guard lock(mutex_);
    root_=game;
    publish_=publish;
    worker_=std::thread(&Stream::Work,this);
    enabled_.store(true,std::memory_order_release);
}

void Stream::Stop() noexcept {
    if (!worker_.joinable()) return;
    {
        std::lock_guard lock(mutex_);
        enabled_.store(false,std::memory_order_release);
        generation_.fetch_add(1,std::memory_order_relaxed);
        key_.clear();
        publish_(nullptr,0);
        publish_=nullptr;
    }
    changed_.notify_one();
    worker_.join();
}

void Stream::Opened(const std::string& path) noexcept {
    if (!enabled_.load(std::memory_order_acquire)) return;
    try {
        std::string key;
        if (!RuntimeWorldChange(path,key)) return;
        {
            std::lock_guard lock(mutex_);
            if (!publish_ || key_==key) return;
            generation_.fetch_add(1,std::memory_order_relaxed);
            key_.swap(key);
            // Do not keep a previous map visible during loading or retry an
            // old build if the same level is entered again in quick succession.
            publish_(nullptr,0);
        }
        changed_.notify_one();
    } catch (...) {
        std::fputs("Estacado: could not request world lighting\n",stderr);
    }
}

void Stream::Work() {
    uint64_t seen=UINT64_MAX;
    for (;;) {
        std::string key;
        {
            std::unique_lock lock(mutex_);
            changed_.wait(lock,[&] {
                return !publish_ || seen!=generation_.load(std::memory_order_relaxed);
            });
            if (!publish_) return;
            seen=generation_.load(std::memory_order_relaxed);
            if (key_.empty()) continue;
            key=key_;
        }
        try {
            const auto begin=std::chrono::steady_clock::now();
            auto result=BuildWorld(root_,key,generation_,seen);
            std::lock_guard lock(mutex_);
            if (generation_.load(std::memory_order_relaxed)!=seen) continue;
            if (!publish_(result.words.data(),uint32_t(result.words.size())))
                throw std::runtime_error("Renderer declined scene");
            const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now()-begin).count();
            std::fprintf(stderr,"WORLD_READY level=%s triangles=%u lights=%u tiles=%u masked=%u ms=%lld\n",
                         key.c_str(),result.words[2],result.words[3],result.tiles,result.masked,
                         static_cast<long long>(ms));
        } catch (const std::exception& e) {
            if (generation_.load(std::memory_order_relaxed)==seen)
                std::fprintf(stderr,"WORLD_UNAVAILABLE level=%s reason=%s\n",key.c_str(),e.what());
        }
    }
}
}  // namespace darkness::lighting
