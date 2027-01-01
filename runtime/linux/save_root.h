#pragma once

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

// Keep native development saves separate from both Proton and the test pad.
class LinuxSaveRoot {
    std::filesystem::path path_, portable_root_;
    int lock_ = -1;
public:
    enum class Kind { Scratch, Development, Probe, Player };
    explicit LinuxSaveRoot(bool persistent, bool profileProbe = false)
        : LinuxSaveRoot(!persistent ? Kind::Scratch : profileProbe ? Kind::Probe : Kind::Development) {}
    explicit LinuxSaveRoot(Kind kind, const std::filesystem::path& install = {}) {
        namespace fs = std::filesystem;
        if (kind == Kind::Scratch) {
            std::string name = (fs::temp_directory_path() / "estacado-entry-XXXXXX").string();
            if (!mkdtemp(name.data())) throw std::runtime_error("Cannot create scratch save root");
            path_ = name;
            return;
        }
        if (kind == Kind::Player && install.is_absolute() &&
            fs::is_regular_file(fs::symlink_status(install / "portable.txt"))) {
            portable_root_ = fs::canonical(install);
            path_ = portable_root_ / "runtime_data";
        } else {
            const auto* data = std::getenv("XDG_DATA_HOME");
            const auto* home = std::getenv("HOME");
            if (data && fs::path(data).is_absolute()) path_ = data;
            else if (home && fs::path(home).is_absolute()) path_ = fs::path(home) / ".local/share";
            else throw std::runtime_error("Native saves need an absolute XDG_DATA_HOME or HOME");
            path_ /= kind == Kind::Player ? "estacado-native" :
                     kind == Kind::Probe ? "estacado-smoke" : "estacado-native-dev";
        }
        fs::create_directories(path_.parent_path());
        if (mkdir(path_.c_str(), 0700) && errno != EEXIST)
            throw std::runtime_error("Cannot create native save directory");
        int fd = open(path_.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        struct stat info{};
        if (fd < 0 || fstat(fd, &info) || info.st_uid != geteuid() ||
            (info.st_mode & 0022) || flock(fd, LOCK_EX | LOCK_NB)) {
            if (fd >= 0) close(fd);
            throw std::runtime_error("Native save directory is unavailable, insecure or already in use");
        }
        lock_ = fd;
    }
    LinuxSaveRoot(const LinuxSaveRoot&) = delete;
    LinuxSaveRoot& operator=(const LinuxSaveRoot&) = delete;
    const std::filesystem::path& path() const { return path_; }
    const std::filesystem::path& portable_root() const { return portable_root_; }
    ~LinuxSaveRoot() {
        if (lock_ >= 0) close(lock_);
        else {
            std::error_code ec;
            std::filesystem::remove_all(path_, ec);
        }
    }
};
