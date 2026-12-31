#include "title_image.h"
#include "runtime_modules.h"
#include <set>
#include "guest_memory.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>

int main(int argc, char** argv) {
    LinuxGuestMemory space;
    auto* base = space.data();
    constexpr uint32_t entry = 0x828aa3e8;
    base[entry] = 0x55;
    if (argc == 1) {
        std::string name = (std::filesystem::temp_directory_path() / "estacado-test-XXXXXX").string();
        const auto fd = mkstemp(name.data());
        if (fd < 0) return 1;
        struct Temp {
            int fd;
            const char* path;
            ~Temp() { close(fd); unlink(path); }
        } temp{fd, name.c_str()};
        for (auto size : {20, 11120640}) {
            if (ftruncate(fd, size)) return 2;
            try { LinuxTitleImage image(base, 0x20000, 1, name); return 3; }
            catch (const std::invalid_argument&) {}
            if (LinuxTitle::Active(base) || base[entry] != 0x55) return 4;
        }
        std::puts("Rejected truncated and incorrect title without touching guest memory");
        return 0;
    }
    base[0x82b08000] = 0xaa;
    base[0x82b579e3] = 0xbb;
    base[0x82b579e4] = 0xcc;
    {
        LinuxTitleImage image(base, 0x20000, 1, argv[1]);
        if (image.Entry() != entry || !LinuxTitle::Active(base) ||
            std::memcmp(base+entry, base+0x928aa3e8, 16) ||
            !std::memcmp(base+entry, base+0x81000000, 16) ||
            base[0x82b08000] || base[0x82b579e3] || base[0x82b579e4] != 0xcc) return 5;
        if (ExecutableTitleId() != 0x545407ee ||
            ExecutableExecutionInfoAddress() != kExecutableExecutionInfoGuestAddress ||
            ExecutableAchievements().empty()) return 7;
        std::set<uint32_t> ids;
        for (const auto& item : ExecutableAchievements())
            if (item.label.empty() || !ids.insert(item.id).second) return 8;
        std::printf("Read %zu unique title achievements\n", ids.size());
        std::printf("Mapped 17 title sections, entry %08x, alias and zero fill passed\n", image.Entry());
    }
    if (ExecutableTitleId() || ExecutableExecutionInfoAddress() || !ExecutableAchievements().empty()) return 9;
    if (LinuxTitle::Active(base) || base[entry] || base[0x82b579e4] != 0xcc) return 6;
    return 0;
}
