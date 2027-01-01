// Native Linux player. No scripted input, bounded swap count or scratch saves.
#include "guest_run.h"
#include "guest_memory.h"
#include "player_paths.h"
#include "native_settings.h"
#include "input.h"
#include "engines.h"
#include "display_config.h"
#include "runtime_widescreen.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>

[[noreturn]] void Missing(const char* name, PPCContext&) {
    throw std::runtime_error(std::string("The game requested an unsupported system service: ") + name);
}

namespace {
using namespace native_player;
constexpr const char* help =
    "Estacado 0.16.1  |  Linux x86-64, Vulkan\n"
    "Usage: ./estacado [--safe-mode | --steam-deck] [--select | extracted game directory]\n"
    "       ./estacado --check <extracted game directory>\n"
    "The first launch asks for the folder containing default.xex.\n"
    "For portable use, put portable.txt and the extracted game/ beside estacado.\n"
    "Use --select to change it. --safe-mode starts at 720p in a window.\n"
    "Use --steam-deck for a 1280x800 borderless window with a 40 FPS cap.\n"
    "Use --check to validate your extracted game without starting it.\n";

struct Choice {
    std::atomic<bool> done{};
    std::string path;
    bool failed = false;
};
void SDLCALL OnFolder(void* user, const char* const* files, int) noexcept {
    auto& result = *static_cast<Choice*>(user);
    try {
        if (!files) result.failed = true;
        else if (files[0]) result.path = files[0];
    } catch (...) { result.failed = true; }
    result.done.store(true, std::memory_order_release);
}

fs::path ChooseGame() {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    struct Scope { ~Scope() { SDL_QuitSubSystem(SDL_INIT_VIDEO); } } scope;
    Choice result;
    SDL_ShowOpenFolderDialog(OnFolder, &result, nullptr, nullptr, false);
    while (!result.done.load(std::memory_order_acquire)) {
        SDL_Event event;
        SDL_WaitEventTimeout(&event, 35);
    }
    if (result.failed)
        throw std::runtime_error("Folder picker unavailable. Start ./estacado with the path to your extracted game.");
    return result.path;
}

int Start(const fs::path& root, const LinuxSaveRoot& profile, bool& blocked) {
    const auto lib = fs::canonical("/proc/self/exe").parent_path() / "lib";
    if (!fs::is_regular_file(lib / "librexgpu-xenos.so"))
        throw std::runtime_error("Graphics plugin missing. Extract the whole archive, including lib.");
    LinuxSetEngineDirectory(lib);
    LinuxSetPhotoDirectory(profile.path()/"screenshots");
    const auto& display = linux_display::StartupDisplay();
    LinuxGuestMemory space;
    auto* base = space.data();
    LinuxTitleImage image(base, 0x20000, 1, GameChild(root, "default.xex"));
    // Only remember an installation after validating the supported title.
    RememberGame(profile,root);
    if (display.guest.Widescreen()) {
        ConfigureRuntimeWidescreen(display.guest);
        ApplyRuntimeWidescreenImagePatches(base);
    }
    LinuxGuestDispatch dispatch(base, PPCFuncMappings, LinuxFrameEntry);
    const auto* mouse = std::getenv("ESTACADO_MOUSE_LOOK");
    LinuxInput input(0, LinuxInput::Keyboard::Fallback, mouse && std::string_view(mouse) == "1");
    struct HardwareScope { ~HardwareScope() { LinuxStopEngines(); } } hardware;
    GetGuestFileSystem().SetGameRoot(root);
    return RunLinuxGuest(base, image, profile, blocked);
}

int Run(int argc, char** argv, bool& blocked, bool& interactive) {
    bool choose = false, safe = false, deck = false, check = false, positional = false;
    fs::path folder;
    for (int i=1; i<argc; ++i) {
        const std::string_view arg = argv[i];
        if (!positional && arg == "--") positional = true;
        else if (!positional && arg == "--help") { std::fputs(help,stdout); return 0; }
        else if (!positional && arg == "--version") { std::puts("Estacado 0.16.1 native Linux"); return 0; }
        else if (!positional && arg == "--select") choose = true;
        else if (!positional && arg == "--safe-mode") safe = true;
        else if (!positional && arg == "--steam-deck") deck = true;
        else if (!positional && arg == "--check") check = true;
        else if (folder.empty() && !arg.empty() && (positional || arg[0]!='-')) folder = argv[i];
        else { std::fputs(help,stderr); return 2; }
    }
    if ((choose && !folder.empty()) || (check && (folder.empty() || safe || deck)) ||
        (deck && safe)) {
        std::fputs(help,stderr);
        return 2;
    }
    rlimit noCore{};
    setrlimit(RLIMIT_CORE, &noCore);
    if (check) {
        folder = fs::canonical(folder);
        if (!GameFolder(folder)) throw std::invalid_argument("Missing default.xex, Content or System.");
        LinuxGuestMemory space;
        LinuxTitleImage image(space.data(), 0x20000, 1, GameChild(folder, "default.xex"));
        std::puts("Supported executable and game directory found.");
        return 0;
    }
    interactive = !isatty(STDERR_FILENO) && !std::getenv("ESTACADO_NO_DIALOG");
    if (safe) {
        for (const char* name : {"ESTACADO_OUTPUT","ESTACADO_FILL_SCREEN","ESTACADO_WINDOW_MODE",
                                 "ESTACADO_RENDER_SCALE","ESTACADO_MOUSE_LOOK","ESTACADO_FPS","ESTACADO_PHOTO_STICKS"})
            unsetenv(name);
    }
    if (deck) {
        // Limit the internal grid independently of the Gamescope output.
        // These overrides live only in the current process.
        if (setenv("ESTACADO_OUTPUT", "1280x800", 1) ||
            setenv("ESTACADO_RENDER_SCALE", "1", 1) ||
            setenv("ESTACADO_WINDOW_MODE", "borderless", 1) ||
            setenv("ESTACADO_FILL_SCREEN", "1", 1) ||
            setenv("ESTACADO_FPS", "40", 1))
            throw std::runtime_error("Could not apply the Steam Deck preset.");
    }
    LinuxSaveRoot profile(LinuxSaveRoot::Kind::Player, fs::canonical("/proc/self/exe").parent_path());
    if (folder.empty() && !choose) folder = PreviousGame(profile);
    if (folder.empty()) {
        folder = ChooseGame();
        if (folder.empty()) return 0;
    }
    folder = fs::canonical(folder);
    if (!GameFolder(folder))
        throw std::invalid_argument("Select the extracted game folder containing default.xex, Content and System.");
    fs::current_path(profile.path());  // Keep driver caches out of the installation.
    NativeSettings preferences(profile,safe);
    menuSettings=&preferences;
    struct DetachSettings { ~DetachSettings() { menuSettings=nullptr; } } detach;
    try { return Start(folder, profile, blocked); }
    catch (const GuestRuntimeStop&) {
        if (!blocked && LinuxExitRequested()) return 0;
        throw std::runtime_error("The game stopped unexpectedly. Check the terminal for the last system service or renderer error.");
    }
}
} // namespace

int main(int argc, char** argv) {
    bool blocked = false, interactive = false;
    try {
        int result = Run(argc, argv, blocked, interactive);
        return blocked ? 1 : result;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Estacado: %s\n", e.what());
        if (interactive) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Estacado",e.what(),nullptr);
        return 1;
    }
}
