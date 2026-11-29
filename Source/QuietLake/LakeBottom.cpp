#include "LakeBottom.h"
#include "LakeMap.h"

namespace
{
    // Task 5: submerged plants. The beds follow LakeMap's weed zones and the shallow warm water,
    // never the casting lanes of the fishing spots.
    constexpr int32 WeedBudget = 4200;
    constexpr int32 TallBudget = 1400;
    constexpr int32 MaxAttempts = 300000;
    constexpr float BedMinDepth = 25.0f;
    constexpr float BedMaxDepth = 257.0f;   // instances sit 3 cm into the floor, so the depth stays <= 260
    constexpr float TallMinDepth = 63.0f;   // ditto: the plant's own depth must land in 60-150
    constexpr float TallMaxDepth = 147.0f;

    struct FWeedMesh
    {
        const TCHAR* Path;
        float MinDepth;
        float MaxDepth;
        float Height;   // cm, from the model bounds (see Saved/Bottom/tall_weeds.txt)
        bool bTall;
    };

    const FWeedMesh WeedMeshes[] =
    {
        { TEXT("/Game/Plants/Weeds/SM_Weed_Chara.SM_Weed_Chara"), 25, 70, 22.5f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_Elodea.SM_Weed_Elodea"), 25, 90, 53.4f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_Grass.SM_Weed_Grass"), 25, 120, 57.9f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_Hornwort.SM_Weed_Hornwort"), 40, 170, 78.1f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_Pondweed.SM_Weed_Pondweed"), 60, 230, 114.0f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_Ribbon.SM_Weed_Ribbon"), 60, 230, 114.8f, false },
        { TEXT("/Game/Plants/Weeds/SM_Weed_RibbonTall.SM_Weed_RibbonTall"), 60, 150, 181.6f, true },
        { TEXT("/Game/Plants/Weeds/SM_Weed_PondweedTall.SM_Weed_PondweedTall"), 60, 150, 168.2f, true },
    };

    /** How steep the floor falls under a point, in cm per 80 cm: the beds keep off the scarps. */
    float SlopeAt(const FVector2D& P)
    {
        const float Dx = FMath::Abs(LakeMap::Ground(P.X + 40.0f, P.Y) - LakeMap::Ground(P.X - 40.0f, P.Y));
        const float Dy = FMath::Abs(LakeMap::Ground(P.X, P.Y + 40.0f) - LakeMap::Ground(P.X, P.Y - 40.0f));
        return FMath::Max(Dx, Dy);
    }
    constexpr float MaxSlope = 14.0f;
}

void LakeBottom::BuildLayout(FRandomStream& Random, TArray<FLakeBottomGroup>& OutGroups)
{
    OutGroups.Reset();
    for (const FWeedMesh& Mesh : WeedMeshes)
    {
        FLakeBottomGroup Group;
        Group.MeshPath = Mesh.Path;
        OutGroups.Add(Group);
    }

    const FBox2D Lake = LakeMap::LakeBounds();
    int32 Placed = 0;
    int32 TallPlaced = 0;
    for (int32 Attempt = 0; Attempt < MaxAttempts && (Placed < WeedBudget || TallPlaced < TallBudget); ++Attempt)
    {
        const FVector2D P(Random.FRandRange(Lake.Min.X, Lake.Max.X), Random.FRandRange(Lake.Min.Y, Lake.Max.Y));
        if (!LakeMap::IsWater(P.X, P.Y)) continue;
        const float Depth = LakeMap::Depth(P.X, P.Y);
        if (Depth < BedMinDepth || Depth > BedMaxDepth) continue;
        if (LakeMap::SpotAmount(P) > 0.15f) continue;

        // Dense in LakeMap's weed beds, thinner in the warm shallow water open to the light.
        const float Zone = LakeMap::WeedAmount(P);
        const bool bShallows = Depth < 150.0f && LakeMap::LilyAllowed(P)
            && FMath::PerlinNoise2D(P / 700.0) > 0.05f;
        if (Zone < 0.2f && !bShallows) continue;

        const bool bWantTall = Depth >= TallMinDepth && Depth <= TallMaxDepth && Random.FRand() < 0.35f;
        if (bWantTall && TallPlaced >= TallBudget) continue;

        TArray<int32, TInlineAllocator<8>> Candidates;
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(WeedMeshes); ++Index)
        {
            const FWeedMesh& Mesh = WeedMeshes[Index];
            if (bWantTall != Mesh.bTall) continue;
            if (Depth < Mesh.MinDepth || Depth > Mesh.MaxDepth) continue;
            Candidates.Add(Index);
        }
        if (Candidates.IsEmpty()) continue;

        if (SlopeAt(P) > MaxSlope) continue;
        const int32 Chosen = Candidates[Random.RandRange(0, Candidates.Num() - 1)];
        const FWeedMesh& ChosenMesh = WeedMeshes[Chosen];
        const FVector Location(P.X, P.Y, LakeMap::Ground(P.X, P.Y) - 3.0f);
        const float InstanceDepth = LakeMap::SurfaceZ - Location.Z;
        float Scale;
        if (ChosenMesh.bTall)
        {
            // The tall plants come up to the surface: their tips just break it (0-1 cm).
            Scale = FMath::Clamp((InstanceDepth + Random.FRandRange(0.0f, 1.0f)) / FMath::Max(1.0f, ChosenMesh.Height), 0.3f, 1.5f);
        }
        else
        {
            // Shallow water only gets short plants: no leaf sticks more than 1 cm out of the water.
            Scale = FMath::Min(Random.FRandRange(0.85f, 1.25f), (InstanceDepth + 1.0f) / FMath::Max(1.0f, ChosenMesh.Height));
            Scale = FMath::Max(Scale, 0.45f);
        }
        const float Yaw = Random.FRandRange(0.0f, 360.0f);
        OutGroups[Chosen].Instances.Emplace(FRotator(0.0f, Yaw, 0.0f), Location, FVector(Scale));
        ++Placed;
        TallPlaced += WeedMeshes[Chosen].bTall ? 1 : 0;
    }

    // Task 6: the litter on the floor. Pebbles gather in the shallows, sunken wood lies deeper by
    // the beds, shells and crayfish are rare.
    struct FPropMesh
    {
        const TCHAR* Path;
        int32 Count;
        float MinDepth;
        float MaxDepth;
        float MinScale;
        float MaxScale;
        float SpotLimit;   // the wood is long: keep its base well away from the casting lanes
    };
    const FPropMesh Props[] =
    {
        { TEXT("/Game/Bottom/SM_Pebble_FlatOval.SM_Pebble_FlatOval"), 140, 30, 120, 0.7f, 1.2f, 0.15f },
        { TEXT("/Game/Bottom/SM_Pebble_Round.SM_Pebble_Round"), 130, 30, 120, 0.7f, 1.2f, 0.15f },
        { TEXT("/Game/Bottom/SM_Pebble_Asymmetric.SM_Pebble_Asymmetric"), 120, 30, 130, 0.7f, 1.2f, 0.15f },
        { TEXT("/Game/Bottom/SM_Pebble_Teardrop.SM_Pebble_Teardrop"), 110, 30, 130, 0.7f, 1.2f, 0.15f },
        { TEXT("/Game/Bottom/SM_BottomLog.SM_BottomLog"), 60, 70, 200, 0.6f, 0.9f, 0.05f },
        { TEXT("/Game/Bottom/SM_BottomBranch1.SM_BottomBranch1"), 40, 60, 210, 0.7f, 1.1f, 0.05f },
        { TEXT("/Game/Bottom/SM_BottomBranch2.SM_BottomBranch2"), 35, 60, 210, 0.7f, 1.1f, 0.05f },
        { TEXT("/Game/Bottom/SM_BottomBranch3.SM_BottomBranch3"), 35, 60, 210, 0.7f, 1.1f, 0.05f },
        { TEXT("/Game/Bottom/SM_BottomShell.SM_BottomShell"), 35, 30, 120, 0.8f, 1.2f, 0.10f },
        { TEXT("/Game/Bottom/SM_BottomCrayfish.SM_BottomCrayfish"), 14, 40, 160, 0.8f, 1.2f, 0.10f },
    };
    for (const FPropMesh& Prop : Props)
    {
        FLakeBottomGroup Group;
        Group.MeshPath = Prop.Path;
        OutGroups.Add(Group);
        int32 PropPlaced = 0;
        for (int32 Attempt = 0; Attempt < Prop.Count * 400 && PropPlaced < Prop.Count; ++Attempt)
        {
            const FVector2D P(Random.FRandRange(Lake.Min.X, Lake.Max.X), Random.FRandRange(Lake.Min.Y, Lake.Max.Y));
            if (!LakeMap::IsWater(P.X, P.Y)) continue;
            const float Depth = LakeMap::Depth(P.X, P.Y);
            if (Depth < Prop.MinDepth || Depth > Prop.MaxDepth) continue;
            if (LakeMap::SpotAmount(P) > Prop.SpotLimit || SlopeAt(P) > MaxSlope) continue;
            const float Yaw = Random.FRandRange(0.0f, 360.0f);
            const float Scale = Random.FRandRange(Prop.MinScale, Prop.MaxScale);
            const FVector Location(P.X, P.Y, LakeMap::Ground(P.X, P.Y) - 2.0f);
            OutGroups.Last().Instances.Emplace(FRotator(0.0f, Yaw, 0.0f), Location, FVector(Scale));
            ++PropPlaced;
        }
    }
}

const TArray<FLakeBottomGroup>& LakeBottom::DefaultLayout()
{
    static const TArray<FLakeBottomGroup> Layout = []
    {
        TArray<FLakeBottomGroup> Built;
        FRandomStream Random(29112026);
        BuildLayout(Random, Built);
        return Built;
    }();
    return Layout;
}
