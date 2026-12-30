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
        bool impactTest=argc>5&&atoi(argv[5])!=0;
        printf("Scripted impact sequence: %s\n",impactTest?"on":"off");
        printf("Anti-aliasing: %s\n",gfx.antialias?"on":"off");
        printf("Deck shadow rays: %s\n",gfx.rayShadows?"on":"off");
        ComPtr<IDXGIDevice> api;check(gfx.dev.As(&api));
        ComPtr<IDXGIAdapter> a;check(api->GetAdapter(&a));DXGI_ADAPTER_DESC desc{};a->GetDesc(&desc);
        printf("D3D11 adapter: %ls\n",desc.Description);
        if(desc.VendorId==0x1414){puts("Software rendering only. No representative hardware benchmark.");return 0;}
        auto query=[&](D3D11_QUERY kind){
            ComPtr<ID3D11Query> result;
            D3D11_QUERY_DESC description{kind,0};
            check(gfx.dev->CreateQuery(&description,&result));
            return result;
        };
        // Mirror the two-frame queue in the desktop launcher. A fence on every
        // submission serializes simulation and rendering.
        struct FrameQueries {ComPtr<ID3D11Query> done,disjoint,start,end;};
        FrameQueries commands[2];
        for(auto& frame:commands)frame={query(D3D11_QUERY_EVENT),query(D3D11_QUERY_TIMESTAMP_DISJOINT),
                                         query(D3D11_QUERY_TIMESTAMP),query(D3D11_QUERY_TIMESTAMP)};
        std::vector<float> frames,gpuFrames;
        game.begin(513);game.step(3);
        auto start=clock::now();float dt=1.f/60;
        auto previous=clock::now();
        bool hitRegular=false,hitCharged=false;
        for(int i=0;i<362;++i){
            auto& frame=commands[i%2];
            if(i>=2){
                auto reading=clock::now();
                HRESULT result;
                while((result=gfx.ctx->GetData(frame.done.Get(),nullptr,0,D3D11_ASYNC_GETDATA_DONOTFLUSH))==S_FALSE){
                    if(std::chrono::duration<double>(clock::now()-reading).count()>4)throw std::runtime_error("GPU timeout");
                    SwitchToThread();
                }
                check(result,"Benchmark fence");
                auto completed=clock::now();
                if(i>=14){
                    frames.push_back(std::chrono::duration<float,std::milli>(completed-previous).count());
                    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clockData{};
                    UINT64 a=0,b=0;
                    if(gfx.ctx->GetData(frame.disjoint.Get(),&clockData,sizeof(clockData),0)==S_OK&&
                       gfx.ctx->GetData(frame.start.Get(),&a,sizeof(a),0)==S_OK&&
                       gfx.ctx->GetData(frame.end.Get(),&b,sizeof(b),0)==S_OK&&
                       !clockData.Disjoint&&clockData.Frequency&&b>=a)
                        gpuFrames.push_back(float(1000.*double(b-a)/clockData.Frequency));
                }
                previous=completed;
            }
            int bar=game.target().number;
            bool skipAction=impactTest&&(bar==1||bar==3);
            if(!skipAction&&game.until()<.24&&game.now-game.run[0].moved>.49){
                game.action(game.target().needs);game.action(Move::Duck,false);
            }
            game.step(dt);
            for(int j=0;j<game.numCues;++j){
                const auto& cue=game.events[j];
                if(cue.runner!=0)continue;
                hitRegular|=cue.what==Signal::Hit;
                hitCharged|=cue.what==Signal::Shock;
            }
            game.numCues=0;gfx.upload(game);
            gfx.ctx->Begin(frame.disjoint.Get());
            gfx.ctx->End(frame.start.Get());
            gfx.flat(game);hud.show(game);
            gfx.ctx->End(frame.end.Get());
            gfx.ctx->End(frame.disjoint.Get());
            gfx.ctx->End(frame.done.Get());gfx.ctx->Flush();
            if(std::chrono::duration<double>(clock::now()-start).count()>12)break;
        }
        if(impactTest){
            if(!hitRegular||!hitCharged)throw std::runtime_error("Impact benchmark requires both regular and charged hits");
            puts("Regular and charged impacts confirmed");
        }
        if(frames.size()<5){puts("Not enough frames.");return 0;}
        std::sort(frames.begin(),frames.end());
        double avg=std::accumulate(frames.begin(),frames.end(),0.)/frames.size();
        printf("Windows %u x %u, scene %.0f%%, match camera + HUD, offscreen, two frames in flight, no VSync, 12 warmup frames\n",gfx.w,gfx.h,gfx.renderScale*100);
        printf("%zu samples, mean %.2f ms (%.1f FPS equivalent), median %.2f ms, p95 %.2f ms\n",frames.size(),avg,1000./avg,frames[frames.size()/2],frames[frames.size()*95/100]);
        if(!gpuFrames.empty()){
            std::sort(gpuFrames.begin(),gpuFrames.end());
            printf("GPU timestamps: %zu samples, median %.2f ms, p95 %.2f ms\n",
                   gpuFrames.size(),gpuFrames[gpuFrames.size()/2],gpuFrames[gpuFrames.size()*95/100]);
        }
    }catch(const std::exception& e){puts(e.what());return 2;}
}
