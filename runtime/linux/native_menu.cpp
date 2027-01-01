// Player-only overrides. Tests and guest import probes do not own a photo session.
#include "engines.h"
#include "native_settings.h"
#include "runtime_photo_bridge.h"
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"
#include <atomic>

static void RuntimeSelectNativeOption(size_t i,size_t choice) {
    if (auto* settings=native_player::menuSettings) settings->Select(i,choice);
}
#include "runtime_native_dispatch.inl"

extern "C" PPC_FUNC(__imp__sub_82787CC0);
PPC_FUNC(sub_82787CC0) {
    auto* settings=native_player::menuSettings;
    const auto address=ctx.r4.u32;
    if (settings && address && PPC_LOAD_U8(address)=='E') {
        char name[12]{};
        for (size_t i=0;i<sizeof(name);++i) {
            name[i]=char(PPC_LOAD_U8(address+uint32_t(i)));
            if (name[i]) continue;
            auto label=settings->Label(std::string_view(name,i));
            if (!label || label->size()>48) break;
            const auto saved=ctx.r1.u32, result=ctx.r3.u32;
            const uint32_t frame=(saved-320u)&~15u, buffer=frame+128;
            PPC_STORE_U32(frame,saved);
            for (size_t j=0;j<=label->size();++j)
                PPC_STORE_U16(buffer+uint32_t(j*2),label->c_str()[j]);
            ctx.r1.u32=frame;
            ctx.r4.u32=buffer;
            sub_821F8728(ctx,base);
            ctx.r1.u32=saved;
            ctx.r3.u32=result;
            return;
        }
    }
    __imp__sub_82787CC0(ctx,base);
}

// Mirror the same client-frame and modal-window gates as runtime_mouse_look.
static std::atomic<uint64_t> clientFrames{0};
extern "C" PPC_FUNC(__imp__sub_823F8AF0);
PPC_FUNC(sub_823F8AF0) {
    __imp__sub_823F8AF0(ctx,base);
    clientFrames.fetch_add(1,std::memory_order_relaxed);
}
extern "C" PPC_FUNC(__imp__sub_820E29D8);
PPC_FUNC(sub_820E29D8) {
    const uint32_t game=ctx.r3.u32;
    __imp__sub_820E29D8(ctx,base);
    static thread_local uint64_t last=0;
    static thread_local unsigned quiet=4, previous=~0u;
    const uint64_t frames=clientFrames.load(std::memory_order_relaxed);
    if (frames!=last) quiet=0;
    else if (quiet<4) ++quiet;
    last=frames;
    const auto context=game>=0x10000 ? PPC_LOAD_U32(game+0xae4) : 0;
    const auto window=context>=0x10000 ? PPC_LOAD_U32(context+0xe58) : 0;
    const bool modal=window>=0x10000 && PPC_LOAD_U32(window+0x10);
    // While we hold a pause reference, input polls can outnumber client
    // draws, especially during shader compilation. Keep the camera until
    // the user exits, the world goes away or a real modal takes focus.
    const bool playing=quiet<4 || RuntimePhotoPaused();
    const unsigned menu=!playing ? 1u : modal ? 2u : 0u;
    if (previous!=menu) {
        std::fprintf(stderr,"LINUX_MENU state=%u client_wait=%u modal=%d\n",menu,quiet,int(modal));
        LinuxSetMenuState(menu);
        previous=menu;
    }
}
