#include "HelixMode.h"
#include "HelixScene.h"
#include "HelixSound.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, TorxHelix, "TorxHelix");

namespace {
FVector Centimetres(helix::V P){ return FVector(P.y*100.,P.x*100.,P.z*100.); }
FVector Direction(helix::V P){return FVector(P.y,P.x,P.z);}

}
AHelixMode::AHelixMode(){
    DefaultPawnClass=AHelixPilot::StaticClass();
    HUDClass=AHelixDisplay::StaticClass();
}
void AHelixMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer){
    if(NewPlayer&&!NewPlayer->GetPawn()) RestartPlayerAtTransform(NewPlayer,FTransform::Identity);
    if(NewPlayer&&!NewPlayer->GetPawn()) Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}
AHelixPilot::AHelixPilot(){
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
    View=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));View->SetupAttachment(RootComponent);
    Hall=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Cylinders"));Hall->SetupAttachment(RootComponent);
    Moving=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DeckAndRunners"));Moving->SetupAttachment(RootComponent);
    Hall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Moving->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AutoPossessPlayer=EAutoReceiveInput::Disabled;
}
void AHelixPilot::BeginPlay(){
    Super::BeginPlay();
    SetActorTransform(FTransform::Identity);
    Headset=UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
    if(Headset){
        UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::Local);
        UHeadMountedDisplayFunctionLibrary::ResetOrientationAndPosition();
        Race.firstPerson=true;
        if(APlayerController* PC=Cast<APlayerController>(Controller)){
            for(const TCHAR* Cmd:{TEXT("r.DynamicGlobalIlluminationMethod 0"),TEXT("r.ReflectionMethod 0"),
                    TEXT("r.VolumetricFog 0"),TEXT("r.MotionBlurQuality 0"),TEXT("r.BloomQuality 0"),
                    TEXT("r.ShadowQuality 0"),TEXT("vr.PixelDensity 0.9")})PC->ConsoleCommand(Cmd,false);
        }
    }
    View->bLockToHmd=Headset;
    View->PostProcessSettings.bOverride_BloomIntensity=true;
    View->PostProcessSettings.BloomIntensity=Headset?0.f:.31f;
    if(!Headset){
        auto& Grade=View->PostProcessSettings;
        Grade.bOverride_ColorContrast=true;
        Grade.ColorContrast=FVector4(1.f,1.f,1.f,1.13f);
        Grade.bOverride_ColorGainShadows=true;
        Grade.ColorGainShadows=FVector4(.9f,.975f,1.035f,1.f);
        Grade.bOverride_ColorGainHighlights=true;
        Grade.ColorGainHighlights=FVector4(1.055f,1.015f,.963f,1.f);
    }
    View->PostProcessSettings.bOverride_MotionBlurAmount=true;View->PostProcessSettings.MotionBlurAmount=0;
    View->PostProcessSettings.bOverride_AutoExposureBias=true;View->PostProcessSettings.AutoExposureBias=0.f;
    Cover=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Helix/Helix_Run_Crew.Helix_Run_Crew"));
    for(int Index=0;Index<helix::rosterSize;++Index)
        SuitSheets.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Helix/Suit%d.Suit%d"),Index,Index)));
    for(const TCHAR* Suffix:{TEXT("ArmorLit"),TEXT("Deck"),TEXT("RackLit"),TEXT("Vault"),TEXT("Suit0"),TEXT("Suit1"),TEXT("Suit2"),TEXT("Suit3"),TEXT("Suit4"),TEXT("Face0"),TEXT("Face1"),TEXT("Face2"),TEXT("Face3"),TEXT("Face4")}){
        auto* Mat=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Helix/M_%s.M_%s"),Suffix,Suffix));
        if(!Mat){
            Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/VertexColorViewMode_ColorOnly.VertexColorViewMode_ColorOnly"));
            UE_LOG(LogTemp,Warning,TEXT("Missing Helix material %s. Run bootstrap() in Content/Python/init_unreal.py."),Suffix);
        }
        Materials.Add(Mat?Mat:UMaterial::GetDefaultMaterial(MD_Surface));
    }
    Attenuation=NewObject<USoundAttenuation>(this);
    auto& A=Attenuation->Attenuation;
    A.bAttenuate=true;A.bSpatialize=true;A.AttenuationShapeExtents=FVector(Headset?280:750,0,0);A.FalloffDistance=2100.f;
    for(int Index=0;Index<helix::clipCount;Index++){
        FString Path=Index==helix::musicLoop?TEXT("/Game/Helix/Race_Music.Race_Music"):
            (Index==8||Index==11||Index==29?FString::Printf(TEXT("/Game/Helix/Recorded_%02d.Recorded_%02d"),Index,Index):
                FString::Printf(TEXT("/Game/Helix/Drive_%02d.Drive_%02d"),Index,Index));
        Sounds.Add(LoadObject<USoundBase>(nullptr,*Path));
    }
    SoundDirector=MakeShared<helix::SoundStage>();
    for(int Index=helix::hallLoop;Index<=helix::musicLoop;Index++){
        UAudioComponent* Bed=Sounds[Index]?UGameplayStatics::SpawnSound2D(this,Sounds[Index],.001f,1.f,0.f,nullptr,false,false):nullptr;
        Beds.Add(Bed);
    }
    auto Light=[this](FRotator Rot,FLinearColor Color,float Strength,bool Shadows){
        auto* L=NewObject<UDirectionalLightComponent>(this);
        L->SetupAttachment(RootComponent);L->SetMobility(EComponentMobility::Movable);
        L->SetRelativeRotation(Rot);L->SetLightColor(Color);L->SetIntensity(Strength);
        L->SetCastShadows(Shadows&&!Headset);L->RegisterComponent();
    };
    Light(FRotator(-54,130,0),FLinearColor(.86f,.966f,1.f),5.6f,true);
    Light(FRotator(-23,-60,0),FLinearColor(.98f,.64f,.33f),1.5f,false);
    if(!Headset){
        auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
        Fog->SetupAttachment(RootComponent);Fog->SetFogDensity(.036f);Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogScatteringDistribution(.44f);Fog->RegisterComponent();
        for(int J=0;J<6;++J){
            auto* P=NewObject<UPointLightComponent>(this);
            P->SetupAttachment(RootComponent);P->SetMobility(EComponentMobility::Movable);
            P->SetRelativeLocation(Centimetres(helix::deck((J-1)*5.f,-1.4f,4.3f)));
            P->SetLightColor(J%3?FLinearColor(.72f,.91f,1):FLinearColor(1,.65f,.29f));
            P->SetAttenuationRadius(820);P->SetIntensity(3850.f);
            P->SetSourceRadius(13.f);P->SetCastShadows(J==1);
            P->SetVolumetricScatteringIntensity(1.4f);P->RegisterComponent();
        }
        auto Spot=[this](helix::V At,helix::V Aim,FLinearColor Color,float Power,bool Shadow){
            auto* S=NewObject<USpotLightComponent>(this);
            S->SetupAttachment(RootComponent);S->SetMobility(EComponentMobility::Movable);
            S->SetRelativeLocationAndRotation(Centimetres(At),Direction(Aim-At).Rotation());
            S->SetLightColor(Color);S->SetIntensity(Power);S->SetAttenuationRadius(1220);
            S->SetOuterConeAngle(43.f);S->SetInnerConeAngle(23.f);
            S->SetSourceRadius(12.f);S->SetCastShadows(Shadow);
            S->SetVolumetricScatteringIntensity(1.1f);S->RegisterComponent();
        };
        Spot({-2.65f,2.65f,5.7f},{0,.30f,.50f},FLinearColor(.59f,.86f,1.f),12400.f,true);
        Spot({-1.5f,8.3f,6.1f},{-3.3f,7.f,.8f},FLinearColor(1.f,.76f,.51f),9700.f,true);
        for(int i=0;i<4;i++){
            auto* Flash=NewObject<UPointLightComponent>(this);
            Flash->SetupAttachment(RootComponent);Flash->SetMobility(EComponentMobility::Movable);
            Flash->SetAttenuationRadius(146);Flash->SetLightColor(FLinearColor(.08f,.41f,1));
            Flash->SetCastShadows(false);Flash->SetIntensity(0);Flash->RegisterComponent();
            ArcLights.Add(Flash);
        }
    }
    helix::Geo Static;Static.lite=Headset;helix::buildHall(Static);Upload(Hall,Static,true);Refresh();
}
void AHelixPilot::Upload(UProceduralMeshComponent* Component,const helix::Geo& Geo,bool IsHall){
    // UE moves forward on X. Convert units and reverse the handedness once.
    FProcMeshSection Sections[14];TArray<int32> Map;Map.SetNumUninitialized(int32(Geo.size()));
    TArray<uint8> Ids;Ids.SetNumUninitialized(int32(Geo.size()));
    for(int32 Id=0;Id<Map.Num();++Id){
        const auto& In=Geo.vertices[Id];
        const auto& P=In.pos;const float Marker=In.rgb.z;
        uint8 Slot=Marker<-5.5f?uint8(-Marker-2):IsHall&&Marker<0?uint8(-Marker):0;
        Ids[Id]=Slot;
        FProcMeshSection& S=Sections[Slot];
        FProcMeshVertex Out;
        Out.Position=Centimetres(P);Out.Normal=Direction(In.normal).GetSafeNormal();
        FVector Side=FVector::CrossProduct(FVector::UpVector,Out.Normal).GetSafeNormal();
        if(Side.IsNearlyZero())Side=FVector::ForwardVector;
        Out.Tangent=FProcMeshTangent(Side,false);
        const float Angle=FMath::Atan2(P.y,helix::radius+P.x);
        helix::V RGB=In.rgb;
        if(Slot==1){
            Out.UV0=FVector2D(.366f*(FMath::Sqrt(FMath::Square(P.x+helix::radius)+P.y*P.y)-helix::radius),P.z/.12f*.328f);
            RGB={.09f,.12f,.15f};
        }else if(Slot==2){Out.UV0=FVector2D(Angle*6.366198f,-P.z*.479f);RGB={.03f,.06f,.07f};}
        else if(Slot==3){Out.UV0=FVector2D(.32f+Angle*.477465f,.55f-P.z*.025f);RGB={.04f,.08f,.09f};}
        else if(Slot>=4){Out.UV0=FVector2D(RGB.x,RGB.y);RGB={.17f,.18f,.2f};}
        else if(Marker<0)RGB=(Marker<-4.5f?helix::pink:helix::amber)+helix::V{.04f,.16f,.44f}*In.rgb.y;
        float Peak=FMath::Max3(RGB.x,RGB.y,RGB.z);
        float Glow=Marker<-3.5f?.78f:Peak>1.f?.47f:Peak>.65f?.063f:.012f;
        Out.Color=FLinearColor(RGB.x,RGB.y,RGB.z,Glow).ToFColor(false);
        S.SectionLocalBox+=Out.Position;Map[Id]=S.ProcVertexBuffer.Add(Out);
    }
    for(size_t T=0;T<Geo.indices.size();T+=3){
        uint32 A=Geo.indices[T],B=Geo.indices[T+1],C=Geo.indices[T+2];
        auto& Index=Sections[Ids[A]].ProcIndexBuffer;
        Index.Add(Map[A]);Index.Add(Map[B]);Index.Add(Map[C]);
    }
    for(int32 Slot=0;Slot<(IsHall?4:14);Slot++){
        if(!IsHall&&Slot>0&&Slot<4)continue;
        auto& S=Sections[Slot];S.bEnableCollision=false;S.bSectionVisible=true;
        Component->SetProcMeshSection(Slot,S);
        if(Component->GetMaterial(Slot)!=Materials[Slot].Get())Component->SetMaterial(Slot,Materials[Slot]);
    }
}
void AHelixPilot::Refresh(){
    const auto Cam=helix::camera(Race,Headset);
    if(!Headset){
        for(int i=0;i<ArcLights.Num();i++){
            const auto& R=Race.run[i];
            const float Energy=i<Race.count()?R.shock(Race.now):0.f;
            if(Energy>0){
                const float Age=float(Race.now-R.struck);
                const float Path=helix::ease(Age/.27f);
                const float Height=helix::mix(.31f,1.34f,R.hitLow?Path:1-Path)+.61f*R.air(Race.now);
                ArcLights[i]->SetRelativeLocation(Centimetres(helix::deck(Race.originShift()-R.setback(Race.now),helix::lane[i],Height)));
            }
            ArcLights[i]->SetIntensity(265.f*Energy);
        }
        const float Strength=FMath::Abs(Race.zoomSpeed());
        auto& Post=View->PostProcessSettings;
        Post.bOverride_VignetteIntensity=true;Post.VignetteIntensity=.26f+.32f*Strength;
        Post.bOverride_SceneFringeIntensity=true;Post.SceneFringeIntensity=.62f*Strength;
        Post.MotionBlurAmount=.17f*Strength;
        View->SetRelativeLocationAndRotation(Centimetres(Cam.eye),Direction(Cam.target-Cam.eye).Rotation());
        View->SetFieldOfView(Race.firstPerson?106.f:FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Cam.vfov*.5f))*16.f/9.f)));
    }else{
        // bLockToHmd drives the camera relative to its parent. Offset only the camera origin.
        if(View->GetAttachParent()==RootComponent){
            auto* Pivot=NewObject<USceneComponent>(this);Pivot->SetupAttachment(RootComponent);
            Pivot->SetRelativeLocation(Centimetres(Cam.eye));Pivot->RegisterComponent();
            View->AttachToComponent(Pivot,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        }
    }
    if(!LiveGeometry.IsValid())LiveGeometry=MakeShared<helix::Geo>();
    auto& Mesh=*LiveGeometry;Mesh.lite=Headset;helix::dynamicScene(Mesh,Race,Headset);Upload(Moving,Mesh,false);
}
void AHelixPilot::PlayFeedback(float Dt){
    APlayerController* PC=Cast<APlayerController>(Controller);
    for(int i=0;i<Race.numCues;i++){
        const auto Event=Race.events[i];
        const float Amp=helix::vibration(Event);
        if(Race.rumble&&PC&&Amp>0){
            float Duration=Amp>.6f?.14f:.043f;
            if(Headset){PC->SetHapticsByValue(.62f,Amp,EControllerHand::Right);PulseTime=Duration;}
            else PC->PlayDynamicForceFeedback(Amp,Duration,true,true,true,true,EDynamicForceFeedbackAction::Start,FDynamicForceFeedbackHandle());
        }
    }
    auto& Stage=*SoundDirector;
    Stage.frame(Race,Dt,Headset?0.f:Race.zoomSpeed());
    for(int Index=0;Index<Beds.Num();Index++)if(IsValid(Beds[Index].Get())){
        Beds[Index]->SetVolumeMultiplier(!Race.sounds?0.f:Index==2?Stage.song:Index==1?Stage.air:Stage.hall);
        if(Index==1)Beds[Index]->SetPitchMultiplier(Stage.rateAir);
    }
    for(int i=0;i<Stage.count;i++){
        const auto& S=Stage.shots[i];
        if(!Sounds[S.clip])continue;
        if(S.centered)UGameplayStatics::PlaySound2D(this,Sounds[S.clip],S.gain,S.pitch);
        else UGameplayStatics::PlaySoundAtLocation(this,Sounds[S.clip],Centimetres(helix::origin(S,Race,Headset)),
            FRotator::ZeroRotator,S.gain,S.pitch,0.f,Attenuation);
    }
    Race.numCues=0;
}
void AHelixPilot::Tick(float DeltaSeconds){
    Super::Tick(DeltaSeconds);
    if(PulseTime>0&&(PulseTime-=DeltaSeconds)<=0)
        if(auto* PC=Cast<APlayerController>(Controller))PC->SetHapticsByValue(0,0,EControllerHand::Right);
    Race.step(FMath::Min(DeltaSeconds,.1f));PlayFeedback(DeltaSeconds);Refresh();
}
void AHelixPilot::EndPlay(const EEndPlayReason::Type Reason){
    if(PulseTime>0)if(auto* PC=Cast<APlayerController>(Controller))PC->SetHapticsByValue(0,0,EControllerHand::Right);
    for(auto& Bed:Beds)if(IsValid(Bed.Get()))Bed->Stop();
    Super::EndPlay(Reason);
}
void AHelixPilot::SetupPlayerInputComponent(UInputComponent* Input){
    Super::SetupPlayerInputComponent(Input);
#define HELIX_BIND(Name, Fn) Input->BindAction(TEXT(Name),IE_Pressed,this,&AHelixPilot::Fn)
    HELIX_BIND("Music",ToggleMusic);HELIX_BIND("SpeedEffects",ToggleSpeedEffects);
    HELIX_BIND("Leap",JumpPressed);HELIX_BIND("Slide",DuckPressed);
    Input->BindAction(TEXT("Slide"),IE_Released,this,&AHelixPilot::DuckReleased);
    HELIX_BIND("Accept",Accept);HELIX_BIND("Cancel",Back);
    HELIX_BIND("Next",NextSuit);HELIX_BIND("Prev",PrevSuit);
    HELIX_BIND("UpMode",ModeUp);HELIX_BIND("DownMode",ModeDown);
    Input->BindAction(TEXT("DownMode"),IE_Released,this,&AHelixPilot::DuckReleased);
    HELIX_BIND("View",ToggleView);HELIX_BIND("Freeze",PauseRun);HELIX_BIND("Again",Again);
    HELIX_BIND("TouchX",PressX);HELIX_BIND("TouchY",PressY);HELIX_BIND("Quiet",ToggleAudio);HELIX_BIND("Motors",ToggleHaptics);
#undef HELIX_BIND
}
void AHelixPilot::JumpPressed(){if(Race.phase==helix::Phase::Race)Race.action(helix::Move::Jump);else if(Race.phase!=helix::Phase::Countdown)Accept();}
void AHelixPilot::DuckPressed(){if(Race.phase==helix::Phase::Finish||Race.phase==helix::Phase::Paused)Back();else Race.action(helix::Move::Duck);}
void AHelixPilot::DuckReleased(){Race.action(helix::Move::Duck,false);}
void AHelixPilot::Accept(){if(Race.phase==helix::Phase::Hangar||Race.phase==helix::Phase::Finish)Race.begin();else Race.pause();}
void AHelixPilot::Back(){Race.hangar();}
void AHelixPilot::NextSuit(){Race.select(1);}
void AHelixPilot::PrevSuit(){Race.select(-1);}
void AHelixPilot::ModeUp(){if(Race.phase==helix::Phase::Hangar)Race.switchMode(-1);else Race.action(helix::Move::Jump);}
void AHelixPilot::ModeDown(){if(Race.phase==helix::Phase::Hangar)Race.switchMode();else Race.action(helix::Move::Duck);}
void AHelixPilot::ToggleView(){if(!Headset)Race.firstPerson=!Race.firstPerson;}
void AHelixPilot::PauseRun(){Race.pause();}
void AHelixPilot::Again(){if(Race.phase!=helix::Phase::Hangar)Race.begin();}
void AHelixPilot::PressX(){if(Race.phase==helix::Phase::Hangar)Race.switchMode();else Race.pause();}
void AHelixPilot::PressY(){if(Race.phase==helix::Phase::Hangar)Race.select(1);else if(!Race.run[0].alive())Again();else UHeadMountedDisplayFunctionLibrary::ResetOrientationAndPosition();}
void AHelixPilot::ToggleMusic(){Race.music=!Race.music;}
void AHelixPilot::ToggleSpeedEffects(){Race.speedEffects=!Race.speedEffects;}
void AHelixPilot::ToggleAudio(){Race.sounds=!Race.sounds;}
void AHelixPilot::ToggleHaptics(){Race.rumble=!Race.rumble;}
