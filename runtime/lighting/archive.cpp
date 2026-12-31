#include "detail.h"
#include <fstream>

// Use the same bounded decoder as the updater. Input and decompressed lengths
// are capped independently, before calling the decoder.
#define STBI_SUPPORT_ZLIB
#define STBI_ONLY_ZLIB
#define STBI_NO_STDIO
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

namespace darkness::lighting::detail {
namespace {
struct Entry {
    Word index, size, first;
    std::string name;
};

struct Block {
    Word next, file, length, offset, data;
};
static_assert(sizeof(Block)==20);

class Pack {
    std::vector<uint8_t> data_, raw_;
    std::vector<Block> blocks_;
    size_t compressed_ = 0;
    size_t output_ = 0;
public:
    std::vector<Entry> entries;

    explicit Pack(const fs::path& path) {
        std::ifstream file(path, std::ios::binary|std::ios::ate);
        const auto length = file.tellg();
        Require(length >= 16 && length <= 128 * MiB, "Unsupported archive size");
        data_.resize(size_t(length));
        file.seekg(0);
        Require(bool(file.read(reinterpret_cast<char*>(data_.data()),length)), "Incomplete archive");
        const Bytes src(data_);
        Require(Read(src,0) == 0x101, "Unsupported archive");
        auto names = Text(Slice(src,8,Read(src,4)));
        size_t pos = 8 + names.size();
        const auto count = Read(src,pos);
        pos += 4;
        Require(count <= 65536 && names.size() <= 16*MiB, "Invalid archive directory");
        for (Word i=0; i<count; ++i, pos+=24) {
            const auto start = Read(src,pos);
            Require(start<names.size(), "Invalid file name");
            const auto name = names.substr(start,1025);
            const auto end = name.find('\0');
            Require(end != std::string_view::npos, "Invalid archive string");
            entries.push_back({i,Read(src,pos+12),Read(src,pos+4),Lower(name.substr(0,end))});
        }
        const auto n = Read(src,pos);
        pos += 4;
        Require(n<=1048576, "Archive block limit");
        const auto table = Slice(src,pos,size_t(n)*sizeof(Block));
        blocks_.resize(n);
        if (n) std::memcpy(blocks_.data(),table.data(),table.size());
        for (const auto& block : blocks_)
            output_ = std::max(output_,size_t(block.data)+block.length);
        Require(output_ <= 256*MiB, "Archive output limit");
        compressed_ = pos + table.size();
    }

    template<typename Fn> void Visit(const Entry& entry, Fn emit) {
        if (raw_.empty()) {
            Require(output_ && data_.size() >= compressed_ + 6, "Missing compressed blocks");
            raw_.resize(output_);
            int decoded = stbi_zlib_decode_buffer(reinterpret_cast<char*>(raw_.data()),int(output_),
                reinterpret_cast<const char*>(data_.data()+compressed_),int(data_.size()-compressed_));
            Require(decoded == int(output_), "Archive decompression failed");
            std::vector<uint8_t>().swap(data_);
        }
        size_t steps = 0, copied = 0;
        for (auto i=entry.first; i!=UINT32_MAX;) {
            Require(i<blocks_.size() && ++steps<=blocks_.size(), "Invalid archive chain");
            const auto& block = blocks_[i];
            copied += block.length;
            Require(block.file==entry.index && size_t(block.offset)+block.length<=entry.size &&
                    copied<=256*MiB, "Invalid file block");
            emit(block.offset,Slice(raw_,block.data,block.length));
            i = block.next;
        }
    }
};

Directory ImageDirectory(const std::string& base, const Entry& entry, Pack& pack) {
    std::map<Word, Bytes> pieces;
    pack.Visit(entry,[&](Word pos, Bytes bytes){ pieces[pos] = bytes; });
    Require(entry.size>=96, "Incomplete texture archive");
    const auto tail = pieces.at(entry.size-96);
    Require(tail.size()==96 && Text(Slice(tail,48,24)).substr(0,16)=="IMAGEDIRECTORY5\0"sv,
            "Unknown texture archive");
    const auto bytes = pieces.at(Read(tail,80));
    const auto count = Read(tail,88);
    Require(bytes.size()==Read(tail,84) && count && count<=65536, "Invalid image table");
    Directory result{base,{}};
    size_t pos=0;
    for (Word i=0; i<count; ++i) {
        const size_t n = Read(bytes,pos+8);
        Require(Read(bytes,pos)==UINT32_MAX && !Read(bytes,pos+4) && n && n<=128,
                "Unknown image record");
        const auto name=Lower(Text(Slice(bytes,pos+12,n)));
        pos += 12 + ((n+3)&~size_t(3));
        const auto row = Slice(bytes,pos,58);
        result.images.push_back({name,Read(row,8),Read(row,12),Read(row,20),Read(row,24),Read(row,28)});
        pos += row.size();
    }
    Require(pos==bytes.size(), "Unexpected image data");
    return result;
}

std::vector<fs::path> FindArchives(const Request& request, std::string_view prefix) {
    std::vector<fs::path> result;
    for (const auto& file : fs::directory_iterator(request.content/"Xdf")) {
        request.Check();
        if (!fs::is_regular_file(file.symlink_status())) continue;
        const auto name=Lower(file.path().filename().string());
        if (name.starts_with(prefix) && name.ends_with(".xdf")) result.push_back(file.path());
    }
    Require(!result.empty() && result.size()<=32, "Missing or ambiguous world archives");
    std::sort(result.begin(),result.end());
    return result;
}
}  // namespace

Bytes Source::Recorded(size_t pos, size_t len) const {
    const auto slice = Slice(bytes,pos,len);
    const auto it = std::upper_bound(ranges.begin(),ranges.end(),std::pair(pos,SIZE_MAX));
    Require(it!=ranges.begin() && std::prev(it)->second >= pos+len, "Unrecorded world range");
    return slice;
}

Source LoadBsp(const Request& request, const std::string& key) {
    Source world;
    const std::string wanted = "worlds\\"+key+".xw";
    for (const auto& path : FindArchives(request,key+"_")) {
        request.Check();
        Pack pack(path);
        for (const auto& entry : pack.entries) {
            if (entry.name!=wanted) continue;
            Require(entry.size && entry.size<=256*MiB, "World size limit");
            if (world.bytes.empty()) world.bytes.resize(entry.size);
            Require(world.bytes.size()==entry.size, "Inconsistent world sizes");
            pack.Visit(entry,[&](size_t offset,Bytes bytes) {
                std::memcpy(world.bytes.data()+offset,bytes.data(),bytes.size());
                world.ranges.emplace_back(offset,offset+bytes.size());
            });
        }
    }
    // Only the byte ranges recorded by the game are meaningful.
    std::sort(world.ranges.begin(),world.ranges.end());
    size_t n=0;
    for (const auto range : world.ranges) {
        if (n && range.first<=world.ranges[n-1].second)
            world.ranges[n-1].second = std::max(world.ranges[n-1].second,range.second);
        else world.ranges[n++] = range;
    }
    world.ranges.resize(n);
    Require(Text(world.Recorded(0,16))=="MOS DATAFILE2.0\0"sv, "Missing world data");
    return world;
}

std::vector<Directory> TextureDirectories(const Request& request) {
    const auto paths = FindArchives(request,"gamecontext_create.xdf");
    Require(paths.size()==1, "Ambiguous game context");
    Pack pack(paths.front());
    std::vector<Directory> result;
    constexpr auto prefix = "textures\\alltextures."sv;
    for (const auto& e : pack.entries) {
        if (!e.name.starts_with(prefix) || !e.name.ends_with(".xtc") ||
            e.name.size()!=prefix.size()+7) continue;
        const auto id = e.name.substr(prefix.size(),3);
        if (id.find_first_not_of("0123456789")!=std::string::npos) continue;
        Require(result.size()<32, "Too many texture archives");
        result.push_back(ImageDirectory("AllTextures."+id+".xtc.xt", e, pack));
    }
    Require(!result.empty(), "Missing texture directories");
    return result;
}
}  // namespace darkness::lighting::detail
