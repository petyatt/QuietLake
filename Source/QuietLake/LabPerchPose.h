#pragma once
#include "CoreMinimal.h"

class UPoseableMeshComponent;
struct FLakeSwimmer;

// Cosmetic pose only. Physics, line tension and the hook stay with FLakeSwimmer.
struct FLabPerchPose
{
    bool Init(UPoseableMeshComponent& Skin, bool bRoachRig=false);
    void Update(UPoseableMeshComponent& Skin, const FLakeSwimmer& Swim, const FQuat& Pose,
                float Dt, bool bHooked, bool bFeed, bool bStillFins);
    float Gape=0, Vent=0;
private:
    FQuat Basis=FQuat::Identity;
    FVector Mouth=FVector::ZeroVector;
    float LeftSign=1, Units=1, Breath=0, Paddle=0, Fatigue=0, Time=0, FeedTime=2;
    TArray<FTransform> Rest;
    TArray<FQuat> Axes;
    TMap<FName,int32> Index;
    bool bOpenBind=false, bRoach=false, bFinTips=false;
};
