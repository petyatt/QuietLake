#include "LakeSwimLab.h"
#include "LakeFish.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

ALakeSwimLabMode::ALakeSwimLabMode() { DefaultPawnClass=nullptr; }
void ALakeSwimLabMode::BeginPlay()
{
    Super::BeginPlay();
    GetWorld()->SpawnActor<ALakeSwimLab>();
}
ALakeSwimLab::ALakeSwimLab() { PrimaryActorTick.bCanEverTick=true; }
void ALakeSwimLab::BuildPool()
{
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto Material=[this](const TCHAR* Name)
    {
        const FString Path=FString::Printf(TEXT("/Game/SwimLab/Pool/M_Pool%s.M_Pool%s"),Name,Name);
        auto* Base=LoadObject<UMaterialInterface>(nullptr,*Path);
        return Base ? UMaterialInstanceDynamic::Create(Base,this) : nullptr;
    };
    Tiles=Material(TEXT("Tile"));
    Water=Material(TEXT("Water"));
    auto* Surround=Material(TEXT("Deck"));
    auto* Sky=Material(TEXT("Sky"));
    if(!ensure(Plane && Tiles && Water && Surround && Sky)) return;
    auto Panel=[&](FVector Location,FVector Size,FRotator Rotation,UMaterialInterface* Mat)
    {
        auto* Actor=GetWorld()->SpawnActor<AStaticMeshActor>(Location,Rotation);
        auto* Component=Actor->GetStaticMeshComponent();
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Plane);
        Component->SetCastShadow(false);
        Actor->SetActorEnableCollision(false);
        Actor->SetActorScale3D(Size/100.);
        Component->SetMaterial(0,Mat);
        return Actor;
    };
    constexpr float X=FSwimPool::HalfX,Y=FSwimPool::HalfY,H=FSwimPool::Rim-FSwimPool::Bottom;
    constexpr float Top=FSwimPool::Rim,Mid=Top-H*.5f;
    const FRotator Flat=FRotator::ZeroRotator;
    Panel({0,0,FSwimPool::Bottom},{2*X,2*Y,100},Flat,Tiles);
    Panel({0,0,FSwimPool::Surface},{2*X,2*Y,100},Flat,Water);
    // The backs of the four panels are open for a camera looking into the tank.
    for(int Sign : {-1,1})
    {
        Panel({Sign*X,0,Mid},{H,2*Y,100},FRotator(Sign*90.,0,0),Tiles);
        Panel({0,Sign*Y,Mid},{2*X,H,100},FRotator(0,0,-Sign*90.),Tiles);
        Deck.Add(Panel({Sign*(X+1500),0,Top},{3000,6000,100},Flat,Surround));
        Deck.Add(Panel({0,Sign*(Y+1500),Top},{2*X,3000,100},Flat,Surround));
    }
    auto* Dome=Panel({0,0,0},{10000,10000,10000},Flat,Sky);
    Dome->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    UE_LOG(LogTemp,Display,TEXT("SWIM_POOL ready 800x400x150 cm"));
}

void ALakeSwimLab::BeginPlay()
{
    Super::BeginPlay();
    bAuto=FParse::Param(FCommandLine::Get(),TEXT("SwimLabAuto"));
    bFry=FParse::Param(FCommandLine::Get(),TEXT("LabFry"));
    bRoach=!bFry && FParse::Param(FCommandLine::Get(),TEXT("LabRoach"));
    const EFishSpecies Species=bRoach ? EFishSpecies::Roach : EFishSpecies::Perch;
    if(bRoach) BodyGrams=200;
    if(bFry) BodyGrams=2;
    BodyLength=bFry ? 6.f : LakeFish::LengthCm(Species,BodyGrams/1000);
    if(bFry || bRoach || FParse::Param(FCommandLine::Get(),TEXT("LabPerch")))
    {
        const TCHAR* MeshPath=bFry ? TEXT("/Game/SwimLab/Fry/SK_LabFry.SK_LabFry") :
            bRoach ? TEXT("/Game/SwimLab/Roach/SK_LabRoach.SK_LabRoach") :
            FParse::Param(FCommandLine::Get(),TEXT("LegacyPerch"))
            ? TEXT("/Game/SwimLab/Perch/SK_LabPerch.SK_LabPerch")
            : TEXT("/Game/SwimLab/PerchV5/SK_LabPerch.SK_LabPerch");
        if(auto* Asset=LoadObject<USkeletalMesh>(nullptr,MeshPath))
        {
            Perch=NewObject<UPoseableMeshComponent>(this);
            Perch->SetSkinnedAssetAndUpdate(Asset);
            Perch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Perch->SetBoundsScale(2);
            Perch->RegisterComponent();
            if(PerchPose.Init(*Perch,bRoach || bFry))
            {
                bSideView=true;
                bCapture=FParse::Param(FCommandLine::Get(),TEXT("PerchCapture"));
                bDemo=bCapture || FParse::Param(FCommandLine::Get(),TEXT("PerchDemo"));
            }
            else { Perch->DestroyComponent(); Perch=nullptr; }
        }
        if(!Perch)
        {
            UE_LOG(LogTemp,Error,TEXT("SwimLab missing rig %s"),MeshPath);
            if(bFry || FParse::Param(FCommandLine::Get(),TEXT("PerchCapture"))) { FPlatformMisc::RequestExit(false); return; }
        }
    }
    // Only the grid and fallback modes need a separate static fish actor.
    if(!Perch)
    {
        Fish=GetWorld()->SpawnActor<ALakeFish>();
        Fish->Setup(Species,BodyGrams/1000,FVector::ZeroVector,-1,42);
        Fish->SetActorTickEnabled(false);
        Body=Fish->FindComponentByClass<UStaticMeshComponent>();
    }
    StartFish();
    Camera=GetWorld()->SpawnActor<ACameraActor>();
    auto* Lens=Camera->GetCameraComponent();
    Lens->SetFieldOfView(50);
    if(Perch)
    {
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
        Lens->PostProcessSettings.MotionBlurAmount=0;
    }
    Lens->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
    Lens->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
    Lens->PostProcessSettings.AutoExposureMinBrightness=1;
    Lens->PostProcessSettings.AutoExposureMaxBrightness=1;
    if(Perch) BuildPool();
    else
    {
        Floor=GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0,0,FloorZ-0.3f),FRotator::ZeroRotator);
        Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
        Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
        Floor->SetActorScale3D(FVector(40,40,1));
        Floor->SetActorEnableCollision(false);
        if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
        {
            auto* Surface=UMaterialInstanceDynamic::Create(Material,this);
            Surface->SetVectorParameterValue(TEXT("Color"),FLinearColor(0.06f,0.12f,0.16f));
            Floor->GetStaticMeshComponent()->SetMaterial(0,Surface);
        }
    }
    for(FVector Position : {FVector(0,-100,180),FVector(200,150,100),FVector(-200,0,100)})
    {
        auto* Lamp=GetWorld()->SpawnActor<APointLight>(Position,FRotator::ZeroRotator);
        // The lamps travel with the fish (Tick), or a burst would take it out of the light.
        Lamp->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Lamps.Add(Lamp);
        LampOffsets.Add(Position);
        auto* Light=Cast<UPointLightComponent>(Lamp->GetLightComponent());
        Light->SetIntensity(5000);
        if(Perch)
        {
            const int32 N=Lamps.Num()-1;
            Light->SetIntensity(N==0 ? 5800.f : N==1 ? 3400.f : 2600.f);
            Light->SetCastShadows(N==0);
            Light->SetSpecularScale(N==0 ? .65f : N==1 ? .25f : 0.f);
            if(N!=0) Light->SetLightColor(FLinearColor(.66f,.87f,1.f));
        }
        Light->SetAttenuationRadius(2500);
        Light->SetSourceRadius(60);
    }
    if(auto* PC=GetWorld()->GetFirstPlayerController())
    {
        PC->SetViewTarget(Camera);
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor=false;
    }
}
void ALakeSwimLab::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Camera || (!Perch && (!Fish || !Body))) return;
    if(bCapture) DeltaSeconds=Frame<24 ? 0.f : 1.f/24;
    if(Perch && bAuto && !bDemo) DeltaSeconds=1.f/30;
    Elapsed+=DeltaSeconds;
    auto* PC=GetWorld()->GetFirstPlayerController();
    float Effort=0,Steering=0,TargetPitch=0,Reel=0;
    bool bThrash=false,bWantHook=bHooked;
    bool bFeed=false;
    if(bDemo)
    {
        const float T=FMath::Fmod(Elapsed,12.f);
        bFeed=T>=3.15f && T-DeltaSeconds<3.15f;
        Effort=T<4 ? 0.f : T<7 ? Easy : T<7.65f ? .78f : T<9 ? .1f : 0.f;
        Steering=T>5 && T<6 ? .26f : T>7 && T<7.5f ? -.39f : 0.f;
    }
    else if(bAuto)
    {
        // From above: an easy swim with a turn, a glide, a burst with a turn the other way. From the
        // side: a dive, a climb, then a line takes the fish by the mouth, draws it out of the water
        // against its pull, and it hangs and thrashes.
        Effort=Elapsed<8 ? Easy : Elapsed<12 ? 0 : Elapsed<14 ? 1 : Elapsed<22 ? Easy : Elapsed<25 ? 0.4f : Elapsed>=29 ? 1 : 0;
        Steering=Elapsed>5 && Elapsed<7 ? 0.6f : Elapsed>12.6f && Elapsed<13.4f ? -0.6f : 0;
        TargetPitch=Elapsed>14 && Elapsed<17 ? -40 : Elapsed>17 && Elapsed<20 ? 40 : Elapsed>22 && Elapsed<25 ? -40 : 0;
        bSideView=Elapsed>=14;
        bWantHook=Elapsed>=22;
        Reel=Elapsed>=22 && Swimmer.LineLength>70 ? 1 : 0;
        bThrash=Elapsed>=29;
        if(Perch)
        {
            bSideView=Elapsed<10 || Elapsed>=14;
            bPoolView=(Elapsed>5 && Elapsed<7) || (Elapsed>=12 && Elapsed<14);
            bClose=Elapsed>=18 && Elapsed<21;
            bFeed=Elapsed>=19.36f && Elapsed-DeltaSeconds<19.36f;
        }
    }
    else if(PC)
    {
        const bool bBurst=PC->IsInputKeyDown(EKeys::LeftShift);
        Effort=PC->IsInputKeyDown(EKeys::W) ? (bBurst ? 1.0f : Easy) : 0;
        Steering=(PC->IsInputKeyDown(EKeys::A) ? 1.0f : 0)-(PC->IsInputKeyDown(EKeys::D) ? 1.0f : 0);
        TargetPitch=50*((PC->IsInputKeyDown(EKeys::Q) ? 1.0f : 0)-(PC->IsInputKeyDown(EKeys::E) ? 1.0f : 0));
        Reel=(PC->IsInputKeyDown(EKeys::T) ? 1.0f : 0)-(PC->IsInputKeyDown(EKeys::G) ? 1.0f : 0);
        bThrash=PC->IsInputKeyDown(EKeys::SpaceBar);
        if(PC->WasInputKeyJustPressed(EKeys::C))
        {
            bPoolView=false;
            bSideView=!bSideView;
            CameraOrbit={};
        }
        if(Perch && PC->WasInputKeyJustPressed(EKeys::V)) bPoolView=!bPoolView;
        if(Perch && PC->WasInputKeyJustPressed(EKeys::Z)) { bClose=!bClose; bPoolView=false; }
        bFeed=PC->WasInputKeyJustPressed(EKeys::B);
        if(PC->WasInputKeyJustPressed(EKeys::F)) bWantHook=!bHooked;
        if(PC->WasInputKeyJustPressed(EKeys::R)) { StartFish(); bWantHook=false; }
    }
    // The hook: a line from a tip 120 cm above the water over the fish, as long as it is from the mouth.
    if(bWantHook && !bHooked)
    {
        Swimmer.LineTip=FVector(Swimmer.P[0].X,Swimmer.P[0].Y,SurfaceZ+120);
        Swimmer.LineLength=FVector::Distance(Swimmer.LineTip,Swimmer.P[0]);
    }
    else if(!bWantHook) Swimmer.LineLength=0;
    bHooked=bWantHook;
    if(bHooked) Swimmer.LineLength=FMath::Clamp(Swimmer.LineLength-30*Reel*DeltaSeconds,20.0f,600.0f);
    // Thrashing: the whole body bends one way and the other, four times a second.
    if(bThrash) { Effort=1; Steering=FMath::Fmod(Elapsed*4,1.0f)<0.5f ? 1.0f : -1.0f; }
    // The fish holds the pitch it is asked for, damped (in the water: in the air it has nothing to
    // steer with). The pitch is the front of the body's, not the head's alone.
    const float Pitch=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(float((Swimmer.P[0]-Swimmer.P[3]).GetSafeNormal().Z),-1.0f,1.0f)));
    const float PitchRate=DeltaSeconds>0 ? (Pitch-LastPitch)/DeltaSeconds : 0;
    LastPitch=Pitch;
    const float Climb=Swimmer.WaterShare()>0.5f ? FMath::Clamp((TargetPitch-Pitch-0.4f*PitchRate)/30,-1.0f,1.0f) : 0;
    if(Perch) Pool.Advance(Swimmer,DeltaSeconds,Effort,Steering,Climb);
    else Swimmer.Advance(DeltaSeconds,Effort,Steering,Climb);
    const FQuat Pose=FRotationMatrix::MakeFromXZ(Swimmer.Forward(),Swimmer.Back).ToQuat();
    static const bool bFinCheck=FParse::Param(FCommandLine::Get(),TEXT("FinDebug")), bNoFins=FParse::Param(FCommandLine::Get(),TEXT("NoFins"));
    if(Perch) PerchPose.Update(*Perch,Swimmer,Pose,DeltaSeconds,bHooked,bFeed,bNoFins);
    else
    {
        Fish->SetActorLocationAndRotation(Swimmer.P[0]-Pose.RotateVector(Fish->MouthOffset()),Pose);
        // Deform the existing perch material from simulated joints; no cosmetic swimming wave.
        Body->SetCustomPrimitiveDataFloat(0,0);
        Body->SetCustomPrimitiveDataFloat(1,0);
        for(int I=1;I<5;++I)
        {
            const FVector Direction=Pose.UnrotateVector((Swimmer.P[I+1]-Swimmer.P[I]).GetSafeNormal());
            Body->SetCustomPrimitiveDataFloat(3+2*I,FMath::Atan2(float(-Direction.Y),float(-Direction.X)));
            Body->SetCustomPrimitiveDataFloat(4+2*I,FMath::Asin(FMath::Clamp(float(Direction.Z),-1.0f,1.0f)));
        }
        // Fins: the pectorals paddle at rest, in a turn and when steering up or down, the dorsal lies
        // flat at speed; out of the water everything stands out.
        const float Pace=Swimmer.Velocity().Size()/BodyLength;
        const float Dry=1-Swimmer.WaterShare();
        Body->SetCustomPrimitiveDataFloat(13,FMath::Clamp(0.8f-0.5f*Pace+0.4f*FMath::Abs(Swimmer.Bend)+0.4f*FMath::Abs(Swimmer.Lift)+Dry,0.1f,1.0f));
        Body->SetCustomPrimitiveDataFloat(14,FMath::Lerp(FMath::Lerp(0.6f,-0.8f,FMath::SmoothStep(1.5f,4.0f,Pace)),1.0f,Dry));
        Body->SetCustomPrimitiveDataFloat(15,FMath::Lerp(6.0f,16.0f,Dry));
        // -FinDebug blows the marked fins out, -NoFins keeps them still: for checking the fin marks.
        Body->SetCustomPrimitiveDataFloat(16,bFinCheck ? 1.0f : 0.0f);
        if(bNoFins) { Body->SetCustomPrimitiveDataFloat(13,0); Body->SetCustomPrimitiveDataFloat(14,0); }
    }
    const FVector Centre=Swimmer.Centre();
    // The side view stays abeam of the fish as it turns (hanging upright, it keeps where it was).
    const FVector Lying=FVector(Swimmer.P[0].X-Swimmer.P[5].X,Swimmer.P[0].Y-Swimmer.P[5].Y,0);
    if(Lying.Size()>0.5f*BodyLength)
        ViewSide=FMath::VInterpTo(ViewSide,FVector(Lying.Y,-Lying.X,0).GetSafeNormal(),DeltaSeconds,2).GetSafeNormal(UE_SMALL_NUMBER,FVector(0,-1,0));
    FVector View=Centre+(bSideView ? ViewSide*130+FVector(0,0,12) : FVector(10,-70,60));
    FVector Focus=Centre;
    if(Perch)
    {
        const float T=FMath::Fmod(Elapsed,12.f);
        const float Zoom=bDemo ? FMath::SmoothStep(.65f,2.f,T)*(1-FMath::SmoothStep(3.6f,4.65f,T)) : float(bClose);
        const FVector Face=Swimmer.P[0]-Swimmer.Forward()*.165*BodyLength;
        const FVector Middle=(Swimmer.P[0]+Swimmer.P[5])*.5;
        Focus=FMath::Lerp((Swimmer.P[2]+Swimmer.P[3])*.28+Middle*.44+Swimmer.Back*BodyLength*.038,Face,double(Zoom));
        // A small look-behind on acceleration makes a burst visible even as
        // the camera follows. No delay on mouse orbit or the close-up.
        const FVector Lag=(Swimmer.Velocity()*.045).GetClampedToMaxSize(BodyLength*.27);
        CameraTrail=FMath::Lerp(CameraTrail,Lag,1.-FMath::Exp(-9.*DeltaSeconds));
        Focus-=CameraTrail*(1-Zoom);
        const FVector NearSide=-Pose.GetAxisY();
        const float FrontView=bDemo ? FMath::SmoothStep(2.25f,3.05f,T)*(1-FMath::SmoothStep(3.55f,4.5f,T))
                                   : float(!bSideView);
        const float Orbit=bDemo ? FMath::SmoothStep(4.f,6.9f,T)*(1-FMath::SmoothStep(8.5f,11.8f,T)) : 0.f;
        const float Overhead=bDemo ? FMath::SmoothStep(6.f,7.2f,T)*(1-FMath::SmoothStep(8.25f,10.2f,T))
                                  : float(!bSideView && !bClose);
        const FVector Profile=FMath::Lerp(ViewSide,NearSide,double(Zoom)) + FVector(0,0,.055+.23*Orbit)
                             + Pose.GetAxisX()*((.16+1.95*FrontView)*Zoom) + Swimmer.Heading()*(.62*Orbit);
        // Keep a small horizontal component to preserve camera yaw at the top.
        FVector Ray=FMath::Lerp(Profile.GetSafeNormal(),FVector::UpVector+ViewSide*.06,double(Overhead));
        // For a six-centimetre fry, zoom optically to stay outside the near plane.
        if(bFry) Camera->GetCameraComponent()->SetFieldOfView(bPoolView ? 50.f : FMath::Lerp(39.f,22.f,Zoom));
        float Distance=FMath::Lerp(3.15f*BodyLength,bFry ? 10.f : FMath::Max(16.f,.64f*BodyLength),Zoom);
        if(!bDemo && !bAuto && PC)
        {
            auto& WheelZoom=bClose ? HeadZoom : BodyZoom;
            const float Wheel=PC->GetInputAnalogKeyState(EKeys::MouseWheelAxis);
            Distance*=WheelZoom.Update(Wheel,DeltaSeconds);
            const bool bDragging=PC->IsInputKeyDown(EKeys::RightMouseButton) && PC->PlayerInput;
            if(bDragging || Wheel!=0) bPoolView=false;
            Ray=CameraOrbit.Update(Ray,ViewSide,bDragging,
                bDragging ? PC->PlayerInput->GetRawKeyValue(EKeys::MouseX) : 0.f,
                bDragging ? PC->PlayerInput->GetRawKeyValue(EKeys::MouseY) : 0.f);
            // Looking back along the body from the tail can put a close-up
            // camera inside the fish. Allow for the near plane at either end.
            if(bClose && CameraOrbit.bManual)
            {
                const FVector Back=Swimmer.P[5]-Focus;
                const double Alignment=FVector::DotProduct(Back.GetSafeNormal(),Ray);
                const float Clearance=FMath::SmoothStep(.74f,.97f,float(Alignment));
                Distance=FMath::Max(Distance,Clearance*(float(Back.Size())+7.f));
            }
        }
        View=Focus+Ray.GetSafeNormal()*Distance;
        if(bPoolView)
        {
            Focus=FVector(0,0,-20);
            View=FVector(0,-350,1050);
        }
        View.Z=FMath::Max(View.Z,FSwimPool::Bottom+9.);
        // A grazing line of sight may cross the coping before reaching the water.
        const double ToDeck=View.Z>FSwimPool::Rim && Focus.Z<FSwimPool::Rim
            ? (FSwimPool::Rim-Focus.Z)/(View.Z-Focus.Z) : 0.;
        const FVector Crossing=Focus+(View-Focus)*ToDeck;
        for(int I=0;I<Deck.Num();++I)
        {
            const int Sign=I<2 ? -1 : 1;
            const bool NearEdge=(I%2==0 ? Sign*Crossing.X>FSwimPool::HalfX-5 : Sign*Crossing.Y>FSwimPool::HalfY-5);
            Deck[I]->SetActorHiddenInGame(NearEdge && ToDeck>0);
        }
        const FLinearColor Position(Centre.X,Centre.Y,Centre.Z,1);
        if(Water) Water->SetVectorParameterValue(TEXT("Fish"),Position);
        if(Tiles)
        {
            const FVector Heading=Swimmer.Heading().GetSafeNormal2D();
            Tiles->SetVectorParameterValue(TEXT("Fish"),Position);
            Tiles->SetVectorParameterValue(TEXT("Heading"),FLinearColor(Heading.X,Heading.Y,0,1));
        }
    }
    Camera->SetActorLocationAndRotation(View,(Focus-View).Rotation());
    if(Perch)
    {
        const FVector Front=(View-Focus).GetSafeNormal();
        const FVector Right=Camera->GetActorRightVector(), Up=Camera->GetActorUpVector();
        Lamps[0]->SetActorLocation(Centre+Front*115+Up*110-Right*75);
        Lamps[1]->SetActorLocation(Centre-Front*65+Up*135+Right*80);
        Lamps[2]->SetActorLocation(Centre+Front*165-Up*80+Right*120);
    }
    else
    {
        if(Floor) Floor->SetActorLocation(FVector(Centre.X,Centre.Y,FloorZ-0.3f));
        for(int I=0;I<Lamps.Num();++I) if(Lamps[I]) Lamps[I]->SetActorLocation(Centre+LampOffsets[I]);
    }
    // The bottom's grid and the water's surface, drawn around the fish wherever it has swum to.
    const FVector Cell(FMath::GridSnap(Centre.X,50.0),FMath::GridSnap(Centre.Y,50.0),0);
    for(int I=-20;!Perch && I<=20;++I)
    {
        DrawDebugLine(GetWorld(),Cell+FVector(-1000,I*50,FloorZ),Cell+FVector(1000,I*50,FloorZ),FColor(70,110,125),false,0,0,0.3f);
        DrawDebugLine(GetWorld(),Cell+FVector(I*50,-1000,FloorZ),Cell+FVector(I*50,1000,FloorZ),FColor(70,110,125),false,0,0,0.3f);
    }
    for(int I=-12;!Perch && I<=12;++I)
    {
        DrawDebugLine(GetWorld(),Cell+FVector(-300,I*25,SurfaceZ),Cell+FVector(300,I*25,SurfaceZ),FColor(150,205,225),false,0,0,0.2f);
        DrawDebugLine(GetWorld(),Cell+FVector(I*25,-300,SurfaceZ),Cell+FVector(I*25,300,SurfaceZ),FColor(150,205,225),false,0,0,0.2f);
    }
    if(bHooked)
    {
        DrawDebugLine(GetWorld(),Swimmer.LineTip,Swimmer.P[0],FColor::White,false,0,0,0.12f);
        DrawDebugPoint(GetWorld(),Swimmer.LineTip,8,FColor::Yellow,false,0);
    }
    const float Speed=Swimmer.Velocity().Size();
    const FString Line=bHooked ? FString::Printf(TEXT("%.0f см, тянет %.0f гс"),Swimmer.LineLength,Swimmer.LineTension) : FString(TEXT("нет"));
    if(Perch && !bDemo && GEngine)
    {
        GEngine->AddOnScreenDebugMessage(903,0,FColor(170,235,255),FString::Printf(
            TEXT("Бассейн 8 × 4 м  ·  %s %.0f г  ·  %.2f м/с  ·  Глубина %.2f м"),
            bFry?TEXT("Малёк"):bRoach?TEXT("Плотва"):TEXT("Окунь"),BodyGrams,Speed*.01,FMath::Max(0.,(SurfaceZ-Centre.Z)*.01)));
        GEngine->AddOnScreenDebugMessage(902,0,FColor::White,
        TEXT("W плыть  ·  Shift рывок  ·  A/D поворот  ·  Q/E глубина  ·  B захват  ·  R сброс\nV бассейн  ·  ПКМ вращать  ·  Колесо масштаб  ·  Z крупно  ·  C ракурс  ·  F леска  ·  T/G выбрать или отдать  ·  Пробел сопротивление"));
    }
    if(!Perch && GEngine) GEngine->AddOnScreenDebugMessage(901,0,FColor::White,FString::Printf(
        TEXT("Окунь %.0f см, %.0f г: физическое плавание | W — плыть, Shift+W — бросок, отпустить — скользить | A/D — поворот | Q/E — вверх/вниз | C — вид сбоку | R — сначала\nF — крючок, T — выбирать леску, G — отдавать | пробел — биться\nСкорость %.0f см/с (%.1f длины тела в секунду) | хвост %.1f взмаха/с | мышцы на пределе %.0f%%\nГлубина %.0f см | в воде %.0f%% тела | леска: %s"),
        BodyLength,BodyGrams,Speed,Speed/BodyLength,Swimmer.Drive>0.02f ? Swimmer.Beat : 0.0f,Swimmer.MuscleUse*100,
        SurfaceZ-Centre.Z,Swimmer.WaterShare()*100,*Line));
    if(bCapture)
    {
        if(Frame>=24 && Frame<312)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s/Frames/P%04d.png"),bFry?TEXT("LabFry"):bRoach?TEXT("LabRoach"):TEXT("LabPerchV5"),Frame-24),false,false);
        if(Frame%12==0) UE_LOG(LogTemp,Display,TEXT("PERCH_FRAME %d jaw %.2f gill %.2f speed %.1f"),Frame,PerchPose.Gape,PerchPose.Vent,Speed);
        if(++Frame>314) FPlatformMisc::RequestExit(false);
    }
    else if(bAuto)
    {
        const float Shots[]={4,6.5f,11,13.2f,16.5f,19.5f,23.9f,28,30.6f};
        if(NextShot<9 && Elapsed>=Shots[NextShot])
        {
            const FString Shot=FString::Printf(TEXT("%s_%d.png"),bFry ? TEXT("LabFry/Pool") : bRoach ? TEXT("LabRoach/Pool") : Perch ? TEXT("LabPerchV5/Pool") : TEXT("SwimLab"),NextShot);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Shot,false,false);
            UE_LOG(LogTemp,Display,TEXT("SWIM_LAB t %.1f centre %s speed %.1f cm/s = %.2f lengths/s beat %.1f/s muscles at limit %.0f%% forward %s depth %.0f cm in water %.0f%% line %.0f cm %.0f gf"),Elapsed,*Centre.ToCompactString(),Speed,Speed/BodyLength,Swimmer.Beat,Swimmer.MuscleUse*100,*Swimmer.Forward().ToCompactString(),SurfaceZ-Centre.Z,Swimmer.WaterShare()*100,Swimmer.LineLength,Swimmer.LineTension);
            ++NextShot;
        }
        if(Elapsed>33) FPlatformMisc::RequestExit(false);
    }
}
void ALakeSwimLab::StartFish()
{
    BodyZoom={};
    HeadZoom={};
    CameraOrbit={};
    bPoolView=false;
    Pool={};
    CameraTrail=FVector::ZeroVector;
    ViewSide=FVector(0,-1,0);
    LastPitch=0;
    if(Perch) { bClose=false; bSideView=true; }
    Swimmer.Reset(FVector::ZeroVector,BodyLength,BodyGrams,FVector::ForwardVector,bFry?.19f:.27f);
    // Keep the lab spring stable for a head weighing only 0.24 g.
    if(bFry) Swimmer.LineStiffness=.8f;
    Swimmer.Surface=SurfaceZ;
    Swimmer.Floor=Perch ? FSwimPool::Bottom+4.f : FloorZ;
    bHooked=false;
}
