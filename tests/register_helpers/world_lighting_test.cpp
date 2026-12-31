#include "../../runtime/lighting/detail.h"
#include "../../runtime/lighting/stream.h"
#include "../../runtime/runtime_world_cache.h"
#include "../../external/ReXGlue/include/rex/graphics/vulkan/transfer_samples.h"
#include <iostream>

namespace {
using namespace darkness::lighting;
using namespace darkness::lighting::detail;
std::atomic<unsigned> retired{0}, uploaded{0};
uint32_t PublishTest(const uint32_t* data, uint32_t size) {
    if (!data && !size) ++retired;
    else ++uploaded;
    return 1;
}
bool TestTree() {
    Mesh m;
    m.atlas.resize(TileSide*TileSide,0x00331122);
    m.emitters.push_back({0,0,2,16,1,1,1,1});
    m.emitters.push_back({0,0,2,16,2,2,2,1});
    for (int i=0;i<513;++i) {
        Projection uv{};
        uv[0]=1;
        m.faces.push_back({{float(i%8),float(i%5),0},{1,0,0},{0,1,0},0x1001122u,uv});
    }
    std::atomic<uint64_t> generation{5};
    Request request{{},generation,5};
    const auto w=Encode(request,m);
    auto& s=w.words;
    if (s[0]!=0x39485642 || w.mapped!=513 || s[2]!=513 || s[3]!=2 || w.tiles!=1) return false;
    const Word n=s[1], triangles=s[2];
    const auto order=4+8*n+11*triangles+16;
    if (order+8*n+1+9*triangles+TileSide*TileSide!=s.size()) return false;
    for (Word i=0;i<triangles;++i)
        if (s[4+8*n+9*triangles+i]!=0x10002u) return false;
    for (Word j=0;j<8;++j) {
        const Word* ids=s.data()+order+j*n;
        std::vector<bool> visited(n),covered(triangles);
        if (ids[0]!=0) return false;
        for (Word k=0;k<n;++k) {
            Word i=ids[k];
            if (i>=n || visited[i]) return false;
            visited[i]=true;
            const auto skip=[&](Word p){return s[4+8*p+3];};
            const auto leaf=s[4+8*i+7];
            if (skip(i)<=i || skip(i)>n || skip(i)-i>n-k) return false;
            if (leaf) {
                const Word start=leaf>>4, len=leaf&15u;
                if (!len || len>8 || len+start>triangles || skip(i)!=i+1) return false;
                for (Word t=start;t<start+len;++t) {
                    if (covered[t]) return false;
                    covered[t]=true;
                }
            } else {
                if (i+1>=n || k+1>=n) return false;
                const auto a=i+1,b=skip(a),first=ids[k+1];
                if (b>=n || skip(b)!=skip(i) || (first!=a && first!=b)) return false;
                const auto next=k+1+skip(first)-first;
                if (next>=n || ids[next]!=(first==a ? b : a)) return false;
            }
        }
        if (std::find(covered.begin(),covered.end(),false)!=covered.end()) return false;
    }
    generation=6;
    try { (void)Encode(request,m); return false; } catch (const std::runtime_error&) {}
    return true;
}
}  // namespace

int main() {
    if (!TestTree()) return 1;
    std::string key="old";
    if (!RuntimeWorldChange("D:\\Content\\Xdf\\NY1_Consite_Common.XDF",key) ||
        key!="ny1_consite" || !ValidKey(key)) return 2;
    if (RuntimeWorldChange("d:/content/xdf/../bad_common.xdf",key) ||
        ValidKey("../bad") || ValidKey(std::string(64,'x'))) return 3;
    if (!RuntimeWorldChange("d:/content/xdf/test_load.xdf",key) || !key.empty()) return 4;
    Source source{{0,1,2,3,4,5},{{0,2},{3,6}}};
    if (source.Recorded(3,3)[1]!=4) return 5;
    try {source.Recorded(1,3);return 6;} catch (const std::runtime_error&) {}
    try {source.Recorded(SIZE_MAX,2);return 7;} catch (const std::runtime_error&) {}
    Stream session;
    for (unsigned i=1;i<=8;++i) {
        session.Start("missing-world-test-directory",PublishTest);
        session.Opened("d:/content/xdf/map_common.xdf");
        session.Opened("d:/content/xdf/map_common.xdf");
        session.Opened("d:/content/xdf/irrelevant.xdf");
        session.Opened("d:/content/xdf/guiprecache.xdf");
        session.Stop();
        if (retired!=3*i || uploaded) return 8;
    }
    using rex::graphics::vulkan::TransferSampleCounts;
    const auto query=[](unsigned mask){ return mask; };
    if (TransferSampleCounts(5,7,1,std::array{7,5},query)!=5 ||
        TransferSampleCounts(5,7,1,std::array{7,3},query)!=1 ||
        TransferSampleCounts(7,7,1,std::array<int,0>{},query)!=1) return 9;
    std::cout<<"Lighting hierarchy, cancellation, map transitions and sample coverage passed\n";
}
