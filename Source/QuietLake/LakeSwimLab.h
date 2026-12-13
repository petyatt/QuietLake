#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "LakeSwimmer.h"
#include "LabPerchPose.h"
#include "SwimPool.h"
#include "LakeSwimLab.generated.h"

struct FPerchCameraZoom
{
    float Steps=0, Target=0;

    float Update(float Wheel,float Dt)
    {
        // Six notches double the distance. Limit travel before interpolation
        // so reversing the wheel at either end responds immediately.
        Target=FMath::Clamp(Target-Wheel,-3.f,12.f);
        Steps=FMath::Lerp(Steps,Target,1.f-FMath::Exp(-16.f*Dt));
        return FMath::Exp2(Steps/6.f);
    }
};

struct FPerchCameraOrbit
{
    bool bManual=false;
    double YawOffset=0, Pitch=0;

    FVector Update(const FVector& Preset,const FVector& Side,bool bDragging,float DX,float DY)
    {
        if(!bManual)
        {
            if(!bDragging || (DX==0 && DY==0)) return Preset;
            const FRotator Start=Preset.Rotation();
            YawOffset=Start.Yaw-Side.Rotation().Yaw;
            Pitch=Start.Pitch;
            bManual=true;
        }
        if(bDragging)
        {
            // Mouse deltas already measure travel over this frame.
            YawOffset=FRotator::NormalizeAxis(YawOffset+.21*DX);
            Pitch=FMath::Clamp(Pitch+.21*DY,-88.,88.);
        }
        return FRotator(Pitch,Side.Rotation().Yaw+YawOffset,0).Vector();
    }
};

// Opt-in laboratory map mode. Never spawned by the lake's normal game mode.
UCLASS()
class QUIETLAKE_API ALakeSwimLab : public AActor
{
    GENERATED_BODY()
public:
    ALakeSwimLab();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    FLakeSwimmer Swimmer;
    UPROPERTY() TObjectPtr<class ALakeFish> Fish;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Perch;
    FLabPerchPose PerchPose;
    bool bRoach=false, bFry=false;
    FPerchCameraZoom BodyZoom, HeadZoom;
    FPerchCameraOrbit CameraOrbit;
    FSwimPool Pool;
    bool bPoolView=false;
    void BuildPool();
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Tiles;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Water;
    UPROPERTY() TArray<TObjectPtr<class AStaticMeshActor>> Deck;
    bool bClose=false, bDemo=false, bCapture=false;
    int32 Frame=0;
    UPROPERTY() TObjectPtr<class ACameraActor> Camera;
    UPROPERTY() TArray<TObjectPtr<class APointLight>> Lamps;
    TArray<FVector> LampOffsets;
    FVector ViewSide=FVector(0,-1,0);
    FVector CameraTrail=FVector::ZeroVector;
    UPROPERTY() TObjectPtr<class AStaticMeshActor> Floor;
    // Effort of an unhurried swim, about one body length a second.
    static constexpr float Easy=0.15f;
    // The water's surface and the bottom: the fish starts 40 cm deep, 60 cm above the bottom.
    static constexpr float SurfaceZ=40;
    static constexpr float FloorZ=-60;
    float Elapsed=0, BodyLength=30, BodyGrams=350, LastPitch=0;
    bool bSideView=false, bHooked=false;
    void StartFish();
    int32 NextShot=0;
    bool bAuto=false;
};

UCLASS()
class QUIETLAKE_API ALakeSwimLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ALakeSwimLabMode();
    virtual void BeginPlay() override;
};
