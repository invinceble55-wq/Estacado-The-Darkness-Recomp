#include <rex/graphics/pipeline/texture/auto_hd.h>
#include <rex/graphics/pipeline/texture/texture_pack.h>
#include <iostream>

namespace hd = rex::graphics::auto_hd;
using rex::graphics::texture_pack::DdsImage;
int main() {
  if (hd::Eligible(128, 192, 8) || hd::Eligible(128,128,1) ||
      hd::Scale(4,1024,512) != 2 || hd::Scale(4,512,512) != 4) return 1;
  DdsImage base, hd2, hd4;
  base.width = 128;
  base.height = 64;
  base.dxgi_format = 71;
  base.mip_levels = 8;
  for (int i=0; i<8; ++i) {
    base.mip_offsets.push_back(base.data.size());
    unsigned rows = std::max(1u,16u >> i);
    unsigned bytes = std::max(1u,32u >> i)*8;
    base.mip_rows.push_back(rows);
    base.mip_row_bytes.push_back(bytes);
    base.data.resize(base.data.size()+bytes*rows,0);
  }
  // A diagonal stair edge. Both output resolutions must preserve the
  // entire source mip chain and opaque pixels, with no seams on flat areas.
  for (unsigned y=0; y<16; ++y) {
    for (unsigned x=0; x<32; ++x) {
      size_t offset = y*256+x*8;
      base.data[offset] = base.data[offset+1] = 255;
      for (int row=0; row<4; ++row)
        base.data[offset+4+row] = x>y ? 0 : x<y ? 85 : uint8_t((1<<(row*2))-1) & 85;
    }
  }
  if (!hd::Enhance(base,2,hd2) || !hd::Enhance(base,4,hd4)) return 2;
  for (const DdsImage* result : {&hd2,&hd4}) {
    if (result->height*2 != result->width ||
        !std::equal(base.data.rbegin(),base.data.rend(),result->data.rbegin())) return 3;
    std::vector<hd::Pixel> decoded;
    if (!hd::Decode(result->data.data(),result->width,result->height,decoded)) return 4;
    if (decoded.back().Y()!=255 || decoded[decoded.size()-result->width].Y()!=0) return 5;
  }
  if (hd2.mip_levels != 9 || hd4.mip_levels != 10 || hd4.width != 512 ||
      !std::equal(hd2.data.rbegin(),hd2.data.rend(),hd4.data.rbegin())) return 6;
  // The Detail path is deterministic, never changes distant levels, and
  // leaves the legacy path untouched. Verify the extra contrast on a ramp.
  {
    std::vector<hd::Pixel> flat(128*64,{82,82,82}), before;
    hd::Refine(flat,128,64,105);
    for (auto p : flat) if (p.r!=82 || p.g!=82 || p.b!=82) return 8;
    for (int y=0;y<64;++y) for(int x=0;x<128;++x){
      const int level = 75 + (x*7+y*5)%67;
      flat[y*128+x]={level,level,level};
    }
    before=flat;
    hd::Refine(flat,128,64,105);
    int changed=0;
    for (size_t i=0;i<flat.size();++i) {
      if (flat[i].r!=flat[i].g || flat[i].g!=flat[i].b ||
          std::abs(flat[i].r-before[i].r)>12) return 9;
      if (flat[i].r!=before[i].r) ++changed;
    }
    if (changed<100) return 10;
    DdsImage detail,repeat,texture=base;
    hd::Encode(before,128,64,texture.data.data());
    if (!hd::Enhance(texture,4,detail,true) || !hd::Enhance(texture,4,repeat,true) ||
        detail.data!=repeat.data || detail.mip_levels!=10 || detail.width!=512 ||
        !std::equal(texture.data.begin()+texture.mip_offsets[1],texture.data.end(),
                    detail.data.begin()+detail.mip_offsets[3])) return 11;
    DdsImage rgba=texture;
    rgba.dxgi_format=77;
    rgba.data.assign(texture.data.size()*2,0);
    for (size_t m=0;m<rgba.mip_levels;++m) {
      rgba.mip_offsets[m]*=2;
      rgba.mip_row_bytes[m]*=2;
    }
    for (size_t i=0;i<texture.data.size();i+=8) {
      rgba.data[i*2]=255;
      std::memcpy(&rgba.data[i*2+8],&texture.data[i],8);
    }
    if (hd::Enhance(rgba,4,detail) || !hd::Enhance(rgba,4,detail,true) ||
        detail.dxgi_format!=77 || detail.data.size()!=repeat.data.size()*2) return 12;
    for (size_t i=0; i<detail.mip_offsets[3];i+=16) {
      if (!hd::OpaqueAlpha(&detail.data[i])) return 13;
    }
    rgba.data[2]=1;
    if (hd::Enhance(rgba,4,detail,true)) return 14;
    rgba.data[1]=255;
    rgba.data[2]=6;
    if (hd::Enhance(rgba,2,detail,true)) return 15;
    rgba.data[2]=7;
    if (!hd::Enhance(rgba,2,detail,true)) return 16;
    rgba.mip_offsets[0]=1;
    if (hd::Enhance(rgba,2,detail,true)) return 17;
  }
  {
    auto corrupt=base;
    corrupt.mip_offsets.back()+=1;
    if (hd::Enhance(corrupt,4,hd2,true)) return 18;
    corrupt=base;
    corrupt.data.pop_back();
    if (hd::Enhance(corrupt,2,hd2)) return 19;
    if (hd::Enhance(base,4,base,true)) return 20;
    corrupt=base;
    corrupt.mip_rows[2]=0;
    if (hd::Enhance(corrupt,4,hd2,true)) return 21;
  }
  // Alpha-tested textures must not be turned opaque.
  base.data[0] = base.data[1] = 0;
  // Alternating flecks get interpolation only. A coherent edge still
  // uses the network. No mode may enhance an obvious tangent-space map.
  {
    std::vector<hd::Pixel> flecks(64*64);
    for (unsigned y=0;y<64;++y) for (unsigned x=0;x<64;++x) {
      int v=((x^y)&1)?168:88;
      flecks[y*64+x]={v,v,v};
    }
    auto fine=hd::Double(flecks,64,64);
    hd::Refine(flecks,64,64,57);
    for (unsigned y=2;y<62;++y) for (unsigned x=2;x<62;++x) {
      if (flecks[y*64+x].Y()!=(((x^y)&1)?168:88)) return 19;
      if (fine[y*2*128+x*2].Y()!=(((x^y)&1)?138:118)) return 20;
    }
    if (hd::EdgeGain(0,400)!=0 || hd::EdgeGain(1020,765)<64) return 21;
    DdsImage normals=base, rejected;
    std::vector<hd::Pixel> blue(128*64,{128,128,255});
    hd::Encode(blue,128,64,normals.data.data());
    if (hd::Enhance(normals,2,rejected) || hd::Enhance(normals,4,rejected) ||
        hd::Enhance(normals,4,rejected,true)) return 22;
  }
  base.data[4] = 255;
  if (hd::Enhance(base,2,hd2) || hd::Enhance(base,4,hd2,true)) return 7;
  std::cout << "Auto HD checks passed\n";
  return 0;
}
