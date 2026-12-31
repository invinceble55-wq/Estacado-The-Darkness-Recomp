#include "virtual_memory.h"
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

int main() {
    using Arena = LinuxVirtualMemory;
    Arena heap;
    constexpr auto page = Arena::quantum;
    constexpr auto capacity = Arena::limit - Arena::first;
    uint32_t a = 0, b = 0, c = 0, bytes = 0;
    auto get = [&](uint32_t& address, uint32_t count, uint32_t flags = 0x3000) {
        bytes = count;
        return heap.Allocate(address, bytes, flags, 4, 1);
    };
    if (get(a, 0) != Arena::invalid || get(a, UINT32_MAX) != Arena::unavailable ||
        get(a, 1, 0x1000) != Arena::invalid || a) return 1;
    if (get(a, page + 1) || a != Arena::first || bytes != 2 * page ||
        get(b, 5 * 4096, 0x903000) || b != Arena::limit - page || bytes != page) return 2;
    if (get(c, capacity - 2 * page) != Arena::unavailable || c ||
        bytes != capacity - 2 * page || get(c, capacity - 3 * page) ||
        c != Arena::first + 2 * page) return 3;
    if (heap.Release(a + page, bytes, 0x8000, 0) != Arena::notAllocated ||
        heap.Release(a + 1, bytes, 0x8000, 0) != Arena::notAllocated ||
        heap.Release(a, bytes, 0x4000, 0) != Arena::invalid ||
        heap.Release(b, bytes, 0x8000, 0) || bytes != page ||
        heap.Release(a, bytes, 0x8000, 1) || bytes != 2 * page) return 4;
    a = 0;
    if (get(a, 3 * page) != Arena::unavailable || heap.Release(c, bytes, 0x8000, 0) ||
        get(a, capacity) || a != Arena::first || heap.Release(a, bytes, 0x8000, 0) ||
        bytes != capacity || heap.Release(a, bytes, 0x8000, 0) != Arena::notAllocated) return 5;

    std::array<std::atomic_bool, capacity / page> busy{};
    std::atomic_bool failed{};
    std::vector<std::thread> threads;
    for (unsigned k = 0; k < 8; ++k) {
        threads.emplace_back([&, k] {
            for (unsigned j = 0; j < 1000; ++j) {
                uint32_t addr = 0, n = 1 + (j % 7) * page;
                if (heap.Allocate(addr, n, k % 2 ? 0x903000 : 0x3000, 4, 0) ||
                    addr < Arena::first || addr > Arena::limit - n || addr % page ||
                    n != (1 + j % 7) * page) { failed = true; return; }
                const auto start = (addr - Arena::first) / page;
                for (unsigned i = 0; i < n / page; ++i)
                    if (busy[start+i].exchange(true)) failed = true;
                std::this_thread::yield();
                for (unsigned i = 0; i < n / page; ++i) busy[start+i] = false;
                uint32_t length = 0;
                if (heap.Release(addr, length, 0x8000, 0) || length != n) failed = true;
            }
        });
    }
    for (auto& t : threads) t.join();
    a = 0;
    if (failed || get(a, capacity)) return 6;
    std::puts("Virtual allocation, release, fragmentation, bounds and 8000 concurrent operations passed");
}
