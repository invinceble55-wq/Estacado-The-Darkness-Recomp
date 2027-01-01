// Shared by the title's CubeMenu and the settings service. All editable keys
// come from the same schema as the launcher. The game controls navigation.
namespace {
struct NativeSettings {
    struct Entry {
        bool available = false, live = false, number = false;
        std::string current;
        bool failed = false;
    };
    std::mutex mutex;
    std::array<Entry,std::size(pc_options::kOptions)> items{};
    ui::Values edits;
    bool persistence = false;

    static std::string Caption(const pc_options::Option& option, bool number, std::string raw) {
        if (option.key == "output_resolution") {
            if (raw == "1280x720") raw = "720p";
            if (raw == "1920x1080") raw = "1080p";
            if (raw == "2560x1440") raw = "1440p";
            if (raw == "3840x2160") raw = "4k";
        }
        for (const auto& choice : option.choices) {
            if (choice.value.empty()) continue;
            if (raw == choice.value || (number && !raw.empty() &&
                std::abs(std::strtod(raw.c_str(),nullptr) -
                         std::strtod(choice.value.data(),nullptr)) < .00001))
                return std::string(choice.caption);
        }
        if (raw.size() <= 12 && !raw.empty() && raw.find_first_not_of("0123456789.xX") == std::string::npos) {
            std::replace(raw.begin(),raw.end(),'x','X');
            return raw;
        }
        return raw.empty() ? "DEFAULT" : "CUSTOM";
    }

    void Load(const ui::Schema& schema, const ui::Values& defaults, const ui::Values& saved,
              bool writable, const ui::Values* failed = nullptr) {
        std::lock_guard<std::mutex> lock(mutex);
        persistence = writable;
        for (size_t i=0;i<items.size();++i) {
            const auto& option = pc_options::kOptions[i];
            const std::string key(option.key);
            auto& item = items[i];
            const auto* spec = schema.Find(key);
            if (!spec) { item = {}; continue; }
            item.available = true;
            item.live = spec->live;
            item.number = spec->editor == ui::Editor::kNumber;
            item.failed = failed && failed->count(key);
            const auto& source = edits.count(key) ? edits : saved.count(key) ? saved : defaults;
            auto p = source.find(key);
            item.current = Caption(option,item.number,p == source.end() ? "" : p->second);
        }
    }
    ui::Values Take() {
        std::lock_guard<std::mutex> lock(mutex);
        ui::Values changes;
        edits.swap(changes);
        return changes;
    }
};
NativeSettings nativeSettings;
} // namespace

void RuntimeSelectNativeOption(size_t i,size_t j) {
    if (i>=std::size(pc_options::kOptions)) return;
    const auto& option=pc_options::kOptions[i];
    if (j>=option.choices.size() || option.choices[j].value.empty()) return;
    std::lock_guard<std::mutex> lock(nativeSettings.mutex);
    auto& item=nativeSettings.items[i];
    if (!item.available || (!nativeSettings.persistence && !item.live)) return;
    const std::string key(option.key), value(option.choices[j].value);
    nativeSettings.edits[key]=value;
    item.current=option.choices[j].caption;
    item.failed=false;
    std::fprintf(stderr,"RUNTIME_NATIVE_EDIT key=%s value=%s live=%d\n",
                 key.c_str(),value.c_str(),int(item.live));
}

std::optional<std::u16string> RuntimeNativeMenuText(std::string_view key) {
    const bool value=key.substr(0,8)==pc_options::kValue;
    if (!value && key.substr(0,7)!=pc_options::kWhen) return std::nullopt;
    key.remove_prefix(value?8:7);
    if (key.empty() || key.size()>2) return std::nullopt;
    size_t i=0;
    for(char c:key) {
        if (c<'0'||c>'9') return std::nullopt;
        i=i*10+size_t(c-'0');
    }
    if(i>=nativeSettings.items.size()) return std::nullopt;
    std::lock_guard<std::mutex> lock(nativeSettings.mutex);
    const auto& item=nativeSettings.items[i];
    if(!item.available) return value?u"UNAVAILABLE":u"";
    if(item.failed) return value?u"SAVE FAILED":u"CHECK CONFIG";
    if(!nativeSettings.persistence && !item.live) return value?u"READ ONLY":u"";
    if (!value) {
        if (!nativeSettings.persistence) return u"THIS SESSION";
        if (item.live) return u"APPLIES NOW";
        const auto option = pc_options::kOptions[i].key;
        if (option == "graphics.auto_hd" || option == "graphics.ray_tracing" ||
            option == "graphics.reflections" || option == "graphics.path_tracing" ||
            option == "graphics.upscaler" || option == "graphics.upscale_mode" ||
            option == "streamline.frame_generation")
            return u"DX12   NEXT START";
        return u"NEXT START";
    }
    const char* prefix = pc_options::kOptions[i].choices.back().value.empty()
        ? "SET  " : item.live ? "LIVE  " : "NEXT START  ";
    const std::string name=prefix+item.current;
    return std::u16string(name.begin(),name.end());
}
