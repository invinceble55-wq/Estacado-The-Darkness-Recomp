#pragma once
#include "player_paths.h"
#include "runtime_native_choices.h"
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

namespace native_player {
// Keep the native Vulkan profile separate from Proton. An override supplied
// by the player (including --steam-deck) wins only for this invocation.
class NativeSettings {
    using Values = std::array<std::string, std::size(pc_options::kOptions)>;
    static constexpr size_t Index(std::string_view key) {
        for (size_t i=0; i<std::size(pc_options::kOptions); ++i)
            if (pc_options::kOptions[i].key == key) return i;
        return std::size(pc_options::kOptions);
    }
    static bool SupportsFill(std::string_view output) {
        return output == "1280x800" || output == "2560x1080";
    }
    static bool Known(size_t i, std::string_view value) {
        if (value.empty() || i>=std::size(pc_options::kOptions)) return false;
        for (auto& choice : pc_options::kOptions[i].choices)
            if (choice.value == value) return true;
        return false;
    }
    fs::path file_;
    Values profile_{}, overrides_{};
    bool safe_, dirty_ = false, failed_ = false, closing_ = false;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::thread writer_;

    std::string_view Effective(size_t i) const {
        if (!overrides_[i].empty()) return overrides_[i];
        if (!profile_[i].empty()) return profile_[i];
        return pc_options::kOptions[i].choices[0].value;
    }
    void Worker() {
        std::unique_lock lock(mutex_);
        for (;;) {
            changed_.wait(lock,[this]{return dirty_ || closing_;});
            if (!dirty_) return;
            dirty_ = false;
            const auto values = profile_;
            lock.unlock();
            bool error = false;
            try {
                std::string bytes;
                for (size_t i=0;i<values.size();++i) {
                    if (values[i].empty()) continue;
                    bytes += pc_options::kOptions[i].key;
                    bytes += "=" + values[i] + "\n";
                }
                WriteProfileFile(file_,bytes);
            } catch (const std::exception& e) {
                error = true;
                std::fprintf(stderr,"Could not save PC settings: %s\n",e.what());
            }
            lock.lock();
            failed_ = error;
        }
    }
public:
    explicit NativeSettings(const LinuxSaveRoot& root, bool safe)
        : file_(root.path()/"pc-settings"), safe_(safe) {
        if (safe_) return;
        std::istringstream entries(ReadProfileFile(file_));
        std::string line;
        while (std::getline(entries,line)) {
            const auto p=line.find('=');
            if (p==std::string::npos) continue;
            const auto i=Index(std::string_view(line).substr(0,p));
            if (Known(i,line.substr(p+1))) profile_[i]=line.substr(p+1);
        }
        for (size_t i=0;i<profile_.size();++i) {
            if (auto v=std::getenv(pc_options::kOptions[i].key.data()); v && *v) overrides_[i]=v;
        }
        constexpr auto display=Index("ESTACADO_OUTPUT"), fill=Index("ESTACADO_FILL_SCREEN");
        // Never feed an incompatible saved pair to the startup validator.
        if (!SupportsFill(Effective(display)) && profile_[fill]=="1") {
            if (overrides_[display].empty()) profile_[fill]="0";
            else if (overrides_[fill].empty()) overrides_[fill]="0";
        }
        for (size_t i=0;i<profile_.size();++i) {
            if (!profile_[i].empty() && overrides_[i].empty() &&
                setenv(pc_options::kOptions[i].key.data(),profile_[i].c_str(),1))
                throw std::runtime_error("Cannot apply native settings");
        }
        writer_ = std::thread([this]{Worker();});
    }
    ~NativeSettings() {
        if (!writer_.joinable()) return;
        { std::lock_guard lock(mutex_); closing_=true; }
        changed_.notify_one();
        writer_.join();
    }
    void Select(size_t i,size_t j) {
        std::lock_guard lock(mutex_);
        if (safe_ || i>=profile_.size() || !overrides_[i].empty()) return;
        auto& option=pc_options::kOptions[i];
        if (j>=option.choices.size() || option.choices[j].value.empty()) return;
        constexpr auto display=Index("ESTACADO_OUTPUT"), fill=Index("ESTACADO_FILL_SCREEN");
        const auto value=option.choices[j].value;
        if (i==fill && value=="1" && !SupportsFill(Effective(display))) return;
        if (i==display && !SupportsFill(value)) {
            if (overrides_[fill]=="1") return;
            profile_[fill]="0";
        }
        profile_[i]=value;
        dirty_=true;
        changed_.notify_one();
    }
    std::optional<std::u16string> Label(std::string_view key) {
        auto value=key.starts_with(pc_options::kValue);
        if (!value && !key.starts_with(pc_options::kWhen)) return {};
        key.remove_prefix(value?8:7);
        if (key.size()!=1 || key[0]<'0' || key[0]>'9') return {};
        size_t i=size_t(key[0]-'0');
        if (i>=profile_.size()) return {};
        std::lock_guard lock(mutex_);
        if (safe_) return value?u"SAFE MODE":u"READ ONLY";
        if (failed_) return value?u"SAVE FAILED":u"CHECK PROFILE";
        const bool forced=!overrides_[i].empty();
        if (!value) {
            if (forced) return u"LAUNCH OVERRIDE";
            if (i==Index("ESTACADO_FILL_SCREEN") && !SupportsFill(Effective(Index("ESTACADO_OUTPUT"))))
                return u"16X10 OR 21X9 ONLY";
            return u"NEXT START";
        }
        std::string name=forced?"OVERRIDE  ":"NEXT  ";
        const auto setting=Effective(i);
        for (auto& choice : pc_options::kOptions[i].choices) {
            if (choice.value!=setting) continue;
            name+=choice.caption;
            return std::u16string(name.begin(),name.end());
        }
        return u"CUSTOM OVERRIDE";
    }
};
inline NativeSettings* menuSettings=nullptr;
} // namespace native_player
