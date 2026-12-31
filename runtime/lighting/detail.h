#pragma once
#include "world.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace darkness::lighting::detail {
using namespace std::literals::string_view_literals;
namespace fs = std::filesystem;
using Word = uint32_t;
using Bytes = std::span<const uint8_t>;
constexpr size_t MiB = 1024 * 1024;
constexpr size_t MaxWords = (128 * MiB) / sizeof(Word);
constexpr Word TileSide = 256;
static_assert(std::endian::native == std::endian::little && sizeof(float) == 4);

inline void Require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Request {
    fs::path content;
    const std::atomic<uint64_t>& generation;
    uint64_t requested;
    void Check() const {
        Require(generation.load(std::memory_order_relaxed) == requested, "World changed");
    }
};

inline Bytes Slice(Bytes data, size_t pos, size_t len) {
    Require(pos <= data.size() && len <= data.size() - pos, "Incomplete lighting record");
    return data.subspan(pos, len);
}

template<typename T = Word> T Read(Bytes data, size_t offset) {
    static_assert(std::is_trivially_copyable_v<T>);
    T result;
    std::memcpy(&result, Slice(data,offset,sizeof(T)).data(),sizeof(T));
    return result;
}

inline std::string_view Text(Bytes data) {
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

inline std::string Lower(std::string_view text) {
    std::string result(text);
    for (char& c : result)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return result;
}

struct Source {
    std::vector<uint8_t> bytes;
    std::vector<std::pair<size_t,size_t>> ranges;
    Bytes Recorded(size_t pos, size_t len) const;
};

struct Image {
    std::string name;
    Word version, format, width, height, codec;
};
struct Directory {
    std::string base;
    std::vector<Image> images;
};
Source LoadBsp(const Request& request, const std::string& key);
std::vector<Directory> TextureDirectories(const Request& request);

struct Material {
    Word average = 0, index = 0;
    Word width = 0, height = 0;
};
using Materials = std::map<std::string, Material, std::less<>>;
struct Atlas {
    std::vector<Word> pixels;
    Materials colors;
};
void LoadTiles(const Request& request, Atlas& atlas);

using V3 = std::array<float,3>;
using Projection = std::array<Word,9>;
using Light = std::array<float,8>;
struct Face {
    V3 origin, u, v;
    Word color;
    Projection uv;
};
struct Mesh {
    std::vector<Face> faces;
    std::vector<Light> emitters;
    std::vector<Word> atlas;
    Word surfaces = 0;
};
inline float Dot(V3 a,V3 b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline V3 Cross(V3 a,V3 b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
inline V3 operator-(V3 a,V3 b) {
    return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};
}
inline V3 operator+(V3 a,V3 b) {
    return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};
}
inline V3 operator*(V3 a,float s) {
    return {a[0]*s,a[1]*s,a[2]*s};
}
World Encode(const Request& request, const Mesh& mesh);

}  // namespace darkness::lighting::detail
