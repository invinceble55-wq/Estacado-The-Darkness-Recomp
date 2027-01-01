#include "native_settings.h"
#include <iostream>

int main() {
    using namespace native_player;
    LinuxSaveRoot root(false);
    const auto file=root.path()/"pc-settings";
    auto clean=[] { for (auto& o:pc_options::kOptions) unsetenv(o.key.data()); };
    clean();
    {
        NativeSettings settings(root,false);
        if (settings.Label("ESTVALUE0")!=u"NEXT  1280 X 720") return 1;
        if (settings.Label("ESTWHEN0")!=u"NEXT START" || settings.Label("ESTVALUE8")) return 2;
        settings.Select(99,0); settings.Select(0,88); settings.Select(3,1);
        if (settings.Label("ESTVALUE3")!=u"NEXT  ORIGINAL") return 3;
        settings.Select(0,1); settings.Select(3,1); settings.Select(4,2); settings.Select(6,1);
        if (settings.Label("ESTVALUE3")!=u"NEXT  FILL SCREEN") return 4;
    }
    const auto saved=ReadProfileFile(file);
    if (saved.find("ESTACADO_FILL_SCREEN=1\n")==std::string::npos || saved.find("ESTACADO_FPS=40\n")==std::string::npos) return 5;
    setenv("ESTACADO_OUTPUT","1080p",1);
    {
        NativeSettings settings(root,false);
        settings.Select(0,3);
        if (settings.Label("ESTVALUE0")!=u"OVERRIDE  1920 X 1080" ||
            settings.Label("ESTVALUE3")!=u"OVERRIDE  ORIGINAL" ||
            settings.Label("ESTVALUE6")!=u"NEXT  OFF") return 6;
    }
    if (ReadProfileFile(file)!=saved) return 7;
    clean();
    {
        NativeSettings settings(root,true);
        settings.Select(4,0);
        if (std::getenv("ESTACADO_OUTPUT") || settings.Label("ESTVALUE3")!=u"SAFE MODE") return 8;
    }
    if (ReadProfileFile(file)!=saved) return 9;
    WriteProfileFile(file, saved+"ESTACADO_FPS=999\nESTACADO_UNLISTED=/tmp/not-an-option\nESTACADO_OUTPUT=;exit\n");
    unsetenv("ESTACADO_UNLISTED");
    {
        NativeSettings settings(root,false);
        if (std::getenv("ESTACADO_UNLISTED") || settings.Label("ESTVALUE4")!=u"NEXT  40" ||
            settings.Label("ESTVALUE0")!=u"NEXT  1280 X 800") return 10;
        settings.Select(0,2);
        if (settings.Label("ESTVALUE3")!=u"NEXT  ORIGINAL") return 11;
    }
    if (ReadProfileFile(file).find("ESTACADO_UNLISTED")!=std::string::npos || ReadProfileFile(file).find("ESTACADO_FILL_SCREEN=0")==std::string::npos) return 12;
    clean();
    std::cout << "Native PC settings and profile overrides passed\n";
}
