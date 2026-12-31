#pragma once
#include <string>
#include <string_view>

// Return false for unrelated opens. An empty key is a request to retire the
// previous world during loading or the transition back to the front end.
inline bool RuntimeWorldChange(std::string_view path, std::string& key) {
    constexpr std::string_view prefix = "d:/content/xdf/";
    if (path.size() <= prefix.size() || path.size() > 128) return false;
    auto fold = [](char c) { return c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c+32) : c; };
    for (size_t i = 0; i < prefix.size(); ++i)
        if (fold(path[i]) != prefix[i]) return false;
    std::string name(path.substr(prefix.size()));
    for (char& c : name) c = fold(c);
    auto suffix = [&](std::string_view end) {
        return name.size() > end.size() && name.compare(name.size()-end.size(), end.size(), end) == 0;
    };
    constexpr std::string_view common = "_common.xdf";
    if (suffix(common)) {
        name.resize(name.size() - common.size());
        if (name.size() > 63 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")
                != std::string::npos) return false;
        key = name;
        return true;
    }
    if (name != "guiprecache.xdf" && name != "gamecontext_create.xdf" && !suffix("_load.xdf"))
        return false;
    key.clear();
    return true;
}
