#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "HelixCore.h"
#include "HelixMode.generated.h"

class UProceduralMeshComponent;
class UCameraComponent;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;
class UAudioComponent;
class UTexture2D;
class UMaterialInterface;
namespace helix { struct Geo; struct SoundStage; }

UCLASS()
class TORXHELIX_API AHelixMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AHelixMode();
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
};

UCLASS()
class TORXHELIX_API AHelixPilot : public APawn
{
    GENERATED_BODY()
public:
    AHelixPilot();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

    helix::Game Race;
    bool Headset = false;
    UPROPERTY() TObjectPtr<UTexture2D> Cover;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> SuitSheets;
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> View;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Hall;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Moving;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Materials;
    UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> ArcLights;
    UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
    TSharedPtr<helix::Geo> LiveGeometry;
    float PulseTime = 0;
    void Upload(UProceduralMeshComponent* Component, const helix::Geo& Geo, bool IsHall);
    void Refresh();
    TSharedPtr<helix::SoundStage> SoundDirector;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Beds;
    void PlayFeedback(float Dt);
    void JumpPressed();
    void DuckPressed();
    void DuckReleased();
    void Accept();
    void Back();
    void NextSuit();
    void PrevSuit();
    void ModeUp();
    void ModeDown();
    void ToggleView();
    void PauseRun();
    void Again();
    void PressX();
    void PressY();
    void ToggleMusic();
    void ToggleSpeedEffects();
    void ToggleAudio();
    void ToggleHaptics();
};

UCLASS()
class TORXHELIX_API AHelixDisplay : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
