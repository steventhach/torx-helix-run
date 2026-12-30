#include "../Desktop/Hud.h"
#include <chrono>
#include <numeric>
#include <algorithm>
int main(int argc,char** argv){
    using clock=std::chrono::steady_clock;
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    try {
        Renderer gfx;Hud hud;Game game;
        unsigned int width=argc>1?unsigned(atoi(argv[1])):3840;
        gfx.init(nullptr,width,width*9/16,nullptr,false);hud.init(gfx);
        if(argc>2)gfx.renderScale=float(atof(argv[2]));
        gfx.rayShadows=argc<4||atoi(argv[3])!=0;
        gfx.antialias=argc<5||atoi(argv[4])!=0;
        printf("Anti-aliasing: %s\n",gfx.antialias?"on":"off");
        printf("Deck shadow rays: %s\n",gfx.rayShadows?"on":"off");
        ComPtr<IDXGIDevice> api;check(gfx.dev.As(&api));
        ComPtr<IDXGIAdapter> a;check(api->GetAdapter(&a));DXGI_ADAPTER_DESC desc{};a->GetDesc(&desc);
        printf("D3D11 adapter: %ls\n",desc.Description);
        if(desc.VendorId==0x1414){puts("Software rendering only. No representative hardware benchmark.");return 0;}
        ComPtr<ID3D11Query> done;D3D11_QUERY_DESC q{D3D11_QUERY_EVENT,0};check(gfx.dev->CreateQuery(&q,&done));
        std::vector<float> frames;game.begin(513);game.step(3);
        auto start=clock::now();float dt=1.f/60;
        for(int i=0;i<192;++i){
            auto k=clock::now();
            if(game.until()<.24&&game.now-game.run[0].moved>.49){
                game.action(game.gates[0].needs);game.action(Move::Duck,false);
            }
            game.step(dt);game.numCues=0;gfx.upload(game);gfx.flat(game);hud.show(game);
            gfx.ctx->End(done.Get());gfx.ctx->Flush();
            while(gfx.ctx->GetData(done.Get(),nullptr,0,0)==S_FALSE){
                if(std::chrono::duration<double>(clock::now()-k).count()>4)throw std::runtime_error("GPU timeout");
                SwitchToThread();
            }
            float elapsed=std::chrono::duration<float,std::milli>(clock::now()-k).count();
            if(i>=12)frames.push_back(elapsed);
            // Keep the camera path identical between graphics settings.
            if(std::chrono::duration<double>(clock::now()-start).count()>12)break;
        }
        if(frames.size()<5){puts("Not enough frames.");return 0;}
        std::sort(frames.begin(),frames.end());
        double avg=std::accumulate(frames.begin(),frames.end(),0.)/frames.size();
        printf("Windows %u x %u, scene %.0f%%, match camera + HUD, offscreen, one frame in flight, no VSync, 12 warmup frames\n",gfx.w,gfx.h,gfx.renderScale*100);
        printf("%zu samples, mean %.2f ms (%.1f FPS equivalent), median %.2f ms, p95 %.2f ms\n",frames.size(),avg,1000./avg,frames[frames.size()/2],frames[frames.size()*95/100]);
    }catch(const std::exception& e){puts(e.what());return 2;}
}
