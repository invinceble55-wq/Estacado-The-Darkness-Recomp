#pragma once
#include "runtime_native_choices.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// Retail CubeWnd contains two serialized registries. Keep the original LE
// registry, keys, text, style and shared blocks. Only extend the in-memory BE
// registry, after checking the exact supported layout.
namespace pc_options {
using Bytes = std::vector<uint8_t>;
constexpr size_t kSize = 399536;
inline uint32_t Read(const Bytes& bytes, size_t at) {
    uint32_t v;
    std::memcpy(&v, bytes.data()+at, sizeof(v));
    return v;
}
inline void Put(Bytes& bytes, size_t at, uint32_t v) {
    std::memcpy(bytes.data()+at, &v, sizeof(v));
}

class CubeMenu {
    // Node blocks may occur multiple times in the tree. Keep their identity
    // and emit the block only at its first reference, like the game loader.
    struct Node {
        uint16_t hash;
        uint32_t flags, block;
    };
    using Rows = std::vector<Node>;
    static constexpr size_t kStart = 199838, kPool = kStart + 116120;
    static constexpr uint32_t kFresh = 65536;
    std::map<uint32_t, Rows> blocks_;
    std::map<std::string,uint32_t> strings_;
    std::map<uint32_t,uint32_t> slots_;
    uint32_t fresh_ = kFresh;
    size_t cursor_ = kStart + 20;
    Bytes pool_, out_;
    bool failed_ = false;

    bool ReadBlock(const Bytes& src, uint32_t block, size_t count, unsigned depth) {
        if (depth > 24 || cursor_ + ((count+1)/2)*4 > kPool-4) return false;
        auto& rows = blocks_[block];
        const size_t hashes = cursor_;
        cursor_ += ((count+1)/2)*4;
        for (size_t i=0; i<count; ++i) {
            if (cursor_+8 > kPool-4 || Read(src,cursor_) != 0) return false;
            uint16_t hash;
            std::memcpy(&hash,src.data()+hashes+2*i,2);
            const uint32_t flags = Read(src,cursor_+4);
            cursor_ += 8;
            uint32_t child = 0;
            if (flags & 1) {
                if (cursor_+4 > kPool-4) return false;
                const uint32_t x = Read(src,cursor_);
                cursor_ += 4;
                if (const uint32_t n = (x>>1)&32767) {
                    child = x>>16;
                    if (!child) return false;
                    if (!blocks_.count(child) && !ReadBlock(src,child,n,depth+1)) return false;
                    if (blocks_.at(child).size() != n) return false;
                }
            }
            rows.push_back({hash,flags,child});
        }
        return true;
    }
    void Word(uint32_t v) {
        out_.resize(out_.size()+4);
        Put(out_,out_.size()-4,v);
    }
    uint32_t Allocate(const Rows& rows) {
        const uint32_t n = uint32_t(rows.size());
        const bool wide = std::any_of(rows.begin(),rows.end(),[](const Node& r) { return r.flags&1u; });
        const uint32_t wideCount = Read(out_,kStart+4), smallCount = Read(out_,kStart+8);
        const uint32_t hashes = Read(out_,kStart+12);
        const uint32_t start = wideCount*4+smallCount*3+hashes;
        if (n>32767 || start+(n+1)/2+n*(wide?4:3)>65535) failed_=true;
        Put(out_,kStart+4,wideCount+(wide?n:0));
        Put(out_,kStart+8,smallCount+(wide?0:n));
        Put(out_,kStart+12,hashes+(n+1)/2);
        return (start<<16) | (n<<1) | uint32_t(wide);
    }
    void WriteBlock(const Rows& rows) {
        for (size_t i=0; i<rows.size(); i+=2) {
            Word(uint32_t(rows[i].hash) | (i+1<rows.size()?uint32_t(rows[i+1].hash)<<16:0));
        }
        for (const Node& n : rows) {
            Word(0);
            Word(n.flags);
            if (!(n.flags&1)) continue;
            if (!n.block) { Word(0); continue; }
            auto [p, first] = slots_.emplace(n.block,0);
            const auto& children = blocks_.at(n.block);
            if (first) p->second = Allocate(children);
            Word(p->second);
            if (first) WriteBlock(children);
        }
    }
    void Big16(size_t u) {
        if (u > 65535) failed_ = true;
        pool_.push_back(uint8_t(u>>8));
        pool_.push_back(uint8_t(u));
    }
    void Text(Node& node, const std::string& text) {
        auto [it, first] = strings_.emplace(text,0);
        if (first) {
            while (pool_.size() % 4) pool_.push_back(0);
            const size_t pos = pool_.size();
            Big16(2);
            pool_.insert(pool_.end(),text.begin(),text.end());
            pool_.push_back(0);
            if (pool_.size()&1) pool_.push_back(0);
            const size_t ref = pool_.size();
            Big16(pos/4);
            it->second = uint32_t(pool_.size()/2);
            Big16(2);
            Big16(ref/2);
            if (pool_.size()>131068) failed_=true;
        }
        node.flags = (node.flags&65535u) | (it->second<<16);
    }
    Node Copy(Node n) {
        const uint32_t id = fresh_++;
        blocks_[id] = blocks_.at(n.block);
        n.block = id;
        return n;
    }
    void Move(Node& row, int y, bool button=true) {
        auto& c = blocks_.at(row.block);
        auto at = std::find_if(c.begin(),c.end(),[](const Node& v){return v.hash==36999;}); // RGN
        if (at==c.end()) { failed_=true;return; }
        Text(*at, "0, "+std::to_string(y)+", 20, "+(button?"1":"2"));
    }
    Node Label(const std::string& caption, int y) {
        Node n = Copy(blocks_.at(6298).at(12));  // CubeText heading
        Text(blocks_.at(n.block).at(1), "nc, "+caption);
        Move(n,y,false);
        return n;
    }
    Node Button(const std::string& caption, const std::string& action, int y) {
        Node n = Copy(templateButton_);
        auto& c = blocks_.at(n.block);
        Text(c[1],"nc, "+caption);
        Text(c[2],action);
        Move(n,y);
        return n;
    }
    static std::string Go(const std::string& id) { return "cg_submenu('"+id+"')"; }
    Node templateButton_{};
    Rows& Page(const std::string& id, const std::string& caption) {
        auto& roots = blocks_.at(0);
        // Audio is a plain CubeMenu. Its first nine properties provide the
        // same cancel/back handling, keyboard bindings, grid and typography.
        Node page = Copy(roots.at(84));
        Text(page,id);
        roots.push_back(page);
        auto& rows = blocks_.at(page.block);
        rows.resize(9);
        rows.push_back(Label(caption,2));
        return rows;
    }
    void ExtendMenus() {
        auto& options = blocks_.at(6298);
        templateButton_ = options.at(13);
        for (int i=0;i<7;++i) Move(options.at(13+i),6+i*2);
        options.insert(options.begin()+13,Button("PC SETTINGS",Go("est_options"),4));

        auto& pause = blocks_.at(18371); // GAMEMENU_real, never multiplayer or title
        for (int i=0;i<4;++i) Move(pause.at(20+i),10+i*2);
        pause.insert(pause.begin()+20,Button("PHOTO MODE",Go(kPhoto)+";cg_rootmenu('BACKTOGAME')",8));

        auto& menu = Page("est_options","PC SETTINGS");
        int y = 4;
        for (size_t s=0;s<std::size(kSections);++s) {
            const std::string section(kSections[s]);
            const std::string id="est_section"+std::to_string(s);
            menu.push_back(Button(section,Go(id),y));
            y+=2;
            auto& page = Page(id,section);
            int row = 4;
            for (size_t i=0;i<std::size(kOptions);++i) {
                const Option& option=kOptions[i];
                if (option.section!=section) continue;
                const std::string number=OptionID(i), name="est_choice"+number;
                const std::string label(option.label);
                page.push_back(Button(label,Go(name),row));
                row+=2;
                auto& choices=Page(name,label);
                choices.push_back(Label(std::string("\xA7L")+kValue+number,4));
                for(size_t j=0;j<option.choices.size();++j) {
                    if (option.choices[j].value.empty()) break;
                    choices.push_back(Button(std::string(option.choices[j].caption),
                        Go(SelectCommand(i,j))+";cg_prevmenu()",6+int(2*j)));
                }
                if (option.choices[6].value.empty())
                    choices.push_back(Label(std::string("\xA7L")+kWhen+number,18));
            }
            if(row>20) failed_=true;
        }
#ifndef __linux__
        menu.push_back(Button("ALL PC SETTINGS",Go(kCommand),y));
#endif
    }
public:
    Bytes Build(const Bytes& src) {
        if (!ReadBlock(src,0,232,0) || cursor_!=kPool-4 ||
            blocks_.at(0).at(79).block!=6298 || blocks_.at(0).at(152).block!=18371 ||
            blocks_.at(0).at(84).block!=7456) return {};
        pool_.assign(src.begin()+kPool,src.end());
        ExtendMenus();
        if (failed_) return {};
        out_.assign(src.begin(),src.begin()+kStart);
        const auto& roots=blocks_.at(0);
        Word(1);Word(0);Word(0);Word(0);Word(uint32_t(roots.size()));
        Allocate(roots);
        WriteBlock(roots);
        if(failed_) return {};
        Word(uint32_t(pool_.size()));
        out_.insert(out_.end(),pool_.begin(),pool_.end());
        Put(out_,132,uint32_t(out_.size()-kStart));
        return std::move(out_);
    }
    static bool Supported(const Bytes& b) {
        if(b.size()!=kSize || std::memcmp(b.data(),"MOS DATAFILE2.0",15) ||
           std::memcmp(b.data()+96,"XCR_BE",7) || Read(b,136)!=0x203 ||
           Read(b,128)!=kStart || Read(b,132)!=kSize-kStart || Read(b,kPool-4)!=kSize-kPool)
            return false;
        uint32_t hash=2166136261u;
        for (size_t i=kStart;i<kSize;i++) hash=(hash^b[i])*16777619u;
        return hash==0xbd78522du;
    }
};

inline bool Extend(Bytes& bytes) {
    if(!CubeMenu::Supported(bytes)) return false;
    static const Bytes menu = CubeMenu{}.Build(bytes);
    if(menu.empty()) return false;
    // Preserve the caller's LE body even for installations with a local edit.
    bytes.resize(199838);
    bytes.insert(bytes.end(),menu.begin()+199838,menu.end());
    Put(bytes,132,uint32_t(bytes.size()-199838));
    return true;
}
} // namespace pc_options
