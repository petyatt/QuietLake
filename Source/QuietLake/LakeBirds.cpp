#include "LakeBirds.h"
#include "LakeMap.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
    /** The stretch of open water along a line through P, from the last water one way to the last the other. */
    void WaterLine(const FVector2D& P, const FVector2D& Dir, FVector2D& A, FVector2D& B)
    {
        auto Walk = [&](float Side)
        {
            FVector2D Last = P;
            for (float Step = 200; Step <= 9000; Step += 200)
            {
                const FVector2D Q = P + Dir * (Side * Step);
                if (!LakeMap::IsWater(Q.X, Q.Y) || LakeMap::Depth(Q.X, Q.Y) < 40) break;
                Last = Q;
            }
            return Last;
        };
        A = Walk(-1);
        B = Walk(1);
        if (FVector2D::Distance(A, B) > 2500) return;
        // Too little open water along that line: a short pass across the water at P instead.
        if (!LakeMap::IsWater(P.X, P.Y)) return;
        const FVector2D Out = LakeMap::NearestShore(P).Outward;
        A = P - Out * 400;
        B = P + Out * 400;
    }

    /** Where a flock's low pass crosses the water, and which way it flies. */
    void PassLine(int32 Flock, FVector2D& Anchor, FVector2D& Dir)
    {
        if (Flock >= 2)
        {
            Anchor = LakeMap::WestBay();
            Dir = FVector2D(0, 1);
            return;
        }
        if (Flock == 1)
        {
            Anchor = LakeMap::Centre;
            Dir = FVector2D(1, 0);
            return;
        }
        // Over the water by the camp landing, flying across the angler's water and on past the pier.
        const LakeMap::FShorePoint Landing = LakeMap::Landing();
        Anchor = Landing.Location - Landing.Outward * 1800;
        Dir = FVector2D(-Landing.Outward.Y, Landing.Outward.X);
    }
}

void LakeBirds::FlockCentres(const UWorld* World, TArray<FVector>& Out)
{
    FVector2D Facing;
    const FVector2D Camp = LakeMap::StartSpot(&Facing);
    const FVector2D Side(-Facing.Y, Facing.X);
    Out = { FVector(Camp + Facing * 5500 + Side * 3500, LakeMap::SurfaceZ + 2300),
        FVector(LakeMap::Centre, LakeMap::SurfaceZ + 3400),
        FVector(LakeMap::WestBay(), LakeMap::SurfaceZ + 2900) };
}

LakeBirds::FSwoop LakeBirds::Swoop(const UWorld* World, int32 Flock)
{
    FSwoop Result;
    if (!World) return Result;
    const double Time = World->GetTimeSeconds();
    auto Consider = [&](int32 F)
    {
        // Each flock comes down over the water now and then, at its own steady rhythm.
        const float Period = 61.0f + 19.0f * F, Window = 7.0f, Start = 13.0f + 23.0f * F;
        double T = FMath::Fmod(Time - Start, Period);
        if (T < 0) T += Period;
        if (T > Window) return;
        const float U = float(T / Window);
        FVector2D Anchor, Dir;
        PassLine(F, Anchor, Dir);
        FVector2D A, B;
        WaterLine(Anchor, Dir, A, B);
        const FVector2D At = FMath::Lerp(A, B, U);
        const FVector2D Along = (B - A).GetSafeNormal();
        const float Height = FMath::Lerp(2400.0f, 300.0f, FMath::Sin(UE_PI * U));
        if (Result.bActive && Height >= Result.Height) return;   // keep the lowest pass in the air
        Result.bActive = true;
        Result.Point = FVector(At, LakeMap::SurfaceZ);
        Result.Forward = FVector(Along, 0);
        Result.Height = Height;
    };
    if (Flock >= 0) Consider(Flock);
    else for (int32 F = 0; F < 3; ++F) Consider(F);
    return Result;
}

ALakeBirds::ALakeBirds()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.05f;
    Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BirdFlocks"));
    RootComponent = Mesh;
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->bAffectDistanceFieldLighting = false;
    Mesh->bAffectDynamicIndirectLighting = false;
}

void ALakeBirds::BeginPlay()
{
    Super::BeginPlay();
    LakeBirds::FlockCentres(GetWorld(), Centres);
    Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Bark.M_Bark")));
    Tick(0);
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_BIRDS 3 flocks, 12 birds, low passes over the water, cosmetic 20 Hz"));
}

void ALakeBirds::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Centres.IsEmpty()) return;
    const double Time = GetWorld()->GetTimeSeconds();
    TArray<FVector> Vertices, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colours;
    TArray<FProcMeshTangent> Tangents;
    for (int32 Bird = 0; Bird < 12; ++Bird)
    {
        const int32 Flock = Bird / 4;
        // A low pass: the flock leaves its circle and skims the water in line, then climbs back.
        const LakeBirds::FSwoop Swoop = LakeBirds::Swoop(GetWorld(), Flock);
        FVector Forward;
        FVector Position;
        float Flap = 1;
        if (Swoop.bActive)
        {
            Forward = Swoop.Forward;
            const FVector Side(-Forward.Y, Forward.X, 0);
            const int32 Rank = Bird % 4;
            Position = Swoop.Point + Forward * ((Rank - 1.5f) * 320) + Side * ((Rank % 2 ? 1.0f : -1.0f) * 240)
                + FVector(0, 0, Swoop.Height + 70 * FMath::Sin(Time * 3 + Bird));
            Flap = 4;   // flying hard, wings going all the way
        }
        else
        {
            const float Phase = Time * (0.18f + Flock * 0.025f) + (Bird % 4) * 0.12f;
            const float Radius = 2200 + 120 * (Bird % 4);
            Position = Centres[Flock] + FVector(FMath::Cos(Phase) * Radius, FMath::Sin(Phase) * Radius * 0.55f,
                90 * FMath::Sin(Phase * 2 + Bird));
            Forward = FVector(-FMath::Sin(Phase), FMath::Cos(Phase) * 0.55f, 0).GetSafeNormal();
        }
        Position.Z = FMath::Max(Position.Z, double(LakeMap::Ground(Position.X, Position.Y) + 1200));
        const FVector Side(-Forward.Y, Forward.X, 0);
        // A short burst of wingbeats alternates with a glide, separately for every bird.
        const float Beat = FMath::Fmod(float(Time) + Bird * 0.73f, 5.0f) < 2.0f
            ? FMath::Sin(Time * 24 * Flap + Bird * 1.7f) : 0.12f;
        auto At = [&](float X, float Y, float Z) { return Position + Forward * X + Side * Y + FVector(0, 0, Z); };
        auto Triangle = [&](FVector A, FVector B, FVector C)
        {
            const int32 Base = Vertices.Num();
            Vertices.Append({ A, B, C });
            const FVector Normal = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
            for (int32 I = 0; I < 3; ++I)
            {
                Normals.Add(Normal); UV.Add(FVector2D::ZeroVector);
                Colours.Add(FLinearColor(0.1f, 0.09f, 0.07f)); Tangents.Add(FProcMeshTangent(Forward, false));
            }
            Indices.Append({ Base, Base + 1, Base + 2, Base + 2, Base + 1, Base });
        };
        for (float Sign : { -1.0f, 1.0f })
        {
            const FVector Shoulder = At(3, Sign * 2.5f, 1);
            const FVector Elbow = At(-2, Sign * 16, Beat * 9);
            const FVector Tip = At(-14, Sign * 32, Beat * 18);
            Triangle(Shoulder, Elbow, At(-10, Sign * 8, Beat * 3));
            Triangle(Elbow, Tip, At(-12, Sign * 8, Beat * 3));
            Triangle(At(12, 0, 0), At(-13, 0, 0), At(-4, Sign * 4, 3));
            Triangle(At(-12, 0, 0), At(-24, Sign * 6, 1), At(-19, 0, 1));
        }
    }
    if (!bReady)
    {
        Mesh->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UV, Colours, Tangents, false);
        bReady = true;
    }
    else Mesh->UpdateMeshSection_LinearColor(0, Vertices, Normals, UV, Colours, Tangents);
}
