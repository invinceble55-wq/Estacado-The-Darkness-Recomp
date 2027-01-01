// Original vector title treatment. All geometry is normalized to the hero.
void DrawNight(Launcher& app, ImVec2 origin, ImVec2 size) {
    ImDrawList* d=ImGui::GetWindowDrawList();
    const float w=size.x,h=size.y;
    auto P=[&](float x,float y){return ImVec2(origin.x+x*w,origin.y+y*h);};
    auto rect=[&](float a,float b,float c,float e,ImU32 color){d->AddRectFilled(P(a,b),P(c,e),color);};
    auto line=[&](float a,float b,float c,float e,ImU32 color,float thick=1.f){
        d->AddLine(P(a,b),P(c,e),color,thick);};
    d->PushClipRect(origin,P(1,1),true);
    const ImU32 ink=IM_COL32(6,10,16,255), red=IM_COL32(149,36,57,255);
    d->AddRectFilledMultiColor(origin,P(1,1),ink,IM_COL32(14,27,43,255),
                               IM_COL32(41,86,109,255),IM_COL32(16,24,39,255));
    unsigned seed=128621;
    auto rnd=[&](){seed=1664525*seed+1013904223;return float(seed>>8)/16777216.f;};
    const bool portrait=app.art.portrait && app.gameStatus==setup::GameStatus::kOk;
    const bool title=app.art.title && app.gameStatus==setup::GameStatus::kOk;
    if (portrait) {
        // Preserve the original aspect ratio. Frame the portrait above the credits.
        const float height=std::min(2.06f*h,1.23f*w);
        const float width=height*16/9;
        const auto focus=P(.739f,.473f);
        for(int i=45;i>0;--i)
            d->AddCircleFilled(focus,h*.014f*i,IM_COL32(46,104,132,6),96);
        d->AddImage((ImTextureID)(intptr_t)app.art.portrait.Get(),
                    ImVec2(focus.x-width*.424f,focus.y-height*.298f),
                    ImVec2(focus.x+width*.576f,focus.y+height*.702f));
        d->AddRectFilledMultiColor(origin,P(.60f,1),ink,IM_COL32(6,10,16,0),IM_COL32(6,10,16,0),ink);
        d->AddRectFilledMultiColor(P(0,.69f),P(1,.97f),0,0,ink,ink);
        rect(0,.97f,1,1,ink);
    } else {
    const ImVec2 sun=P(.758f,.412f);
    float radius=std::min(h*.302f,w*.158f);
    for(int i=18;i>0;--i)
        d->AddCircleFilled(sun,radius*(1+.08f*i),IM_COL32(97,178,226,7),80);
    d->AddCircleFilled(sun,radius,IM_COL32(176,212,221,255),100);
    for(int i=0;i<120;++i) {
        float x=.37f+rnd()*.69f,y=rnd()*.65f;
        rect(x,y,x+.02f+rnd()*.24f,y+.0008f+.008f*rnd(),IM_COL32(19,32,46,24));
    }
    for(int layer=0;layer<3;++layer) {
        float x=.26f;
        while(x<1.f) {
            float width=.012f+rnd()*.043f;
            float y=.48f+.132f*layer+rnd()*.27f;
            if(x>.79f && x<.86f) y-=.134f;
            const ImU32 color=layer==0 ? IM_COL32(36,61,82,231) :
                              layer==1 ? IM_COL32(17,32,48,255) : ink;
            rect(x,y,x+width,1,color);
            rect(x+width*.18f,y-.026f,x+.83f*width,y,color);
            line(x+width*.4f,y,x+width*.4f,y-.036f-rnd()*.082f,color);
            for(float col=x+.004f;col<x+width-.003f;col+=.006f)
                for(float row=y+.02f;row<.94f;row+=.025f)
                    if(rnd()>.82f) rect(col,row,col+.0025f,row+.009f,IM_COL32(183,216,225,108));
            x+=width+.002f;
        }
    }
    // Water tower, spire and elevated suspension bridge.
    rect(.831f,.305f,.871f,.85f,ink);
    rect(.836f,.265f,.866f,.324f,ink);
    for(int i=0;i<5;++i) rect(.841f+.0016f*i,.245f-i*.014f,.861f-.0016f*i,.28f,ink);
    line(.851f,.205f,.851f,.09f,ink,2.3f);
    for(int j=0;j<3;++j) for(int i=0;i<22;++i)
        if(rnd()>.35f) rect(.836f+.011f*j,.328f+i*.02f,.839f+.011f*j,.336f+i*.02f,IM_COL32(195,219,217,150));
    for(float x : {.545f,.914f}) {
        float y=x>.8f?.31f:.49f;
        for(float a:{x,x+.038f}) rect(a,y,a+.009f,1.f,ink);
        for(float a:{y+.025f,y+.075f,.76f}) rect(x,a,x+.047f,a+.016f,ink);
        for(int s:{-1,1}) {
            float a=x+(s==1?.043f:.004f),px=a,py=y;
            for(int n=1;n<=25;++n) {
                float t=n/25.f,tx=a+s*t*.193f,ty=y+(.795f-y)*(2*t-t*t);
                line(px,py,tx,ty,ink,2.4f);
                line(tx,ty,tx,.839f,ink);
                px=tx;py=ty;
            }
        }
    }
    rect(.26f,.824f,1,.862f,ink);
    d->AddRectFilledMultiColor(origin,P(.68f,1),ink,IM_COL32(6,10,16,0),IM_COL32(6,10,16,0),ink);
    d->AddRectFilledMultiColor(P(0,.7f),P(1,1),0,0,ink,ink);
    // Curved black ink strokes along the silhouette.
    for(int j=0;j<4;j++) {
        float m=j*.035f;
        d->AddBezierCubic(P(1.04f,.035f+m),P(.805f,.07f+m),P(.923f,.35f+m),P(.63f,.19f+m),
                          IM_COL32(10,9,13,180-j*29),h*(.04f-.009f*j),42);
    }
    }
    for(int i=0;i<170;++i) {
        float x=rnd(),y=rnd(),r=rnd();
        y=std::fmod(y+1.f-float(std::fmod(ImGui::GetTime()*.013*(r+.3f),1.)),1.f);
        d->AddCircleFilled(P(x,y),.5f+r*1.2f,IM_COL32(140,202,238,int(35+110*r)),5);
    }
    auto font=app.titleFont?app.titleFont:ImGui::GetFont();
    auto text=[&](float x,float y,float height,ImU32 color,const char* s){
        d->AddText(font,height,P(x,y),color,s);};
    float f=std::min(w*.075f,h*.17f);
    if (title) {
        float width=std::min(.585f*w,1.12f*h),height=width*9/16;
        auto center=P(.212f,.477f);
        line(.045f,.119f,.075f,.119f,red,3.f);
        text(.085f,.119f-f*.133f/h,f*.24f,IM_COL32(193,211,222,255),"E S T A C A D O");
        d->AddImage((ImTextureID)(intptr_t)app.art.title.Get(),
            ImVec2(center.x-width*.5f,center.y-height*.5f),
            ImVec2(center.x+width*.5f,center.y+height*.5f));
    } else {
    line(.044f,.24f,.092f,.24f,red,3.f);
    text(.103f,.24f-f*.151f/h,f*.27f,IM_COL32(194,218,228,255),"E S T A C A D O");
    text(.04f,.291f,f*.49f,IM_COL32(229,221,205,255),"T H E");
    text(.036f,.365f,f,IM_COL32(245,238,221,255),"DARKNESS");
    for(int i=0;i<94;++i){
        float a=.05f+rnd()*f*4.93f/w,b=.37f+rnd()*f*.95f/h;
        line(a,b,a+.002f+rnd()*.015f,b-.001f,IM_COL32(15,13,17,124));
    }
    line(.045f,.59f,.22f,.59f,red,2.f);
    }
    d->PopClipRect();
}

bool OpenFolder(const std::filesystem::path& folder);

void SelectPage(Launcher& app,int page) {
    app.page=page;
    if (app.image) { app.image->Release(); app.image=nullptr; }
    app.photos.clear();
    app.selectedPhoto=-1;
    if (page==2) {
        namespace fs=std::filesystem;
        std::error_code ec;
        auto dir=app.userData.root/L"screenshots";
        for (fs::directory_iterator it(dir,ec),end; !ec && it!=end;it.increment(ec)) {
            if (it->path().extension()==L".bmp" && it->is_regular_file(ec) &&
                player_library::Plain(it->path()) && it->file_size(ec)<256ull*1024*1024)
                app.photos.push_back(it->path());
        }
        std::sort(app.photos.rbegin(),app.photos.rend());
        app.photoIndex=0;
    }
}

void DrawGallery(Launcher& app) {
    ImGui::Spacing();
    if (ImGui::Button("Open screenshots folder")) OpenFolder(app.userData.root/L"screenshots");
    ImGui::SameLine();
    if(ImGui::Button("Refresh")) SelectPage(app,2);
    if (app.photos.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("No photos yet. Open Photo Mode with F6 in gameplay, then select Save photo or press F12.");
        return;
    }
    const int count=int(app.photos.size());
    ImGui::SameLine();
    if (ImGui::Button("< Previous")) app.photoIndex=(app.photoIndex+count-1)%count;
    ImGui::SameLine();
    if (ImGui::Button("Next >")) app.photoIndex=(app.photoIndex+1)%count;
    ImGui::SameLine();
    ImGui::Text("%d / %d",app.photoIndex+1,count);
    auto path=app.photos[app.photoIndex];
    ImGui::TextDisabled("%s",path.filename().u8string().c_str());
    if (app.selectedPhoto!=app.photoIndex) {
        app.selectedPhoto=app.photoIndex;
        if (app.image) { app.image->Release(); app.image=nullptr; }
        SDL_Surface* file=SDL_LoadBMP(path.u8string().c_str());
        if (file) {
            auto rgba=SDL_ConvertSurface(file,SDL_PIXELFORMAT_RGBA32);
            SDL_DestroySurface(file);
            if (rgba) {
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width=rgba->w; desc.Height=rgba->h; desc.ArraySize=desc.MipLevels=1;
                desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
                desc.SampleDesc.Count=1;
                desc.Usage=D3D11_USAGE_IMMUTABLE;
                desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA pixels{rgba->pixels,UINT(rgba->pitch),0};
                ID3D11Texture2D* tex=nullptr;
                if (SUCCEEDED(g_device->CreateTexture2D(&desc,&pixels,&tex))) {
                    g_device->CreateShaderResourceView(tex,nullptr,&app.image);
                    tex->Release();
                    app.photoAspect=float(rgba->w)/rgba->h;
                }
                SDL_DestroySurface(rgba);
            }
        }
    }
    if (!app.image) { ImGui::TextDisabled("Unable to open this picture."); return; }
    auto available=ImGui::GetContentRegionAvail();
    float width=std::min(available.x,available.y*app.photoAspect);
    if (width>0) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX()+(available.x-width)/2);
        ImGui::Image((ImTextureID)(intptr_t)app.image, ImVec2(width,width/app.photoAspect));
    }
}

void BatteryPreset(Launcher& app) {
    for (int i=0; i<int(app.presets.size()); ++i) {
        if (app.presets[i].filename==L"steam_deck_800p_compatibility.toml") {
            LoadPreset(app,i);
            if (app.loadedPreset!=i) return;
            app.model.values["display.frame_rate"]="original";
            app.model.values["display.menu_frame_rate"]="battery";
            app.model.values["graphics.auto_hd"]="off";
            app.presetEdited=true;
            SetStatus(app,"Steam Deck battery saver loaded. Save to apply.");
            return;
        }
    }
    SetStatus(app,"Steam Deck preset unavailable.",true);
}

void DrawLibrary(Launcher& app) {
    namespace fs=std::filesystem;
    const auto& root=app.userData.root;
    auto read=[&](const fs::path& file) {
        std::string error;
        auto values=InspectConfig(app,file,error);
        if (!values) { ShowModal(app,"Cannot load settings",error); return; }
        app.loadedPreset=-1;
        app.model.values=std::move(*values);
        app.presetEdited=true;
        SetStatus(app,"Settings loaded. Review and save to apply.");
        SelectPage(app,1);
    };
    try {
        ImGui::SeparatorText("Graphics profiles");
        if (ImGui::Button("Steam Deck battery saver")) BatteryPreset(app);
        ImGui::SameLine(); ImGui::TextDisabled("1280 x 800    /    30 FPS in gameplay and menus");
        ImGui::Spacing();
        ImGui::TextWrapped("Save current applies the pending edits and stores a copy in the selected slot. Loading a profile lets you review it before saving.");
        for (int i=1;i<=3;++i) {
            const auto file=root/("custom-profile-"+std::to_string(i)+".toml");
            const bool saved=fs::is_regular_file(file);
            ImGui::PushID(i);
            ImGui::Text("Custom %d",i);
            ImGui::SameLine(); ImGui::BeginDisabled(!saved);
            if (ImGui::Button("Load")) read(file);
            ImGui::EndDisabled(); ImGui::SameLine();
            if (ImGui::Button("Save current")) {
                if (saved) ImGui::OpenPopup("Replace profile?");
                else if (Save(app)) {
                    try { player_library::Replace(app.activeConfig,file); SetStatus(app,"Custom profile saved."); }
                    catch (...) { SetStatus(app,"Cannot write this profile.",true); }
                }
            }
            if (ImGui::BeginPopup("Replace profile?")) {
                ImGui::Text("Replace custom profile %d?",i);
                if (ImGui::Button("Replace")) {
                    ImGui::CloseCurrentPopup();
                    if (Save(app)) {
                        try { player_library::Replace(app.activeConfig,file); SetStatus(app,"Custom profile saved."); }
                        catch (...) { SetStatus(app,"Cannot write this profile.",true); }
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        ImGui::SeparatorText("Crash recovery");
        const auto last=root/L"last-working.toml";
        if (fs::exists(root/L"session-start.toml"))
            ImGui::TextWrapped("The previous session did not close normally. Try the last working settings or launch in Safe mode.");
        ImGui::BeginDisabled(!fs::exists(last));
        if (ImGui::Button("Load last working settings")) read(last);
        ImGui::EndDisabled();
        ImGui::SeparatorText("Installation");
        if (app.userData.mode == RuntimeUserDataMode::kPortable) {
            ImGui::TextWrapped("Portable mode is active. Copy the whole Estacado folder when moving it.");
        } else if (app.gameStatus == setup::GameStatus::kOk) {
            if (ImGui::Button("Convert to portable mode...")) ImGui::OpenPopup("Make a portable copy?");
            if (ImGui::BeginPopupModal("Make a portable copy?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::PushTextWrapPos(ImGui::GetFontSize()*25.f);
                ImGui::TextWrapped("Copy this game, saves, profiles, screenshots and settings into the launcher folder. Original files stay where they are. Existing files will not be overwritten.");
                ImGui::TextDisabled("%s",app.directory.u8string().c_str());
                const bool pending = app.loadedPreset>=0 || !ui::PendingKeys(app.model).empty();
                const auto pack=app.packJob->step.load();
                const bool installing = pack==GameSetupJob::Step::kChecking || pack==GameSetupJob::Step::kExtracting;
                if (pending) ImGui::TextWrapped("Save or discard pending settings before converting.");
                if (installing) ImGui::TextWrapped("Wait for the language pack to finish.");
                ImGui::PopTextWrapPos();
                ImGui::BeginDisabled(pending || installing);
                if (ImGui::Button("Copy and switch")) {
                    app.portableSetup = app.portableConversion = true;
                    SetUpFromFolder(app, app.gameFolder);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        } else ImGui::TextWrapped("Select Portable during game setup to keep files together.");
        ImGui::SeparatorText("Save backups");
        if (ImGui::Button("Open saves folder")) OpenFolder(root);
        ImGui::TextWrapped("The game keeps five automatic backups from recent starts. Restoring also keeps your current saves.");
        auto items=player_library::List(root);
        if (items.empty()) ImGui::TextDisabled("No backups yet. Available after a restart with existing saves.");
        for (const auto& dir:items) {
            auto label=dir.filename().u8string();
            ImGui::PushID(label.c_str());
            if (ImGui::Button("Restore...")) {app.restore=dir;}
            ImGui::SameLine(); ImGui::TextUnformatted(label.substr(0,19).c_str());
            ImGui::PopID();
        }
        if (!app.restore.empty()) ImGui::OpenPopup("Restore saved game?");
        if (ImGui::BeginPopupModal("Restore saved game?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Restore saves from %s?",app.restore.filename().u8string().substr(0,19).c_str());
            if (ImGui::Button("Restore saves")) {
                try {
                    RuntimeSingleInstance lock(kRuntimeTitleLockName);
                    if (!lock.acquired()) SetStatus(app,"Close the game before restoring saves.",true);
                    else {player_library::Restore(root,app.restore); SetStatus(app,"Saves restored.");}
                } catch (...) {SetStatus(app,"Restore failed. Check the saves folder.",true);}
                app.restore.clear(); ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {app.restore.clear(); ImGui::CloseCurrentPopup();}
            ImGui::EndPopup();
        }
    } catch (const std::exception&) {SetStatus(app,"Check permissions on your saves folder.",true);}
}

void DrawHome(Launcher& app) {
    ImVec2 pos=ImGui::GetCursorScreenPos(),size=ImGui::GetContentRegionAvail();
    if (size.y<150) size.y=150;
    if (app.gameStatus==setup::GameStatus::kOk) app.art.Update(g_device,app.gameFolder);
    DrawNight(app,pos,size);
    ImGui::SetCursorScreenPos(ImVec2(pos.x+size.x*.045f,pos.y+size.y*.66f));
    bool ready=app.gameStatus==setup::GameStatus::kOk;
    ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(128,22,44,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(175,31,57,255));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,2.f);
    bool dirty=app.loadedPreset>=0 || !ui::PendingKeys(app.model).empty();
    if (ImGui::Button(ready?(dirty?"SAVE AND PLAY   >":"PLAY   >"):"SET UP GAME   >",
                      ImVec2(size.x*.27f,std::clamp(size.y*.115f,34.f,68.f)))) {
        if(!ready) SelectPage(app,1);
        else if ((!dirty || Save(app)) && Launch(app,false)) PostQuitMessage(0);
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::SetCursorScreenPos(ImVec2(pos.x+size.x*.045f,pos.y+size.y*.82f));
    ImGui::TextDisabled("%s",ready?app.savedDescription.c_str():"Choose your game folder or disc image");
    ImGui::SetCursorScreenPos(ImVec2(pos.x,pos.y+size.y-1));
    ImGui::Dummy(ImVec2(1,1));
}
