#pragma once
#include "Render.h"
#include <map>
using std::wstring;
inline wstring wide(const char* s){return wstring(s,s+strlen(s));}
inline wstring caps(const char* s){auto t=wide(s);for(auto& c:t)c=wchar_t(towupper(c));return t;}
inline wstring num(int v,int pad=0){auto n=std::to_wstring(v);while(n.length()<size_t(pad))n=L"0"+n;return n;}
constexpr UINT sea=0x62ffdc, milk=0xf3faff, frost=0x9fafbf, night=0x040e18, coral=0xff5c66, hot=0xc5e6ed, sun=0xffbc49;
inline UINT accent(int i){UINT scheme[]={0xb298ff,0x81bfff,sea,0xff85c1,0xffcc83};return scheme[i];}
struct Hud {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> type;
    ComPtr<ID2D1RenderTarget> canvas;
    ComPtr<ID2D1SolidColorBrush> paint;
    ComPtr<ID2D1Bitmap> key,cast[5];
    ComPtr<ID2D1LinearGradientBrush> shade;
    std::map<int,ComPtr<IDWriteTextFormat>> fonts;
    float scale=1,offx=0,offy=0;
    void init(Renderer& r){
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)type.GetAddressOf()));
        ComPtr<IDXGISurface> dx;check(r.output.As(&dx));
        auto prop=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        check(factory->CreateDxgiSurfaceRenderTarget(dx.Get(),&prop,&canvas),"HUD target");
        check(canvas->CreateSolidColorBrush(D2D1::ColorF(milk),&paint));
        for(int i:{101,107,108,109,110,111}){
            ImageData img(r.wic.Get(),i);
            check(canvas->CreateBitmap(D2D1::SizeU(img.w,img.h),img.pixels.data(),4*img.w,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),i==101?key.GetAddressOf():cast[i-107].GetAddressOf()));
        }
        D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(0x030b12,.99f)},{.29f,D2D1::ColorF(0x030b12,.96f)},{.58f,D2D1::ColorF(0x030b12,.39f)},{1,D2D1::ColorF(0x030b12,.02f)}};
        ComPtr<ID2D1GradientStopCollection> gs;check(canvas->CreateGradientStopCollection(stops,4,&gs));
        check(canvas->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0,0},{1280,0}),gs.Get(),&shade));
        scale=(std::min)(r.w/1280.f,r.h/720.f);offx=(r.w-scale*1280)/2;offy=(r.h-scale*720)/2;
    }
    ID2D1Brush* color(UINT c,float a=1){paint->SetColor(D2D1::ColorF(c,a));return paint.Get();}
    void rect(float x,float y,float w,float h,UINT c,float a=1){
        canvas->FillRectangle({x,y,x+w,y+h},color(c,a));
    }
    void line(float x,float y,float x2,float y2,float width,UINT c){canvas->DrawLine({x,y},{x2,y2},color(c),width);}
    void text(wstring t,float x,float y,float w,int size,UINT c=milk,int align=0,int style=0){
        int ident=size+1000*style;
        if(!fonts.count(ident)){
            auto face=style==1?L"Consolas":style==2?L"Arial":L"Segoe UI";
            auto bold=style==2?DWRITE_FONT_WEIGHT_BLACK:style==3?DWRITE_FONT_WEIGHT_REGULAR:DWRITE_FONT_WEIGHT_BOLD;
            check(type->CreateTextFormat(face,nullptr,bold,style==2?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"en-US",&fonts[ident]));
            fonts[ident]->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        auto* f=fonts[ident].Get();f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
        canvas->DrawText(t.c_str(),UINT32(t.length()),f,{x,y,x+w,y+size*1.6f},color(c));
    }
    void badge(int n,float x,float y,float size,float opacity=1){
        float cx=portraitX[n];auto dims=cast[n]->GetSize();
        D2D1_RECT_F src={(cx-114)*dims.width/1672,0,(cx+114)*dims.width/1672,228*dims.height/941};
        canvas->DrawBitmap(cast[n].Get(),D2D1::RectF(x,y,x+size,y+size),opacity,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);
    }
    void pips(float x,float y,int hits,float width,UINT c){
        for(int k=0;k<7;k++)rect(x+k*width,y,width-3,5,k>=7-hits?0x394553:hits>=5?coral:c);
    }
    void brand(float x,float y){
        for(int n=0;n<3;n++){line(x+n*10.f,y+19,x+n*10.f+9,y+1,6,sea);}
        text(L"T O R X",x+46,y-4,190,20,milk,0,2);
    }
    void hangar(const Game& g,bool preview){
        if(!preview){
        canvas->Clear(D2D1::ColorF(night));
        canvas->DrawBitmap(key.Get(),D2D1::RectF(-80,0,1360,720));
        }
        canvas->FillRectangle({0,0,1280,720},shade.Get());
        brand(62,52);
        text(L"HELIX",53,95,580,96,milk,0,2);text(L"RUN",53,177,580,96,sea,0,2);
        text(L"01   RUNNER",64,312,260,16,frost,0,1);
        text(wide(name(g.chosen)),265,309,183,19,accent(g.chosen),2);
        for(int i=0;i<5;i++){
            float x=64+i*79.f;
            bool selected=g.chosen==i;
            if(selected)rect(x-2,346,72,72,accent(i));
            else rect(x,348,68,68,night);
            badge(i,x,348,68,selected?1:.69f);
            if(selected)rect(x,417,68,3,accent(i));
        }
        text(L"02   MODE",64,447,260,16,frost,0,1);
        rect(64,477,384,51,0x112738,.94f);
        text(L"<",78,487,32,24,sea,1,1);text(L">",403,487,32,24,sea,1,1);
        text(caps(modeName(g.mode)),95,488,322,19,milk,1);
        text(g.mode==Mode::Solo?L"Run alone until your seventh miss.":g.mode==Mode::Knockout?L"Outlast three rivals. Seven hits and you’re out.":L"Keep running until everyone is out.",64,539,520,16,0xcad8e1,0,3);
        rect(64,587,384,60,sea);
        text(L"START RUN",81,602,224,22,night,0,2);
        text(L"ENTER   /   A",269,609,160,15,night,2,1);
        rect(0,674,1280,46,0x030b12,.96f);
        text(L"← →  RUNNER    ↑ ↓  MODE    V  VIEW    F11  FULLSCREEN    ESC  QUIT",64,690,985,14,0xbbcbd5,0,1);
        text(L"F2 GRAPHICS",595,689,110,15,sea,1,1);
        text(preview?L"C   COVER ART":L"C   MOTION PREVIEW",685,689,267,15,sea,1,1);
        text(g.firstPerson?L"FIRST PERSON":L"CHASE CAM",1096,689,148,15,sea,2,1);
        if(preview){text(L"Z    TOGGLE CLOSE-UP",930,689,169,14,milk,1,1);return;}
        rect(996,593,216,54,night,.9f);
        text(L"SESSION BEST",1015,613,142,14,frost,0,1);
        text(num(g.best[int(g.mode)],3),1130,604,66,23,milk,2,1);
    }
    void overlay(const Game& g){
        const auto& p=g.run[0];UINT badgeColor=accent(g.chosen);
        rect(34,30,268,88,night,.92f);rect(34,30,4,88,badgeColor);
        badge(g.chosen,48,42,64);
        text(wide(name(g.chosen)),127,42,171,15,badgeColor,0,1);
        text(num(p.points,3),124,56,125,34,milk,0,2);
        text(L"PTS",214,71,67,14,frost,2,1);
        pips(127,99,p.hits,22.5f,badgeColor);
        if(p.hits&&p.alive()){
            wchar_t lost[48];swprintf_s(lost,L"SETBACK    %.2f m",p.setback(g.now));
            rect(34,120,268,29,night,.89f);text(lost,49,125,238,15,milk,0,1);
        }
        rect(1016,30,230,g.count()==1?60.f:152.f,night,.91f);
        wchar_t speed[40];swprintf_s(speed,L"%04.1f m/s",g.speed());
        text(speed,1036,44,193,22,sea,2,1);
        text(L"SPEED",1036,47,90,15,frost,0,1);
        for(int k=1;k<g.count();++k){
            float y=43+32.f*k;auto& bot=g.run[k];UINT col=bot.alive()?accent(bot.suit):frost;
            rect(1036,y+3,4,14,col);text(wide(name(bot.suit)),1052,y,110,15,col,0,1);
            text(bot.alive()?num(bot.points,3):L"OUT",1164,y,62,15,milk,2,1);
            pips(1052,y+19,bot.hits,16,col);
        }
        if(g.phase==Phase::Countdown){
            rect(448,197,384,194,night,.91f);text(L"GET READY",448,220,384,16,sea,1,1);
            text(num(int(std::ceil(-g.now))),448,233,384,107,milk,1,2);
            rect(290,588,700,72,night,.95f);
            text(L"SPACE  /  A     JUMP",290,611,350,20,sun,1,1);
            text(L"↓  /  B     DUCK",640,611,350,20,hot,1,1);
        }else if(g.phase==Phase::Race){
            if(!p.alive()){
                rect(415,576,450,97,night,.94f);
                text(L"OUT   /   SPECTATING",415,590,450,22,coral,1);
                text(L"R  RESTART      ESC  MENU",415,633,450,16,milk,1,1);
            }else{
                const Rod& r=g.target();bool low=r.needs==Move::Jump;
                UINT col=low?sun:hot;
                float u=sat(1-float(g.until())/.96f);
                rect(479,575,322,97,night,.94f);
                rect(497,651,286,5,0x283d4c);rect(497,651,286*u,5,col);
                rect(655,647,2,12,milk);
                float sign=low?1.f:-1.f;
                for(int i=0;i<2;i++)for(float dir:{-1.f,1.f})line(518,609-sign*6+i*10,518+13*dir,609+sign*3+i*10,4,col);
                text(low?L"JUMP":L"DUCK",552,594,192,32,col,0,2);
                text(low?L"A / SPACE":L"B / DOWN",682,607,100,15,milk,2,1);
                if(r.kind||g.until()<.433){
                    text(r.kind==1?L"COOLANT VENT":r.kind==2?L"ARC DISCHARGE":L"NOW",493,577,292,13,col,1,1);
                }
                if(g.now-p.struck<.44){rect(506,122,268,45,night,.89f);text((p.electricHit?L"SHOCK    ":L"HIT    ")+num(p.hits)+L" / 7",506,131,268,21,p.electricHit?0x7deaff:coral,1,1);}
                else if(g.now-p.scored<.38){rect(535,122,210,44,night,.86f);text(L"+1    STREAK "+num(p.streak),535,133,210,18,sea,1,1);}
            }
            rect(34,636,310,36,night,.84f);
            text(L"P  PAUSE   V  VIEW   F2  GRAPHICS",48,646,290,14,frost,0,1);
        }
    }
    void results(const Game& g){
        bool pause=g.phase==Phase::Paused;
        rect(0,0,1280,720,0x030c16,.72f);
        rect(338,95,604,529,night,.95f);
        rect(338,95,604,4,sea);
        text(caps(modeName(g.mode)),382,127,516,17,sea,0,1);
        text(pause?L"PAUSED":g.count()==1?L"RUN OVER":g.rank(0)==1?g.active==0?L"TOP SCORE":L"YOU WIN":L"RESULTS",377,158,526,49,milk,0,2);
        if(pause){
            text(L"Space or A jumps over amber rods.",382,253,516,22,sun);
            text(L"Down or B slides under white rods.",382,299,516,22,hot);
            text(L"Each clear scores one. The seventh miss ends your run.",382,361,550,18,milk,0,3);
            text(g.sounds?L"M    Sound on":L"M    Sound off",382,421,170,16,frost,0,1);
            text(g.music?L"N    Music on":L"N    Music off",556,421,160,16,frost,0,1);
            text(g.rumble?L"H    Haptics on":L"H    Haptics off",722,421,172,16,frost,0,1);
        }else{
            text(L"RANK     RUNNER",382,233,345,16,frost,0,1);text(L"BEST STREAK     PTS",613,233,279,16,frost,2,1);
            int lineNo=0;
            for(int n=1;n<=g.count();++n)for(int i=0;i<g.count();i++)if(g.rank(i)==n){
                float y=266+lineNo++*54.f;const auto& p=g.run[i];
                if(i==0)rect(376,y-4,524,49,0x153439);
                text(num(n,2),388,y+4,61,22,milk,0,1);badge(p.suit,455,y,40);
                text(wide(name(p.suit))+(i?L"":L"   (you)"),506,y+4,196,20,accent(p.suit));
                text(num(p.peak),695,y+5,80,21,milk,2,1);text(num(p.points,3),802,y+5,85,21,milk,2,1);
            }
        }
        rect(380,496,520,55,sea);
        text(pause?L"RESUME   /   P":L"RUN AGAIN   /   ENTER",380,511,520,20,night,1,1);
        text(L"ESC   /   RETURN TO MENU",380,573,520,15,frost,1,1);
    }
    void show(const Game& g,bool preview=false,Renderer* settings=nullptr,bool sync=true){
        canvas->BeginDraw();
        canvas->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(offx,offy));
        if(g.phase==Phase::Hangar)hangar(g,preview);
        else if(g.phase==Phase::Finish||g.phase==Phase::Paused)results(g);
        else overlay(g);
        if(settings){
            auto& r=*settings;
            rect(0,0,1280,720,night,.76f);rect(305,111,670,498,night);rect(305,111,670,4,sea);
            text(L"GRAPHICS",345,144,500,36,milk,0,2);
            text(r.gpu,345,205,605,16,sea,0,1);
            text(L"Output   "+num(r.w)+L" × "+num(r.h),345,237,600,16,frost,0,1);
            auto row=[&](int n,const wchar_t* title,wstring value){
                float y=271+n*40.f;rect(345,y,590,35,0x122636);
                text(title,363,y+7,305,19,milk);text(value,649,y+8,265,18,sea,2,1);
            };
            row(0,L"F3    Scene resolution",num(int(100*r.renderScale))+L"%   "+num(int(r.w*r.renderScale))+L" × "+num(int(r.h*r.renderScale)));
            row(1,L"F4    Floor reflections",r.mirrors?L"On":L"Off");
            row(2,L"F5    Bloom",r.renderScale<.99f?L"Requires 100%":r.bloom?L"On":L"Off");
            row(3,L"F6    VSync",sync?L"On":L"Off");
            row(4,L"F7    Zoom and speed FX",r.zoomEffects?L"On":L"Off");
            row(5,L"F8    Ray-traced deck shadows",r.rayShadows?L"On":L"Off");
            row(6,L"F9    Anti-aliasing",r.antialias?L"On":L"Off");
            text(L"F2   CLOSE     /     CHANGES APPLY IMMEDIATELY",345,567,602,16,frost,0,1);
        }
        check(canvas->EndDraw(),"HUD paint");
    }
};
