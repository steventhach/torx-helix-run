#include "Hud.h"
#include "Feedback.h"
#include "Headset.h"
#include <chrono>
#include <cwchar>

static Game game;
static bool preview=false,graphics=false,syncOn=true,resumeAfter=false;
static Renderer* desktop=nullptr;
static bool focused=true,fullscreen=false,stereo=false,quit=false;
static UINT width=1920,height=1080;
static RECT oldBounds{};
void keyEvent(int code,bool down){
    if(!down){
        if(code==VK_DOWN||code=='S'||code=='B'||code==VK_CONTROL)game.action(Move::Duck,false);return;
    }
    const auto phase=game.phase;
    if(desktop&&!stereo&&(graphics||code==VK_F2)){
        auto& r=*desktop;
        if(code==VK_F2||code==VK_ESCAPE){
            graphics=!graphics;
            if(graphics){
                resumeAfter=phase==Phase::Race||phase==Phase::Countdown;
                if(resumeAfter)game.pause();
            }else if(resumeAfter&&phase==Phase::Paused)game.pause();
        }else if(code==VK_F3)r.renderScale=r.renderScale==1?.75f:r.renderScale==.75f?.5f:1.f;
        else if(code==VK_F4)r.mirrors=!r.mirrors;
        else if(code==VK_F5&&r.renderScale==1)r.bloom=!r.bloom;
        else if(code==VK_F6)syncOn=!syncOn;
        else if(code==VK_F9)r.antialias=!r.antialias;
        else if(code==VK_F8)r.rayShadows=!r.rayShadows;
        else if(code==VK_F7){r.zoomEffects=!r.zoomEffects;game.speedEffects=r.zoomEffects;}
        return;
    }
    if(code==VK_ESCAPE){if(phase==Phase::Hangar)quit=true;else game.hangar();return;}
    if(code=='V'&&!stereo){
        if(desktop&&desktop->zoomEffects&&phase==Phase::Race){
            if(desktop->switchTime<=0){desktop->switchSign=game.firstPerson?-1.f:1.f;desktop->switchTime=.23f;}
        }else game.firstPerson=!game.firstPerson;
    }
    if(code=='M')game.sounds=!game.sounds;
    if(code=='N')game.music=!game.music;
    if(code=='H')game.rumble=!game.rumble;
    if(code=='P'){game.pause();return;}
    if(code=='R'&&phase!=Phase::Hangar){game.begin();return;}
    if(phase==Phase::Hangar){
        if(code=='C'&&!stereo){preview=!preview;if(desktop)desktop->closeup=false;}
        if(code=='Z'&&!stereo&&desktop){preview=true;desktop->closeup=!desktop->closeup;}
        if(code==VK_LEFT)game.select(-1);if(code==VK_RIGHT)game.select(1);
        if(code==VK_UP)game.switchMode(-1);if(code==VK_DOWN||code==VK_TAB)game.switchMode();
    }
    if(phase==Phase::Hangar||phase==Phase::Finish||phase==Phase::Paused){
        if(code==VK_RETURN||code==VK_SPACE||code=='A'){if(phase==Phase::Paused)game.pause();else game.begin();}
        return;
    }
    if(code==VK_UP||code=='A'||code==VK_SPACE||code=='W')game.action(Move::Jump);
    if(code==VK_DOWN||code=='B'||code=='S'||code==VK_CONTROL)game.action(Move::Duck);
}
void clickAt(int x,int y){
    if(graphics){
        if(x>=345&&x<=935&&y>=271&&y<551)keyEvent(VK_F3+(y-271)/40,true);
        else if(y>=551)keyEvent(VK_F2,true);
        return;
    }
    if(game.phase==Phase::Hangar){
        if(x>=64&&x<=449&&y>=347&&y<=420)game.select((x-64)/79-game.chosen);
        if(x>=64&&x<=449&&y>=475&&y<=530)game.switchMode(x<160?-1:1);
        if(x>=64&&x<=449&&y>=584&&y<=650)keyEvent(VK_RETURN,true);
        if(x>705&&x<952&&y>675)keyEvent('C',true);
        if(x>595&&x<=705&&y>675)keyEvent(VK_F2,true);
        if(preview&&x>=952&&x<1100&&y>675)keyEvent('Z',true);
        if(x>1100&&y>675)keyEvent('V',true);
    }else if(game.phase==Phase::Paused||game.phase==Phase::Finish){
        if(x>=380&&x<=905&&y>=495&&y<=553)keyEvent(VK_RETURN,true);
        if(y>=559&&y<609&&x>=448&&x<=834)game.hangar();
    }else game.action(Move::Jump);
}
constexpr DWORD frameStyle=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
void toggle(HWND h){
    fullscreen=!fullscreen;
    if(fullscreen){
        GetWindowRect(h,&oldBounds);MONITORINFO mon{sizeof(mon)};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mon);
        RECT r=mon.rcMonitor;SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(h,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        RECT r=oldBounds;SetWindowLongPtr(h,GWL_STYLE,frameStyle|WS_VISIBLE);
        SetWindowPos(h,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }
}
LRESULT CALLBACK handler(HWND h,UINT id,WPARAM wp,LPARAM lp){
    switch(id){
    case WM_DESTROY:quit=true;PostQuitMessage(0);return 0;
    case WM_ACTIVATEAPP:
        focused=wp!=0;
        if(!focused&&!stereo&&(game.phase==Phase::Countdown||game.phase==Phase::Race))game.pause();
        return 0;
    case WM_KEYDOWN:case WM_KEYUP:
        if(id==WM_KEYDOWN&&(lp&(1<<30)))return 0;
        if(wp==VK_F11&&id==WM_KEYDOWN){toggle(h);return 0;}
        keyEvent(int(wp),id==WM_KEYDOWN);return 0;
    case WM_LBUTTONDOWN:{RECT r{};GetClientRect(h,&r);if(r.right&&r.bottom)clickAt(GET_X_LPARAM(lp)*1280/r.right,GET_Y_LPARAM(lp)*720/r.bottom);return 0;}
    case WM_RBUTTONDOWN:game.action(Move::Duck);return 0;
    case WM_RBUTTONUP:game.action(Move::Duck,false);return 0;
    }
    return DefWindowProcW(h,id,wp,lp);
}
void pad(){
    if(graphics)return;
    static WORD prev=0;static ULONGLONG next=0;
    if(GetTickCount64()<next)return;
    XINPUT_STATE state{};if(XInputGetState(0,&state)!=ERROR_SUCCESS)next=GetTickCount64()+850;
    WORD cur=state.Gamepad.wButtons;
    struct Bind{int mask,key;};
    Bind map[]={{XINPUT_GAMEPAD_A,'A'},{XINPUT_GAMEPAD_B,'B'},{XINPUT_GAMEPAD_X,'V'},{XINPUT_GAMEPAD_Y,'R'},{XINPUT_GAMEPAD_DPAD_UP,VK_UP},{XINPUT_GAMEPAD_DPAD_DOWN,VK_DOWN},{XINPUT_GAMEPAD_DPAD_LEFT,VK_LEFT},{XINPUT_GAMEPAD_DPAD_RIGHT,VK_RIGHT},{XINPUT_GAMEPAD_BACK,VK_ESCAPE},{XINPUT_GAMEPAD_START,'P'}};
    for(auto b:map)if((prev^cur)&b.mask){
        if(b.mask==XINPUT_GAMEPAD_B&&(cur&b.mask)&&(game.phase==Phase::Paused||game.phase==Phase::Finish))game.hangar();
        else if(b.mask==XINPUT_GAMEPAD_START&&game.phase==Phase::Hangar&&(cur&b.mask))game.begin();
        else keyEvent(b.key,(cur&b.mask)!=0);
    }
    prev=cur;
}
void snapshots(bool ultra){
    Renderer r;Hud hud;r.init(nullptr,ultra?3840:1600,ultra?2160:900,nullptr,false,true);hud.init(r);
    auto snap=[&](const wchar_t* path,bool ui=true){
        if(game.phase!=Phase::Hangar){r.upload(game);r.flat(game);}
        else if(preview)r.preview(game);
        if(ui)hud.show(game,preview,graphics?&r:nullptr,syncOn);r.save(path);
    };
    if(!ultra){
        snap(L"Title.png");
        keyEvent('C',true);
        const wchar_t* photos[]={L"Seven.png",L"GV.png",L"Goose-Black.png",L"jICE.png",L"xtina-preview.png"};
        for(int i=0;i<5;i++){game.clock=.63; snap(photos[i]);game.select(1);}
        desktop=&r;keyEvent('Z',true);
        r.updateView(game,.12f,true);snap(L"Zoom.png");r.updateView(game,1.3f,true);
        const wchar_t* closePhotos[]={L"Seven-Face.png",L"GV-Face.png",L"Goose-Black-Face.png",L"jICE-Face.png",L"xtina-Face.png"};
        for(int i=0;i<5;i++){game.clock=.77; snap(closePhotos[i]);game.select(1);}
        game.clock=2.23;snap(L"Profile.png");
        keyEvent('C',true);game.clock=0;
        game.begin(517);game.step(3);game.step(game.until()+.213);snap(L"Impact.png");
        for(int miss=1;miss<6;++miss){
            game.step(game.until()+.127);
            if(miss==2){game.step(.338);snap(L"Shock.png");}
            game.step(.173);
        }
        snap(L"Trailing.png");game.hangar();
        game.select(-1);game.begin();game.step(3.86);snap(L"xtina.png");
        game.hangar();game.select(1);
    }
    keyEvent(VK_RETURN,true);game.step(3.68);if(!ultra)snap(L"Approach.png");
    if(!ultra){
        r.antialias=false;snap(L"AAControl.png");r.antialias=true;
        r.rayShadows=false;snap(L"ShadowControl.png");r.rayShadows=true;
        desktop=&r;keyEvent(VK_F2,true);keyEvent(VK_F3,true);keyEvent(VK_F4,true);
        keyEvent(VK_F7,true);if(r.zoomEffects)throw std::runtime_error("Zoom toggle failed");keyEvent(VK_F7,true);
        keyEvent(VK_F8,true);if(r.rayShadows)throw std::runtime_error("Ray toggle failed");keyEvent(VK_F8,true);
        keyEvent(VK_F9,true);if(r.antialias)throw std::runtime_error("AA toggle failed");keyEvent(VK_F9,true);
        snap(L"Graphics.png");keyEvent(VK_F3,true);keyEvent(VK_F3,true);keyEvent(VK_F4,true);
        keyEvent(VK_F2,true);desktop=nullptr;
    }
    game.step(game.until()-.255);keyEvent(VK_SPACE,true);game.step(.224);
    snap(ultra?L"Helix-4K.png":L"Jump.png");
    if(ultra)return;
    game.step(.18);if(game.run[0].points!=1)throw std::runtime_error("Jump check failed.");
    game.step(game.until()-.212);keyEvent(VK_DOWN,true);game.step(.211);snap(L"Duck.png");
    game.step(.04);keyEvent(VK_DOWN,false);if(game.run[0].points!=2)throw std::runtime_error("Duck check failed.");
    game.step(.33);game.step(-46.*std::log(9.8/10.6)+.145-game.now);snap(L"Speed.png");
    keyEvent('N',true);if(game.music)throw std::runtime_error("Music switch");keyEvent('N',true);
    keyEvent('V',true);snap(L"FirstPerson.png");
    keyEvent('P',true);snap(L"Pause.png");keyEvent('P',true);
    keyEvent('V',true);game.step(180);snap(L"Results.png");
    if(game.phase!=Phase::Finish||game.run[0].hits!=7)throw std::runtime_error("Elimination check failed.");
    keyEvent('R',true);if(game.phase!=Phase::Countdown)throw std::runtime_error("Retry check failed.");
    keyEvent(VK_ESCAPE,true);keyEvent(VK_RIGHT,true);keyEvent(VK_DOWN,true);
    if(game.mode!=Mode::Practice||game.chosen!=1)throw std::runtime_error("Selection check failed.");
}
int smokeTest(){
    // Hidden-window integration test of the swap chain, game input and UI.
    HWND probe=CreateWindowW(L"STATIC",L"Torx test",WS_POPUP,0,0,960,540,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!probe)return 3;
    {
        Renderer r;Hud hud;Feedback audio;r.init(probe,960,540,nullptr,false,true);hud.init(r);audio.init();
        hud.show(game);check(r.chain->Present(0,0));
        clickAt(245,607);game.step(4.2);r.upload(game);r.flat(game);hud.show(game);check(r.chain->Present(0,0));
        if(game.phase!=Phase::Race)return 4;
        if(audio.output)audio.output->SetVolume(0);
        // Exercise embedded buffer submission silently on machines with an audio device.
        for(int k=0;k<hallLoop;k++)audio.play({k,0,.1f,1,false},game,false,camera(game),Z);
        if(audio.voice[0]){
            XAUDIO2_VOICE_STATE state{};audio.voice[hallLoop-1]->GetState(&state);
            if(!state.BuffersQueued)return 5;
            if(!audio.musicVoice)return 9;
            audio.musicTick(true,0);
            audio.musicVoice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(!audio.musicRunning||!state.BuffersQueued)return 10;
            audio.musicTick(false,0);
        }
        desktop=&r;keyEvent('V',true);
        r.updateView(game,.06f,false);if(game.firstPerson)return 6;
        r.updateView(game,.07f,false);if(!game.firstPerson)return 7;
        r.updateView(game,.13f,false);if(r.switchTime!=0)return 8;
        desktop=nullptr;game.firstPerson=false;
        game.hangar();
    }
    DestroyWindow(probe);
    {
        Renderer r;r.init(nullptr,1152,800,nullptr,true,true);
        r.upload(game);r.flat(game);r.save(L"Visor.png");game.begin();game.step(4.115);
        r.upload(game);r.flat(game);r.save(L"VisorRun.png");
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    bool test=wcsstr(args,L"-capture")!=nullptr,ultra=wcsstr(args,L"-4k")!=nullptr;
    stereo=wcsstr(args,L"-vr")!=nullptr;
    SetProcessDPIAware();CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    try{
        if(test){if(wcsstr(args,L"-smoke"))return smokeTest();snapshots(ultra);return 0;}
        if(ultra){width=3840;height=2160;}else if(stereo||wcsstr(args,L"-720")){width=1280;height=720;}
        Renderer r;Headset xr;Feedback audio;Hud hud;
        if(stereo)xr.identify();
        WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=handler;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"TorxHelixWindow";
        RegisterClassW(&wc);int sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN);
        int factor=(std::min)(100,(std::min)(sw/18,sh/11));RECT bounds{0,0,16*factor,9*factor};AdjustWindowRect(&bounds,frameStyle,FALSE);
        int ww=bounds.right-bounds.left,wh=bounds.bottom-bounds.top;
        HWND win=CreateWindowW(wc.lpszClassName,stereo?L"TorX   /   Helix Run   •   Quest Link":L"TorX   /   Helix Run",frameStyle,(sw-ww)/2,(sh-wh)/2,ww,wh,nullptr,nullptr,instance,nullptr);
        if(!win)throw std::runtime_error("Could not create the game window.");
        desktop=&r;
        r.init(win,width,height,xr.adapter.Get(),stereo);
        if(ultra&&!stereo&&wcsstr(args,L"-performance"))r.renderScale=.5f;
        hud.init(r);audio.init();
        if(stereo){game.firstPerson=true;xr.connect(r);}
        ShowWindow(win,SW_SHOW);if(ultra)toggle(win);
        using Clock=std::chrono::steady_clock;auto prev=Clock::now();double mirrorTimer=0;
        while(!quit&&!xr.exit){
            MSG msg{};
            while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessage(&msg);}
            if(quit)break;
            if(!stereo&&focused&&syncOn&&r.frameReady){
                DWORD ready=MsgWaitForMultipleObjectsEx(1,&r.frameReady,100,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                if(ready==WAIT_OBJECT_0+1||ready==WAIT_TIMEOUT)continue;
            }
            auto now=Clock::now();double dt=(std::min)(.099,std::chrono::duration<double>(now-prev).count());prev=now;
            audio.advance(float(dt));
            if(stereo)xr.poll(game);
            if((stereo&&!xr.running)||(!stereo&&!focused)){if(audio.output)audio.output->SetVolume(0);audio.musicTick(false,0);Sleep(20);continue;}

            if(focused)pad();
            r.updateView(game,float(dt),preview);
            game.step(dt);
            for(int i=0;i<game.numCues;i++){
                Cue event=game.events[i];if(!stereo&&game.rumble&&vibration(event)>0)audio.pulse(vibration(event));
                if(stereo&&game.rumble)xr.pulse(vibration(event));
            }
            float zoom=game.phase==Phase::Hangar&&preview?std::tanh(r.portraitZoom.velocity*.32f):game.zoomSpeed();
            if(r.switchTime>0)zoom=r.switchSign*ease(1-std::abs(r.switchTime/.115f-1));
            audio.update(game,float(dt),stereo,xr.listener,xr.up,r.zoomEffects?zoom:0);
            game.numCues=0;
            if(stereo||game.phase!=Phase::Hangar)r.upload(game);
            if(stereo)xr.present(r,game);
            mirrorTimer+=dt;
            if(!stereo||mirrorTimer>.125){
                if(!stereo&&game.phase!=Phase::Hangar)r.flat(game);
                if(stereo&&game.phase!=Phase::Hangar){
                    float bg[]={.015f,.039f,.061f,1};r.ctx->ClearRenderTargetView(r.target.Get(),bg);
                }
                if(preview&&game.phase==Phase::Hangar)r.preview(game);
                hud.show(game,preview,graphics?&r:nullptr,syncOn);check(r.chain->Present(stereo||!syncOn?0:1,0),"Display");mirrorTimer=0;
            }
        }
    }catch(const std::exception& e){
        if(test){FILE* f=nullptr;fopen_s(&f,"capture-error.txt","w");if(f){fputs(e.what(),f);fclose(f);}}
        else MessageBoxA(nullptr,e.what(),"TorX Helix Run",MB_ICONERROR);
        return 2;
    }
    CoUninitialize();return 0;
}
