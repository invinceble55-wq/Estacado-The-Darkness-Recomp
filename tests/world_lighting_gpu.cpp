// Direct3D 12 smoke test for the actual embedded program. No title files
// or desktop window required. Use a known surface, a light, a second surface
// behind the camera, and one moving triangle with a synthetic BC1 texture.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <cstring>
#include <charconv>
#include <cmath>
#include "world_lighting_params.h"
#include "world_scene.h"
#include "world_skin_layout.h"
#include "world_skin_lights.h"
#include "ray_main_cs.h"
#include "ray_world_cs.h"
#include "ray_world_dxr_cs.h"
#include "world_dxr.h"
#include "../external/ReXGlue/include/rex/graphics/d3d12/world_lighting_history.h"
using rex::graphics::d3d12::WorldDxr;
using rex::graphics::d3d12::WorldLightingParams;
using rex::graphics::d3d12::kWorldLightingWords;

using Microsoft::WRL::ComPtr;
using Words = std::vector<uint32_t>;
using Color = std::array<float,4>;
enum class Plane { Front, Wall, Floor };

static void Check(HRESULT hr) {
    if (FAILED(hr)) {
        std::fprintf(stderr,"HRESULT %08lx\n",hr);
        throw std::runtime_error("D3D12 call failed");
    }
}
static void Require(bool test, const char* message) {
    if (!test) throw std::runtime_error(message);
}
static uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
static void Append(Words& words,std::initializer_list<float> values) {
    for (float x:values) words.push_back(Bits(x));
}

static Words Scene(bool back, bool cutout=false) {
    const unsigned n=back?2u:1u;
    Words w{0x39485642u,1,n,1};
    Append(w,{-120,-120,back?-20.f:20.f}); w.push_back(1);
    Append(w,{200,200,20}); w.push_back(n);
    Append(w,{-120,-120,20,320,0,0,0,320,0});
    if (back) Append(w,{-120,-120,-20,320,0,0,0,320,0});
    w.insert(w.end(),n,1); // emitter ids
    Append(w,{12,0,0,80,1,1,1,0});
    w.insert(w.end(),n,0); // no fallback albedo
    w.insert(w.end(),8,0); // octant orders
    w.push_back(n);
    for (unsigned i=1;i<=n;++i) {
        w.push_back(cutout && i==1 ? 0x80000001u : i);
        w.insert(w.end(),8,0);
    }
    w.insert(w.end(),65536,cutout ? 0xffff0000u : 0x00ff0000u);
    if (back) w.insert(w.end(),65536,0x00ff00ffu);
    Require(rex::graphics::d3d12::PrepareWorld(w),"Synthetic BVH rejected");
    return w;
}

static Words Moving(int kind,bool dxr) {
    Words w{77,0,dxr ? 0u : 1u,1};
    float x=(kind==1 || kind==2)?4.f:-8.f;
    if (!dxr) {
        Append(w,{x,-8,10}); w.push_back(1);
        Append(w,{x+24,16,10}); w.push_back(1);
    }
    Append(w,{x,-8,10,x+24,-8,10,x,16,10}); w.push_back(0);
    using namespace rex::graphics::d3d12::world_skin;
    // Exercise the final draw slot: an accidental two-slot mask, wrong
    // tint offset or stale light-list layout must fail the material test.
    constexpr uint32_t slot=kSlots-1;
    constexpr uint32_t layout=kTag|(slot<<25)|0x00110000; // BC1, 128 by 128
    static_assert(Slot(layout)==slot);
    w.push_back(layout|1); w.insert(w.end(),6,0);
    w.insert(w.end(),slot*4,0);
    w.push_back(layout); Append(w,{1,1,1});
    w.insert(w.end(),slot*(1+kLightLimit),0);
    w.push_back(1); w.push_back(1); // one in-range light
    w.resize(kPageBytes/4);
    w[(kGeometryBytes+slot*kSlotBytes)/4]=kind==4 ? 0x0004 : 0xe007; // half/full green, swapped bytes
    return w;
}

struct Fixture {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> cmd;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pipeline;
    ComPtr<ID3D12DescriptorHeap> heap;
    ComPtr<ID3D12Fence> fence;
    UINT pitch=0;
    UINT64 id=0;

    const bool dxr;
    explicit Fixture(bool warp, bool hardware, int index) : dxr(hardware) {
        ComPtr<IDXGIAdapter> adapter;
        if (warp || index >= 0) {
            ComPtr<IDXGIFactory4> factory;
            Check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
            if (warp) Check(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)));
            else Check(factory->EnumAdapters(static_cast<UINT>(index), adapter.GetAddressOf()));
            DXGI_ADAPTER_DESC desc{};
            Check(adapter->GetDesc(&desc));
            std::printf("Adapter %d vendor=%04x device=%04x\n",index,desc.VendorId,desc.DeviceId);
        }
        Check(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)));
        D3D12_COMMAND_QUEUE_DESC q{};
        Check(device->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
        Check(device->CreateCommandAllocator(q.Type,IID_PPV_ARGS(&allocator)));
        Check(device->CreateCommandList(0,q.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&cmd)));
        Check(cmd->Close());
        if (dxr) Require(WorldDxr::Supported(device.Get(),cmd.Get()),"Device requires DXR 1.1");
        Check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,8,
            D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
        Check(device->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
        pitch=device->GetDescriptorHandleIncrementSize(hd.Type);
        D3D12_ROOT_PARAMETER param[9]{};
        param[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        param[0].Constants={0,0,kWorldLightingWords};
        D3D12_DESCRIPTOR_RANGE ranges[8]{};
        for (UINT i=0;i<(dxr?8u:7u);++i) {
            ranges[i]={i==5 ? D3D12_DESCRIPTOR_RANGE_TYPE_UAV : D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
                       1,i==5 ? 0u : i==7 ? 5u : i,0,0};
            param[i+1].DescriptorTable={1,&ranges[i]};
        }
        D3D12_ROOT_SIGNATURE_DESC rs{dxr?9u:8u,param};
        ComPtr<ID3DBlob> blob,error;
        Check(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error));
        Check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};
        ps.pRootSignature=root.Get();
        if (dxr) ps.CS={ray_world_dxr_cs,sizeof(ray_world_dxr_cs)};
        else ps.CS={ray_world_cs,sizeof(ray_world_cs)};
        Check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)));
    }
    ComPtr<ID3D12Resource> Resource(UINT width,UINT height,DXGI_FORMAT fmt,
                                    D3D12_HEAP_TYPE type,D3D12_RESOURCE_STATES state) {
        D3D12_HEAP_PROPERTIES prop{};
        prop.Type=type;
        D3D12_RESOURCE_DESC d{};
        d.Dimension=fmt ? D3D12_RESOURCE_DIMENSION_TEXTURE2D : D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width=width;
        d.Height=height;
        d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;
        d.Format=fmt;
        if (!fmt) d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (state==D3D12_RESOURCE_STATE_UNORDERED_ACCESS) d.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        ComPtr<ID3D12Resource> resource;
        Check(device->CreateCommittedResource(&prop,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&resource)));
        return resource;
    }
    ComPtr<ID3D12Resource> Upload(const Words& data) {
        const auto size=UINT(data.size()*4);
        auto buffer=Resource(size,1,DXGI_FORMAT_UNKNOWN,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        void* dst=nullptr;
        D3D12_RANGE zero{};
        Check(buffer->Map(0,&zero,&dst)); std::memcpy(dst,data.data(),size); buffer->Unmap(0,nullptr);
        return buffer;
    }
    void Barrier(ID3D12Resource* r,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to) {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition={r,0,from,to};
        cmd->ResourceBarrier(1,&b);
    }
    // Exercise the shipping composite with a flat surface and sub-grid
    // markings. A lighting texel cannot see the two marked pixels, so
    // their contrast must come from the full-resolution material.
    void CheckMaterial(unsigned stride) {
        constexpr unsigned side=17, row=64;  // 256-byte upload pitch
        constexpr auto common=DXGI_FORMAT_R16G16B16A16_UNORM;
        constexpr auto dest=D3D12_RESOURCE_STATE_COPY_DEST;
        constexpr auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        constexpr auto write=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        D3D12_DESCRIPTOR_RANGE ranges[]{
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,3,0,0,0},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,1,1,0,3}};
        D3D12_ROOT_PARAMETER params[2]{};
        params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[0].Constants={0,0,kWorldLightingWords};
        params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[1].DescriptorTable={2,ranges};
        D3D12_ROOT_SIGNATURE_DESC desc{2,params};
        ComPtr<ID3DBlob> blob;
        Check(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
        ComPtr<ID3D12RootSignature> signature;
        Check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),
                                          IID_PPV_ARGS(&signature)));
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};
        ps.pRootSignature=signature.Get();
        ps.CS={ray_main_cs,sizeof(ray_main_cs)};
        ComPtr<ID3D12PipelineState> composite;
        Check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&composite)));
        const unsigned grid=(side+stride-1)/stride;
        Words scene(row*side),depth(row*side,Bits((1.8f/20-1.8f/22500)/(1-1.8f/22500)));
        // Grid centres sample the unmarked material, including across
        // the two features in row eight. The final grid cell is truncated.
        for (unsigned y=0;y<side;++y) for (unsigned x=0;x<side;++x) {
            uint32_t v=y==8 && x==6 ? 1048 : y==8 && x==10 ? 262 : 655;
            scene[y*row+x*2]=v|(v<<16);
            scene[y*row+x*2+1]=v|0xffff0000u;
        }
        for (int mode=0;mode<3;++mode) {
            Check(allocator->Reset());
            Check(cmd->Reset(allocator.Get(),composite.Get()));
            Words indirect(row*grid);
            for (unsigned y=0;y<grid;++y) for (unsigned x=0;x<grid;++x) {
                auto* texel=&indirect[y*row+4*x];
                texel[0]=texel[1]=texel[2]=Bits(mode==2 ? 0.f : .008f);
                texel[3]=Bits(mode==1 ? 20.f : -20.f);
            }
            auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
            ComPtr<ID3D12Resource> uploads[3],images[3];
            auto input=[&](unsigned i,const Words& data,unsigned width,DXGI_FORMAT fmt) {
                uploads[i]=Upload(data);
                images[i]=Resource(width,width,fmt,D3D12_HEAP_TYPE_DEFAULT,dest);
                D3D12_TEXTURE_COPY_LOCATION src{},dst{};
                src.pResource=uploads[i].Get();
                src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                src.PlacedFootprint={0,{fmt,width,width,1,row*4}};
                dst.pResource=images[i].Get();
                cmd->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
                Barrier(dst.pResource,dest,read);
                device->CreateShaderResourceView(dst.pResource,nullptr,cpu);
                cpu.ptr+=pitch;
            };
            input(0,scene,side,common);
            input(1,depth,side,DXGI_FORMAT_R32_FLOAT);
            input(2,indirect,grid,DXGI_FORMAT_R32G32B32A32_FLOAT);
            auto result=Resource(side,side,common,D3D12_HEAP_TYPE_DEFAULT,write);
            device->CreateUnorderedAccessView(result.Get(),nullptr,nullptr,cpu);
            auto* descriptors=heap.Get();
            cmd->SetDescriptorHeaps(1,&descriptors);
            cmd->SetComputeRootSignature(signature.Get());
            WorldLightingParams p{side,side,4,4};
            p.reflections=1; p.paths=p.world_paths=6; p.light_step=stride; p.highlight=1;
            p.SetJitter(0,0);
            cmd->SetComputeRoot32BitConstants(0,kWorldLightingWords,&p,0);
            cmd->SetComputeRootDescriptorTable(1,heap->GetGPUDescriptorHandleForHeapStart());
            cmd->Dispatch((side+7)/8,(side+7)/8,1);
            Barrier(result.Get(),write,D3D12_RESOURCE_STATE_COPY_SOURCE);
            auto back=Resource(side*row*4,1,DXGI_FORMAT_UNKNOWN,D3D12_HEAP_TYPE_READBACK,dest);
            D3D12_TEXTURE_COPY_LOCATION src{},dst{};
            src.pResource=result.Get();
            dst.pResource=back.Get();
            dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            dst.PlacedFootprint={0,{common,side,side,1,row*4}};
            cmd->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
            Check(cmd->Close());
            ID3D12CommandList* lists[]{cmd.Get()};
            queue->ExecuteCommandLists(1,lists);
            Check(queue->Signal(fence.Get(),++id));
            Check(fence->SetEventOnCompletion(id,nullptr));
            Check(device->GetDeviceRemovedReason());
            void* mapped=nullptr;
            Check(back->Map(0,nullptr,&mapped));
            auto sample=[&](unsigned x,unsigned y) {
                return int(static_cast<const uint16_t*>(mapped)[y*row*2+x*4]);
            };
            const int bright=sample(6,8),dark=sample(10,8),plain=sample(8,8),edge=sample(15,15);
            std::printf("material stride %u, mode %d: bright %d, dark %d, plain %d, edge %d\n",
                        stride,mode,bright,dark,plain,edge);
            D3D12_RANGE noWrite{};
            back->Unmap(0,&noWrite);
            if (mode==0) {
                Require(std::abs(plain-524)<=2 && std::abs(edge-524)<=2,"Uniform lighting changed");
                Require(bright>760 && dark<290,"Relit surface lost sub-grid detail");
            } else if (mode==1) {
                Require(std::abs(bright-1572)<=2 && std::abs(dark-786)<=2,
                        "Additive reflection was modulated by material detail");
            } else {
                Require(bright==0 && dark==0 && plain==0,"Light leaked into unlit surface");
            }
        }
    }

    Color Run(const Words& scene,float z=20,bool spec=false,int moving=0,unsigned paths=6,
              unsigned stride=2,bool projection=false,Plane plane=Plane::Front,float jitter=0,
              float previousZ=0, float previousRed=0) {
        Check(allocator->Reset());
        Check(cmd->Reset(allocator.Get(),pipeline.Get()));
        auto tree=Upload(scene);
        ComPtr<ID3D12Resource> previousTexture,previousUpload;
        if (previousZ) {
            Words old(8*64);
            for (int i=0; i<8*64; i+=4) {
                old[i]=Bits(previousRed);
                old[i+3]=Bits(previousZ);
            }
            previousUpload=Upload(old);
            previousTexture=Resource(8,8,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D12_HEAP_TYPE_DEFAULT,
                                     D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_TEXTURE_COPY_LOCATION source{},dest{};
            source.pResource=previousUpload.Get();
            source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            source.PlacedFootprint={0,{DXGI_FORMAT_R32G32B32A32_FLOAT,8,8,1,256}};
            dest.pResource=previousTexture.Get();
            cmd->CopyTextureRegion(&dest,0,0,0,&source,nullptr);
            Barrier(previousTexture.Get(),D3D12_RESOURCE_STATE_COPY_DEST,
                    D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }
        ComPtr<ID3D12Resource> skin;
        Words mesh;
        if (moving) {
            mesh=Moving(moving,dxr);
            skin=Upload(mesh);
        }
        const float nearPlane=projection?1.2f:1.8f, ratio=nearPlane/(projection?12000.f:22500.f);
        Words depths(16*64,Bits((nearPlane/z-ratio)/(1.f-ratio)));
        if (plane!=Plane::Front) {
            // Turn the camera parallel to the triangle at world Z=20, one
            // unit above it. Rasterize its reversed depth at the shifted
            // pixel centers for the fixture's 16x16 viewport and scale 4.
            for (int y=0;y<16;++y) for (int x=0;x<16;++x) {
                const float invZ=((plane==Plane::Floor ? y : x)+.5f-jitter-8.f)/32.f;
                depths[64*y+x]=Bits(invZ>0 ? (nearPlane*invZ-ratio)/(1.f-ratio) : 0.f);
            }
        }
        auto data=Upload(depths);
        auto depth=Resource(16,16,DXGI_FORMAT_R32_FLOAT,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto light=Resource(8,8,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        auto readback=Resource(8*256,1,DXGI_FORMAT_UNKNOWN,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION src{},dst{};
        src.pResource=data.Get();
        src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint={0,{DXGI_FORMAT_R32_FLOAT,16,16,1,256}};
        dst.pResource=depth.Get();
        cmd->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        Barrier(depth.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        auto cpu=heap->GetCPUDescriptorHandleForHeapStart();
        for (UINT i=0;i<5;++i,cpu.ptr+=pitch) {
            D3D12_SHADER_RESOURCE_VIEW_DESC d{};
            d.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            ID3D12Resource* r=nullptr;
            if (i<3) {
                d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
                d.Texture2D.MipLevels=1;
                d.Format=i==0?DXGI_FORMAT_R16G16B16A16_UNORM:i==1?DXGI_FORMAT_R32_FLOAT:DXGI_FORMAT_R32_UINT;
                if (i==1) r=depth.Get();
            } else {
                d.ViewDimension=D3D12_SRV_DIMENSION_BUFFER;
                d.Buffer.Flags=D3D12_BUFFER_SRV_FLAG_RAW;
                d.Format=DXGI_FORMAT_R32_TYPELESS;
                r=i==3?tree.Get():skin.Get();
                d.Buffer.NumElements=r?UINT(r->GetDesc().Width/4):4;
            }
            device->CreateShaderResourceView(r,&d,cpu);
        }
        device->CreateUnorderedAccessView(light.Get(),nullptr,nullptr,cpu);
        cpu.ptr+=pitch;
        D3D12_SHADER_RESOURCE_VIEW_DESC history{};
        history.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        history.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        history.Texture2D.MipLevels=1;
        history.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        device->CreateShaderResourceView(previousTexture.Get(),&history,cpu);
        WorldDxr acceleration;
        std::array<ComPtr<ID3D12Resource>,2> uploads;
        unsigned used=0;
        if (dxr) {
            Require(acceleration.Initialize(device.Get(),scene),"Could not allocate DXR scene");
            WorldDxr::Job job;
            auto allocate=[&](size_t size, D3D12_GPU_VIRTUAL_ADDRESS& address) {
                auto& r=uploads.at(used++);
                r=Resource(UINT(size),1,DXGI_FORMAT_UNKNOWN,D3D12_HEAP_TYPE_UPLOAD,
                           D3D12_RESOURCE_STATE_GENERIC_READ);
                address=r->GetGPUVirtualAddress();
                void* ptr=nullptr;
                D3D12_RANGE none{};
                Check(r->Map(0,&none,&ptr));
                return static_cast<uint8_t*>(ptr);
            };
            Require(acceleration.Prepare(job,mesh,allocate),"Could not prepare DXR scene");
            for (unsigned i=0;i<used;++i) uploads[i]->Unmap(0,nullptr);
            WorldDxr::Record(&job,cmd.Get());
            cpu.ptr+=pitch;
            acceleration.WriteView(device.Get(),cpu);
        }
        auto* h=heap.Get();
        cmd->SetDescriptorHeaps(1,&h);
        cmd->SetComputeRootSignature(root.Get());
        WorldLightingParams p{16,16,4,4};
        p.reflections=spec; p.paths=p.world_paths=paths;
        if (previousZ) {
            p.old_x[0]=p.old_y[1]=1;
            p.reuse=.7f;
        }
        p.light_step=stride;
        if (projection) {
            p.eye[3]=nearPlane/(1.f-ratio);
            p.axisZ[3]=ratio/(1.f-ratio);
        }
        if (plane==Plane::Front) {
            p.axisX[0]=p.axisY[1]=p.axisZ[2]=1;
        } else {
            const bool floor=plane==Plane::Floor;
            p.eye[2]=19;
            p.axisX[floor?0:2]=p.axisY[floor?2:1]=1;
            p.axisZ[floor?1:0]=-1;
        }
        p.SetJitter(plane==Plane::Wall?jitter:0,plane==Plane::Floor?jitter:0);
        p.axisX[3]=std::bit_cast<float>(moving==2?78u:moving?77u:0u);
        cmd->SetComputeRoot32BitConstants(0,kWorldLightingWords,&p,0);
        auto gpu=heap->GetGPUDescriptorHandleForHeapStart();
        for (UINT i=0;i<(dxr?8u:7u);++i,gpu.ptr+=pitch) cmd->SetComputeRootDescriptorTable(i+1,gpu);
        cmd->Dispatch(1,1,1);
        Barrier(light.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
        dst.pResource=light.Get();
        src.pResource=readback.Get();
        src.PlacedFootprint={0,{DXGI_FORMAT_R32G32B32A32_FLOAT,8,8,1,256}};
        cmd->CopyTextureRegion(&src,0,0,0,&dst,nullptr);
        Check(cmd->Close());
        ID3D12CommandList* lists[]{cmd.Get()};
        queue->ExecuteCommandLists(1,lists);
        Check(queue->Signal(fence.Get(),++id));
        Check(fence->SetEventOnCompletion(id,nullptr));
        Check(device->GetDeviceRemovedReason());
        void* mapped=nullptr;
        Check(readback->Map(0,nullptr,&mapped));
        Color out;
        std::memcpy(out.data(),static_cast<char*>(mapped)+(256+16)*(8/stride),sizeof(out));
        D3D12_RANGE noWrite{};
        readback->Unmap(0,&noWrite);
        std::printf("sample %llu: %.6f %.6f %.6f mask=%.2f\n",id,out[0],out[1],out[2],out[3]);
        for (auto x:out) Require(std::isfinite(x),"Non-finite lighting");
        return out;
    }
};

int main(int argc,char** argv) try {
    bool warp=false, dxr=false;
    int adapter=-1;
    for (int i=1;i<argc;++i) {
        if (std::strcmp(argv[i],"--warp")==0) warp=true;
        else if (std::strcmp(argv[i],"--dxr")==0) dxr=true;
        else if (std::strcmp(argv[i],"--adapter")==0 && i+1<argc) {
            const char* value=argv[++i];
            const auto end=value+std::strlen(value);
            auto [ptr,error]=std::from_chars(value,end,adapter);
            Require(error==std::errc{} && ptr==end && adapter>=0,"Expected DXGI adapter number");
        } else throw std::runtime_error("Usage: [--warp | [--dxr] [--adapter N]]");
    }
    Require(!warp || (!dxr && adapter<0),"Use --warp alone");
    // A depth lookup for the reconstructed point must return to the same
    // pixel center, including at the native 4K resolution.
    for (unsigned scale : {1u,2u,3u}) {
        WorldLightingParams p{1280*scale,720*scale,1.07f,1.90f};
        p.SetJitter(-.4375f,.375f);
        for (unsigned i=0;i<2;++i) {
            const float size=float(i?p.h:p.w), pixel=i?369.f*scale:881.f*scale;
            const float projection=i?p.sy:p.sx;
            const float ray=((pixel+p.pixel_center[i])/size*2-1)/projection;
            const float sample=(p.uv_center[i]+.5f*projection*ray)*size;
            Require(std::abs(sample-(pixel+.5f))<.001f,"Jittered depth projection drift");
        }
    }

    {
        rex::graphics::d3d12::WorldLightHistory h;
        WorldLightingParams p{3840,2160,1.07f,1.90f};
        p.axisX[0]=p.axisY[1]=p.axisZ[2]=1;
        p.light_step=6;
        h.Record(p,19,3);
        p.eye[1]=.2f;
        h.Project(p,20,3);
        Require(p.reuse>.7f && p.old_y[3]==.2f,"Light history projection");
        h.Project(p,21,3);
        Require(p.reuse==0.f,"Reused light across skipped frame");
        h.Project(p,20,4);
        Require(p.reuse==0.f,"Reused light across map");
        p.photo=1; h.Project(p,20,3);
        Require(p.reuse==0.f,"Reused light across photo transition");
        p.photo=0; p.light_step=5; h.Project(p,20,3);
        Require(p.reuse==0.f,"Reused light at a different scale");
        p.light_step=6; p.eye[0]=120; h.Project(p,20,3);
        Require(p.reuse==0.f,"Reused light across camera cut");
    }
    Fixture gpu(warp,dxr,adapter);
    auto front=Scene(false);
    auto direct=gpu.Run(front);
    Require(direct[0]>.01f && direct[1]==0 && direct[2]==0 && direct[3]<0,"Direct lighting");
    auto accumulate=[&](float previousZ) {
        return gpu.Run(front,20,false,0,6,2,false,Plane::Front,0,previousZ,direct[0]*.8f);
    };
    auto stable=accumulate(-20);
    Require(stable[0]<direct[0] && stable[0]>direct[0]*.80f,"No stable light accumulation");
    Require(accumulate(-17)==direct && accumulate(20)==direct,"Wrong surface reused");
    auto two=Scene(true);
    auto bounced=gpu.Run(two);
    Require(bounced[0]>direct[0] && bounced[2]==0,"Indirect light from offscreen geometry");
    auto spec=gpu.Run(two,20,true);
    Require(spec[2]>0,"Offscreen reflection");
    Require(gpu.Run(front,10)[3]>0,"Nearer raster surface overwritten");
    Require(gpu.Run(Scene(false,true))[3]>0,"Transparent cutout lit as opaque");
    Require(gpu.Run(front,20,false,1)[0]==0,"Moving object did not shadow surface");
    Require(gpu.Run(front,20,false,2)==direct,"Stale frame shadow");
    auto moving=gpu.Run(front,10,false,3);
    Require(moving[1]>.01f && moving[0]==0 && moving[2]==0 && moving[3]<0,"Moving BC1 material");
    auto middle=gpu.Run(front,10,false,4);
    const auto ratio=middle[1]/moving[1];
    Require(ratio>.20f && ratio<.25f, "Moving material should use linear lighting");
    auto clipped=gpu.Run(front,20,false,3);
    Require(clipped[3]<0 && clipped[1]==0,"Clipped attachment displaced the camera hit");
    auto resampled=gpu.Run(front,20,false,0,6,6,true);
    Require(resampled[0]>.01f && std::abs(resampled[3]+20.f)<.01f,"Projection or lighting stride");
    // A hit at a shallow angle must stay relit across AA phases, without
    // relaxing the tolerance that protects closer raster-only surfaces.
    for (auto plane : {Plane::Wall,Plane::Floor}) {
        for (float shift : {0.f,-.4375f,.375f}) {
            const auto hit=gpu.Run(front,20,false,0,6,6,true,plane,shift);
            Require(hit[3]<0 && hit[0]>0,"Jitter switched a grazing surface to raster lighting");
        }
    }
    Require(gpu.Run(front)==direct,"Non-deterministic output");
    gpu.CheckMaterial(2);
    gpu.CheckMaterial(4);
    gpu.CheckMaterial(6);
    gpu.CheckMaterial(16);
    std::puts("World lighting GPU checks passed");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
