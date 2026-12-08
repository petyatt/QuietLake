#include "LakeDucks.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LakeBirds.h"
#include "LakeGame.h"
#include "LakeMap.h"
#include "LakeRipples.h"
#include "LakeWaves.h"
#include "Materials/MaterialInterface.h"

namespace
{
    // The Tripo duck is a metre long; a mallard is about 55 cm, her chick about 30.
    constexpr float DuckScale = 0.55f;
    constexpr float DucklingScale = 0.30f;
    // How far the model's origin sits under the water: the belly just breaks the surface.
    constexpr float SinkPerScale = 38.0f;
    // How far behind the mother each duckling paddles.
    constexpr float DuckSpacing = 70.0f;
    // Bolting: straight away from the fright, fast, for a few seconds.
    constexpr float FleeSpeed = 300.0f;
    constexpr float FleeSeconds = 5.5f;
    // Steering.
    constexpr float TurnDegrees = 110.0f;
    constexpr float DucklingTurnDegrees = 220.0f;
    constexpr float Accel = 140.0f;
    // How close a person or a low bird may come before the family bolts.
    constexpr float PersonFright = 1400.0f;
    constexpr float BirdFright = 1500.0f;
    constexpr float BirdLowPass = 900.0f;

    bool LaneInWater(const UWorld* World, const LakeDucks::FLane& Lane)
    {
        if (!LakeMap::IsWater(Lane.Centre.X, Lane.Centre.Y)) return false;
        for (int32 Step = 0; Step < 16; ++Step)
        {
            const float A = 2.0f * PI * Step / 16.0f;
            const FVector2D P = Lane.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Lane.Radius;
            if (!LakeMap::IsWater(P.X, P.Y) || LakeMap::Depth(P.X, P.Y) < 70.0f) return false;
        }
        return true;
    }

    void AddLane(const UWorld* World, TArray<LakeDucks::FLane>& Out, FVector2D Centre, float Radius,
                 float Phase, float Speed, int32 Ducklings)
    {
        LakeDucks::FLane Lane;
        Lane.Centre = Centre;
        Lane.Radius = Radius;
        Lane.Phase = Phase;
        Lane.Speed = Speed;
        Lane.Ducklings = Ducklings;
        // A lane that would run into the bank or the shallows is pulled in until it fits.
        while (Lane.Radius > 150.0f && !LaneInWater(World, Lane)) Lane.Radius *= 0.82f;
        if (LaneInWater(World, Lane)) Out.Add(Lane);
    }

    /** Turns From towards To by at most MaxRadians, keeping the length. */
    FVector2D TurnTowards(const FVector2D& From, const FVector2D& To, float MaxRadians)
    {
        const FVector2D A = From.GetSafeNormal();
        const FVector2D B = To.GetSafeNormal();
        if (B.IsNearlyZero()) return A;
        const float Cross = A.X * B.Y - A.Y * B.X;
        const float Dot = FVector2D::DotProduct(A, B);
        const float Delta = FMath::Clamp(FMath::Atan2(Cross, Dot), -MaxRadians, MaxRadians);
        const float C = FMath::Cos(Delta);
        const float S = FMath::Sin(Delta);
        return FVector2D(A.X * C - A.Y * S, A.X * S + A.Y * C).GetSafeNormal();
    }

    // The model was imported with its beak along -Y, so its yaw is the heading turned 90 degrees the
    // other way; the extra half turn puts the beak forward.
    float YawOf(const FVector2D& Heading)
    {
        return FMath::RadiansToDegrees(FMath::Atan2(-Heading.X, Heading.Y)) + 180.0f;
    }
}

void LakeDucks::Lanes(const UWorld* World, TArray<FLane>& Out)
{
    Out.Reset();
    // The bay by the camp: where the angler sees them first.
    const LakeMap::FShorePoint Camp = LakeMap::Landing();
    AddLane(World, Out, Camp.Location - Camp.Outward * 2600.0f, 700.0f, 0.4f, 0.055f, 4);
    // The quiet west bay.
    AddLane(World, Out, LakeMap::WestBay(), 900.0f, 2.1f, 0.040f, 3);
    // Lily pads: ducks love to paddle round them.
    for (const LakeMap::FLilyBed& Bed : LakeMap::LilyBeds())
    {
        if (Bed.MaxDepth < 130.0f) continue;
        AddLane(World, Out, Bed.Centre, FMath::Clamp(Bed.Radius * 0.7f, 260.0f, 460.0f),
                3.7f + 1.3f * Out.Num(), 0.065f, 4);
        if (Out.Num() >= 4) break;
    }
    // And the middle of the lake.
    AddLane(World, Out, FVector2D(LakeMap::Centre) + FVector2D(700.0f, 900.0f), 1100.0f, 1.1f, 0.030f, 3);
}

ALakeDucks::ALakeDucks()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.02f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALakeDucks::BeginPlay()
{
    Super::BeginPlay();

    DuckMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Birds/SKM_Duck.SKM_Duck"));
    Swim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Birds/AS_Duck_Swim.AS_Duck_Swim"));
    Flee = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Birds/AS_Duck_Flee.AS_Duck_Flee"));
    AdultMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Birds/M_Bird_Duck.M_Bird_Duck"));
    ChickMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Birds/M_Bird_Duckling.M_Bird_Duckling"));
    if (!DuckMesh || !Swim)
    {
        UE_LOG(LogTemp, Warning, TEXT("QUIET_LAKE_DUCKS no duck model yet: mesh %s, swim loop %s"),
            DuckMesh ? TEXT("ok") : TEXT("missing"), Swim ? TEXT("ok") : TEXT("missing"));
        return;
    }

    LakeDucks::Lanes(GetWorld(), Lanes);
    for (int32 LaneIndex = 0; LaneIndex < Lanes.Num(); ++LaneIndex) BuildFamily(Lanes[LaneIndex], LaneIndex);
    bReady = Families.Num() > 0;
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DUCKS %d families, %d ducks (%d chicks) on %d lanes"),
        Families.Num(), Ducks.Num(), Ducks.Num() - Families.Num(), Lanes.Num());
}

void ALakeDucks::BuildFamily(const LakeDucks::FLane& Lane, int32 FamilyIndex)
{
    FFamily Family;
    Family.Lane = FamilyIndex;
    const float A = Lane.Phase;
    Family.Pos = Lane.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Lane.Radius;
    Family.Heading = FVector2D(-FMath::Sin(A), FMath::Cos(A));
    Family.Speed = Lane.Speed * Lane.Radius;
    Families.Add(Family);

    FDuck Mother;
    Mother.Family = FamilyIndex;
    Mother.Slot = 0;
    Mother.Scale = DuckScale;
    Mother.Phase = Lane.Phase;
    Mother.Pos = Family.Pos;
    Mother.Heading = Family.Heading;
    Mother.Speed = Family.Speed;
    Mother.NextWake = 1.0 + 0.5 * FamilyIndex;
    BuildDuckBody(Mother);
    Ducks.Add(Mother);

    for (int32 Chick = 0; Chick < Lane.Ducklings; ++Chick)
    {
        FDuck Duck;
        Duck.Family = FamilyIndex;
        Duck.Slot = Chick + 1;
        Duck.Scale = FMath::Lerp(0.21f, 0.27f, FMath::Frac(0.37f * (Chick + 1) + 0.23f * FamilyIndex));
        Duck.Phase = 0.37f * (Chick + 1) + 0.61f * FamilyIndex;
        // They start in the mother's wake.
        Duck.Pos = Family.Pos - Family.Heading * (DuckSpacing * Duck.Slot * DuckScale);
        Duck.Heading = Family.Heading;
        Duck.Speed = Family.Speed;
        Duck.NextWake = 0.6 + 0.7 * (Chick + 1);
        BuildDuckBody(Duck);
        Ducks.Add(Duck);
    }
}

void ALakeDucks::BuildDuckBody(FDuck& Duck)
{
    USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(this,
        *FString::Printf(TEXT("Duck_%d_%d"), Duck.Family, Duck.Slot));
    if (!Body) return;
    Body->SetupAttachment(RootComponent);
    Body->RegisterComponent();
    AddInstanceComponent(Body);
    Body->SetSkeletalMesh(DuckMesh);
    Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Body->PlayAnimation(Swim, true);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCastShadow(true);
    Body->SetRelativeScale3D(FVector(Duck.Scale));
    if (Duck.Slot > 0 && ChickMaterial) Body->SetMaterial(0, ChickMaterial);
    else if (AdultMaterial) Body->SetMaterial(0, AdultMaterial);
    Duck.Body = Body;
}

void ALakeDucks::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bReady) return;
    const float Dt = FMath::Min(DeltaSeconds, 0.1f);
    if (Dt <= 0.0f) return;

    UpdateFright(Dt);
    for (FFamily& Family : Families) SteerFamily(Family, Dt);
    for (FDuck& Duck : Ducks)
    {
        if (Duck.Slot == 0 && Families.IsValidIndex(Duck.Family))
        {
            const FFamily& Family = Families[Duck.Family];
            Duck.Pos = Family.Pos;
            Duck.Heading = Family.Heading;
            Duck.Speed = Family.Speed;
        }
        else if (Families.IsValidIndex(Duck.Family))
        {
            SteerDuck(Duck, Families[Duck.Family], Dt);
        }
        PlaceDuck(Duck, Dt);
    }
}

void ALakeDucks::UpdateFright(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World) return;
    // People: a duck family keeps a good distance from anyone on the bank or in the water.
    for (TActorIterator<ALakeCharacter> It(World); It; ++It) FrightenAt(It->GetActorLocation(), PersonFright);
    // A low pass from the sky is just as alarming.
    const LakeBirds::FSwoop Swoop = LakeBirds::Swoop(World);
    if (Swoop.bActive && Swoop.Height < BirdLowPass) FrightenAt(Swoop.Point, BirdFright);
}

void ALakeDucks::FrightenAt(const FVector& At, float Radius)
{
    UWorld* World = GetWorld();
    if (!World) return;
    const double Time = World->GetTimeSeconds();
    const FVector2D Point(At.X, At.Y);
    for (FFamily& Family : Families)
    {
        if (FVector2D::Distance(Family.Pos, Point) > Radius) continue;
        // A little spread in how long they keep running, so a family does not stop as one.
        Family.FrightUntil = Time + FleeSeconds + 0.7 * FMath::Frac(Family.Pos.X * 0.013f + Family.Pos.Y * 0.007f);
        Family.FleeFrom = Point;
    }
}

void ALakeDucks::FrightenFromShore()
{
    const FVector2D Centre(LakeMap::Centre);
    for (const FFamily& Family : Families)
    {
        FVector2D Out = (Family.Pos - Centre).GetSafeNormal();
        if (Out.IsNearlyZero()) Out = Family.Heading;
        const FVector2D From = Family.Pos + Out * 700.0f;
        FrightenAt(FVector(From.X, From.Y, LakeMap::SurfaceZ), 2200.0f);
    }
}

void ALakeDucks::SteerFamily(FFamily& Family, float DeltaSeconds)
{
    if (!Lanes.IsValidIndex(Family.Lane)) return;
    const LakeDucks::FLane& Lane = Lanes[Family.Lane];
    UWorld* World = GetWorld();
    const double Time = World->GetTimeSeconds();
    const bool bFleeing = Time < Family.FrightUntil;

    FVector2D Desired;
    float TargetSpeed;
    if (bFleeing)
    {
        Desired = (Family.Pos - Family.FleeFrom).GetSafeNormal();
        TargetSpeed = FleeSpeed;
    }
    else
    {
        const float A = Lane.Phase + Time * Lane.Speed;
        // A little wander in and out of the circle, the way ducks do not swim round a compass.
        const float R = Lane.Radius * (1.0f + 0.10f * FMath::Sin(Time * 0.13f + Lane.Phase * 2.0f));
        const FVector2D Target = Lane.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
        Desired = (Target - Family.Pos).GetSafeNormal();
        TargetSpeed = Lane.Speed * R;
        if (FVector2D::Distance(Target, Family.Pos) < 60.0f) TargetSpeed *= 0.6f;
    }
    if (Desired.IsNearlyZero()) Desired = Family.Heading;

    Family.Heading = TurnTowards(Family.Heading, Desired, FMath::DegreesToRadians(TurnDegrees) * DeltaSeconds);
    Family.Speed = FMath::FInterpConstantTo(Family.Speed, TargetSpeed, DeltaSeconds, Accel);

    const FVector2D Next = Family.Pos + Family.Heading * Family.Speed * DeltaSeconds;
    if (LakeMap::IsWater(Next.X, Next.Y) && LakeMap::Depth(Next.X, Next.Y) >= 55.0f)
    {
        Family.Pos = Next;
        return;
    }
    // At the bank or in the shallows: come about towards the open water and try not to run aground.
    Family.Heading = TurnTowards(Family.Heading, FVector2D(LakeMap::Centre) - Family.Pos,
        FMath::DegreesToRadians(TurnDegrees * 1.6f) * DeltaSeconds);
    Family.Speed = FMath::Min(Family.Speed, 60.0f);
}

void ALakeDucks::SteerDuck(FDuck& Duck, const FFamily& Family, float DeltaSeconds)
{
    UWorld* World = GetWorld();
    const double Time = World->GetTimeSeconds();
    const FVector2D Side(-Family.Heading.Y, Family.Heading.X);
    // The line behind the mother, each chick a little out of step and wandering about it.
    const FVector2D Target = Family.Pos - Family.Heading * (DuckSpacing * Duck.Slot * DuckScale)
        + Side * (24.0f * FMath::Sin(Time * 0.6f + Duck.Phase * 6.0f));
    const float Dist = FVector2D::Distance(Target, Duck.Pos);
    FVector2D Desired = (Target - Duck.Pos).GetSafeNormal();
    if (Desired.IsNearlyZero()) Desired = Family.Heading;

    const float MaxSpeed = FMath::Max(Family.Speed * 1.35f, 45.0f);
    const float TargetSpeed = FMath::Clamp(Dist * 1.4f, 0.0f, MaxSpeed);
    Duck.Heading = TurnTowards(Duck.Heading, Desired,
        FMath::DegreesToRadians(DucklingTurnDegrees) * DeltaSeconds);
    Duck.Speed = FMath::FInterpConstantTo(Duck.Speed, TargetSpeed, DeltaSeconds, Accel * 1.6f);

    const FVector2D Next = Duck.Pos + Duck.Heading * Duck.Speed * DeltaSeconds;
    if (LakeMap::IsWater(Next.X, Next.Y)) Duck.Pos = Next;
}

void ALakeDucks::PlaceDuck(FDuck& Duck, float DeltaSeconds)
{
    if (!Duck.Body) return;
    UWorld* World = GetWorld();
    const double Time = World->GetTimeSeconds();
    const bool bFleeing = Families.IsValidIndex(Duck.Family) && Time < Families[Duck.Family].FrightUntil;

    const float Surface = ULakeWaves::SurfaceAt(World, Duck.Pos);
    const float Bob = 0.6f * FMath::Sin(Time * 1.7f + Duck.Phase * 5.0f) * Duck.Scale;
    const FVector Location(Duck.Pos.X, Duck.Pos.Y, Surface - SinkPerScale * Duck.Scale + Bob);
    const float Yaw = YawOf(Duck.Heading) + 3.0f * FMath::Sin(Time * 0.9f + Duck.Phase * 7.0f);
    Duck.Body->SetWorldLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f), false, nullptr,
        ETeleportType::None);

    if (bFleeing != Duck.bFleeing)
    {
        Duck.bFleeing = bFleeing;
        Duck.Body->PlayAnimation(bFleeing && Flee ? Flee : Swim, true);
    }

    ALakeRipples* Ripples = ALakeRipples::Get(World);
    if (Ripples && Time >= Duck.NextWake)
    {
        Duck.NextWake = Time + (bFleeing ? 0.7 : 2.4) + 0.8 * FMath::Frac(Duck.Phase * 5.0f);
        if (Ripples->Covers(Location))
        {
            Ripples->Splash(Location, bFleeing ? 26.0f : 22.0f, bFleeing ? 0.10f : 0.06f);
        }
    }
}
