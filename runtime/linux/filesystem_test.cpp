#include "runtime_filesystem.h"
#include "runtime_pc_options.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace {
struct Scratch {
    fs::path path;
    Scratch() {
        auto pattern = (fs::temp_directory_path() / "estacado-files-XXXXXX").string();
        if (!mkdtemp(pattern.data())) throw std::runtime_error("Temporary folder unavailable");
        path = pattern;
    }
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};
}

// Optional integration check on a locally extracted copy. Read the guest
// view without changing or redistributing the original menu.
int main(int argc, char** argv) {
    if (argc == 2) {
        GuestFileSystem title;
        title.SetGameRoot(argv[1]);
        const auto menu = title.OpenGameFile("D:\\content\\gui\\cubewnd.xcr", true);
        GuestFileAttributes attributes{};
        if (!menu || !title.QueryOpenFile(menu, &attributes) ||
            attributes.endOfFile <= pc_options::kSize ||
            attributes.endOfFile > pc_options::kSize + 256*1024) return 8;
        std::string contents(attributes.endOfFile, '\0');
        uint32_t read{};
        if (!title.Read(menu, 0, reinterpret_cast<uint8_t*>(contents.data()),
                        uint32_t(contents.size()), &read) || read != contents.size() ||
            contents.find("nc, PC SETTINGS") == std::string::npos ||
            contents.find("est_options") == std::string::npos ||
            contents.find(pc_options::kSet) == std::string::npos ||
            contents.find(pc_options::kPhoto) == std::string::npos ||
            contents.find(pc_options::kCommand) != std::string::npos ||
            !title.Close(menu)) return 9;
        std::puts("Native menu row and action verified in the guest file view");
    }
    Scratch scratch;
    const auto game = scratch.path / "Game";
    const auto saves = scratch.path / "Saves";
    fs::create_directories(game / "Data");
    fs::create_directories(saves);
    std::ofstream(game / "Data" / "Test.bin") << "abcdef";
    fs::create_directory_symlink(saves, game / "Escape");
    GuestFileSystem vfs;
    vfs.SetGameRoot(game);
    if (!vfs.RegisterHostMount("SAVE:", saves)) return 1;
    const auto file = vfs.OpenGameFile("D:\\DATA\\test.BIN", true);
    GuestVolumeSizeInformation info{};
    if (!file || !vfs.QueryVolumeSize(file, &info) || !info.bytesPerSector) return 2;
    uint8_t bytes[8]{};
    uint32_t n{};
    if (!vfs.Read(file, 2, bytes, 4, &n) || n != 4 || bytes[0] != 'c' || bytes[3] != 'f') return 3;
    if (vfs.Write(file, 0, bytes, n, &n) == GuestFileWriteResult::Success || !vfs.Close(file)) return 4;
    const auto save = vfs.CreateOrOpenGameFile("save:\\slot.dat", true, 2, true);
    if (!save.handle || vfs.Write(save.handle, 0, bytes, 4, &n) != GuestFileWriteResult::Success ||
        n != 4 || vfs.SetOpenFileLength(save.handle, 3) != GuestFileWriteResult::Success ||
        vfs.Flush(save.handle) != GuestFileWriteResult::Success || !vfs.Close(save.handle)) return 5;
    const auto reopened = vfs.OpenGameFile("SAVE:\\Slot.DAT", true);
    if (!reopened || !vfs.Read(reopened, 0, bytes, 8, &n) || n != 3 ||
        bytes[0] != 'c' || bytes[2] != 'e' || !vfs.Close(reopened)) return 6;
    if (vfs.OpenGameFile("D:\\Escape\\slot.dat", true) ||
        vfs.OpenGameFile("D:\\..\\Saves\\slot.dat", true)) return 7;
    std::puts("Title reads, mounted save round trip and path containment passed");
}
