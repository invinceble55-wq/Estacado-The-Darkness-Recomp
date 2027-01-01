#include "runtime_pc_options.h"
#include "runtime_overlay_chord.h"
#include "runtime_photo_camera.h"
#include "../../external/ReXGlue/include/rex/ui/photo_shortcut.h"
#include <limits>

#include <fstream>
#include <iostream>
#include <iterator>
#include <set>

int main(int argc,char** argv) {
    using namespace pc_options;
    std::set<std::string_view> keys;
    size_t count=0;
    for(const auto& section:kSections){
        size_t rows=0;
        for(size_t i=0;i<std::size(kOptions);++i){
            const auto& item=kOptions[i];
            if(item.section!=section) continue;
            if(!keys.insert(item.key).second || item.label.empty() || item.label.size()>20) return 1;
            ++rows;
            ++count;
            bool ended=false;
            for(size_t j=0;j<item.choices.size();++j){
                const auto& choice=item.choices[j];
                if(choice.value.empty()){ended=true;continue;}
                size_t a=0,b=0;
                if(ended || choice.caption.empty() || choice.caption.size()>16 ||
                   !DecodeSelection(SelectCommand(i,j),a,b) || a!=i || b!=j) return 2;
            }
        }
        if(!rows || rows>8) return 3;
    }
    if(count!=std::size(kOptions)) return 4;
    for(auto text:{"est_set_00","est_set_0_7","est_set_0_5","est_set_99_0","est_set_X_2",
                   "est_set_9_0extra","est_set_1_x","est_set_1_1;quit","options_game",""}) {
        size_t a=0,b=0;
        if(DecodeSelection(text,a,b)) return 5;
    }
    if (!runtime_photo::MainView(0x8249B6F4u,0x7EDA28A0,0x7EDA29E0) ||
        runtime_photo::MainView(0x8249B6F4u,0xFFFFFF00,0x40) ||
        runtime_photo::MainView(1,0x7EDA28A0,0x7EDA29E0) ||
        runtime_photo::MainView(0x8249B6F4u,0x7EDA28A0,0x7EDA29F0)) return 20;
    using runtime_photo::LensView;
    using runtime_photo::LensDegrees;
    if (!LensView(0x8249A1C8u,0x7EDA2690,0x7EDA26E0) ||
        LensView(0x8249A1C8u,0xFFFFFF00,0xFFFFFF50) ||
        LensView(0x8249A1C8u,0xFFFFFFF0,0x40) ||
        LensView(0x8249A1C0u,0x7EDA2690,0x7EDA26E0)) return 26;
    runtime_photo::Lens lens{42,100,123};
    if (lens.Matches(43,123) || lens.Matches(42,120) || !lens.Matches(42,123) ||
        runtime_photo::Lens{}.Matches(0,0)) return 27;
    if (LensDegrees(70,1) != 70 || LensDegrees(70,.7f) <= 89.f ||
        std::abs(LensDegrees(LensDegrees(70,.7f),1/.7f)-70) > .001f ||
        LensDegrees(70,3.f) >= 27.f || LensDegrees(70,0) != 70 ||
        LensDegrees(70,std::numeric_limits<float>::quiet_NaN()) != 70) return 28;
    float camera[16] = {1,0,0,0, 0,0,-1,0, 0,1,0,0, 1,2,3,1};
    float zero[6]{}, turn[6] = {1,2,3, 90,0,0};
    if (runtime_photo::Transform(camera,zero) || !runtime_photo::Transform(camera,turn) ||
        !runtime_photo::Rigid(camera) || std::abs(camera[8]-1)>1e-6f ||
        std::abs(camera[12]-40.37f)>.001f || std::abs(camera[13]-120.11f)>.001f ||
        std::abs(camera[14]-81.74f)>.001f) return 21;
    for (int angle=-180;angle<=180;angle+=15) {
        float pose[6] = {0,0,0, float(angle),float(angle)/3, -float(angle)/4};
        if (angle && (!runtime_photo::Transform(camera,pose) || !runtime_photo::Rigid(camera)))
            return 22;
    }
    float close[6] = {0,0,.25f,180,45,90};
    if (runtime_photo::Detached(close) || !runtime_photo::Detached(turn)) return 25;
    using rex::ui::photo::Shortcut;
    if (Shortcut("F6","F1")!="F6" || Shortcut("F7","F7")!="F6" ||
        Shortcut("","F6")!="F5" || !Shortcut("off","F1").empty() ||
        Shortcut("F3","F1")!="F6") return 26;
    turn[0]=std::numeric_limits<float>::quiet_NaN();
    if (runtime_photo::Transform(camera,turn)) return 23;
    camera[15]=0;
    if (runtime_photo::Rigid(camera)) return 24;
    RuntimePhotoChordFilter chord;
    if(chord.Filter(0x40,0)!=0 || chord.Filter(0x10c0,40)!=0x1000 ||
       chord.Filter(0x40,70)!=0 || chord.Filter(0,120)!=0 || chord.Chords()!=1) return 6;
    if(chord.Filter(0x80,160)!=0 || chord.Filter(0,190)!=0x80 || chord.Filter(0,300)!=0) return 7;
    Bytes wrong(kSize);
    if(Extend(wrong)) return 8;
    // Optional integration test on the player's own unmodified menu.
    if(argc==2) {
        std::ifstream file(argv[1],std::ios::binary);
        Bytes bytes((std::istreambuf_iterator<char>(file)),{});
        if(!CubeMenu::Supported(bytes)) return 9;
        auto corrupt=bytes;
        corrupt.back()^=1;
        const auto preserve=corrupt;
        if(Extend(corrupt) || corrupt!=preserve) return 10;
        if(!Extend(bytes) || Read(bytes,132)+Read(bytes,128)!=bytes.size() || Extend(bytes))return 11;
        const std::string data(bytes.begin(),bytes.end());
        for(auto p:{"nc, PHOTO MODE","nc, PC SETTINGS","est_options","estacado_photo",
                    "nc, PATH TRACING","nc, FRAME GENERATION","nc, RESOLUTION"})
            if(data.find(p)==std::string::npos)return 12;
    }
    std::cout << count << " native settings, identifiers and camera chord passed\n";
}
