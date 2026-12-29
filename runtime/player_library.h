#pragma once
// Per-user save snapshots. Only completed, marked backups are eligible
// for rotation. Leave the live tree untouched until the restore is ready.
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <atomic>
#include <cstdio>
#include <vector>
#include <string>
#include <stdexcept>
#include <ctime>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace player_library {
namespace fs = std::filesystem;
inline bool Plain(const fs::path& path) {
    DWORD attrs=GetFileAttributesW(path.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline void Check(bool ok) {
    if (!ok) throw std::runtime_error("Check file permissions, free space and redirected folders.");
}
inline std::string Stamp() {
    const auto now=std::chrono::system_clock::now();
    const auto t=std::chrono::system_clock::to_time_t(now);
    std::tm tm{}; localtime_s(&tm,&t);
    char s[48]{};
    std::strftime(s,sizeof(s),"%Y-%m-%d %H-%M-%S",&tm);
    static std::atomic<unsigned long long> last{0};
    auto tag=static_cast<unsigned long long>(std::chrono::steady_clock::now().time_since_epoch().count());
    auto old=last.load();
    do { if (tag<=old) tag=old+1; } while (!last.compare_exchange_weak(old,tag));
    std::snprintf(s+19,sizeof(s)-19,"-%020llu",tag);
    return s;
}
inline void Replace(const fs::path& from,const fs::path& to) {
    Check(Plain(from) && fs::is_regular_file(from));
    const auto staged=to.parent_path()/(L".estacado-"+std::to_wstring(GetTickCount64())+L".tmp");
    Check(fs::copy_file(from,staged));
    if (!MoveFileExW(staged.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        std::error_code ignored;
        fs::remove(staged,ignored);
        Check(false);
    }
}
inline void Clone(const fs::path& src,const fs::path& dest) {
    Check(Plain(src) && fs::is_directory(src) && fs::create_directory(dest));
    for (const auto& file:fs::recursive_directory_iterator(src)) {
        Check(Plain(file.path()));
        const auto out=dest/file.path().lexically_relative(src);
        if (file.is_directory()) Check(fs::create_directory(out));
        else Check(file.is_regular_file() && fs::copy_file(file.path(),out) &&
                   fs::file_size(out)==file.file_size());
    }
}
inline std::vector<fs::path> List(const fs::path& root) {
    std::vector<fs::path> items;
    const auto folder=root/L"save_backups";
    if (Plain(folder)) for (const auto& entry:fs::directory_iterator(folder)) {
        auto dir=entry.path();
        const auto name=dir.filename().wstring();
        if (name.size()!=40 || name[19]!=L'-' ||
            name.find_first_not_of(L"0123456789- ")!=std::wstring::npos) continue;
        if (Plain(dir) && entry.is_directory() && Plain(dir/L"content") &&
            Plain(dir/L".estacado-backup") && fs::is_regular_file(dir/L".estacado-backup"))
        {
            std::string signature;
            std::getline(std::ifstream(dir/L".estacado-backup"),signature);
            if (signature=="Estacado save snapshot 1") items.push_back(dir);
        }
    }
    std::sort(items.rbegin(),items.rend());
    return items;
}
inline void Snapshot(const fs::path& root) {
    const auto source=root/L"content";
    if (!fs::exists(source) || fs::is_empty(source)) return;
    const auto folder=root/L"save_backups";
    fs::create_directories(folder);
    const auto target=folder/Stamp();
    Check(Plain(folder) && fs::create_directory(target));
    Clone(source,target/L"content");
    std::ofstream ready(target/L".estacado-backup");
    ready<<"Estacado save snapshot 1\n"; ready.close(); Check(bool(ready));
    const auto items=List(root);
    for (size_t i=5;i<items.size();++i) {
        // Only prune our own snapshots, without traversing any reparse points.
        const auto& item=items[i];
        std::string signature;
        std::getline(std::ifstream(item/L".estacado-backup"),signature);
        if (signature!="Estacado save snapshot 1" || item==target) continue;
        bool clean=true;
        for (const auto& f:fs::recursive_directory_iterator(item))
            if (!Plain(f.path())) { clean=false; break; }
        if (clean) fs::remove_all(item);
    }
}
inline void Restore(const fs::path& root,const fs::path& backup) {
    const auto items=List(root);
    Check(std::find(items.begin(),items.end(),backup)!=items.end());
    const auto temp=root/("restore-"+Stamp());
    Check(fs::create_directory(temp));
    Clone(backup/L"content",temp/L"content");
    const auto current=root/L"content";
    const bool had=fs::exists(current);
    fs::path old;
    if (had) {
        Check(Plain(current));
        old=root/L"save_backups"/Stamp();
        Check(fs::create_directory(old));
        fs::rename(current,old/L"content");
    }
    try { fs::rename(temp/L"content",current); }
    catch (...) { if(had) fs::rename(old/L"content",current); throw; }
    if (had) std::ofstream(old/L".estacado-backup")<<"Estacado save snapshot 1\n";
    fs::remove(temp);
}

// Promote only the startup configuration of a session that exited cleanly.
// A failed start never overwrites the previous good copy.
struct Session {
    fs::path folder;
    bool track=false;
    void Start(const fs::path& root,const fs::path& config,bool ordinary) noexcept {
        try {
            fs::create_directories(root);
            if (ordinary && fs::is_regular_file(config)) {
                folder=root;
                Replace(config,root/L"session-start.toml");
                track=true;
            }
        } catch (...) { std::fprintf(stderr,"RECOVERY settings snapshot unavailable\n"); }
        try { Snapshot(root); }
        catch (...) { std::fprintf(stderr,"RECOVERY save snapshot unavailable\n"); }
    }
    void Finish() noexcept {
        if (track && !MoveFileExW((folder/L"session-start.toml").c_str(),
                (folder/L"last-working.toml").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            std::fprintf(stderr,"RECOVERY could not promote settings\n");
    }
};
}  // namespace player_library
