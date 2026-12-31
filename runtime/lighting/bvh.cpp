#include "detail.h"
#include <numeric>
#include <cfloat>

namespace darkness::lighting::detail {
namespace {
struct Box {
    V3 lo{FLT_MAX,FLT_MAX,FLT_MAX}, hi{-FLT_MAX,-FLT_MAX,-FLT_MAX};
    void Add(V3 p) {
        for (int axis=0;axis<3;++axis) {
            lo[axis]=std::min(lo[axis],p[axis]);
            hi[axis]=std::max(hi[axis],p[axis]);
        }
    }
    void Grow(const Box& other) {
        if (other.lo[0]<=other.hi[0]) { Add(other.lo); Add(other.hi); }
    }
    V3 Center() const {return (hi+lo)*.5f;}
    float Area() const {
        V3 d=hi-lo;
        return d[0]*d[1]+d[1]*d[2]+d[0]*d[2];
    }
};

struct Node { V3 lo; Word next; V3 hi; Word leaf; };
static_assert(sizeof(Node)==32);
struct Primitive { Box box; V3 center; };

class Tree {
    using Range = std::span<Word>;
    const Request& request_;
    std::vector<Primitive> primitives_;

    // Binned surface-area partitioning. Limit unbalanced splits so even
    // coincident or extremely distant surfaces have bounded recursion.
    size_t Split(Range ids,const Box& centers) {
        constexpr unsigned bins=24;
        const auto width=centers.hi-centers.lo;
        const auto bin=[&](Word id,int axis) {
            const float delta=primitives_[id].center[axis]-centers.lo[axis];
            return std::min(bins-1,unsigned((delta/width[axis])*bins));
        };
        float best=FLT_MAX;
        int selected=-1;
        unsigned edge=0;
        if (ids.size()>=16) {
            const size_t guard=std::max<size_t>(1,ids.size()/8);
            for (int axis=0;axis<3;++axis) {
                if (width[axis]<1.e-6f) continue;
                std::array<Box,bins> bounds;
                std::array<unsigned,bins> counts{};
                for (Word id : ids) {
                    const auto index=bin(id,axis);
                    ++counts[index];
                    bounds[index].Grow(primitives_[id].box);
                }
                std::array<Box,bins> suffix;
                suffix[bins-1]=bounds.back();
                for (int i=bins-2;i>=0;--i) {
                    suffix[i]=suffix[i+1];
                    suffix[i].Grow(bounds[i]);
                }
                Box prefix;
                size_t left=0;
                for (unsigned i=0;i<bins-1;++i) {
                    left+=counts[i];
                    prefix.Grow(bounds[i]);
                    const size_t right=ids.size()-left;
                    if (left<guard || right<guard) continue;
                    const float cost=prefix.Area()*float(left)+suffix[i+1].Area()*float(right);
                    if (cost<best) { selected=axis; edge=i; best=cost; }
                }
            }
        }
        if (selected>=0) {
            const auto mid=std::partition(ids.begin(),ids.end(),[&](Word id){
                return bin(id,selected)<=edge;
            });
            return size_t(mid-ids.begin());
        }
        const int axis=int(std::max_element(width.begin(),width.end())-width.begin());
        std::nth_element(ids.begin(),ids.begin()+ids.size()/2,ids.end(),[&](Word a,Word b) {
            const auto x=primitives_[a].center[axis], y=primitives_[b].center[axis];
            return x==y ? a<b : x<y;
        });
        return ids.size()/2;
    }

    void Build(Range ids) {
        const size_t index=nodes.size();
        if (!(index&1023)) request_.Check();
        nodes.emplace_back();
        Box bounds,centers;
        for (Word id:ids) {
            bounds.Grow(primitives_[id].box);
            centers.Add(primitives_[id].center);
        }
        Word leaf=0;
        if (ids.size()<=8) {
            leaf=(Word(ids.data()-order.data())<<4)|Word(ids.size());
        } else {
            const size_t half=Split(ids,centers);
            Require(half && half<ids.size(),"Invalid tree partition");
            Build(ids.first(half));
            Build(ids.subspan(half));
        }
        constexpr V3 margin{.01f,.01f,.01f};
        nodes[index]={bounds.lo-margin,Word(nodes.size()),bounds.hi+margin,leaf};
    }
public:
    std::vector<Node> nodes;
    std::vector<Word> order;
    Tree(const Request& request,const Mesh& mesh):request_(request) {
        order.resize(mesh.faces.size());
        std::iota(order.begin(),order.end(),0u);
        primitives_.reserve(order.size());
        for (const auto& face:mesh.faces) {
            Box box;
            box.Add(face.origin);
            box.Add(face.origin+face.u);
            box.Add(face.origin+face.v);
            primitives_.push_back({box,box.Center()});
        }
        nodes.reserve(order.size()/2);
        Build(order);
    }

    void Visit(std::vector<Word>& output,Word octant,Word i=0) const {
        output.push_back(i);
        if (nodes[i].leaf) return;
        const Word left=i+1, right=nodes[left].next;
        const auto mid=[&](Word node){return (nodes[node].lo+nodes[node].hi)*.5f;};
        const auto delta=mid(right)-mid(left);
        int axis=0;
        for (int j=1;j<3;++j) if (std::abs(delta[j])>std::abs(delta[axis])) axis=j;
        const bool reverse=(delta[axis]<0.f)!=bool((octant>>axis)&1);
        Visit(output,octant,reverse?right:left);
        Visit(output,octant,reverse?left:right);
    }
};

// The full lighting pass evaluates all eligible emitters. Keep a two-light
// estimate for surfaces with no diffuse map and the distant fallback.
Word LightPair(const Face& face,const std::vector<Light>& lights) {
    const V3 center=face.origin+(face.u+face.v)*(1.f/3.f);
    const V3 n=Cross(face.u,face.v);
    float first=0,second=0;
    Word a=0,b=0;
    for (Word i=0;i<lights.size();++i) {
        const auto& l=lights[i];
        const V3 d=V3{l[0],l[1],l[2]}-center;
        const float sq=Dot(d,d);
        if (!(sq<l[3]*l[3])) continue;
        const float r=std::sqrt(sq), falloff=1.f-r/l[3];
        const float luminance=l[4]*.2126f+l[5]*.7152f+l[6]*.0722f;
        const float score=falloff*falloff*luminance*std::abs(Dot(d,n))/std::max(.001f,r);
        if (score>first) { second=first; b=a; first=score; a=i+1; }
        else if (score>second) { second=score; b=i+1; }
    }
    return a | (b<<16);
}
}  // namespace

World Encode(const Request& request,const Mesh& mesh) {
    Tree tree(request,mesh);
    World world;
    world.surfaces=mesh.surfaces;
    world.tiles=Word(mesh.atlas.size()/(TileSide*TileSide));
    const size_t count=5+16*tree.nodes.size()+20*tree.order.size()+
                       8*mesh.emitters.size()+mesh.atlas.size();
    Require(count<=MaxWords,"Scene exceeds the renderer budget");
    auto& output=world.words;
    output.reserve(count);
    output.insert(output.end(),{0x39485642u,Word(tree.nodes.size()),Word(tree.order.size()),
                                Word(mesh.emitters.size())});
    auto append=[&](const auto& object) {
        static_assert(sizeof(object)%4==0);
        const auto pos=output.size();
        output.resize(pos+sizeof(object)/4);
        std::memcpy(output.data()+pos,&object,sizeof(object));
    };
    for (const auto& node:tree.nodes) append(node);
    for (Word i:tree.order) {
        const auto& face=mesh.faces[i];
        append(face.origin); append(face.u); append(face.v);
    }
    size_t checked=0;
    for (Word i:tree.order) {
        if (!(checked++&1023)) request.Check();
        output.push_back(LightPair(mesh.faces[i],mesh.emitters));
    }
    for (const auto& light:mesh.emitters) append(light);
    for (Word i:tree.order) output.push_back(mesh.faces[i].color);
    for (Word octant=0;octant<8;++octant) tree.Visit(output,octant);
    output.push_back(world.tiles);
    for (Word i:tree.order) {
        const auto& uv=mesh.faces[i].uv;
        world.mapped+=uv[0]!=0;
        world.masked+=uv[0]>>31;
        append(uv);
    }
    output.insert(output.end(),mesh.atlas.begin(),mesh.atlas.end());
    Require(output.size()==count && world.mapped>0,"Invalid local world data");
    return world;
}
}  // namespace darkness::lighting::detail
