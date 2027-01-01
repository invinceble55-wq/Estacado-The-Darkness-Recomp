#pragma once
#include "save_root.h"
#include <cerrno>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// Paths are literal. Relative paths are anchored to the portable installation.
namespace native_player {
namespace fs = std::filesystem;

// Match the guest filesystem's ASCII case rules when a disc extractor
// changes capitalization. Prefer the exact spelling and reject ambiguity.
inline fs::path GameChild(const fs::path& dir, std::string_view name) {
    if (!dir.is_absolute()) return {};
    std::error_code ec;
    const auto exact = dir / name;
    if (fs::exists(exact, ec)) return exact;
    fs::path found;
    const auto equal = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : int(c); };
        for (size_t i = 0; i < a.size(); ++i)
            if (lower(a[i]) != lower(b[i])) return false;
        return true;
    };
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!equal(it->path().filename().native(), name)) continue;
        if (!found.empty()) return {};
        found = it->path();
    }
    return ec ? fs::path() : found;
}

inline bool GameFolder(const fs::path& dir) {
    std::error_code ec;
    return dir.is_absolute() && fs::is_regular_file(GameChild(dir, "default.xex"), ec) &&
           fs::is_directory(GameChild(dir, "Content"), ec) && fs::is_directory(GameChild(dir, "System"), ec);
}

inline std::string ReadProfileFile(const fs::path& path) {
    int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return {};
    struct stat st{};
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 4096) {
        close(fd);
        return {};
    }
    std::string bytes(static_cast<size_t>(st.st_size), '\0');
    const ssize_t n = read(fd,bytes.data(),bytes.size());
    close(fd);
    if (n != st.st_size || bytes.find('\0') != std::string::npos) return {};
    return bytes;
}

inline fs::path PreviousGame(const LinuxSaveRoot& profile) {
    const auto& root = profile.portable_root();
    const fs::path saved = ReadProfileFile(profile.path() / "game-directory");
    if (saved.is_absolute() && GameFolder(saved)) return saved;
    if (root.empty()) return {};
    const auto local = saved.lexically_normal();
    if (!local.empty() && local.is_relative() && *local.begin() != "..") {
        std::error_code ec;
        const auto resolved = fs::canonical(root / local, ec);
        const auto relative = resolved.lexically_relative(root);
        if (!ec && !relative.empty() && *relative.begin() != ".." && GameFolder(resolved))
            return resolved;
    }
    // A freshly unpacked portable copy needs no folder picker.
    const auto game = root / "game";
    return GameFolder(game) ? game : fs::path{};
}

inline void WriteProfileFile(const fs::path& target, const std::string& bytes) {
    auto temp = target.string() + ".XXXXXX";
    const int fd = mkstemp(temp.data());
    if (fd < 0) throw std::system_error(errno, std::generic_category(), "Cannot write player preferences");
    size_t done = 0;
    int error = 0;
    while (done < bytes.size()) {
        const ssize_t n = write(fd,bytes.data()+done,bytes.size()-done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { error = n < 0 ? errno : EIO; break; }
        done += size_t(n);
    }
    if (!error && fsync(fd) < 0) error = errno;
    if (close(fd) < 0 && !error) error = errno;
    if (!error && rename(temp.c_str(), target.c_str()) < 0) error = errno;
    if (error) {
        unlink(temp.c_str());
        throw std::system_error(error, std::generic_category(), "Cannot write player preferences");
    }
}

inline void RememberGame(const LinuxSaveRoot& profile, const fs::path& game) {
    const auto& bytes = game.native();
    if (!GameFolder(game) || bytes.size() > 4096 || bytes.find('\0') != std::string::npos)
        throw std::invalid_argument("Select the extracted game folder containing default.xex, Content and System.");
    const auto& root = profile.portable_root();
    fs::path stored = game;
    if (!root.empty()) {
        const auto local = game.lexically_relative(root);
        if (!local.empty() && *local.begin() != "..") stored = local;
    }
    const auto target = profile.path() / "game-directory";
    if (ReadProfileFile(target) != stored.native()) WriteProfileFile(target, stored.native());
}
}  // namespace native_player
