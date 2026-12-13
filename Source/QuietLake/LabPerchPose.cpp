#include "LabPerchPose.h"
#include "LakeSwimmer.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"

bool FLabPerchPose::Init(UPoseableMeshComponent& Skin, bool bRoachRig)
{
    const auto& Ref=Skin.GetSkinnedAsset()->GetRefSkeleton();
    Rest=Ref.GetRefBonePose();
    Index.Reset();
    Axes.Reset();
    TArray<FTransform> Global=Rest;
    for(int32 I=0; I<Rest.Num(); ++I)
    {
        Index.Add(Ref.GetBoneName(I),I);
        int32 Parent=Ref.GetParentIndex(I);
        if(Parent!=INDEX_NONE) Global[I]=Rest[I]*Global[Parent];
    }
    for(const TCHAR* Required : {TEXT("Root"),TEXT("Head"),TEXT("Jaw"),TEXT("Upper"),
        TEXT("PecL"),TEXT("PecR"),TEXT("GillL"),TEXT("GillR"),TEXT("EyeL"),TEXT("EyeR"),
        TEXT("PelvicL"),TEXT("PelvicR"),TEXT("Anal"),TEXT("FanTop"),TEXT("FanBottom")})
        if(!Index.Contains(FName(Required))) return false;
    for(int32 I=0; I<8; ++I)
    {
        if(!Index.Contains(FName(*FString::Printf(TEXT("Spine%d"),I)))) return false;
        if(I<6 && !Index.Contains(FName(*FString::Printf(TEXT("Dorsal%d"),I)))) return false;
    }
    bRoach=bRoachRig;
    bFinTips=Index.Contains(TEXT("PecTipL"));
    if(bFinTips!=Index.Contains(TEXT("PecTipR")) || (bRoach && !bFinTips)) return false;
    bOpenBind=bFinTips && !bRoach;
    auto Point=[&](FName Name){return Global[Index.FindChecked(Name)].GetLocation();};
    Mouth=Point("Head");
    const FVector Axis=Mouth-Point("Spine0");
    Units=Axis.Size()/20;
    if(Units<KINDA_SMALL_NUMBER) return false;
    Basis=FRotationMatrix::MakeFromXZ(Axis,Point("Dorsal1")-Mouth).ToQuat();
    LeftSign=Basis.UnrotateVector(Point("PecL")-Mouth).Y>=0?1.f:-1.f;
    for(const auto& B:Global) Axes.Add(B.GetRotation().Inverse()*Basis);
    UE_LOG(LogTemp,Display,TEXT("LAB_PERCH bones %d units %.3f forward %s back %s"),Rest.Num(),Units,
           *Basis.GetAxisX().ToString(),*Basis.GetAxisZ().ToString());
    return true;
}

void FLabPerchPose::Update(UPoseableMeshComponent& Skin,const FLakeSwimmer& Swim,const FQuat& Pose,
                           float Dt,bool bHooked,bool bFeed,bool bStillFins)
{
    const FQuat World=Pose*Basis.Inverse();
    const float Scale=Swim.Length/(100*Units);
    Skin.SetWorldTransform(FTransform(World,Swim.P[0]-World.RotateVector(Mouth*Scale),FVector(Scale)));
    auto& Local=Skin.BoneSpaceTransforms;
    Local=Rest;
    // Express rotations in each bone's bind frame. No readback of last frame's pose.
    auto Set=[&](FName Name,const FQuat& Rotation)
    {
        int32 I=Index.FindChecked(Name);
        Local[I].SetRotation((Rest[I].GetRotation()*Axes[I]*Rotation*Axes[I].Inverse()).GetNormalized());
    };
    auto Rotate=[&](FName Name,float Pitch,float Yaw=0,float Roll=0)
    { Set(Name,FRotator(Pitch,Yaw,Roll).Quaternion()); };

    Time+=Dt;
    const float Dry=1-Swim.WaterShare();
    const float Speed=Swim.Velocity().Size()/Swim.Length;
    const float Demand=FMath::Clamp(Swim.Drive*.78f+Dry+.2f*Swim.MuscleUse+(bHooked?.18f:0.f),0.f,1.f);
    Fatigue=FMath::FInterpTo(Fatigue,Demand,Dt,Demand>Fatigue?3.f:.42f);
    const float Tempo=FMath::Clamp(FMath::Sqrt(20.f/Swim.Length),1.f,1.55f);
    Breath+=Dt*Tempo*UE_TWO_PI*(.94f+1.03f*Fatigue+.055f*FMath::Sin(1.6f*Time));
    Paddle+=Dt*Tempo*(6.5f+5*Fatigue+.6f*FMath::Sin(Time));
    FeedTime=bFeed?0.f:FeedTime+Dt;
    const float Take=FMath::SmoothStep(0.f,.12f,FeedTime)*(1-FMath::SmoothStep(.16f,.39f,FeedTime));
    const float Pump=.5f-.5f*FMath::Cos(Breath);
    const float Breathing=(3.8f+6*Fatigue+5*Dry)*Pump+(bHooked?2.3f:0.f);
    Vent=(2.6f+2.7f*Fatigue)*(.5f-.5f*FMath::Cos(Breath-1.85f))+Take*1.1f;
    if(bRoach)
    {
        // Neutral closed lips, a smaller intake and less swing of the upper lip.
        Gape=FMath::Lerp(.8f*Breathing,17.f,Take);
        Rotate("Jaw",-Gape);
        Rotate("Upper",.22f*Gape);
    }
    else if(bOpenBind)
    {
        // V5 was captured feeding. Return to the bind gape at peak intake.
        constexpr float Closure=34.5f; // Keep opposing tooth bands clear in the resting pose.
        Gape=FMath::Lerp(Breathing,Closure,Take);
        Rotate("Jaw",Closure-Gape);
        Rotate("Upper",.22f*(Gape-Closure));
    }
    else
    {
        Gape=Breathing+Take*18.f;
        Rotate("Jaw",-Gape);
        Rotate("Upper",.26f*Gape);
    }

    // Eight articulated spans sample the five physics segments at half-span spacing.
    static const FName Spine[]={"Spine0","Spine1","Spine2","Spine3","Spine4","Spine5","Spine6","Spine7"};
    FQuat Previous=FQuat::Identity;
    FQuat Shoulder=FQuat::Identity;
    float FlankYaw=0;
    for(int32 I=0;I<8;++I)
    {
        const float U=FMath::Min(4.f,.75f+.5f*I);
        const int A=FMath::FloorToInt(U);
        const FVector Backwards=FMath::Lerp(Swim.SegmentDir(A),Swim.SegmentDir(FMath::Min(4,A+1)),double(U-A));
        const FVector Forward=Pose.UnrotateVector(-Backwards).GetSafeNormal();
        const float Idle=FMath::Clamp(1.f-2*Speed,0.f,1.f)*(1-Dry);
        const FQuat Desired=FQuat::FindBetweenNormals(FVector::ForwardVector,Forward)*
            FRotator(0,Idle*.065f*I*I*FMath::Sin(2.1f*Time-.48f*I),0).Quaternion();
        Set(Spine[I],Previous.Inverse()*Desired);
        if(I==0) Shoulder=Desired;
        if(I==2) FlankYaw=(Shoulder.Inverse()*Desired).Rotator().Yaw;
        Previous=Desired;
    }

    const float Sweep=FMath::SmoothStep(.12f,3.f,Speed);
    const float Alert=FMath::Max(Take,FMath::Max(Dry,bHooked?1.f:0.f));
    const float Fold=(bRoach?.62f:1.f)*(1-Alert)*(16+13*Sweep+1.8f*FMath::Sin(Breath-.6f));
    static const FName Rays[]={"Dorsal0","Dorsal1","Dorsal2","Dorsal3","Dorsal4","Dorsal5"};
    if(!bStillFins)
    {
        for(int32 I=0;I<6;++I)
            Rotate(Rays[I],Fold*(I<4?1.f:.65f),0,1.5f*FMath::Sin(Paddle-.42f*I));
        Rotate("Anal",-Fold*.35f,0,2*FMath::Sin(Paddle));
        const float Fan=5*Swim.Drive*FMath::Sin(Swim.Phase-.65f);
        Rotate("FanTop",2+3*Sweep,Fan);
        Rotate("FanBottom",-2-3*Sweep,Fan);
    }
    for(int32 I=0;I<2;++I)
    {
        const FName Pec=I?"PecR":"PecL";
        const float Side=I?-LeftSign:LeftSign;
        const float Pan=FMath::Tanh(3.f*FMath::Sin(Time*1.4f+I*.4f));
        Rotate(I?"EyeR":"EyeL",0,Side*(Pan*4.5f-5*Take),Side*1.8f*FMath::Sin(Time*1.8f));
        Rotate(I?"GillR":"GillL",0,-Side*Vent);
        if(bStillFins) continue;
        const float T=Paddle+Side*.44f;
        const float Stroke=FMath::Clamp(1-.82f*Sweep+Side*.42f*Swim.Bend+.3f*Dry,.12f,1.35f);
        // The entire blade pivots at the shoulder. Leave clearance for the
        // curved flank on the inside of a turn, even during the recovery stroke.
        const float Clearance=FMath::Clamp(-Side*FlankYaw,0.f,28.f);
        // The V5 blades already project out at about 43 degrees. Tuck them
        // for a burst, then let the tips trail the shoulder on recovery.
        const float Spread=bRoach ? 1.f-6.f*Sweep+Clearance+Stroke*(8.f+9.f*FMath::Cos(T)) : bOpenBind
            ? -14.f-11.f*Sweep+Clearance+Stroke*(6.f+11.f*FMath::Cos(T))
            : 4.f+Clearance+Stroke*(12.f+8.f*FMath::Cos(T));
        Rotate(Pec,Stroke*(5.f*FMath::Sin(T)+3*Swim.Lift),-Side*Spread,
               Side*Stroke*5.f*FMath::Sin(T-.55f));
        if(bFinTips)
            Rotate(I?"PecTipR":"PecTipL",2.5f*Stroke*FMath::Sin(T-.8f),
                Side*(2.f-5.f*Stroke*FMath::Sin(T)),Side*Stroke*3.f*FMath::Cos(T-.8f));
        Rotate(I?"PelvicR":"PelvicL",-3*Sweep,0,Side*Stroke*(3+2*FMath::Sin(T-.7f)));
    }
    Skin.MarkRefreshTransformDirty();
}
