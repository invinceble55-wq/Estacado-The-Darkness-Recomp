#include "guest_memory.h"
#include "display_config.h"
#include "runtime_memory_access.h"
#include "runtime_widescreen.h"
#include "runtime_video_mode.h"
#include "ppc_recomp_shared.h"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <sstream>
#include <vector>

// Test the entry hook in a blank guest mapping, without any title image.
static unsigned calls;
extern "C" PPC_FUNC(__imp__sub_8223E268) {
    (void)base;
    ++calls;
    ctx.r3.u64 = 0x12345678;
}
PPC_FUNC(sub_8223E268);

static auto settings(const std::string& text) {
    std::istringstream in(text);
    std::vector<std::string> result;
    for (std::string s; std::getline(in,s);)
        if (!s.empty()) result.push_back(s);
    std::sort(result.begin(),result.end());
    return result;
}

int main() {
    LinuxGuestMemory memory;
    auto* base = memory.data();
    constexpr uint32_t aspect = 0x8209F124, original = 0x3FE38E39;
    constexpr uint32_t display = 0x100000, owner=0x101000, list=0x102000, mode=0x103000;
    PPC_STORE_U32(display+24,owner);
    PPC_STORE_U32(owner+24,list);
    PPC_STORE_U32(list+8,mode);
    PPC_STORE_U32(mode+72,0xabcdef01);
    PPCContext ctx{};
    unsigned expected=0;
    for (auto output : {"1280x800","2560x1080"}) {
        for (auto fill : {"1","0"}) {
            const auto size=linux_display::GuestMode(output,fill);
            for (auto scale : {"1","2","3"}) {
                const auto standard=linux_display::MakeConfig(output,scale,"windowed");
                const auto adjusted=linux_display::MakeConfig(output,scale,"windowed",fill);
                if (settings(adjusted)!=settings(RuntimePcConfigWithGuestDisplaySize(standard,size))) return 1;
            }
            ConfigureRuntimeWidescreen(size);
            if (darkness::guest_video_mode::DisplayWidth()!=size.width ||
                darkness::guest_video_mode::DisplayHeight()!=size.height) return 2;
            if (size.Widescreen()) {
                PPC_STORE_U32(aspect,0x1234);
                try { ApplyRuntimeWidescreenImagePatches(base); return 3; }
                catch (const std::runtime_error&) {}
                if (PPC_LOAD_U32(aspect)!=0x1234) return 4;
            }
            PPC_STORE_U32(aspect,original);
            ApplyRuntimeWidescreenImagePatches(base);
            if (PPC_LOAD_U32(aspect)!=std::bit_cast<uint32_t>(float(size.width)/float(size.height))) return 5;
            for (uint32_t index : {2u,64u}) for (uint32_t h : {704u,720u,800u}) {
                PPC_STORE_U32(display+304,index);
                PPC_STORE_U32(mode+64,1280);
                PPC_STORE_U32(mode+68,h);
                ctx.r3.u64=display;
                sub_8223E268(ctx,base);
                const bool changed=size.Widescreen() && index==2 && h!=800;
                if (ctx.r3.u64!=0x12345678 || calls!=++expected ||
                    PPC_LOAD_U32(mode+64)!=(changed?size.width:1280) ||
                    PPC_LOAD_U32(mode+68)!=(changed?size.height:h) ||
                    PPC_LOAD_U32(mode+72)!=0xabcdef01) return 6;
            }
        }
    }
    std::puts("12 native and desktop configuration comparisons and 24 display hook cases passed");
}
