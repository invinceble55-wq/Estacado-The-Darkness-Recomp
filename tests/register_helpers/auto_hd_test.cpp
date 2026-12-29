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
  // Alpha-tested textures must not be turned opaque.
  base.data[0] = base.data[1] = 0;
  base.data[4] = 255;
  if (hd::Enhance(base,2,hd2)) return 7;
  std::cout << "Auto HD checks passed\n";
  return 0;
}
