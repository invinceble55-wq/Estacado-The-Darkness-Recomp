#include "detail.h"
#include <fstream>

namespace darkness::lighting::detail {
namespace {

using RGB = std::array<double,3>;
struct Total {
    RGB sum{};
    uint64_t weight = 0;
    void Add(const RGB& color, unsigned coverage) {
        weight += coverage;
        for (int c=0;c<3;++c) sum[c] += color[c]*coverage;
    }
    Word Color() const {
        if (!weight) return 0;
        Word value=0;
        for (double v : sum)
            value = (value<<8) | Word(std::clamp(std::nearbyint(255.*v/double(weight)),0.,255.));
        return value;
    }
};

// All possible BC endpoint interpolants have denominators 31/63 times
// one, two or three. Reuse conversion to linear light across the archive.
struct GammaTable {
    double values[2][4][190]{};
    GammaTable() {
        for (int green=0;green<2;++green) for (int factor=1;factor<=3;++factor) {
            const int last = factor*(green ? 63 : 31);
            for (int i=0; i<=last;++i) {
                const double x=double(i)/last;
                values[green][factor][i] = x<=.04045 ? x/12.92 : std::pow((x+.055)/1.055,2.4);
            }
        }
    }
};

struct BlockColor {
    RGB colors[4];
    unsigned alpha[8]{};
    uint64_t alphaBits=0;
    Word ids;
    bool opaque;

    BlockColor(Bytes data, bool bc3) {
        if (bc3) {
            alphaBits=Read<uint64_t>(data,0);
            const unsigned a=alpha[0]=data[0], b=alpha[1]=data[1];
            for (unsigned i=1; i<=6; ++i) {
                if (a>b) alpha[i+1]=((7-i)*a+i*b)/7;
                else alpha[i+1]=i<5 ? ((5-i)*a+i*b)/5 : i==5 ? 0 : 255;
            }
            data=data.subspan(8);
        }
        const Word a=Read<uint16_t>(data,0), b=Read<uint16_t>(data,2);
        ids=Read(data,4);
        opaque=bc3 || a>b;
        static const GammaTable table;
        constexpr int shifts[3]={11,5,0};
        for (int c=0; c<3; ++c) {
            const bool green=c==1;
            const Word mask=green?63:31;
            const Word x=(a>>shifts[c])&mask, y=(b>>shifts[c])&mask;
            const auto& lut=table.values[green];
            colors[0][c]=lut[1][x];
            colors[1][c]=lut[1][y];
            colors[2][c]=opaque?lut[3][2*x+y]:lut[2][x+y];
            colors[3][c]=lut[3][x+2*y];
        }
    }
};

void Decode(Atlas& atlas, Material& material, const Image& image, Bytes payload,
            Word width, Word height, bool bc3) {
    const auto fits=[](Word dim, Word side) {
        return dim>=32 && dim%32==0 && std::max(dim,side)%std::min(dim,side)==0;
    };
    // Rectangular maps can span a non-power-of-two number of tiles.
    const bool fine=fits(width,TileSide) && fits(height,TileSide);
    const bool tiled=fine || (fits(width,64) && fits(height,64));
    const Word side=fine ? TileSide : 64u;
    Word w=std::min(side,width), h=std::min(side,height);
    const Word area=width/w*(height/h);
    const size_t blockSize=bc3?16:8;
    std::vector<Total> cells(tiled ? size_t(w)*h : 0);
    Total mean;
    Word low=0, high=0;
    bool binary=true;
    size_t pos=0;
    for (Word y=0; y<height; y+=4) for (Word x=0; x<width; x+=4) {
        BlockColor block(Slice(payload,pos,blockSize),bc3);
        pos+=blockSize;
        for (Word k=0;k<16;++k) {
            const Word id=(block.ids>>(k*2))&3;
            const unsigned alpha=bc3 ? block.alpha[(block.alphaBits>>(16+3*k))&7] :
                                     (!block.opaque && id==3 ? 0 : 255);
            low += alpha<=12;
            high += alpha>=243;
            if (!alpha) continue;
            if (alpha!=255) binary=false;
            mean.Add(block.colors[id],alpha);
            if (tiled) {
                const Word column=(x+(k%4))*w/width, row=(y+k/4)*h/height;
                cells[row*w+column].Add(block.colors[id],alpha);
            }
        }
    }
    if (!mean.weight) return;
    material.average=0x1000000u|mean.Color();
    if (!tiled) return;
    binary = fine && (binary || (std::min(low,high)*20 >= width*height && (low+high)*100 >= 97*width*height));
    if (!binary && std::any_of(cells.begin(),cells.end(),
                                [](const Total& value){return !value.weight;})) {
        // A translucent material is not a binary hole. Try a lower frequency
        // diffuse estimate for the transparent texels, then fall back to its
        // whole-image mean if any of the coarse cells are still empty.
        const Word cw=std::min(64u,w), ch=std::min(64u,h);
        std::vector<Total> coarse(cw*ch);
        for (Word y=0;y<h;++y) for (Word x=0;x<w;++x) {
            const auto& src=cells[y*w+x];
            auto& dst=coarse[(y*ch/h)*cw+x*cw/w];
            dst.weight+=src.weight;
            for (int i=0;i<3;++i) dst.sum[i]+=src.sum[i];
        }
        if (std::any_of(coarse.begin(),coarse.end(),
                        [](const Total& value){return !value.weight;})) return;
        w=cw;
        h=ch;
        cells=std::move(coarse);
    }
    const size_t first=atlas.pixels.size();
    constexpr Word pixels=TileSide*TileSide;
    Require(first+pixels<=MaxWords,"Diffuse tile limit");
    atlas.pixels.resize(first+pixels);
    material.index=Word(first/pixels)+1;
    material.width=image.width;
    material.height=image.height;
    for (Word y=0;y<TileSide;++y) for (Word x=0;x<TileSide;++x) {
        const Total& cell=cells[(y*h/TileSide)*w+x*w/TileSide];
        Word pixel=cell.Color();
        if (binary) {
            const Word uncovered=Word(std::nearbyint((1.-double(cell.weight)/(area*255.))*255.));
            pixel |= uncovered<<24;
            if (uncovered) material.index |= 0x80000000u;
        }
        atlas.pixels[first+y*TileSide+x]=pixel;
    }
}

void ReadMip(const Request& request, Atlas& atlas, const Directory& directory,
             const fs::path& path) {
    if (!fs::is_regular_file(fs::symlink_status(path))) return;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const auto length=file.tellg();
    Require(length>=4 && length<=UINT32_MAX,"Invalid texture container");
    file.seekg(0);
    Word count=0;
    Require(bool(file.read(reinterpret_cast<char*>(&count),4)) && count<=directory.images.size(),
            "Invalid texture count");
    struct Record {Word index,offset;};
    std::vector<Record> records(count+1);
    Require(bool(file.read(reinterpret_cast<char*>(records.data()),count*8ull)),"Short texture table");
    records.back().offset=Word(length);
    for (Word i=0;i<count;++i) {
        const auto [index,pos]=records[i];
        const Word end=records[i+1].offset;
        Require(index<directory.images.size() && pos>=4+8*count && pos<end &&
                end<=Word(length),"Invalid texture offsets");
        const Image& image=directory.images[index];
        const auto it=atlas.colors.find(image.name);
        if (it==atlas.colors.end() || it->second.average || image.version!=768 ||
            image.format!=20480 || image.codec!=2048 || end-pos<44) continue;
        request.Check();
        file.seekg(pos);
        std::array<Word,11> header{};
        Require(bool(file.read(reinterpret_cast<char*>(header.data()),44)), "Short mip header");
        const auto width=header[3], height=header[4], variant=header[7];
        if (!width || !height || width>2048 || height>2048 || width>image.width ||
            height>image.height || (width|height)%4 ||
            uint64_t(width)*image.height!=uint64_t(height)*image.width ||
            (variant!=4 && variant!=0)) continue;
        const Word size=width*height/(variant==4?1:2);
        if (end-pos!=44+size || header!=std::array<Word,11>{768,20480,size+16,
                width,height,2048,0,variant,size,0,16}) continue;
        std::vector<uint8_t> payload(size);
        Require(bool(file.read(reinterpret_cast<char*>(payload.data()),size)), "Short mip payload");
        Decode(atlas,it->second,image,payload,width,height,variant==4);
    }
}
}  // namespace

void LoadTiles(const Request& request, Atlas& atlas) {
    for (const auto& directory : TextureDirectories(request)) {
        for (int mip=0;mip<2;++mip) {
            request.Check();
            ReadMip(request,atlas,directory,request.content/"Textures"/(directory.base+std::to_string(mip)));
        }
    }
    Require(!atlas.pixels.empty(),"No local diffuse material data");
}

}  // namespace darkness::lighting::detail
