#include "HelixMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HelixMesh.h"
void AHelixDisplay::DrawHUD(){
    Super::DrawHUD();
    auto* Pilot=PlayerOwner?Cast<AHelixPilot>(PlayerOwner->GetPawn()):nullptr;
    if(!Pilot||!Canvas||Pilot->Headset)return;
    const auto& G=Pilot->Race;
    const auto& You=G.run[0];
    float W=Canvas->SizeX,H=Canvas->SizeY,Scale=FMath::Min(W/1280.f,H/720.f);
    float Left=(W-1280*Scale)/2,Top=(H-720*Scale)/2;
    FLinearColor White(.89f,.945f,1),Cyan(.115f,.965f,.74f),Gold(1,.47f,.055f),Dark(.003f,.009f,.015f,.92f),Soft(.55f,.71f,.8f);
    auto Box=[&](float X0,float Y0,float Width,float Height,FLinearColor Color){
        DrawRect(Color,Left+X0*Scale,Top+Y0*Scale,Width*Scale,Height*Scale);
    };
    auto Write=[&](FString Line,float X0,float Y0,float Size,FLinearColor C,bool Center=false){
        UFont* Font=GEngine->GetLargeFont();float TW,TH;
        GetTextSize(Line,TW,TH,Font,1.f);
        float Ratio=Size*Scale/FMath::Max(1.f,TH);
        DrawText(Line,C,Left+X0*Scale-(Center?TW*Ratio*.5f:0),Top+Y0*Scale,Font,Ratio);
    };
    auto RunnerName=[&](int I){const char* Value=helix::name(G.run[I].suit);return FString(UTF8_TO_TCHAR(Value));};
    auto ColorFor=[&](int I){auto V=helix::suitGlow(I);return FLinearColor(V.x,V.y,V.z,1);};
    auto TextMode=[&](){const char* Value=helix::modeName(G.mode);return FString(UTF8_TO_TCHAR(Value)).ToUpper();};
    using helix::Phase;
    if(G.phase==Phase::Hangar){
        if(Pilot->Cover)DrawTexture(Pilot->Cover,Left-80*Scale,Top,1440*Scale,720*Scale,0,0,1,1);
        Box(0,0,514,720,Dark);Box(54,61,81,4,Cyan);
        Write(TEXT("T O R X"),54,84,22,White);
        Write(TEXT("HELIX"),50,137,87,White);Write(TEXT("RUN"),50,224,87,Cyan);
        Write(TEXT("LEFT / RIGHT     RUNNER"),56,346,17,Soft);
        Write(RunnerName(0),54,379,33,ColorFor(You.suit));
        if(Pilot->SuitSheets.IsValidIndex(You.suit)&&Pilot->SuitSheets[You.suit]){
            DrawTexture(Pilot->SuitSheets[You.suit],Left+379*Scale,Top+343*Scale,72*Scale,72*Scale,
                (helix::portraitX[You.suit]-114)/1672.f,0,228.f/1672.f,228.f/941.f);
        }
        Write(TEXT("UP / DOWN        MODE"),56,444,17,Soft);Write(TextMode(),54,473,33,White);
        Box(55,547,396,62,Cyan);Write(TEXT("ENTER   /   START RUN"),253,565,24,Dark,true);
        Write(TEXT("V  VIEW       P  PAUSE       R  RESTART"),56,647,16,Soft);
        return;
    }
    if(G.phase==Phase::Paused||G.phase==Phase::Finish){
        bool Paused=G.phase==Phase::Paused;
        Box(0,0,1280,720,FLinearColor(0,0,0,.61f));Box(335,115,610,490,Dark);Box(335,115,610,4,Cyan);
        Write(Paused?TEXT("PAUSED"):G.count()>1&&G.rank(0)==1?TEXT("TOP RANK"):TEXT("RESULTS"),383,157,46,White);
        if(Paused){
            Write(TEXT("SPACE / A     Jump the amber rods"),384,270,22,Gold);
            Write(TEXT("DOWN / B     Duck under white rods"),384,321,22,White);
            Write(TEXT("M   Sound       H   Haptics       R   Restart"),384,402,19,Soft);
        }else{
            int Row=0;
            for(int Rank=1;Rank<=G.count();++Rank)for(int I=0;I<G.count();++I)if(G.rank(I)==Rank){
                float Y0=243+Row++*57.f;
                Write(FString::Printf(TEXT("%02d     %s%s"),Rank,*RunnerName(I),I==0?TEXT("    (YOU)"):TEXT("")),387,Y0,23,ColorFor(G.run[I].suit));
                Write(FString::Printf(TEXT("%03d  PTS"),G.run[I].points),766,Y0,22,White);
            }
        }
        Write(Paused?TEXT("P    RESUME"):TEXT("ENTER    RUN AGAIN"),640,502,25,Cyan,true);
        Write(TEXT("ESC    MAIN MENU"),640,550,17,Soft,true);return;
    }
    Box(32,30,250,99,Dark);Write(RunnerName(0),49,44,20,Cyan);
    Write(FString::Printf(TEXT("%03d    PTS"),You.points),49,69,28,White);
    for(int I=0;I<7;I++)Box(49+I*31.f,109,27,6,I<7-You.hits?Cyan:Soft*.15f);
    if(You.hits&&You.alive()){
        Box(32,131,250,32,Dark);
        Write(FString::Printf(TEXT("SETBACK   %.2f m"),You.setback(G.now)),49,136,16,White);
    }
    Box(1004,30,244,56+G.count()*24.f,Dark);
    Write(FString::Printf(TEXT("%.1f m/s"),G.speed()),1026,43,23,Cyan);
    for(int I=1;I<G.count();++I){
        Write(FString::Printf(TEXT("%s    %03d  %s"),*RunnerName(I),G.run[I].points,G.run[I].alive()?TEXT(""):TEXT("OUT")),
              1026,56+29.f*I,17,ColorFor(G.run[I].suit));
    }
    if(G.phase==Phase::Countdown){
        Write(FString::FromInt(FMath::CeilToInt(-G.now)),640,239,110,White,true);
        Box(260,581,760,75,Dark);
        Write(TEXT("SPACE / A    JUMP          DOWN / B    DUCK"),640,603,25,White,true);
    }else if(!You.alive()){
        Box(401,574,478,82,Dark);Write(TEXT("SPECTATING      R  RETRY"),640,598,26,White,true);
    }else{
        bool Jump=G.target().needs==helix::Move::Jump;FLinearColor C=Jump?Gold:White;
        Box(445,569,390,103,Dark);
        Write(Jump?TEXT("JUMP    SPACE / A"):TEXT("DUCK    DOWN / B"),640,592,27,C,true);
        Box(464,641,352,7,Soft*.26f);Box(464,641,352*helix::sat(1-float(G.until()/.96)),7,C);
        Box(658,637,3,15,White);
        if(G.now-You.struck<.38)Write(FString::Printf(TEXT("HIT  %d / 7"),You.hits),640,104,23,FLinearColor::Red,true);
        else if(G.now-You.scored<.32)Write(TEXT("+1"),640,104,23,Cyan,true);
    }
}
