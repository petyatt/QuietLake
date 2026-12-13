#include "LabPerchPose.h"
#include "LakeSwimLab.h"
#include "LakeSwimmer.h"
#include "LakeFish.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerchPoolTest, "QuietLake.Prototype.PerchPool",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPerchPoolTest::RunTest(const FString&)
{
    const float L=LakeFish::LengthCm(EFishSpecies::Perch,.35f);
    FVector EndAt30=FVector::ZeroVector;
    for(int FPS : {30,60,120})
    {
        FLakeSwimmer Fish;
        FSwimPool Tank;
        Fish.Reset(FVector(-270,0,0),L,350);
        Fish.Surface=Tank.Surface;
        Fish.Floor=Tank.Bottom+4;
        const float Dt=1.f/FPS;
        auto Swim=[&](int Frames,float Power)
        {
            for(int I=0;I<Frames;++I) Tank.Advance(Fish,Dt,Power,0,0);
            return Fish.Velocity().Size();
        };
        const double Cruise=Swim(4*FPS,.15f),Start=Swim(1,1),Burst=Swim(FPS-1,1);
        const FVector Release=Fish.Centre();
        const double Half=Swim(FPS/2,0),Glide=FVector::Dist(Release,Fish.Centre()),Slow=Swim(3*FPS/2,0);
        AddInfo(FString::Printf(TEXT("POOL %d fps %.1fcm 350g cruise %.1f first %.1f burst %.1f coast .5s %.1f over %.1fcm 2s %.1f cm/s"),FPS,L,Cruise,Start,Burst,Half,Glide,Slow));
        TestTrue(TEXT("No instant speed change"),Start<Burst*.5 && Burst>4*L);
        TestTrue(TEXT("Release coasts then slows"),Glide>L && Half>1 && Half<Burst && Slow<Half);
        double Margin=1000,Stretch=0;
        for(int I=0;I<16*FPS;++I)
        {
            Tank.Advance(Fish,Dt,1,0,0);
            for(int J=0;J<Fish.Count;++J)
            {
                const FVector P=Fish.P[J];
                Margin=FMath::Min3(Margin,Tank.HalfX-FMath::Abs(P.X),Tank.HalfY-FMath::Abs(P.Y));
                if(J>0) Stretch=FMath::Max(Stretch,FMath::Abs(FVector::Dist(P,Fish.P[J-1])-L/5));
            }
        }
        AddInfo(FString::Printf(TEXT("POOL %d fps wall clearance %.2fcm %d turns, segment error %.3fcm"),FPS,Margin,Tank.Avoidances,Stretch));
        TestTrue(TEXT("Swims away from boundaries without stretching"),Tank.Avoidances>=2 && Tank.Avoidances<20 && Margin>6 && Stretch<.2);
        if(FPS==30) EndAt30=Fish.Centre();
        else TestTrue(TEXT("Pool path independent of rendering FPS"),FVector::Dist(EndAt30,Fish.Centre())<1);
    }
    // Same length and impulse, different mass. Isolate inertia from shape.
    auto Push=[L](float Grams,FVector Direction)
    {
        FLakeSwimmer Fish;
        Fish.Reset(FVector::ZeroVector,L,Grams);
        Fish.MouthForce=Direction*35;
        Fish.Advance(.05f,0,0);
        return Fish.Velocity()|Direction;
    };
    const double Normal=Push(350,FVector::ForwardVector),Heavy=Push(700,FVector::ForwardVector);
    TestTrue(TEXT("More mass resists acceleration"),Normal>1.65*Heavy && Heavy>0);
    FLakeSwimmer Along,Across;
    Along.Reset(FVector::ZeroVector,L,350);
    Across.Reset(FVector::ZeroVector,L,350);
    Along.SetVelocity(FVector(80,0,0));
    Across.SetVelocity(FVector(0,80,0));
    for(int I=0;I<30;++I)
    {
        Along.Advance(1.f/60,0,0);
        Across.Advance(1.f/60,0,0);
    }
    AddInfo(FString::Printf(TEXT("POOL impulse 350/700g %.2f/%.2f, coast from 80 after .5s forward %.2f sideways %.2f cm/s"),
        Normal,Heavy,Along.Velocity().Size(),Across.Velocity().Size()));
    TestTrue(TEXT("Water checks broadside drift faster"),Across.Velocity().Size()<.6*Along.Velocity().Size());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerchCameraTest, "QuietLake.Prototype.PerchCamera",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPerchCameraTest::RunTest(const FString&)
{
    FPerchCameraZoom Zoom;
    TestEqual(TEXT("Default framing"),Zoom.Update(0,.016f),1.f);
    const float First=Zoom.Update(-6,.016f);
    TestTrue(TEXT("Pull back gradually"),First>1 && First<2);
    TestTrue(TEXT("Six notches double distance"),FMath::IsNearlyEqual(Zoom.Update(0,1),2.f,.001f));
    TestTrue(TEXT("Far limit"),FMath::IsNearlyEqual(Zoom.Update(-100,1),4.f,.001f));
    TestTrue(TEXT("Reverse at far limit"),Zoom.Update(1,.016f)<3.99f);
    const float Near=Zoom.Update(100,1);
    TestTrue(TEXT("Bounded close-up"),Near>.7f && Near<.72f);
    TestTrue(TEXT("Reverse at near limit"),Zoom.Update(-1,.016f)>Near);
    FPerchCameraOrbit Orbit;
    const FVector Side(0,-1,0);
    TestTrue(TEXT("Free mouse leaves preset alone"),Orbit.Update(Side,Side,false,100,100).Equals(Side));
    const FVector Moved=Orbit.Update(Side,Side,true,400,100);
    TestTrue(TEXT("Drag orbits both axes"),Moved.X>.8 && Moved.Z>.3 && Moved.IsUnit());
    TestTrue(TEXT("Release keeps the angle"),Orbit.Update(Side,Side,false,-400,-100).Equals(Moved));
    const FVector Turned=Orbit.Update(Side,FVector::ForwardVector,false,0,0);
    TestTrue(TEXT("Orbit follows a swimming turn"),Turned.Equals(Moved.RotateAngleAxis(90.,FVector::UpVector),.0001));
    const FVector Above=Orbit.Update(Side,Side,true,0,2000);
    const FVector Below=Orbit.Update(Side,Side,true,0,-2000);
    TestTrue(TEXT("Pitch cannot flip over"),Above.Z>.99 && Above.Z<1 && Below.Z<-.99 && Below.Z>-1);
    Orbit={};
    TestTrue(TEXT("Reset restores preset"),Orbit.Update(Side,Side,false,0,0).Equals(Side));
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FLabPerchPoseTest, "QuietLake.Prototype.FishPose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FLabPerchPoseTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
    Names = { TEXT("Perch"), TEXT("Roach"), TEXT("Fry") };
    Commands = Names;
}

bool FLabPerchPoseTest::RunTest(const FString& Kind)
{
    const bool bFry=Kind==TEXT("Fry"), bRoach=Kind==TEXT("Roach");
    const bool bClosed=bRoach || bFry;
    auto* Asset=LoadObject<USkeletalMesh>(nullptr,bFry ? TEXT("/Game/SwimLab/Fry/SK_LabFry.SK_LabFry")
                                                        : bRoach ? TEXT("/Game/SwimLab/Roach/SK_LabRoach.SK_LabRoach")
                                                        : TEXT("/Game/SwimLab/PerchV5/SK_LabPerch.SK_LabPerch"));
    if(!TestNotNull(TEXT("Lab asset"),Asset)) return false;
    TestEqual(TEXT("Four material slots"),Asset->GetMaterials().Num(),4);
    for(const auto& Slot:Asset->GetMaterials())
        TestNotNull(TEXT("Bound material"),Slot.MaterialInterface.Get());
    auto* Skin=NewObject<UPoseableMeshComponent>();
    Skin->SetSkinnedAssetAndUpdate(Asset);
    FLabPerchPose Controller;
    if(!TestTrue(TEXT("All fish joints"),Controller.Init(*Skin,bClosed))) return false;
    const auto& Ref=Asset->GetRefSkeleton();
    const int32 Jaw=Ref.FindBoneIndex(TEXT("Jaw"));
    const int32 Left=Ref.FindBoneIndex(TEXT("PecTipL")),Right=Ref.FindBoneIndex(TEXT("PecTipR"));
    if(!TestTrue(TEXT("Both flexible fins"),Left!=INDEX_NONE && Right!=INDEX_NONE)) return false;
    auto Angle=[&](int32 Bone)
    {
        return FMath::RadiansToDegrees(Ref.GetRefBonePose()[Bone].GetRotation().AngularDistance(
            Skin->GetBoneSpaceTransforms()[Bone].GetRotation()));
    };
    double Closed=0,Feeding=bClosed?0:90,LeftFlex=0,RightFlex=0;
    FLakeSwimmer Swim;
    if(bRoach) Swim.Reset(FVector::ZeroVector,LakeFish::LengthCm(EFishSpecies::Roach,.2f),200);
    if(bFry) Swim.Reset(FVector::ZeroVector,6,2,FVector::ForwardVector,.19f);
    float MaxIdle=0,MaxVent=0,PeakBite=0;
    int32 JawFrame=0,GillFrame=0;
    for(int32 I=0;I<300;++I)
    {
        constexpr float Dt=1.f/60;
        Swim.Advance(Dt,I>120 ? .7f : 0.f,I>160 && I<200 ? .6f : 0.f,0);
        const FQuat Pose=FRotationMatrix::MakeFromXZ(Swim.Forward(),Swim.Back).ToQuat();
        Controller.Update(*Skin,Swim,Pose,Dt,false,I==75,false);
        if(I<60)
        {
            Closed=FMath::Max(Closed,Angle(Jaw));
            LeftFlex=FMath::Max(LeftFlex,Angle(Left));
            RightFlex=FMath::Max(RightFlex,Angle(Right));
        }
        if(I>=75 && I<120) Feeding=bClosed ? FMath::Max(Feeding,Angle(Jaw)) : FMath::Min(Feeding,Angle(Jaw));
        if(I<60 && Controller.Gape>MaxIdle) { MaxIdle=Controller.Gape; JawFrame=I; }
        if(I<60 && Controller.Vent>MaxVent) { MaxVent=Controller.Vent; GillFrame=I; }
        if(I>=75 && I<120) PeakBite=FMath::Max(PeakBite,Controller.Gape);
        for(const auto& Bone:Skin->GetBoneSpaceTransforms())
            if(!Bone.IsValid()) { AddError(TEXT("Invalid local pose")); return false; }
    }
    TestTrue(TEXT("Idle breathing"),MaxIdle>2 && MaxVent>1);
    TestTrue(TEXT("Gill covers lag mouth"),GillFrame>JawFrame && GillFrame-JawFrame<25);
    TestTrue(TEXT("Feeding opens the mouth wider"),PeakBite>MaxIdle*3);
    TestTrue(TEXT("Jaw closes at rest and reaches the feeding pose"),
             bClosed ? Closed<5 && Feeding>16 && Feeding<18 : Closed>25 && Feeding<1);
    TestTrue(TEXT("Each fin tip follows its stroke"),LeftFlex>2 && RightFlex>2);
    return true;
}
#endif
