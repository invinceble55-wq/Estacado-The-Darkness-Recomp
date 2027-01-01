extern "C" PPC_FUNC(__imp__sub_82785F90);

// cg_submenu's single-CStr dispatcher. Intercept our private menu name before
// the title copies/consumes the argument. All other commands run unmodified.
PPC_FUNC(sub_82785F90) {
    if (PPC_LOAD_U32(ctx.r3.u32 + 16) == 0x8237EAF8 && ctx.r4.u32) {
        const uint32_t arg = PPC_LOAD_U32(ctx.r4.u32);
        const uint32_t data = arg ? PPC_LOAD_U32(arg + 4) : 0;
        if (data) {
            const bool wide = (PPC_LOAD_U16(data) & 0x8000) != 0;
            // Only inspect our short ASCII commands. Ordinary page names
            // continue through the retail command dispatcher.
            char name[32]{};
            for (uint32_t i=0;i<sizeof(name);++i) {
                const uint32_t ch=wide ? PPC_LOAD_U16(data+2+i*2) : PPC_LOAD_U8(data+2+i);
                if (ch>127 || (i==0 && ch!='e')) break;
                if (ch) { name[i]=char(ch); continue; }
                const std::string_view id(name,i);
#ifndef __linux__
                if (id==pc_options::kCommand) {
                    RuntimeOpenPcSettings();
                    return;
                }
#endif
                if (id==pc_options::kPhoto) {
                    RuntimeRequestMenuPhoto();
                    return;
                }
                size_t option=0, choice=0;
                if(pc_options::DecodeSelection(id,option,choice)) {
                    RuntimeSelectNativeOption(option,choice);
                    return;
                }
                break;
            }
        }
    }
    __imp__sub_82785F90(ctx, base);
}
