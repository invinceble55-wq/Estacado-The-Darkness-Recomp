#include "save_root.h"
#include <fstream>

int main() {
    namespace fs = std::filesystem;
    LinuxSaveRoot test(false);
    if (setenv("XDG_DATA_HOME", test.path().c_str(), 1)) return 1;
    fs::path original, temporary;
    {
        LinuxSaveRoot profile(true);
        original = profile.path();
        if (original != test.path() / "estacado-native-dev") return 2;
        std::ofstream(original / "_profile") << "saved";
        try { LinuxSaveRoot second(true); return 3; }
        catch (const std::runtime_error&) {}
        LinuxSaveRoot smoke(false);
        temporary = smoke.path();
        if (temporary == original || fs::exists(temporary / "_profile")) return 4;
    }
    if (fs::exists(temporary)) return 5;
    {
        LinuxSaveRoot restored(true);
        std::string text;
        if (!(std::ifstream(restored.path() / "_profile") >> text) || text != "saved") return 6;
    }
    fs::rename(original, test.path() / "elsewhere");
    fs::create_directory_symlink(test.path() / "elsewhere", original);
    try { LinuxSaveRoot linked(true); return 7; }
    catch (const std::runtime_error&) {}
    if (setenv("HOME", test.path().c_str(), 1) || setenv("XDG_DATA_HOME", "relative", 1)) return 8;
    LinuxSaveRoot fallback(true);
    return fallback.path() != test.path() / ".local/share/estacado-native-dev";
}
