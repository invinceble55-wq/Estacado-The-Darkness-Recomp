#include "detail.h"

namespace darkness::lighting {
bool ValidKey(const std::string& key) noexcept {
    return !key.empty() && key.size()<=63 &&
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string::npos;
}

namespace detail {
namespace {
struct Record {
    Bytes bytes;
    Word count;
};

// Only the first BSP model is already in world coordinates.
Record Array(const Source& src,size_t at,std::string_view name,Word stride,
             Word revision=UINT32_MAX) {
    const Bytes row=src.Recorded(at,48);
    const auto label=Text(row.first(24));
    const auto offset=Read(row,32), size=Read(row,36), count=Read(row,40);
    Require(label.substr(0,label.find('\0'))==name && count && size &&
            (!stride || size==uint64_t(count)*stride) &&
            (revision==UINT32_MAX || Read(row,44)==revision), "Unsupported BSP layout");
    return {src.Recorded(offset,size),count};
}

struct Surface {
    std::string name;
    size_t start;
    bool draw;
    const Material* material = nullptr;
};

std::vector<Surface> Surfaces(const Request& request,const Source& src,Atlas& atlas) {
    const auto [data,count]=Array(src,816,"SURFACES",0,0);
    Require(count<=65536 && data.size()<=32*MiB, "Surface directory limit");
    // Invisible boundaries and modeling helpers cannot cast shadows.
    constexpr std::string_view hidden[]{"*playerphysical","*ai_offlimits","*userportal",
                                       "*air","*nodraw","*csg-result","*nooverlap","skyair"};
    std::vector<Surface> out;
    bool pair=false;
    for (size_t i=0;i+10<data.size();++i) {
        if (data[i]!=2 || data[i+1]!=2) continue;
        const Word n=Read(data,i+6);
        if (!n || n>20) continue;
        const size_t pos=i+10, end=pos+((n+3)&~3u);
        if (end>=data.size() || data[end]!=0) continue;
        const auto name=Text(Slice(data,pos,n));
        if (name.find_first_not_of(' ')==std::string_view::npos ||
            std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c>126;}) ||
            Text(Slice(data,pos+n,end-pos-n)).find_first_not_of(' ')!=std::string_view::npos) continue;
        const auto canonical=Lower(name);
        const bool layered=(data[i+3]&0x20)!=0;
        if (pair) {
            Require(!layered && out.back().name==canonical, "Invalid layered surface");
            pair=false;
        } else {
            Require((!out.empty() || i==0) && out.size()<count, "Ambiguous surface directory");
            const bool draw=std::find(std::begin(hidden),std::end(hidden),canonical)==std::end(hidden);
            out.push_back({canonical,i,draw});
            pair=layered;
        }
        i+=9;
    }
    Require(!pair && out.size()==count, "Incomplete surface directory");
    for (size_t i=0; i<out.size(); ++i) {
        auto& surface=out[i];
        const size_t end=i+1<count ? out[i+1].start : data.size();
        const auto bytes=Lower(Text(Slice(data,surface.start,end-surface.start)));
        const std::string key=surface.name+"_c";
        Word length=Word(key.size());
        const auto tag=std::string(reinterpret_cast<const char*>(&length),4)+key;
        if (bytes.find(tag)!=std::string::npos)
            surface.material=&atlas.colors.try_emplace(key).first->second;
    }
    LoadTiles(request,atlas);
    return out;
}

Projection UV(Bytes mappings, Word mapping, const Material* material) {
    Projection result{};
    if (!material || !material->index) return result;
    const auto plane=Read<std::array<float,8>>(mappings,size_t(mapping)*32);
    for (int row=0; row<2; ++row) {
        auto at=plane.data()+4*row;
        const double d=double(at[0])*at[0]+double(at[1])*at[1]+double(at[2])*at[2];
        if (!(std::isfinite(d) && d>1e-10 && std::isfinite(at[3]))) return {};
        const double size=row==0 ? material->width : material->height;
        for (int i=0;i<4;++i) {
            double value=i<3 ? at[i]/d/size : at[i]/size;
            if (i==3) value-=std::floor(value);
            result[1+4*row+i]=std::bit_cast<Word>(float(value));
        }
    }
    result[0]=material->index;
    return result;
}

std::vector<Light> Lights(const Source& src) {
    std::vector<Light> result;
    for (size_t pos=528;pos+48<=src.bytes.size() && pos<MiB;pos+=48) {
        const auto label=Text(Slice(src.bytes,pos,24));
        const auto name=label.substr(0,label.find('\0'));
        if (name=="BSPMODEL") break;
        if (name!="LIGHTS" || !Read(src.bytes,pos+40)) continue;
        const auto [records,count]=Array(src,pos,name,120,256);
        Require(count<=65535,"Light count limit");
        for (size_t i=0;i<count;++i) {
            if (Read(records,120*i)) continue;
            const auto row=Read<std::array<float,30>>(records,120*i);
            Light l{row[13],row[14],row[15],row[20],row[17],row[18],row[19],row[16]};
            for (float value : l) Require(std::isfinite(value), "Invalid light");
            Require(l[3]>0 && l[4]>=0 && l[5]>=0 && l[6]>=0 && l[7]==1,"Invalid light range");
            // Match the world-lighting exposure used by the renderer.
            // Keep the attenuation radius and the original assets untouched.
            for (int c=4;c<=6;++c) {
                l[c]*=8.f;
                Require(std::isfinite(l[c]),"Invalid light intensity");
            }
            result.push_back(l);
        }
        break;
    }
    return result;
}

Mesh Geometry(const Request& request,const Source& src) {
    const auto planes=Array(src,336,"PLANES",16);
    const auto vertices=Array(src,384,"VERTICES",12);
    const auto indices=Array(src,432,"VERTEXINDICES",4);
    const auto faces=Array(src,480,"FACES",32,515);
    const auto mappings=Array(src,768,"MAPPINGS",32,0);
    Require(faces.count<=1048576,"Face count limit");
    Atlas atlas;
    const auto surfaces=Surfaces(request,src,atlas);
    Mesh result;
    result.surfaces=Word(surfaces.size());
    result.atlas=std::move(atlas.pixels);
    result.emitters=Lights(src);
    for (Word i=0;i<faces.count;++i) {
        if (!(i&4095)) request.Check();
        const auto row=Read<std::array<Word,8>>(faces.bytes,32ull*i);
        const auto first=row[1]&0xffffff, n=row[1]>>24, surface=row[3]&0xffff;
        Require(n>=3 && n<=64 && first+n<=indices.count && surface<surfaces.size() &&
                row[4]<planes.count && row[2]<mappings.count, "Invalid face reference");
        const auto& s=surfaces[surface];
        if (!s.draw) continue;
        const auto plane=Read<std::array<float,4>>(planes.bytes,16ull*row[4]);
        const auto point=[&](Word v) {
            Word index=Read(indices.bytes,4ull*(first+v));
            Require(index<vertices.count,"Invalid vertex index");
            V3 p=Read<V3>(vertices.bytes,12ull*index);
            for (float x : p) Require(std::abs(x)<1.e7f,"Unsupported vertex");
            Require(std::abs(Dot(p,{plane[0],plane[1],plane[2]})+plane[3])<=.1f,
                    "Nonplanar BSP face");
            return p;
        };
        auto a=point(0), u=point(1)-a;
        const auto uv=UV(mappings.bytes,row[2],s.material);
        for (Word j=2;j<n;++j) {
            const V3 v=point(j)-a, cross=Cross(u,v);
            if (Dot(cross,cross)>1.e-8f) {
                Require(result.faces.size()<1048576,"Triangle count limit");
                result.faces.push_back({a,u,v,s.material?s.material->average:0u,uv});
            }
            u=v;
        }
    }
    Require(!result.faces.empty(),"Missing visible surfaces");
    return result;
}
}  // namespace
}  // namespace detail

World BuildWorld(const std::filesystem::path& root, const std::string& key,
                 const std::atomic<uint64_t>& generation,uint64_t requested) {
    detail::Require(ValidKey(key),"Invalid world name");
    detail::Request request{root/"Content",generation,requested};
    request.Check();
    auto mesh=detail::Geometry(request,detail::LoadBsp(request,key));
    request.Check();
    return detail::Encode(request,mesh);
}

}  // namespace darkness::lighting
