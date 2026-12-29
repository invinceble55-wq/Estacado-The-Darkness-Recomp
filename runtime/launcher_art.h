#pragma once
// Read stills from the player's local video on a worker. No network, audio,
// disk cache or dependency on Media Foundation at launcher startup.
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <future>
#include <filesystem>
#include <vector>
#include <algorithm>
#pragma comment(lib, "mfuuid.lib")

class LauncherArt {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    struct Frame {
        UINT32 w=0,h=0;
        std::vector<unsigned char> rgba;
        Ptr<ID3D11ShaderResourceView> Upload(ID3D11Device* device) const {
            if (rgba.empty()) return {};
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width=w; desc.Height=h; desc.MipLevels=desc.ArraySize=1;
            desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count=1; desc.Usage=D3D11_USAGE_IMMUTABLE;
            desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA pixels{rgba.data(),w*4,0};
            Ptr<ID3D11Texture2D> texture;
            Ptr<ID3D11ShaderResourceView> result;
            if (SUCCEEDED(device->CreateTexture2D(&desc,&pixels,&texture)))
                device->CreateShaderResourceView(texture.Get(),nullptr,&result);
            return result;
        }
    };
    struct Pair { Frame portrait, title; };
    struct Module {
        HMODULE dll;
        ~Module(){ if (dll) FreeLibrary(dll); }
        template<class T> T Get(const char* name) const {
            return dll ? reinterpret_cast<T>(GetProcAddress(dll,name)) : nullptr;
        }
    };
    static Frame Capture(IMFSourceReader* reader,LONGLONG time,bool lettering) {
        constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
        PROPVARIANT target{};
        target.vt=VT_I8; target.hVal.QuadPart=time;
        if (FAILED(reader->SetCurrentPosition(GUID_NULL,target))) return {};
        for(int i=0;i<220;++i) {
            Ptr<IMFSample> sample;
            LONGLONG stamp=0;
            DWORD flags=0;
            if (FAILED(reader->ReadSample(stream,0,nullptr,&flags,&stamp,&sample)) ||
                flags&(MF_SOURCE_READERF_ENDOFSTREAM|MF_SOURCE_READERF_ERROR)) break;
            if (!sample || stamp<time) continue;
            if (stamp>time+1800000) return {};
            Ptr<IMFMediaType> format;
            Ptr<IMFMediaBuffer> buffer;
            UINT64 dims=0;
            if (FAILED(reader->GetCurrentMediaType(stream,&format)) ||
                FAILED(format->GetUINT64(MF_MT_FRAME_SIZE,&dims)) ||
                FAILED(sample->ConvertToContiguousBuffer(&buffer))) return {};
            Frame out;
            out.w=UINT32(dims>>32); out.h=UINT32(dims);
            if (!out.w || out.w>1920 || !out.h || out.h>1080) return {};
            out.rgba.resize(size_t(out.w)*out.h*4);
            Ptr<IMF2DBuffer> planar;
            BYTE* data=nullptr;
            LONG stride=0;
            bool two=SUCCEEDED(buffer.As(&planar)) && SUCCEEDED(planar->Lock2D(&data,&stride));
            if (!two) {
                DWORD len=0;
                if (FAILED(buffer->Lock(&data,nullptr,&len))) return {};
                if (len!=out.rgba.size()) { buffer->Unlock(); return {}; }
                stride=-LONG(out.w*4);
                data+=(out.h-1)*out.w*4;
            }
            int highlights=0;
            for(UINT32 y=0;y<out.h;++y) {
                auto src=data+LONG(y)*stride;
                auto dst=out.rgba.data()+y*out.w*4;
                for(UINT32 x=0;x<out.w;++x,src+=4,dst+=4) {
                    int l=(src[2]*3+src[1]*6+src[0])/10;
                    if (l>85) ++highlights;
                    if (lettering) {
                        dst[0]=250; dst[1]=244; dst[2]=221;
                        dst[3]=std::clamp((l-8)*2,0,255)*std::min(1.f,float(y)*14/out.h);
                    } else {
                        dst[0]=std::min(255,(l+src[2])*5/9);
                        dst[1]=std::min(255,(l+src[1])*3/5);
                        dst[2]=std::min(255,(l+src[0])*3/4);
                        const float u=float(x)/out.w,v=float(y)/out.h;
                        const float fade=std::min({(u-.21f)*10.f,(.66f-u)*10.f,(.55f-v)*18.f});
                        dst[3]=int(255*std::clamp(fade,0.f,1.f));
                    }
                }
            }
            if(two) planar->Unlock2D(); else buffer->Unlock();
            if (highlights<100 || highlights>int(out.w*out.h/3)) return {};
            return out;
        }
        return {};
    }
    static Pair Load(const std::filesystem::path& path) {
        if(!std::filesystem::is_regular_file(path)) return {};
        Module plat{LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
        Module read{LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
        auto start=plat.Get<decltype(&MFStartup)>("MFStartup");
        auto stop=plat.Get<decltype(&MFShutdown)>("MFShutdown");
        auto attrs=plat.Get<decltype(&MFCreateAttributes)>("MFCreateAttributes");
        auto type=plat.Get<decltype(&MFCreateMediaType)>("MFCreateMediaType");
        auto open=read.Get<decltype(&MFCreateSourceReaderFromURL)>("MFCreateSourceReaderFromURL");
        if (!start || !stop || !attrs || !type || !open ||
            FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return {};
        struct Apartment { ~Apartment(){CoUninitialize();} } apartment;
        if (FAILED(start(MF_VERSION, MFSTARTUP_LITE))) return {};
        struct Session { decltype(&MFShutdown) finish; ~Session(){finish();} } session{stop};
        Ptr<IMFAttributes> options;
        Ptr<IMFSourceReader> reader;
        Ptr<IMFMediaType> rgb;
        constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
        if (FAILED(attrs(&options,1)) ||
            FAILED(options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,1)) ||
            FAILED(open(path.c_str(),options.Get(),&reader)) ||
            FAILED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE)) ||
            FAILED(reader->SetStreamSelection(stream,TRUE)) ||
            FAILED(type(&rgb)) ||
            FAILED(rgb->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video)) ||
            FAILED(rgb->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32)) ||
            FAILED(reader->SetCurrentMediaType(stream,nullptr,rgb.Get()))) return {};
        return {Capture(reader.Get(),324000000,false),Capture(reader.Get(),357500000,true)};
    }
    std::filesystem::path current;
    std::future<Pair> task;
public:
    Ptr<ID3D11ShaderResourceView> portrait,title;
    void Update(ID3D11Device* device,const std::filesystem::path& folder) noexcept {
        try {
            if (task.valid()) {
                if (task.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
                auto pair=task.get();
                portrait=pair.portrait.Upload(device);
                title=pair.title.Upload(device);
            }
            if (folder!=current) {
                portrait.Reset(); title.Reset();
                current=folder;
                if(!folder.empty()) task=std::async(std::launch::async,Load,
                    folder/L"Content/Videos/Wmv/DarknessAttractionVideo.wmv");
            }
        } catch (...) { /* Keep the illustrated fallback on unavailable media. */ }
    }
};
