// The software tree and linear DXR input must describe the same draws.
#include "world_skin_frame.h"
#include "world_skin_upload.h"

#include <array>
#include <limits>

namespace gpu = rex::graphics;
namespace skin = gpu::d3d12::world_skin;
using gpu::d3d12::skin_uv::Face;

int main() {
    constexpr uint64_t frame = (1ull << 37) | 17;
    constexpr uint64_t gen = 7;
    constexpr uint64_t program = 0x462693d95de12ac6ull;
    static_assert(skin::kPageBytes == (10u << 20));
    static_assert(skin::kSlots == 8);
    if (skin::Layout(128, 128, false, skin::kSlots)) return 1;
    gpu::temporal_aa::Camera cam{};
    cam.valid = true;
    const std::array<Face, 1> uv{{{{0,0}, {1,0}, {0,1}}}};
    skin::Frame capture;
    std::vector<uint32_t> words;
    for (bool dxr : {false, true}) {
        for (unsigned i=0; i<skin::kSlots; ++i) {
            const double x=100.0*(skin::kSlots-i);
            const std::array<skin::Triangle, 1> tri{{{{x,0,0}, {x+1,0,0}, {x,1,0}}}};
            if (!capture.Add(gen,frame,cam,tri,3,0)) return 2;
            const auto tag=skin::Layout(128,128,i%2==1,i);
            if (!tag || skin::Slot(tag)!=i) return 3;
            const auto tint=skin::DiffuseTint(program,tag,{.25f,.5f,1.f});
            if (tint[0]!=tag || !capture.Attach(gen,frame,i,program,uv,tag,tint)) return 4;
            if (capture.Attach(gen,frame,i,program,uv,tag,tint)) return 5;
        }
        skin::MaterialOrder order;
        if (capture.Consume(gen,frame,cam,words,&order,dxr)!=skin::kSlots ||
            !order.valid || order.mapped!=skin::kSlots ||
            !skin::ValidUpload(frame,words,false,dxr)) return 6;
        if (dxr != (words[2]==0) || (dxr && order.moved)) return 7;
        if (skin::ValidUpload(frame+1,words,false,dxr)) return 8;
        if (dxr && skin::ValidUpload(frame,words,false,false)) return 9;
        const std::array<skin::Emitter,2> lights{{{100,0,0,5},{800,0,0,5}}};
        skin::DrawLights lists;
        if (!skin::AppendMaterials(frame,words,order,lights,lists,dxr) ||
            !skin::ValidUpload(frame,words,true,dxr)) return 10;
        const size_t base=4+8*words[2];
        const size_t tints=base+17*words[3];
        const size_t ids=tints+4*skin::kSlots;
        for (unsigned i=0; i<skin::kSlots; ++i) {
            const unsigned src=words[base+10*i+9];
            const unsigned tag=words[base+10*words[3]+7*i];
            if (src>=skin::kSlots || skin::Slot(tag)!=src ||
                (tag&0xffffu)!=src+1 ||
                (tag&0xffff0000u)!=words[tints+4*src]) return 11;
            const unsigned index=ids+(1+skin::kLightLimit)*src;
            const unsigned want=src==0 ? 2u : src==7 ? 1u : 0u;
            if (words[index]!=(want ? 1u : 0u) ||
                (want && words[index+1]!=want)) return 12;
        }
        words.pop_back();
        if (skin::ValidUpload(frame,words,true,dxr)) return 13;
        if (capture.Consume(gen,frame,cam,words,&order,dxr) || !words.empty()) return 14;
    }
    const std::array<skin::Triangle,1> invalid{{{{0,0,0},{1,0,0},
        {0,std::numeric_limits<double>::quiet_NaN(),0}}}};
    if (skin::Tree::PackLinear(frame,invalid,words) || !words.empty()) return 15;
    const std::array<skin::Triangle,1> tri{{{{0,0,0},{1,0,0},{0,1,0}}}};
    if (!capture.Add(gen,frame,cam,tri,3,0) ||
        capture.Consume(gen+1,frame,cam,words) || capture.Pending()) return 16;
    return 0;
}
