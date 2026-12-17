#include "LakeGame.h"
#include "Algo/Find.h"
#include "LakeCampfire.h"
#include "LakeMap.h"
#include "LakePier.h"
#include "LakeBottom.h"
#include "LakeBiomes.h"
#include "LakeWindTest.h"
#include "LakeVillage.h"
#include "Components/BoxComponent.h"
#include "LakeWeather.h"
#include "LakeWaves.h"
#include "LandscapeProxy.h"
#include "Engine/CollisionProfile.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyRiverActor.h"
#include "WaterSubsystem.h"
#include "LakeBirds.h"
#include "LakeDucks.h"
#include "LakeRod.h"
#include "LakeRodCase.h"
#include "Async/ParallelFor.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "LakeBanks.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"

ALakeEnvironment::ALakeEnvironment()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("WorldRoot"));
}

float ALakeEnvironment::LakeRadius(float X, float Y) { return FMath::Clamp(1 - LakeMap::ShoreDistance(X, Y) / 10000, 0.0f, 2.0f); }
bool ALakeEnvironment::IsWater(FVector P) { return LakeMap::IsWater(P.X, P.Y); }
float ALakeEnvironment::GroundHeight(float X, float Y) { return LakeMap::Ground(X, Y); }

namespace
{
    float SegmentDistance2D(const FVector2D& P, const FVector2D& A, const FVector2D& B)
    {
        const FVector2D AB = B - A;
        const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(1.0f, AB.SizeSquared()), 0.0f, 1.0f);
        return FVector2D::Distance(P, A + AB * T);
    }
    /** A narrow, gently bent footpath from the village meadow to the pier. */
    float PierApproach(const FVector2D& P)
    {
        const auto& Pier = LakeMap::Pier();
        const FVector2D Side(-Pier.Dir.Y, Pier.Dir.X);
        const FVector2D A = Pier.Root - Pier.Dir * 1450 + Side * 120;
        const FVector2D B = Pier.Root - Pier.Dir * 500 + Side * 45;
        const FVector2D C = Pier.Root + Pier.Dir * 200;
        const float Distance = FMath::Min(SegmentDistance2D(P, A, B), SegmentDistance2D(P, B, C));
        const float Edge = 18 * FMath::PerlinNoise2D(P / 180);
        return 1 - FMath::SmoothStep(55.0f + Edge, 140.0f + Edge, Distance);
    }
    /** Where the forest begins, in metres from the water; close to the water in the woods, varying along the bank. */
    float ForestStart(const FVector2D& P) { return 7.0f + 7.0f * (0.5f + 0.5f * FMath::PerlinNoise2D(P / 4000)); }
    /** 0..1 how wooded a point is: the forest zone, from where the trees begin. */
    float Woodland(const FVector2D& P, float L)
    {
        const float FS = ForestStart(P);
        return LakeMap::ForestAmount(P) * FMath::SmoothStep(FS - 4, FS + 6, L);
    }
    float Slope(float X, float Y)
    {
        return FVector2D(LakeMap::Ground(X + 100, Y) - LakeMap::Ground(X - 100, Y), LakeMap::Ground(X, Y + 100) - LakeMap::Ground(X, Y - 100)).Size() / 200;
    }
    float YawOf(const FVector2D& Dir) { return FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)); }
}

FLinearColor ALakeEnvironment::TerrainLayers(const FVector2D& P)
{
    static const FVector2D Start = LakeMap::StartSpot();
    constexpr float N = 200.0f;
    const float DX = (LakeMap::Ground(P.X + N, P.Y) - LakeMap::Ground(P.X - N, P.Y)) / (2 * N);
    const float DY = (LakeMap::Ground(P.X, P.Y + N) - LakeMap::Ground(P.X, P.Y - N)) / (2 * N);
    const float L = -LakeMap::ShoreDistance(P.X, P.Y) / 100;
    const float Bare = FMath::SmoothStep(0.55f, 0.95f, (float)FVector2D(DX, DY).Size()) * FMath::SmoothStep(0.2f, 1.0f, L);
    const float Open = FMath::SmoothStep(900.0f, 1800.0f, (float)FVector2D::Distance(P, Start));
    const float Forest = Woodland(P, L) * Open;
    const float ShorePatch = 0.55f * FMath::PerlinNoise2D(P / 170 + FVector2D(13, 5)) + 0.35f * FMath::PerlinNoise2D(P / 650);
    const float Meadow = FMath::SmoothStep(0.35f + ShorePatch, 3.2f + ShorePatch, L) * (1 - Forest);
    // Clay faces get some dark forest soil mixed in: dirty, not like a sand dune.
    const float Worn = 1 - 0.85f * FMath::Max(PierApproach(P), 0.8f * LakeMap::PathAmount(P));
    // The beach and the stream channels show the sandy bed.
    const float Sand = FMath::Max(LakeMap::BeachAmount(P), 1 - FMath::SmoothStep(140.0f, 260.0f, LakeMap::StreamDistance(P)));
    // Bare faces of bluffs and steep slopes: mostly dark forest earth with some clay showing,
    // so they read as earth banks, not sand dunes.
    const FLinearColor Natural(Meadow * (1 - Bare) * Worn * (1 - Sand), (Forest * (1 - Bare) * Worn + 0.65f * Bare) * (1 - Sand), 0.35f * Bare * (1 - Sand));
    return FMath::Lerp(Natural, FLinearColor(0,.65f,.3f), LakeMap::SiltShelfAmount(P));
}

namespace
{
    // A static, uneven skirt for the distant edge of the wind-animated PCG forest.
    // Only rasterize it near the viewer. Keep the understory grounded with
    // local shadows, without adding the backdrop to ray tracing or distance fields.
    void PlantForestRim(ALakeEnvironment* Owner)
    {
        const TCHAR* Species[] = {TEXT("Spruce_A"),TEXT("Spruce_B"),TEXT("Birch_B"),
            TEXT("Shrub_A"),TEXT("Shrub_B")};
        TArray<FTransform> Instances[UE_ARRAY_COUNT(Species)];
        FRandomStream Rng(274932);
        FRandomStream Thin(20261216);
        // Extend just the silhouette beyond the surveyed edge, following the same polygon.
        // The nearer band breaks up views between trunks at the height of a walking camera.
        for (int Y=-29500; Y<=38800; Y+=540)
        for (int X=-59100; X<=54000; X+=540)
        {
            const FVector2D P(X+Rng.FRandRange(-242,242), Y+Rng.FRandRange(-242,242));
            const auto Mask = ULakeBiomeLibrary::PlantingMask(P.X,P.Y);
            const float Edge = Mask.X + 10.f * FMath::PerlinNoise2D(P/2050.);
            if (Edge < -32.f || Edge > 47.f || Mask.Y > .03 || LakeMap::StreamDistance(P) < 430
                || LakeMap::ShoreDistance(P.X,P.Y) > -1650 || LakeMap::PathAmount(P) > .05f
                || LakeMap::SpotAmount(P) > 0 || LakeMap::VillagePaved(P,240)) continue;
            const bool bTree = Rng.FRand() < FMath::Lerp(.64f,.13f,FMath::SmoothStep(-8.f,39.f,Edge));
            const int32 Kind = bTree ? (Rng.FRand()<.16f ? 2 : Rng.RandRange(0,1)) : Rng.RandRange(3,4);
            const float H = LakeMap::Ground(P.X,P.Y);
            const float Inner = FMath::SmoothStep(4.f,38.f,Edge);
            const float Scale = bTree ? Rng.FRandRange(.56f,1.04f) :
                Rng.FRandRange(.58f,1.15f) * (1.f - .40f*Inner);
            const float Width = Scale * Rng.FRandRange(1.07f,1.42f);
            const float Turn = Rng.FRandRange(-180,180);
            if (Thin.FRand() < Inner * .56f) continue;
            Instances[Kind].Emplace(FRotator(0,Turn,0),
                FVector(P,H - (bTree ? 42.f : 17.f)),FVector(Width,Width,Scale));
        }
        for (int32 I=0; I<UE_ARRAY_COUNT(Species); ++I)
        {
            const FString Path = FString::Printf(TEXT("/Game/Plants/PV/SM_PV_%s.SM_PV_%s"),Species[I],Species[I]);
            auto* Tree = LoadObject<UStaticMesh>(nullptr,*Path);
            if (!Tree || Instances[I].IsEmpty()) continue;
            auto* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
            C->SetupAttachment(Owner->GetRootComponent());
            C->SetStaticMesh(Tree);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(I>=3);
            C->SetVisibleInRayTracing(false);
            C->SetEvaluateWorldPositionOffset(false);
            C->bAffectDistanceFieldLighting = false;
            C->bAffectDynamicIndirectLighting = false;
            C->SetCullDistances(I<3 ? 13500 : 9600, I<3 ? 17700 : 13100);
            Owner->AddInstanceComponent(C);
            C->RegisterComponent();
            C->AddInstances(Instances[I],false,true,false);
            UE_LOG(LogTemp,Display,TEXT("QUIET_LAKE_RIM %s count=%d size=%s"),
                Species[I],Instances[I].Num(),*Tree->GetBoundingBox().GetSize().ToString());
        }
    }
}

void ALakeEnvironment::BeginPlay()
{
    Super::BeginPlay();
    const double BuildStart = FPlatformTime::Seconds();
    auto Material = [](const TCHAR* Name)
    {
        return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
    };
    // One deterministic layout per peer; foliage transforms do not consume network bandwidth.
    FRandomStream Random(20261027);
    auto Group = [this, &Material](const TCHAR* Shape, const TCHAR* Mat, bool Collision)
    {
        auto* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Component->SetupAttachment(RootComponent);
        Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
        Component->SetMaterial(0, Material(Mat));
        Component->SetCollisionEnabled(Collision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        Component->SetCollisionResponseToAllChannels(ECR_Block);
        Component->SetCullDistances(16000, 22000);
        Component->RegisterComponent();
        AddInstanceComponent(Component);
        return Component;
    };
    auto Add = [](UHierarchicalInstancedStaticMeshComponent* Group, FVector Location, FVector Scale, FRotator Rotation = FRotator::ZeroRotator)
    {
        Group->AddInstance(FTransform(Rotation, Location, Scale));
    };
    auto Ground = [](const FVector2D& P) { return LakeMap::Ground(P.X, P.Y); };
    // Build the distance field, the ground and the fixed places before anything else.
    FVector2D StartFacing(1, 0);
    const FVector2D Start = LakeMap::StartSpot(&StartFacing);
    const FVector2D Village = LakeMap::VillageCentre();
    const LakeMap::FPier& Pier = LakeMap::Pier();
    const FVector2D PierEnd = Pier.Root + Pier.Dir * Pier.Length;
    LakeMap::LilyBeds();
    LakeMap::Snags();
    const FBox2D LakeBox = LakeMap::LakeBounds();
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_BUILD map %.1f s"), FPlatformTime::Seconds() - BuildStart);

    // Dress the flanks of the camp shallows, leaving an open casting lane down the middle.
    const FVector2D CampSide(-StartFacing.Y, StartFacing.X);
    auto AddCampBed = [&](const TCHAR* Asset, const TArray<FTransform>& Instances)
    {
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Asset);
        if (!Mesh || Instances.IsEmpty()) return;
        auto* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Component->SetupAttachment(RootComponent);
        Component->SetStaticMesh(Mesh);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCastShadow(false);
        Component->SetCullDistances(6500, 8500);
        AddInstanceComponent(Component);
        Component->RegisterComponent();
        Component->AddInstances(Instances, false, true);
    };
    FRandomStream CampBedRandom(291126);
    TArray<FTransform> CampWeeds;
    TArray<FTransform> CampPebbles;
    TArray<FTransform> CampLogs;
    auto BedPoint = [&](float Offshore, float Along)
    {
        const FVector2D P = Start + StartFacing * Offshore + CampSide * Along;
        return FVector(P, Ground(P));
    };
    auto ScatterBedPatch = [&](TArray<FTransform>& Instances, float Offshore, float Along, int32 Count,
        float Radius, float MinDepth, float MaxDepth, float MinScale, float MaxScale)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float Angle = CampBedRandom.FRandRange(0.0f, 2.0f * PI);
            const float Offset = Radius * FMath::Sqrt(CampBedRandom.FRand());
            const FVector Position = BedPoint(Offshore + FMath::Cos(Angle) * Offset, Along + FMath::Sin(Angle) * Offset);
            const float Depth = LakeMap::SurfaceZ - Position.Z;
            if (Depth < MinDepth || Depth > MaxDepth) continue;
            const float Scale = CampBedRandom.FRandRange(MinScale, MaxScale);
            Instances.Emplace(FRotator(0, CampBedRandom.FRandRange(0.0f, 360.0f), 0), Position - FVector(0, 0, 5), FVector(Scale));
        }
    };
    ScatterBedPatch(CampWeeds, 620, -480, 13, 160, 90, 320, 0.55f, 0.90f);
    ScatterBedPatch(CampWeeds, 890, -680, 10, 140, 90, 320, 0.55f, 0.90f);
    ScatterBedPatch(CampWeeds, 720, 510, 15, 180, 90, 320, 0.55f, 0.90f);
    ScatterBedPatch(CampWeeds, 1050, 690, 9, 150, 90, 320, 0.55f, 0.90f);
    ScatterBedPatch(CampPebbles, 530, -290, 12, 125, 35, 300, 0.35f, 0.75f);
    ScatterBedPatch(CampPebbles, 840, 290, 16, 150, 35, 300, 0.35f, 0.75f);
    const FVector LogPosition = BedPoint(790, -570);
    if (LakeMap::SurfaceZ - LogPosition.Z >= 90)
    {
        CampLogs.Emplace(FRotator(0, YawOf(CampSide) - 15, 0), LogPosition - FVector(0, 0, 8), FVector(0.65f));
    }
    AddCampBed(TEXT("/Game/Plants/Weeds/SM_Weed_Ribbon.SM_Weed_Ribbon"), CampWeeds);
    AddCampBed(TEXT("/Game/Bottom/SM_Pebble_FlatOval.SM_Pebble_FlatOval"), CampPebbles);
    AddCampBed(TEXT("/Game/Bottom/SM_BottomLog.SM_BottomLog"), CampLogs);
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_CAMP_BED weeds %d, pebbles %d, logs %d"),
        CampWeeds.Num(), CampPebbles.Num(), CampLogs.Num());

    // The underwater beds of the whole lake: submerged plants (and, later, the bottom litter) laid
    // out deterministically by LakeBottom, then drawn as one instanced component per mesh.
    {
        const TArray<FLakeBottomGroup>& Beds = LakeBottom::DefaultLayout();
        int32 BedInstances = 0;
        for (const FLakeBottomGroup& BedGroup : Beds)
        {
            AddCampBed(BedGroup.MeshPath, BedGroup.Instances);
            BedInstances += BedGroup.Instances.Num();
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_BOTTOM_BEDS groups %d, instances %d"), Beds.Num(), BedInstances);
    }

    // The lake level (/Game/Maps/Lake, Tools/BuildLakeLevel.py) brings its own ground and water: a
    // Landscape and the engine Water lake and streams. Then the terrain mesh and the water slab are
    // not built; the distant ring of hills still is.
    const bool bLevelGround = !!TActorIterator<ALandscapeProxy>(GetWorld());
    const bool bLevelWater = !!TActorIterator<AWaterBody>(GetWorld());
    if (bLevelWater && GetNetMode() != NM_DedicatedServer)
    {
        // On sloped streams, the flat Water Mesh tiles cut into the bed. Use the existing
        // spline meshes. WaterBodyComponent::PostLoad can clear a saved mesh override.
        UStaticMesh* RiverMesh = GetDefault<UWaterSubsystem>()->DefaultRiverMesh;
        for (TActorIterator<AWaterBodyRiver> River(GetWorld()); River && RiverMesh; ++River)
        {
            UWaterBodyComponent* Body = River->GetWaterBodyComponent();
            if (Body->GetWaterMeshOverride() != nullptr) continue;
            Body->SetWaterMeshOverride(RiverMesh);
            UMaterialInstanceDynamic* Surface = Body->GetWaterMaterialInstance();
            // Extend only the rendered sheet under the banks so terrain defines its shoreline.
            const FVector2D BankOverlapScale(2.5, 1.0);
            for (UPrimitiveComponent* Component : Body->GetStandardRenderableComponents())
            {
                if (auto* Segment = Cast<USplineMeshComponent>(Component))
                {
                    Segment->SetMaterial(0, Surface);
                    Segment->SetStartScale(Segment->GetStartScale() * BankOverlapScale, false);
                    Segment->SetEndScale(Segment->GetEndScale() * BankOverlapScale, false);
                    Segment->UpdateBounds();
                    Segment->MarkRenderStateDirty();
                }
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_BUILD level ground %d, level water %d"), bLevelGround, bLevelWater);
    if (bLevelGround)
    {
        // How deep the landscape's bowl is against LakeMap's: from the middle of the lake towards the shore.
        FString Line;
        const FVector2D Shore = LakeMap::NearestShore(LakeMap::Centre).Location;
        for (float T : { 0.0f, 0.25f, 0.5f, 0.75f, 0.9f })
        {
            const FVector2D P = FMath::Lerp(LakeMap::Centre, Shore, T);
            // The landscape only: the Water bodies have their own collision at the surface.
            TArray<FHitResult> Hits;
            GetWorld()->LineTraceMultiByObjectType(Hits, FVector(P, 5000), FVector(P, -5000), FCollisionObjectQueryParams(ECC_WorldStatic));
            const FHitResult* Bed = Hits.FindByPredicate([](const FHitResult& H) { return H.GetActor() && H.GetActor()->IsA<ALandscapeProxy>(); });
            Line += FString::Printf(TEXT(" | %.0f%%: landscape %.0f cm, LakeMap %.0f cm"), T * 100, Bed ? LakeMap::SurfaceZ - Bed->ImpactPoint.Z : -1.0f, LakeMap::Depth(P.X, P.Y));
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LEVEL_DEPTHS%s"), *Line);
        // What the float fisher finds in front of each spot, 3 and 6 m out.
        FString Spots;
        for (const LakeMap::FSpot& Spot : LakeMap::Spots())
        {
            const FVector2D A = Spot.Location - Spot.Outward * 300, B = Spot.Location - Spot.Outward * 600;
            Spots += FString::Printf(TEXT(" | %s %.0f/%.0f"), Spot.Name, LakeMap::Depth(A.X, A.Y), LakeMap::Depth(B.X, B.Y));
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LEVEL_SPOTS cm at 3/6 m%s"), *Spots);
    }

    // --- terrain: 64 m chunks, each its own component; 1 m cells near the water, 2 m and 4 m further off --
    {
        const FBox2D Bounds = LakeMap::TerrainBounds;
        constexpr float ChunkSize = 6400.0f;
        UMaterialInterface* TerrainMaterial = Material(TEXT("M_TerrainScanned"));
        int32 Chunks = 0, Vertices1 = 0;
        auto BuildChunk = [&](float CX, float CY, float W, float Hh)
            {
                // Detail by the distance to the water: the banks, the shallows and the faces of the hills near it are fine.
                float Near = TNumericLimits<float>::Max();
                for (float Y = CY; Y <= CY + Hh; Y += 400)
                    for (float X = CX; X <= CX + W; X += 400) Near = FMath::Min(Near, FMath::Abs(LakeMap::ShoreDistance(X, Y)));
                const float Step = Near < 6000 ? 100.0f : Near < 18000 ? 200.0f : 400.0f;
                const int32 NX = FMath::RoundToInt(W / Step), NY = FMath::RoundToInt(Hh / Step);
                TArray<FVector> Verts, Normals;
                TArray<FVector2D> UVs;
                TArray<int32> Triangles;
                TArray<FLinearColor> Colors;
                TArray<FProcMeshTangent> Tangents;
                auto Vertex = [&](float X, float Y, float Drop)
                {
                    const FVector2D P(X, Y);
                    const float H = Ground(P);
                    constexpr float N = 200.0f;     // the same for every chunk, so chunks of different detail shade alike
                    const float DX = (Ground(P + FVector2D(N, 0)) - Ground(P - FVector2D(N, 0))) / (2 * N);
                    const float DY = (Ground(P + FVector2D(0, N)) - Ground(P - FVector2D(0, N))) / (2 * N);
                    Verts.Add(FVector(P, H - Drop));
                    Normals.Add(FVector(-DX, -DY, 1).GetSafeNormal());
                    Tangents.Add(FProcMeshTangent(FVector(1, 0, DX).GetSafeNormal(), false));
                    // On steep faces the texture is laid along the slope, not stretched down it.
                    const FVector2D Grad(DX, DY);
                    const float Steep = FMath::SmoothStep(0.4f, 1.2f, (float)Grad.Size());
                    UVs.Add((P + Grad.GetSafeNormal() * (H - LakeMap::SurfaceZ) * Steep) / 250);
                    Colors.Add(ALakeEnvironment::TerrainLayers(P));
                };
                for (int32 Y = 0; Y <= NY; ++Y)
                    for (int32 X = 0; X <= NX; ++X)
                    {
                        Vertex(CX + X * Step, CY + Y * Step, 0);
                        if (X < NX && Y < NY)
                        {
                            const int32 A = Y * (NX + 1) + X;
                            Triangles.Append({ A, A + NX + 1, A + 1, A + 1, A + NX + 1, A + NX + 2 });
                        }
                    }
                // Skirts: a short curtain hanging from each edge hides the cracks where chunks of
                // different detail meet.
                auto Skirt = [&](int32 X0, int32 Y0, int32 DX, int32 DY, int32 Count)
                {
                    for (int32 K = 0; K < Count; ++K)
                    {
                        const int32 Base = Verts.Num();
                        const float AX = CX + (X0 + DX * K) * Step, AY = CY + (Y0 + DY * K) * Step;
                        const float BX = AX + DX * Step, BY = AY + DY * Step;
                        Vertex(AX, AY, 0); Vertex(BX, BY, 0); Vertex(AX, AY, 120); Vertex(BX, BY, 120);
                        Triangles.Append({ Base, Base + 2, Base + 1, Base + 1, Base + 2, Base + 3, Base, Base + 1, Base + 2, Base + 1, Base + 3, Base + 2 });
                    }
                };
                Skirt(0, 0, 1, 0, NX); Skirt(0, NY, 1, 0, NX); Skirt(0, 0, 0, 1, NY); Skirt(NX, 0, 0, 1, NY);
                auto* Terrain = NewObject<UProceduralMeshComponent>(this);
                Terrain->SetupAttachment(RootComponent);
                Terrain->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
                Terrain->bUseAsyncCooking = true;
                Terrain->RegisterComponent();
                AddInstanceComponent(Terrain);
                Terrain->CreateMeshSection_LinearColor(0, Verts, Triangles, Normals, UVs, Colors, Tangents, true);
                Terrain->SetMaterial(0, TerrainMaterial);
                ++Chunks;
                Vertices1 += Verts.Num();
                return Terrain;
            };
        if (!bLevelGround)
            for (float CY = Bounds.Min.Y; CY < Bounds.Max.Y - 1; CY += ChunkSize)
                for (float CX = Bounds.Min.X; CX < Bounds.Max.X - 1; CX += ChunkSize)
                    BuildChunk(CX, CY, FMath::Min(ChunkSize, (float)Bounds.Max.X - CX), FMath::Min(ChunkSize, (float)Bounds.Max.Y - CY));
        if (FParse::Param(FCommandLine::Get(), TEXT("VerifyLakeBed")))
        {
            const FVector Samples[] = {
                {-23600,0,860}, {-13900,-5400,680}, {-11600,9600,450},
                {-1200,-9600,720}, {10600,-1200,630}, {20600,-1900,550},
                {7000,-800,180}, {17500,1900,185}, {-6800,4500,280}
            };
            for (const FVector& P : Samples)
            {
                TArray<FHitResult> Hits;
                GetWorld()->LineTraceMultiByObjectType(Hits, FVector(P.X,P.Y,LakeMap::SurfaceZ+50), FVector(P.X,P.Y,LakeMap::SurfaceZ-1800),
                    FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(LakeBed),true));
                const auto* Bed = Hits.FindByPredicate([](const FHitResult& Hit) {
                    return Hit.Component.IsValid() && (Hit.Component->IsA<UProceduralMeshComponent>() || Hit.Component->IsA<ULandscapeHeightfieldCollisionComponent>());
                });
                const float Depth = LakeMap::Depth(P.X,P.Y);
                const float HitDepth = Bed ? LakeMap::SurfaceZ - Bed->ImpactPoint.Z : -1;
                UE_LOG(LogTemp,Display,TEXT("LAKE_BED expected=%.0f model=%.1f collision=%.1f matched=%d"), P.Z,Depth,HitDepth,
                    FMath::Abs(Depth-P.Z)<5 && FMath::Abs(HitDepth-Depth)<5);
            }
        }
        // The distant ring: wooded hills out to 3 km on a 40 m grid, no collision, tucked under the
        // terrain where they overlap. They close the horizon seen across the lake.
        constexpr float Far = 300000.0f, FarCell = 4000.0f, FarChunk = 64000.0f;
        const FBox2D Outer = Bounds.ExpandBy(Far);
        const FBox2D Interior = Bounds.ExpandBy(-FarCell);
        for (float CY = Outer.Min.Y; CY < Outer.Max.Y - 1; CY += FarChunk)
            for (float CX = Outer.Min.X; CX < Outer.Max.X - 1; CX += FarChunk)
            {
                const FBox2D ChunkBox(FVector2D(CX, CY), FVector2D(FMath::Min(CX + FarChunk, (float)Outer.Max.X), FMath::Min(CY + FarChunk, (float)Outer.Max.Y)));
                if (Interior.IsInside(ChunkBox)) continue;
                const int32 NX = FMath::RoundToInt(ChunkBox.GetSize().X / FarCell), NY = FMath::RoundToInt(ChunkBox.GetSize().Y / FarCell);
                TArray<FVector> Verts, Normals;
                TArray<FVector2D> UVs;
                TArray<int32> Triangles;
                TArray<FLinearColor> Colors;
                TArray<FProcMeshTangent> Tangents;
                for (int32 Y = 0; Y <= NY; ++Y)
                    for (int32 X = 0; X <= NX; ++X)
                    {
                        const FVector2D P = ChunkBox.Min + FVector2D(X, Y) * FarCell;
                        auto H = [&](const FVector2D& Q) { return LakeMap::Ground(Q.X, Q.Y) - (Bounds.ExpandBy(-FarCell * 0.5f).IsInside(Q) ? 300.0f : 0.0f); };
                        const float DX = (H(P + FVector2D(FarCell, 0)) - H(P - FVector2D(FarCell, 0))) / (2 * FarCell);
                        const float DY = (H(P + FVector2D(0, FarCell)) - H(P - FVector2D(0, FarCell))) / (2 * FarCell);
                        Verts.Add(FVector(P, H(P)));
                        Normals.Add(FVector(-DX, -DY, 1).GetSafeNormal());
                        Tangents.Add(FProcMeshTangent(FVector(1, 0, DX).GetSafeNormal(), false));
                        UVs.Add(P / 250);
                        // Seen only from afar: green hills read better than bare forest floor.
                        const float Forest = LakeMap::ForestAmount(P);
                        Colors.Add(FLinearColor(1 - 0.4f * Forest, 0.4f * Forest, 0));
                        if (X < NX && Y < NY)
                        {
                            // A coarse cell can bridge a valley. Keep the overlap at the edge
                            // of the detailed terrain, where the two meshes meet.
                            if (Interior.IsInside(P) && Interior.IsInside(P + FVector2D(FarCell, FarCell))) continue;
                            const int32 A = Y * (NX + 1) + X;
                            Triangles.Append({ A, A + NX + 1, A + 1, A + 1, A + NX + 1, A + NX + 2 });
                        }
                    }
                auto* Ring = NewObject<UProceduralMeshComponent>(this);
                Ring->SetupAttachment(RootComponent);
                Ring->RegisterComponent();
                AddInstanceComponent(Ring);
                Ring->CreateMeshSection_LinearColor(0, Verts, Triangles, Normals, UVs, Colors, Tangents, false);
                Ring->SetMaterial(0, TerrainMaterial);
            }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_BUILD terrain %d chunks, %d vertices, %.1f s"), Chunks, Vertices1, FPlatformTime::Seconds() - BuildStart);
    }

    // --- water: one surface over the whole lake -----------------------------------------------------
    auto* Water = Group(TEXT("Cube"), TEXT("M_LakeSurface"), true);
    const FVector2D WaterExtent = LakeBox.GetExtent() + FVector2D(3000, 3000);
    if (!bLevelWater) Add(Water, FVector(LakeBox.GetCenter(), LakeMap::SurfaceZ - 6), FVector(WaterExtent.X / 50, WaterExtent.Y / 50, 0.12));
    Water->SetCullDistances(0, 0);
    // The water slab must not shade what is under it: the sun and the sky light the shallows, the
    // bottom and the fish through the water (the water material dims them by depth itself).
    Water->SetCastShadow(false);
    Water->bAffectDistanceFieldLighting = false;
    Water->bAffectDynamicIndirectLighting = false;
    auto* Bark = Group(TEXT("Cylinder"), TEXT("M_OldBark"), true);    // piles, snags, stakes, logs
    auto* Wood = Group(TEXT("Cube"), TEXT("M_WeatheredWood"), true);
    auto* Burrows = Group(TEXT("Sphere"), TEXT("M_OldBark"), false);     // sand martins' holes in the clay
    Burrows->SetCastShadow(false);
    // Plants, stones and wood about the lake are no longer placed here: on the lake level they come from
    // PCG Biome Core (branch experiment/landscape-water). Only the built things below remain: the pier,
    // the boats, the old weir's piles, footbridges, the spring's frame, stakes, the lookout, the burrows,
    // the fishing spots and the camp.
    const TArray<LakeMap::FShorePoint>& Shore = LakeMap::Shoreline();

    // --- snags: dead trees grown in the Procedural Vegetation Editor (SM_PV_Snag_*), lying from the
    // bank into the water and sunk in open water where LakeMap puts them (the fish hold by them), and
    // windfalls on the forest floor. Each tree's trunk runs from root to tip, turned at random about it.
    {
        UStaticMesh* const DeadTrees[] = {
            LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Plants/PV/SM_PV_Snag_Pine.SM_PV_Snag_Pine")),
            LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Plants/PV/SM_PV_Snag_Birch.SM_PV_Snag_Birch")),
        };
        FRandomStream SnagRandom(5501);
        auto Lay = [&](const FVector& Root, const FVector& Tip)
        {
            UStaticMesh* Mesh = DeadTrees[SnagRandom.RandRange(0, 1)];
            if (!Mesh) return false;
            const FVector Dir = Tip - Root;
            const FQuat Along = FRotationMatrix::MakeFromZ(Dir).ToQuat() * FQuat(FVector::UpVector, SnagRandom.FRandRange(0, 2 * PI));
            auto* Tree = NewObject<UStaticMeshComponent>(this);
            Tree->SetupAttachment(RootComponent);
            Tree->SetStaticMesh(Mesh);
            Tree->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Tree->RegisterComponent();
            AddInstanceComponent(Tree);
            Tree->SetWorldLocationAndRotation(Root, Along.Rotator());
            Tree->SetWorldScale3D(FVector(Dir.Size() / FMath::Max(Mesh->GetBoundingBox().Max.Z, 100.0)));
            return true;
        };
        int32 Windfalls = 0;
        for (const LakeMap::FSnag& Snag : LakeMap::Snags()) Lay(Snag.Root, Snag.Tip);
        for (int32 Try = 0; Try < 4000 && Windfalls < 70; ++Try)
        {
            const FVector2D P(SnagRandom.FRandRange(LakeBox.Min.X - 12000, LakeBox.Max.X + 12000), SnagRandom.FRandRange(LakeBox.Min.Y - 12000, LakeBox.Max.Y + 12000));
            const float Inland = -LakeMap::ShoreDistance(P.X, P.Y) / 100;
            if (Inland < 8 || Inland > 120 || LakeMap::ForestAmount(P) < 0.9f || LakeMap::PathAmount(P) > 0 || LakeMap::SpotAmount(P) > 0) continue;
            const FVector2D Q = P + FVector2D(1, 0).GetRotated(SnagRandom.FRandRange(0, 360)) * SnagRandom.FRandRange(600, 1200);
            if (FMath::Abs(Ground(Q) - Ground(P)) > 250 || LakeMap::ShoreDistance(Q.X, Q.Y) > -500) continue;
            Windfalls += Lay(FVector(P, Ground(P) + 15), FVector(Q, Ground(Q) + 25));
        }

    }

    if (GetNetMode() != NM_DedicatedServer && FApp::CanEverRender())
        PlantForestRim(this);

    // --- water lilies: patches of floating leaves (Tools/GenerateShorePlants.py, about a square metre
    // each) over LakeMap's lily beds, some with white lilies in bloom, and the yellow brandy-bottle in
    // the yellow beds. They float at the water level, where Biome Core (it samples the bed) cannot put
    // them; their material M_Plant rides the live waves (ALakeRipples). ----------------------------
    {
        auto LilyGroup = [this](const TCHAR* Name)
        {
            auto* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
            Component->SetupAttachment(RootComponent);
            Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Plants/Shore/SM_%s.SM_%s"), Name, Name)));
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            // Small floating leaves are sub-pixel at the far bank. Keep near shadows,
            // but do not rebuild thousands of ray tracing instances for these flat pads.
            Component->SetCullDistances(10500, 14800);
            Component->SetVisibleInRayTracing(false);
            Component->bAffectDistanceFieldLighting = false;
            Component->bAffectDynamicIndirectLighting = false;
            Component->RegisterComponent();
            AddInstanceComponent(Component);
            return Component;
        };
        auto* Pads = LilyGroup(TEXT("LilyPads"));
        auto* White = LilyGroup(TEXT("LilyWhite"));
        auto* Yellow = LilyGroup(TEXT("LilyNuphar"));
        FRandomStream LilyRandom(4401);
        int32 Patches = 0;
        for (const LakeMap::FLilyBed& Bed : LakeMap::LilyBeds())
        {
            const int32 Count = FMath::RoundToInt(PI * FMath::Square(Bed.Radius / 100) * 0.9f);
            for (int32 K = 0; K < Count; ++K)
            {
                // Denser in the middle of a bed, thinning out at its edge.
                const float A = LilyRandom.FRandRange(0, 2 * PI), R = Bed.Radius * FMath::Pow(LilyRandom.FRand(), 0.7f);
                const FVector2D P = Bed.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
                const float D = LakeMap::Depth(P.X, P.Y);
                if (!LakeMap::IsWater(P.X, P.Y) || D < 20 || D > Bed.MaxDepth + 10 || !LakeMap::LilyAllowed(P)) continue;
                const float Pick = LilyRandom.FRand();
                auto* Patch = Bed.bYellow ? (Pick < 0.35f ? Yellow : Pads) : (Pick < 0.15f ? White : Pads);
                Add(Patch, FVector(P, LakeMap::SurfaceZ + 0.3f), FVector(LilyRandom.FRandRange(0.8f, 1.3f)), FRotator(0, LilyRandom.FRandRange(0, 360), 0));
                ++Patches;
            }
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LILIES %d patches in %d beds"), Patches, LakeMap::LilyBeds().Num());
    }

    // The fishing position for the village pier is beyond the shoreline. Keep the deck aligned with OnPier().
    if (UStaticMesh* PierMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Village/Lakeside/SM_Pier.SM_Pier")))
    {
        const float DeckZ = LakeMap::SurfaceZ + 85.0f;
        const float Yaw = YawOf(Pier.Dir);
        const FVector2D Centre = Pier.Root + Pier.Dir * (Pier.Length * 0.5f);
        const FVector Extent = PierMesh->GetBounds().BoxExtent;
        auto* Deck = NewObject<UStaticMeshComponent>(this);
        Deck->SetupAttachment(RootComponent);
        Deck->SetStaticMesh(PierMesh);
        if (auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Village/Lakeside/Pier/M_SeasonedPier.M_SeasonedPier")))
            Deck->SetMaterial(0, Finish);
        Deck->SetCollisionProfileName(TEXT("NoCollision"));
        Deck->SetWorldTransform(FTransform(FRotator(0, Yaw, 0), FVector(Centre, DeckZ),
            FVector(Pier.Length / (Extent.X * 2.0f), Pier.Width / (Extent.Y * 2.0f), 1.0f)));
        AddInstanceComponent(Deck);
        Deck->RegisterComponent();

        // The walking surface bridges narrow seams between the scanned planks.
        auto* WalkSurface = NewObject<UBoxComponent>(this, TEXT("VillagePierWalkSurface"));
        WalkSurface->SetupAttachment(RootComponent);
        WalkSurface->SetBoxExtent(FVector(Pier.Length * 0.5f, Pier.Width * 0.5f - 3.0f, 6.0f));
        WalkSurface->SetCollisionProfileName(TEXT("BlockAll"));
        WalkSurface->SetWorldLocationAndRotation(FVector(Centre, DeckZ - 6.0f), FRotator(0, Yaw, 0));
        AddInstanceComponent(WalkSurface);
        WalkSurface->RegisterComponent();

        // A short timber ramp bridges the natural bank and the new deck.
        const FVector2D Bank = Pier.Root - Pier.Dir * 250.0f;
        const FVector RampStart(Bank, Ground(Bank) + 9.0f), RampEnd(Pier.Root + Pier.Dir * 10, DeckZ);
        const FVector Slope = RampEnd - RampStart;
        auto* RampSurface = NewObject<UBoxComponent>(this, TEXT("VillagePierRampSurface"));
        RampSurface->SetupAttachment(RootComponent);
        RampSurface->SetBoxExtent(FVector(Slope.Size() * .5, Pier.Width * .5, 4));
        RampSurface->SetCollisionProfileName(TEXT("BlockAll"));
        RampSurface->SetWorldLocationAndRotation((RampStart + RampEnd) * .5 - FVector(0, 0, 4), Slope.Rotation());
        AddInstanceComponent(RampSurface);
        RampSurface->RegisterComponent();
        LakePier::Dress(this, RampStart, RampEnd);
        if (FParse::Param(FCommandLine::Get(), TEXT("VerifyLakeBed")))
        {
            int32 Hits = 0;
            for (float Along : { 50.0f, Pier.Length * 0.5f, Pier.Length - 50.0f })
            {
                const FVector Point(Pier.Root + Pier.Dir * Along, DeckZ);
                FHitResult Hit;
                if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0,0,8), Point - FVector(0,0,8), ECC_Visibility)
                    && Hit.GetComponent() == WalkSurface) ++Hits;
            }
            int32 RampHits = 0;
            for (float Fraction : { .08f, .5f, .92f })
            {
                const FVector Point = FMath::Lerp(RampStart, RampEnd, Fraction);
                FHitResult Hit;
                if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0,0,8), Point - FVector(0,0,8), ECC_Visibility)
                    && Hit.GetComponent() == RampSurface) ++RampHits;
            }
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DECK ramp hits %d/3"), RampHits);
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DECK hits %d/3, ramp %.1f degrees, start %.1f cm, root ground %.1f cm"),
                Hits, Slope.Rotation().Pitch, RampStart.Z, Ground(Pier.Root));
        }
    }
    else
        UE_LOG(LogTemp, Error, TEXT("QUIET_LAKE_LAKESIDE missing pier mesh"));

    // --- the west end: where an old weir once held the water. A ragged row of its rotten piles still
    // stands in the shallows, and an old boat lies upside down on the meadow bank. -------------------
    {
        const LakeMap::FShorePoint Tip = LakeMap::NearestShore(LakeMap::WestEnd());
        const FVector2D Along(-Tip.Outward.Y, Tip.Outward.X);
        int32 Piles = 0;
        bool bBoat = false;
        for (int32 K = -6; K <= 6; ++K)
        {
            if (Random.FRand() < 0.3f) continue;
            const FVector2D P = Tip.Location - Tip.Outward * (800 + Random.FRandRange(-80, 80)) + Along * (K * 220 + Random.FRandRange(-40, 40));
            if (!LakeMap::IsWater(P.X, P.Y) || LakeMap::SpotAmount(P) > 0) continue;
            // Most stick up a little; some are broken off at the waterline.
            const float Bed = Ground(P) - 40, Top = LakeMap::SurfaceZ + (Random.FRand() < 0.3f ? Random.FRandRange(-6, 4) : Random.FRandRange(15, 75));
            const float Radius = Random.FRandRange(9, 14);
            Add(Bark, FVector(P, (Bed + Top) * 0.5f), FVector(Radius / 50, Radius / 50, (Top - Bed) / 100), FRotator(Random.FRandRange(-9, 9), 0, Random.FRandRange(-9, 9)));
            ++Piles;
        }
        // An old boat upside down on the meadow bank south of the end.
        {
            const LakeMap::FShorePoint Bank = LakeMap::NearestShore(Tip.Location - Along * 3200);
            const FVector2D P = Bank.Location + Bank.Outward * 500;
            if (LakeMap::SpotAmount(P) == 0)
            {
                auto* Boat = NewObject<UStaticMeshComponent>(this);
                Boat->SetupAttachment(RootComponent);
                Boat->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Village/SM_Boat_A.SM_Boat_A")));
                Boat->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Boat->SetCollisionResponseToAllChannels(ECR_Block);
                Boat->RegisterComponent();
                AddInstanceComponent(Boat);
                // Turned over, it rests on its gunwales: lift it by the hull's height.
                const float Hull = Boat->GetStaticMesh() ? Boat->GetStaticMesh()->GetBoundingBox().Max.Z : 40.0f;
                const FVector2D Dir(-Bank.Outward.Y, Bank.Outward.X);
                Boat->SetWorldLocationAndRotation(FVector(P, Ground(P) + Hull - 6), FRotator(2, YawOf(Dir) + 12, 178));
                bBoat = true;
            }
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WEST piles %d, boat %d"), Piles, bBoat);
    }

    // --- streams: a ribbon of water down each channel (the lake level has Water rivers instead) ------
    int32 StreamPoints = 0;
    for (const LakeMap::FStream& Stream : LakeMap::Streams())
    {
        if (bLevelWater) break;
        TArray<FVector> Verts, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Triangles;
        TArray<FLinearColor> Colors;
        TArray<FProcMeshTangent> Tangents;
        float Along = 0;
        for (int32 I = 0; I < Stream.Surface.Num(); ++I)
        {
            const FVector Here = Stream.Surface[I];
            const FVector2D Dir = (FVector2D(Stream.Surface[FMath::Min(I + 1, Stream.Surface.Num() - 1)]) - FVector2D(Stream.Surface[FMath::Max(I - 1, 0)])).GetSafeNormal();
            const FVector2D Across(-Dir.Y, Dir.X);
            const float Half = Stream.Width * 0.5f * (0.85f + 0.3f * FMath::PerlinNoise1D(I * 0.37f));
            if (I > 0) Along += FVector::Dist(Here, Stream.Surface[I - 1]);
            for (float Side : { -1.0f, 1.0f })
            {
                Verts.Add(Here + FVector(Across * Side * Half, 0));
                Normals.Add(FVector::UpVector);
                UVs.Add(FVector2D(Along, Side * Half) / 250);
                Colors.Add(FLinearColor::White);
                Tangents.Add(FProcMeshTangent(FVector(Dir, 0), false));
            }
            if (I > 0) { const int32 A = (I - 1) * 2; Triangles.Append({ A, A + 2, A + 1, A + 1, A + 2, A + 3 }); }
        }
        auto* StreamWater = NewObject<UProceduralMeshComponent>(this);
        StreamWater->SetupAttachment(RootComponent);
        StreamWater->RegisterComponent();
        AddInstanceComponent(StreamWater);
        StreamWater->CreateMeshSection_LinearColor(0, Verts, Triangles, Normals, UVs, Colors, Tangents, false);
        StreamWater->SetMaterial(0, Material(TEXT("M_LakeSurface")));
        StreamWater->SetCastShadow(false);
        StreamWater->bAffectDistanceFieldLighting = false;
        StreamWater->bAffectDynamicIndirectLighting = false;
        StreamPoints += Stream.Surface.Num();
    }
    // Footbridges where the path crosses the streams: two log stringers and a deck of planks.
    for (const LakeMap::FFootbridge& Bridge : LakeMap::Footbridges())
    {
        const FVector2D Dir = (Bridge.B - Bridge.A).GetSafeNormal(), Side(-Dir.Y, Dir.X);
        const float Length = FVector2D::Distance(Bridge.A, Bridge.B);
        const float Z = FMath::Max(Ground(Bridge.A), Ground(Bridge.B)) + 12;
        for (float S : { -35.0f, 35.0f })
        {
            const FVector A(Bridge.A + Side * S - Dir * 60, Z), B(Bridge.B + Side * S + Dir * 60, Z);
            Add(Bark, (A + B) * 0.5f, FVector(0.16f, 0.16f, FVector::Dist(A, B) / 100), FRotationMatrix::MakeFromZ(B - A).Rotator());
        }
        for (float T = 0; T <= Length; T += 26)
        {
            const FVector2D P = Bridge.A + Dir * T;
            Add(Wood, FVector(P, Z + 10), FVector(0.22f, 1.05f, 0.04f), FRotator(Random.FRandRange(-1.5f, 1.5f), YawOf(Dir) + Random.FRandRange(-3, 3), 0));
        }
    }
    // The log frame over the spring: three courses of logs round a square of clear water.
    {
        const LakeMap::FBankThing Spring = LakeMap::Spring();
        const FVector2D F = Spring.Facing, R(-F.Y, F.X);
        const float Base = Ground(Spring.Location);
        for (int32 Course = 0; Course < 3; ++Course)
            for (int32 Wall = 0; Wall < 4; ++Wall)
            {
                const FVector2D Normal = Wall == 0 ? F : Wall == 1 ? -F : Wall == 2 ? R : -R;
                const FVector2D Run(-Normal.Y, Normal.X);
                const FVector2D C = Spring.Location + Normal * 60;
                const FVector A(C - Run * 80, Base + 8 + Course * 17 + (Wall >= 2 ? 8 : 0)), B(C + Run * 80, A.Z);
                Add(Bark, (A + B) * 0.5f, FVector(0.16f, 0.16f, 1.6f), FRotationMatrix::MakeFromZ(B - A).Rotator());
            }
    }
    // A row of old stakes in the south bay, sticking out of the water at different heights.
    for (const FVector2D& Stake : LakeMap::Stakes())
    {
        const float Bed = Ground(Stake) - 30, Top = LakeMap::SurfaceZ + Random.FRandRange(10, 70);
        Add(Bark, FVector(Stake, (Bed + Top) * 0.5f), FVector(0.1f, 0.1f, (Top - Bed) / 100), FRotator(Random.FRandRange(-10, 10), 0, Random.FRandRange(-10, 10)));
    }
    // The lookout by the old pine: a plank bench on two stumps, facing the sunset over the outflow.
    {
        const LakeMap::FBankThing Seat = LakeMap::Lookout();
        const FVector2D Side(-Seat.Facing.Y, Seat.Facing.X);
        const float Yaw = YawOf(Seat.Facing);
        for (float S : { -70.0f, 70.0f })
        {
            const FVector2D P = Seat.Location + Side * S;
            Add(Bark, FVector(P, Ground(P) + 20), FVector(0.3f, 0.3f, 0.4f), FRotator::ZeroRotator);
        }
        Add(Wood, FVector(Seat.Location, Ground(Seat.Location) + 44), FVector(0.4f, 1.9f, 0.06f), FRotator(0, Yaw, 0));
    }
    // Sand martins' burrows: rows of small dark holes high on the clay faces.
    for (const LakeMap::FBankThing& Colony : LakeMap::SwallowBanks())
    {
        const FVector2D Along(-Colony.Facing.Y, Colony.Facing.X);
        for (int32 K = 0; K < 28; ++K)
        {
            const FVector2D P = Colony.Location + Along * Random.FRandRange(-600, 600) - Colony.Facing * Random.FRandRange(-40, 60);
            const float Z = Ground(P) + Random.FRandRange(-30, 30);
            if (Z < LakeMap::SurfaceZ + 120) continue;
            Add(Burrows, FVector(P + Colony.Facing * 6, Z), FVector(0.09f, 0.09f, 0.07f), FRotator(0, YawOf(Colony.Facing), 0));
        }
    }
    // --- the village on the hill above the middle of the lake ------------------------------------------
    GetWorld()->SpawnActor<ALakeVillage>();

    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DETAILS streams %d (%d points), footbridges %d, stakes %d"),
        LakeMap::Streams().Num(), StreamPoints, LakeMap::Footbridges().Num(), LakeMap::Stakes().Num());

    // The interaction, flame and ring share a single position on every machine.
    LakeBanks::Dress(this);
    if (GetNetMode() != NM_Client)
    {
        const FVector2D P = LakeMap::Spots()[0].Location - StartFacing * LakeBanks::CampFire.X
            + FVector2D(StartFacing.Y, -StartFacing.X) * LakeBanks::CampFire.Y;
        GetWorld()->SpawnActor<ALakeCampfire>(FVector(P, Ground(P) + 30), FRotator(0, YawOf(StartFacing), 0));
    }
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_MAP lake=%.0fx%.0f m lily beds=%d snags=%d spots=%d, built in %.1f s"),
        LakeBox.GetSize().X / 100, LakeBox.GetSize().Y / 100, LakeMap::LilyBeds().Num(), LakeMap::Snags().Num(), LakeMap::Spots().Num(),
        FPlatformTime::Seconds() - BuildStart);

    // Depth survey: what a 6 m pole reaches. At every spot straight out from the waterline, then
    // along all banks: the share of the bank with 0.8-2 m of water at 2, 4 and 6 m out.
    {
        auto Out = [](const FVector2D& Location, const FVector2D& Outward, float Metres)
        {
            const FVector2D P = Location - Outward * Metres * 100;
            return LakeMap::Depth(P.X, P.Y);
        };
        for (const LakeMap::FSpot& Spot : LakeMap::Spots())
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DEPTH spot %s: 1 m %.0f, 2 m %.0f, 3 m %.0f, 4 m %.0f, 6 m %.0f cm"), Spot.Name,
                Out(Spot.Location, Spot.Outward, 1), Out(Spot.Location, Spot.Outward, 2), Out(Spot.Location, Spot.Outward, 3),
                Out(Spot.Location, Spot.Outward, 4), Out(Spot.Location, Spot.Outward, 6));
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DEPTH pier end: under it %.0f, 2 m beyond %.0f, 4 m %.0f, 6 m %.0f cm"),
            Out(PierEnd, -Pier.Dir, 0), Out(PierEnd, -Pier.Dir, 2), Out(PierEnd, -Pier.Dir, 4), Out(PierEnd, -Pier.Dir, 6));
        const float Marks[] = { 1, 2, 4, 6 };
        for (int32 Kind = 0; Kind < 2; ++Kind)
        {
            // 0: the main banks, 1: the weedy shallows (backwater, bay, upper end, the crucian shallow).
            int32 Count = 0, Good[4] = {}, AllGood = 0;
            TArray<float> At[4];
            for (const LakeMap::FShorePoint& S : LakeMap::Shoreline())
            {
                const float Back = LakeMap::BackwaterAmount(S.Location.X, S.Location.Y);
                const int32 Own = Back > 0.5f ? 1 : 0;
                if (Own != Kind || (Kind == 0 && Back > 0.2f)) continue;
                ++Count;
                bool bAll = true;
                for (int32 M = 0; M < 4; ++M)
                {
                    const float D = Out(S.Location, S.Outward, Marks[M]);
                    At[M].Add(D);
                    const bool bGood = D >= 80 && D <= 200;
                    Good[M] += bGood;
                    if (M > 0) bAll &= bGood;
                }
                AllGood += bAll;
            }
            if (!Count) continue;
            FString Line;
            for (int32 M = 0; M < 4; ++M)
            {
                At[M].Sort();
                Line += FString::Printf(TEXT(", %.0f m: %.0f/%.0f/%.0f cm %d%%"), Marks[M], At[M][Count / 10], At[M][Count / 2], At[M][Count * 9 / 10], Good[M] * 100 / Count);
            }
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_DEPTH banks %s: %d points (10th/50th/90th percentile, share 0.8-2 m)%s; 0.8-2 m at all of 2-6 m: %d%%"),
                Kind == 0 ? TEXT("main") : TEXT("shallows"), Count, *Line, AllGood * 100 / Count);
        }
    }

    if (GetNetMode() != NM_DedicatedServer)
    {
        // Early morning. The sun is low and ahead of the starting view, just above the
        // far tree line, so the mist and foliage are backlit and light shafts form.
        auto* Sun = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,3000), FRotator(-6,205,0));
        Sun->SetMobility(EComponentMobility::Movable);
        auto* SunComponent = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
        SunComponent->SetAtmosphereSunLight(true);
        if (ULakeWaves* Waves = ULakeWaves::Get(GetWorld()))
            Waves->SetLakeSun(SunComponent);
        // The sun is the forward shading light by day: the moon takes over at night (LakeWeather).
        SunComponent->SetForwardShadingPriority(1);
        SunComponent->SetIntensity(6.5f);
        SunComponent->SetUseTemperature(true);
        SunComponent->SetTemperature(5500.0f);
        SunComponent->SetLightSourceAngle(0.8f);
        SunComponent->SetEnableLightShaftBloom(true);
        SunComponent->SetBloomScale(0.04f);
        auto* Atmosphere = GetWorld()->SpawnActor<ASkyAtmosphere>();
        Atmosphere->GetComponent()->SetMieScatteringScale(0.008f); // humid morning haze
        // The sun is dimmed (6.5 instead of 10) so sunlit ground is not glaring; the sky, which the
        // atmosphere lights by the sun, is raised back so the shade and the sky stay as they were.
        Atmosphere->GetComponent()->SetSkyLuminanceFactor(FLinearColor(10.0f / 6.5f, 10.0f / 6.5f, 10.0f / 6.5f));
        GetWorld()->SpawnActor<AVolumetricCloud>();
        auto* Sky = GetWorld()->SpawnActor<ASkyLight>();
        Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Sky->GetLightComponent()->SetIntensity(1.0f);
        Sky->GetLightComponent()->SetRealTimeCapture(true);

        // Two fog layers: haze over the whole valley plus a dense layer hugging the water.
        // Density is extinction per km, falloff halves density every 1000/falloff cm, so for a
        // ~50 m scene the values are far above the engine defaults.
        auto* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0,0,-25), FRotator::ZeroRotator)->GetComponent();
        Fog->SetFogDensity(0.045f);
        Fog->SetFogHeightFalloff(0.5f);
        FExponentialHeightFogData WaterMist;
        WaterMist.FogDensity = 0.3f;
        WaterMist.FogHeightFalloff = 2.0f;   // the engine maximum: halves every 5 m
        WaterMist.FogHeightOffset = 0.0f;
        Fog->SetSecondFogData(WaterMist);
        Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogScatteringDistribution(0.25f); // a soft glow toward the sun, the mist itself stays grey-white
        // The haze beyond the volumetric fog: neutral grey with a little coolness, a pale glow toward the sun.
        Fog->SetFogInscatteringColor(FLinearColor(0.42f, 0.47f, 0.55f));
        Fog->SetDirectionalInscatteringColor(FLinearColor(0.2f, 0.19f, 0.16f));
        Fog->SetVolumetricFogAlbedo(FColor(250,252,255)); // milky, slightly cool
        Fog->SetVolumetricFogExtinctionScale(1.0f);
        Fog->SetVolumetricFogDistance(12000.0f);
        auto* Post = GetWorld()->SpawnActor<APostProcessVolume>();
        Post->bUnbound = true;
        auto& PP = Post->Settings;
        PP.bOverride_AutoExposureMethod = true;
        PP.AutoExposureMethod = AEM_Histogram;
        PP.bOverride_AutoExposureBias = true;
        PP.AutoExposureBias = 0.3f;
        PP.bOverride_AutoExposureSpeedUp = true;
        PP.AutoExposureSpeedUp = 2.0f;
        PP.bOverride_AutoExposureSpeedDown = true;
        PP.AutoExposureSpeedDown = 1.5f;
        PP.bOverride_BloomIntensity = true;
        PP.BloomIntensity = 0.35f;
        PP.bOverride_VignetteIntensity = true;
        PP.VignetteIntensity = 0.3f;
        PP.bOverride_MotionBlurAmount = true;
        PP.MotionBlurAmount = 0.0f;
        PP.bOverride_ColorSaturation = true;
        PP.ColorSaturation = FVector4(1.0f,1.0f,1.0f,0.92f);
        PP.bOverride_ColorContrast = true;
        PP.ColorContrast = FVector4(1.0f,1.0f,1.0f,1.05f);
        PP.bOverride_ColorGainHighlights = true;
        PP.ColorGainHighlights = FVector4(1.02f,1.0f,0.97f,1.0f); // gently warm sunlit highlights
        PP.bOverride_ColorGainShadows = true;
        PP.ColorGainShadows = FVector4(0.95f,1.0f,1.06f,1.0f);    // cool shade
        PP.bOverride_FilmGrainIntensity = true;
        PP.FilmGrainIntensity = 0.08f;
        PP.bOverride_LumenFinalGatherQuality = true;
        PP.LumenFinalGatherQuality = 1.0f;   // 2 doubled the indirect lighting cost among the bank grass
        PP.bOverride_LumenReflectionQuality = true;
        PP.LumenReflectionQuality = 2.0f;

        auto Audio = [this](const TCHAR* Name, FVector Location, float Volume, bool Spatial)
        {
            auto* Sound = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"),Name,Name));
            if (!Sound) return;
            auto* Component = NewObject<UAudioComponent>(this);
            Component->SetupAttachment(RootComponent);
            Component->SetSound(Sound);
            Component->SetVolumeMultiplier(Volume);
            Component->bAutoActivate = false;
            if (Spatial)
            {
                FSoundAttenuationSettings Settings;
                Settings.bAttenuate = true;
                Settings.bSpatialize = true;
                Settings.AttenuationShapeExtents = FVector(800,0,0);
                Settings.FalloffDistance = 4500;
                Component->AdjustAttenuation(Settings);
            }
            Component->RegisterComponent();
            AddInstanceComponent(Component);
            Component->SetWorldLocation(Location);
            Component->Play();
        };
        Audio(TEXT("A_Wind"),FVector::ZeroVector,0.32f,false);
        // Quiet local sounds: the streams babbling, frogs in the warm shallows, a cuckoo far off.
        for (const LakeMap::FSoundPlace& Sound : LakeMap::SoundPlaces())
            Audio(Sound.Sound, FVector(Sound.Location, LakeMap::SurfaceZ + 60), Sound.Volume, true);
        // No bird ambience: it was the wrong sound for this lake and got on the player's nerves.
        // The flocks themselves (-LakeBirds) still fly over the water.
    }
#if !UE_BUILD_SHIPPING
    // Direct art review: one selected camera, one screenshot, no lake tour or fishing sequence.
    FString SceneView;
    if (FParse::Value(FCommandLine::Get(), TEXT("ScenePreview="), SceneView))
    {
        const FVector2D Side(-StartFacing.Y, StartFacing.X);
        FVector Eye(Start - StartFacing * 250, Ground(Start - StartFacing * 250) + 170);
        FRotator View(-6, YawOf(StartFacing) + 25, 0);
        // Check reflections from the free camera, across the crests and down onto a light breeze.
        // Album cameras use the local pier axes so they follow changes to the bank.
        struct FBankView { const TCHAR* Name; double Along, Across, Height, Pitch, Yaw; float Fov; };
        static constexpr FBankView PierViews[] = {
            { TEXT("PierAlbum"), 2677, 599, 553, -10, 194, 78 },
            { TEXT("PierWalk"), -556, 1, 243, -12, 0, 94 },
            { TEXT("PierRope"), 1454, 271, 152, -8, 187, 72 },
            { TEXT("PierCast"), 1612, -8, 247, -12, 0, 88 },
            { TEXT("PierLane"), -1324, -169, 291, -10, 5, 74 },
        };
        const auto* PierView = Algo::FindByPredicate(PierViews, [&SceneView](const FBankView& V)
        {
            return SceneView.Equals(V.Name, ESearchCase::IgnoreCase);
        });
        // Outflow views use the fishing spot's frame, with height relative to
        // the lake on the water and to the ground for the two walking views.
        static constexpr FBankView OutflowViews[] = {
            { TEXT("OutflowAlbum"), -1390, -399, 384, -8, 17, 73 },
            { TEXT("OutflowClose"), -1305, -525, 379, -10, 22, 73 },
            { TEXT("OutflowStones"), -395, -578, 103, -9, -27, 72 },
            { TEXT("OutflowReeds"), -550, 383, 149, -6, 23, 77 },
            { TEXT("OutflowPath"), -327, -113, 154, -4, 1, 84 },
            { TEXT("OutflowWalk"), 951, -205, 174, -10, 167, 85 },
            { TEXT("OutflowCast"), 223, -5, 164, -11, 180, 89 },
            { TEXT("OutflowWater"), -1227, -410, 95, -1, 19, 84 },
        };
        const auto* OutflowView = Algo::FindByPredicate(OutflowViews, [&SceneView](const FBankView& V)
        {
            return SceneView.Equals(V.Name, ESearchCase::IgnoreCase);
        });
        // Fixed review cameras for matching the archived alder reference and casting view.
        struct FAlderView { const TCHAR* Name; FVector Eye; FRotator Rotation; float Fov; };
        static const FAlderView AlderViews[] = {
            { TEXT("AldersAlbum"), {-24808,5749,339}, {-8,133,0}, 82 },
            { TEXT("AldersRoots"), {-25752,6201,96}, {-2,165,0}, 68 },
            { TEXT("AldersPath"), {-26654,7287,239}, {-12,-25,0}, 81 },
            { TEXT("AldersCast"), {-26104,7095,214}, {-12,-36,0}, 94 },
        };
        const auto* AlderView = Algo::FindByPredicate(AlderViews, [&SceneView](const FAlderView& V)
        {
            return SceneView.Equals(V.Name, ESearchCase::IgnoreCase);
        });
        const bool bSurvey = SceneView == TEXT("ShoreLight") && GetNetMode() == NM_Standalone;
        const bool bWaterView = SceneView == TEXT("WaterClose") || SceneView == TEXT("WaterLine") || SceneView == TEXT("WaterFine") || SceneView == TEXT("WaterCamp");
        if (bWaterView)
        {
            Eye = FVector(-4760, -21, LakeMap::SurfaceZ + 61);
            View = FRotator(-16.6, -54, 0);
            if (SceneView == TEXT("WaterLine"))
            {
                Eye.Z = LakeMap::SurfaceZ + 14;
                View = FRotator(-8, -65, 0);
            }
            if (SceneView == TEXT("WaterFine"))
            {
                Eye.Z = LakeMap::SurfaceZ + 160;
                View = FRotator(-28, -120, 0);
            }
            if (SceneView == TEXT("WaterCamp"))
            {
                // Standing angler, looking obliquely across the wind at the near bank.
                View = FRotator(-22, -74, 0);
                Eye = FVector(Start, Ground(Start) + 160) + FRotator(0, View.Yaw, 0).Vector() * 14;
            }
        }
        else if (SceneView.Equals(TEXT("Mist"), ESearchCase::IgnoreCase)
            || SceneView.Equals(TEXT("MistWind"), ESearchCase::IgnoreCase))
        {
            Eye.Z = FMath::Max(Eye.Z, LakeMap::SurfaceZ + 220);
            View = (FVector(-15700, 6000, LakeMap::SurfaceZ + 35) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("Shore"), ESearchCase::IgnoreCase))
        {
            Eye = FVector(Start + StartFacing * 500 + Side * 500, LakeMap::SurfaceZ + 160);
            const FVector2D Bank = Start + Side * 450;
            View = (FVector(Bank, Ground(Bank) + 25) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("VillageBank"), ESearchCase::IgnoreCase))
        {
            // View the instanced willow canopies against the lake from the village road.
            Eye = FVector(-6800, 14300, LakeMap::SurfaceZ + 575);
            View = FRotator(-10, -111, 0);
        }
        else if (OutflowView)
        {
            const auto& Site = LakeMap::Spots()[3];
            const FVector2D Across(-Site.Outward.Y, Site.Outward.X);
            const FVector2D At = Site.Location + Site.Outward * OutflowView->Along + Across * OutflowView->Across;
            Eye = FVector(At, (OutflowView->Along > 0 ? Ground(At) : LakeMap::SurfaceZ) + OutflowView->Height);
            View = FRotator(OutflowView->Pitch, YawOf(Site.Outward) + OutflowView->Yaw, 0);
        }
        else if (AlderView)
        {
            Eye = AlderView->Eye;
            View = AlderView->Rotation;
        }
        else if (PierView)
        {
            const FVector2D Across(-Pier.Dir.Y, Pier.Dir.X);
            Eye = FVector(Pier.Root + Pier.Dir * PierView->Along + Across * PierView->Across, LakeMap::SurfaceZ + PierView->Height);
            View = FRotator(PierView->Pitch, YawOf(Pier.Dir) + PierView->Yaw, 0);
        }
        else if (SceneView.Equals(TEXT("Pier"), ESearchCase::IgnoreCase))
        {
            Eye = FVector(Pier.Root + Pier.Dir * 600 + FVector2D(-Pier.Dir.Y, Pier.Dir.X) * 900, LakeMap::SurfaceZ + 240);
            View = (FVector(Pier.Root + Pier.Dir * 700, LakeMap::SurfaceZ + 70) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("PierWide"), ESearchCase::IgnoreCase))
        {
            const FVector2D PierSide(-Pier.Dir.Y, Pier.Dir.X);
            Eye = FVector(Pier.Root + Pier.Dir * 750 + PierSide * 1850, LakeMap::SurfaceZ + 360);
            View = (FVector(Pier.Root + Pier.Dir * 750, LakeMap::SurfaceZ + 50) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("PierBank"), ESearchCase::IgnoreCase))
        {
            const FVector2D PierSide(-Pier.Dir.Y, Pier.Dir.X);
            Eye = FVector(Pier.Root + Pier.Dir * 500 + PierSide * 950, LakeMap::SurfaceZ + 230);
            const FVector2D Target = Pier.Root - Pier.Dir * 420;
            View = (FVector(Target, Ground(Target) + 35) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("Forest"), ESearchCase::IgnoreCase))
        {
            const LakeMap::FShorePoint* Best = nullptr;
            for (const auto& Sh : LakeMap::Shoreline())
                if (LakeMap::ForestAmount(Sh.Location) > 0.9f && LakeMap::BluffHeight(Sh.Location) < 0.3f
                    && LakeMap::SpotAmount(Sh.Location) < 0.02f && FVector2D::Distance(Sh.Location, Start) > 3000
                    && (!Best || FVector2D::Distance(Sh.Location, Start) < FVector2D::Distance(Best->Location, Start))) Best = &Sh;
            if (Best)
            {
                Eye = FVector(Best->Location - Best->Outward * 1600, LakeMap::SurfaceZ + 260);
                View = (FVector(Best->Location + Best->Outward * 1000, LakeMap::SurfaceZ + 380) - Eye).Rotation();
            }
        }
        else if (SceneView.Equals(TEXT("Air"), ESearchCase::IgnoreCase) || SceneView.Equals(TEXT("AirDry"), ESearchCase::IgnoreCase))
        {
            if (SceneView.Equals(TEXT("AirDry"), ESearchCase::IgnoreCase)) GEngine->Exec(GetWorld(), TEXT("r.Water.Enabled 0"));
            // The whole lake from 350 m up, south of it: the bowl, the shores and the streams.
            const FBox2D Box = LakeMap::LakeBounds();
            Eye = FVector(Box.GetCenter() + FVector2D(0, Box.GetSize().Y * 0.9f), LakeMap::SurfaceZ + 35000);
            View = (FVector(Box.GetCenter(), LakeMap::SurfaceZ) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("Underwater"), ESearchCase::IgnoreCase))
        {
            const FVector2D P = LakeMap::Spots()[0].Location - LakeMap::Spots()[0].Outward * 650;
            Eye = FVector(P, LakeMap::SurfaceZ - 65);
            View = FRotator(-6, YawOf(-LakeMap::Spots()[0].Outward), 0);
        }
        else if (SceneView.Equals(TEXT("Bowl"), ESearchCase::IgnoreCase))
        {
            // The lake level's landscape with its water hidden: the bowl the Water lake carved.
            for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It) It->SetActorHiddenInGame(true);
            GEngine->Exec(GetWorld(), TEXT("r.Water.Enabled 0"));
            Eye = FVector(Start - StartFacing * 1500, Ground(Start - StartFacing * 1500) + 2500);
            View = (FVector(Start + StartFacing * 6000, LakeMap::SurfaceZ - 300) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("Birds"), ESearchCase::IgnoreCase))
        {
            Eye = FVector(Start + StartFacing * 5500 + Side * 3500, LakeMap::SurfaceZ + 2600);
            View = FRotator(0, YawOf(StartFacing), 0);
        }
        else if (SceneView.Equals(TEXT("Ducks"), ESearchCase::IgnoreCase))
        {
            // The ducks paddle near the camp: stand on the shore side and look across their circle.
            TArray<LakeDucks::FLane> DuckLanes;
            LakeDucks::Lanes(GetWorld(), DuckLanes);
            const FVector2D Centre = DuckLanes.Num() > 0 ? DuckLanes[0].Centre
                : LakeMap::Landing().Location - LakeMap::Landing().Outward * 2600.0f;
            // Where the lead duck will be when the shot is taken (the first shot comes at 8 s).
            const LakeDucks::FLane& First = DuckLanes.Num() > 0 ? DuckLanes[0] : LakeDucks::FLane();
            const float Len = DuckLanes.Num() > 0 ? First.Radius : 700.0f;
            const float A = DuckLanes.Num() > 0 ? First.Phase + 8.0f * First.Speed : 0.5f;
            const FVector2D Where = Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Len;
            const FVector2D Radial = (Where - Centre).GetSafeNormal();
            const FVector2D LookSide(-Radial.Y, Radial.X);
            Eye = FVector(Where - Radial * 175 + LookSide * 235, LakeMap::SurfaceZ + 52);
            View = (FVector(Where + LookSide * 25, LakeMap::SurfaceZ + 2) - Eye).Rotation();
        }
        else if (SceneView.StartsWith(TEXT("StreamMouth")))
        {
            int32 Index = INDEX_NONE;
            const auto& Streams = LakeMap::Streams();
            if (LexTryParseString(Index, *SceneView.RightChop(11)) && Streams.IsValidIndex(Index)
                && Streams[Index].Surface.Num() > 0)
            {
                const FVector2D Mouth(Streams[Index].Surface[0]);
                const auto MouthShore = LakeMap::NearestShore(Mouth);
                Eye = FVector(Mouth - MouthShore.Outward * 570, LakeMap::SurfaceZ + 550);
                View = (FVector(Mouth, LakeMap::SurfaceZ) - Eye).Rotation();
            }
        }
        else if (SceneView.Equals(TEXT("Outflow"), ESearchCase::IgnoreCase) && LakeMap::Streams().Num() > 0)
        {
            // The outflow's riffle and its footbridge, from the bank beside the stream.
            for (const LakeMap::FStream& Stream : LakeMap::Streams())
                if (Stream.bOutflow && Stream.Surface.Num() > 25)
                {
                    const FVector2D A(Stream.Surface[3]), B(Stream.Surface[25]);
                    const FVector2D Dir = (B - A).GetSafeNormal();
                    const FVector2D P = A + Dir * 900 + FVector2D(-Dir.Y, Dir.X) * 900;
                    Eye = FVector(P, Ground(P) + 170);
                    View = (FVector(A + Dir * 1200, Stream.Surface[12].Z + 20) - Eye).Rotation();
                }
        }
        else if (SceneView.Equals(TEXT("Spring"), ESearchCase::IgnoreCase))
        {
            const LakeMap::FBankThing Spring = LakeMap::Spring();
            const FVector2D P = Spring.Location + Spring.Facing * 900 + FVector2D(-Spring.Facing.Y, Spring.Facing.X) * 500;
            Eye = FVector(P, FMath::Max(Ground(P), LakeMap::SurfaceZ) + 170);
            View = (FVector(Spring.Location, Ground(Spring.Location) + 40) - Eye).Rotation();
        }
        else if (SceneView.Equals(TEXT("Oak"), ESearchCase::IgnoreCase) || SceneView.Equals(TEXT("Willow"), ESearchCase::IgnoreCase))
        {
            // From the water, looking at the old oak above the pier or at the first willow.
            const LakeMap::FBankThing Tree = SceneView.Equals(TEXT("Oak"), ESearchCase::IgnoreCase) ? LakeMap::OldOak() : LakeMap::Willows()[0];
            const LakeMap::FShorePoint Bank = LakeMap::NearestShore(Tree.Location);
            Eye = FVector(Bank.Location - Bank.Outward * 2600, LakeMap::SurfaceZ + 180);
            View = (FVector(Tree.Location, Ground(Tree.Location) + 450) - Eye).Rotation();
        }
        else if (SceneView == TEXT("CampBank") || SceneView == TEXT("CampWalk") || SceneView == TEXT("CampCast") || SceneView == TEXT("Twilight") || bSurvey)
        {
            const auto& Site = LakeMap::Spots()[0];
            const auto At = [&](double X, double Y) { return Site.Location + Site.Outward * X - Side * Y; };
            if (SceneView == TEXT("CampBank") || SceneView == TEXT("Twilight") || bSurvey)
            {
                Eye = FVector(At(-875, 229), LakeMap::SurfaceZ + 300);
                View = FRotator(-11, YawOf(Site.Outward) - 12, 0);
            }
            else if (SceneView == TEXT("CampWalk"))
            {
                const FVector2D P = At(67, 24);
                Eye = FVector(P, Ground(P) + 162);
                View = (FVector(At(435, 75), LakeMap::SurfaceZ + 102) - Eye).Rotation();
            }
            else
            {
                const FVector2D P = At(245, 0);
                Eye = FVector(P, Ground(P) + 162);
                View = FRotator(-18, YawOf(StartFacing), 0);
            }
        }
        else if (!SceneView.Equals(TEXT("Camp"), ESearchCase::IgnoreCase))
        {
            for (const auto& Spot : LakeMap::Spots())
                if (SceneView.Equals(Spot.Name, ESearchCase::IgnoreCase))
                {
                    const FVector2D P = Spot.Location + Spot.Outward * 220;
                    Eye = FVector(P, Ground(P) + 170);
                    View = FRotator(-8, YawOf(-Spot.Outward), 0);
                }
        }
        // Dynamic Wind spike: three instanced skinned birches in front of the camera.
        // Spawn during BeginPlay (not from the timer) so component changes don't land post-tick.
        if (FParse::Param(FCommandLine::Get(), TEXT("WindTest")))
        {
            FRotator SpotRot = View;
            SpotRot.Pitch = 0;
            FVector Anchor = Eye + View.Vector() * 1200.0f;
            bool bDry = false;
            for (float Dist = 1600.0f; Dist >= 400.0f; Dist -= 100.0f)
            {
                const FVector2D P(Eye + View.Vector() * Dist);
                if (Ground(P) > LakeMap::SurfaceZ + 20.0f)
                {
                    Anchor = FVector(P, Ground(P));
                    bDry = true;
                    break;
                }
            }
            const FVector Right = FRotationMatrix(SpotRot).GetUnitAxis(EAxis::Y);
            TArray<FTransform> Spots;
            for (int32 Index = -1; Index <= 1; ++Index)
            {
                const FVector2D P(Anchor + Right * (Index * 600.0f));
                Spots.Add(FTransform(FRotator(0, SpotRot.Yaw + Index * 30.0f, 0),
                    FVector(P, Ground(P) - 5.0f), FVector(1.0f)));
            }
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WIND_TEST anchor=X=%.0f Y=%.0f Z=%.0f dry=%d eye=X=%.0f Y=%.0f Z=%.0f"),
                Anchor.X, Anchor.Y, Anchor.Z, bDry ? 1 : 0, Eye.X, Eye.Y, Eye.Z);
            if (ALakeWindTest* Test = GetWorld()->SpawnActor<ALakeWindTest>(Anchor, SpotRot))
                Test->Setup(Spots);
            for (int32 Shot = 0; Shot < 4; ++Shot)
            {
                FTimerHandle ShotTimer;
                const FString ShotFile = FString::Printf(TEXT("WindTest_%d.png"), Shot);
                GetWorldTimerManager().SetTimer(ShotTimer, [ShotFile]
                {
                    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / ShotFile, false, false);
                }, 6.0f + Shot * 0.5f, false);
            }
        }
        FTimerHandle CameraTimer, CaptureTimer, ExitTimer;
        float PreviewWind = -1.0f;
        FParse::Value(FCommandLine::Get(), TEXT("SceneWind="), PreviewWind);
        GetWorldTimerManager().SetTimer(CameraTimer, [this, Eye, View, SceneView, PreviewWind, bWaterView, PierView, AlderView, OutflowView]() mutable
        {
            if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
            {
                FLakeWeatherState Clear;
                const bool bCampCamera = SceneView == TEXT("CampBank") || SceneView == TEXT("CampWalk") || SceneView == TEXT("CampCast");
                Clear.Cloud = bCampCamera ? 0.08f : 0.3f;
                Clear.Fog = 0; Clear.Rain = 0; Clear.Wind = 0.1f; Clear.WindYaw = 40;
                if (bWaterView)
                {
                    Clear.Wind = SceneView == TEXT("WaterFine") ? .20f : .45f;
                    Clear.WindYaw = 60;
                }
                Weather->SetWeatherNow(Clear);
                Weather->SetHours(SceneView == TEXT("WaterCamp") ? 13.f : (bWaterView ? 14.78f : 9.5f));
                // The drake's green head and chestnut breast read in the afternoon sun, not against it.
                if (SceneView.Equals(TEXT("Ducks"), ESearchCase::IgnoreCase)
                    || SceneView.Equals(TEXT("VillageBank"), ESearchCase::IgnoreCase)) Weather->SetHours(15.0f);
                if (SceneView.Equals(TEXT("Mist"), ESearchCase::IgnoreCase)
                    || SceneView.Equals(TEXT("MistWind"), ESearchCase::IgnoreCase))
                {
                    Clear.Fog = 0.08f;
                    Clear.Wind = SceneView.Equals(TEXT("MistWind"), ESearchCase::IgnoreCase) ? 0.65f : 0.06f;
                    Weather->SetWeatherNow(Clear);
                    Weather->SetHours(6.0f);
                }
                if (SceneView.StartsWith(TEXT("Night")))
                {
                    Clear.Cloud = SceneView == TEXT("NightCloudy") ? 1.0f : 0.05f;
                    Weather->SetWeatherNow(Clear); Weather->SetHours(0.0f);
                    const FVector SunDir = Weather->SunDirection();
                    const FVector MoonDir(-SunDir.X, -SunDir.Y, FMath::Max(0.3f, -SunDir.Z * 0.8f + 0.2f));
                    View = MoonDir.Rotation();
                    View.Pitch -= 12;
                }
                if (bCampCamera)
                {
                    float Hour = 8.18f;
                    FParse::Value(FCommandLine::Get(), TEXT("CampHour="), Hour);
                    Weather->SetHours(FMath::Clamp(Hour, 0.f, 23.999f));
                }
                // Reproduce the same light across the bank, approach and casting views.
                float PreviewHour, PreviewCloud;
                if (FParse::Value(FCommandLine::Get(), TEXT("SceneHour="), PreviewHour))
                    Weather->SetHours(FMath::Clamp(PreviewHour, 0.f, 23.999f));
                const bool bSetCloud = FParse::Value(FCommandLine::Get(), TEXT("SceneCloud="), PreviewCloud);
                if (PreviewWind >= 0.0f || bSetCloud)
                {
                    if (bSetCloud) Clear.Cloud = FMath::Clamp(PreviewCloud, 0.f, 1.f);
                    if (PreviewWind >= 0.0f) Clear.Wind = FMath::Clamp(PreviewWind, 0.0f, 1.0f);
                    Weather->SetWeatherNow(Clear);
                }
            }
            if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
            {
                PC->SetIgnoreLookInput(true); PC->SetIgnoreMoveInput(true);
                if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
                if (PC->GetPawn()) PC->GetPawn()->SetActorHiddenInGame(true);
                // Tackle lives on separate actors and the rod visuals update visibility
                // every tick. Keep them out of this camera without changing play state.
                for (TActorIterator<ALakeRod> It(GetWorld()); It; ++It) PC->HiddenActors.AddUnique(*It);
                for (TActorIterator<ALakeRodCase> It(GetWorld()); It; ++It) PC->HiddenActors.AddUnique(*It);
                auto* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, View);
                Cam->GetCameraComponent()->SetFieldOfView(SceneView.Equals(TEXT("VillageBank"), ESearchCase::IgnoreCase) ? 88 : 60);
                if (PierView) Cam->GetCameraComponent()->SetFieldOfView(PierView->Fov);
                if (AlderView) Cam->GetCameraComponent()->SetFieldOfView(AlderView->Fov);
                if (OutflowView) Cam->GetCameraComponent()->SetFieldOfView(OutflowView->Fov);
                if (SceneView == TEXT("CampBank")) Cam->GetCameraComponent()->SetFieldOfView(70);
                if (SceneView == TEXT("CampWalk")) Cam->GetCameraComponent()->SetFieldOfView(103);
                if (SceneView == TEXT("CampCast")) Cam->GetCameraComponent()->SetFieldOfView(86);
                if (SceneView == TEXT("WaterClose")) Cam->GetCameraComponent()->SetFieldOfView(80);
                if (SceneView == TEXT("WaterFine")) Cam->GetCameraComponent()->SetFieldOfView(48);
                if (SceneView == TEXT("WaterCamp")) Cam->GetCameraComponent()->SetFieldOfView(90);
                PC->SetViewTarget(Cam);
            }
        }, 0.2f, false);
        const FString WindSuffix = PreviewWind >= 0.0f ? FString::Printf(TEXT("_Wind%.2f"), PreviewWind) : FString();
        const FString Base = TEXT("Scene_") + FPaths::MakeValidFileName(SceneView) + WindSuffix;
        int32 ShotCount = 1;
        FParse::Value(FCommandLine::Get(), TEXT("SceneShots="), ShotCount);
        ShotCount = FMath::Clamp(ShotCount, 1, 99);
        float ShotGap = 3.0f;
        FParse::Value(FCommandLine::Get(), TEXT("SceneShotGap="), ShotGap);
        ShotGap = FMath::Max(ShotGap, 0.1f);
        // Match the existing -WaveFrames -UseFixedTimeStep -FPS=24 motion check.
        const bool bCaustics = SceneView == TEXT("Caustics") && GetNetMode() == NM_Standalone;
        const bool bFrames = (bWaterView || bCaustics) && FParse::Param(FCommandLine::Get(), TEXT("WaveFrames"));
        if (bFrames)
        {
            ShotCount = 96;
            FParse::Value(FCommandLine::Get(), TEXT("WaveFrameCount="), ShotCount);
            ShotCount = FMath::Clamp(ShotCount, 1, 720);
            ShotGap = 1.0f / 24;
        }
        // -ScenePreview=Caustics compares the same shallow water at several banks and light levels.
        // -WaveFrames -CausticView=1..12 holds one camera for a 24 fps clip.
        struct FBedView { int32 Spot; float Depth, Height, Pitch, Hour, Wind, Cloud, Rain; const TCHAR* Subject = nullptr; };
        static constexpr FBedView BedViews[] = {
            {0, 42, 128, -60, 13, .18f, .08f, 0}, {10, 35, 92, -74, 13, .18f, .08f, 0},
            {5, 45, 110, -48, 10, .16f, .08f, 0}, {13, 84, -28, -42, 13, .18f, .08f, 0, TEXT("SM_BottomLog")},
            {10, 65, -18, -43, 13, .18f, .08f, 0, TEXT("SM_Weed_Elodea")}, {0, 185, -70, -50, 13, .18f, .08f, 0},
            {0, 42, 128, -60, 5, .18f, .08f, 0}, {0, 42, 128, -60, 20.5f, .18f, .08f, 0},
            {0, 42, 128, -60, 1, .18f, .08f, 0}, {0, 42, 128, -60, 13, .18f, 1, .8f},
            {0, 42, 128, -60, 13, 0, .08f, 0}, {0, 42, 128, -60, 13, .55f, .08f, 0}
        };
        int32 BedView = 1;
        if (bCaustics)
        {
            FParse::Value(FCommandLine::Get(), TEXT("CausticView="), BedView);
            BedView = FMath::Clamp(BedView, 1, int32(UE_ARRAY_COUNT(BedViews)));
            if (!bFrames)
            {
                ShotCount = UE_ARRAY_COUNT(BedViews);
                ShotGap = FMath::Max(ShotGap, 6.f);
            }
        }
        // -ScenePreview=ShoreAlbum [-ShoreFirst=5] visits the surveyed sites in
        // album order. The same camera cuts can be replayed across art passes.
        const bool bAlbum = SceneView == TEXT("ShoreAlbum");
        struct FAlbumPose { int32 Distance, Offset, Elevation, DetailSide, PathSide; };
        static constexpr FAlbumPose Album[] = {
            {1200,  362, 298, -368, 460}, // Омут
            {1450, -605, 348, -365, 257}, // Берёзовая гряда
            {1370,  330, 330,  240, 545}, // Овраг
            {1460, -510, 322, -365, 163}, // Под яром
            {1430,  240, 340, -416, 233}, // Северный плёс
            {1390, -245, 391,  218,-567}, // Лесной берег
            {1400,  416, 365,  175, 512}, // Отмель
            {1490, -380, 348,  429, 238}, // Плёс
            {1400,  325, 315,  393, 221}, // Сосновый яр
            {1400, -185, 322,  389,-546}, // Коряжник
            {1300,  230, 313, -270, 477}, // Верховье
            {1370, -255, 313, -448,-636}, // Залив
            {1510,  332, 381,  130, 120}, // Луговая бровка
            {1410, -332, 298, -411,-460}, // У гряды
            {1340,  261, 311, -430, 435}, // За деревней
        };
        int32 ShoreFirst = 5;
        if (bAlbum)
        {
            FParse::Value(FCommandLine::Get(), TEXT("ShoreFirst="), ShoreFirst);
            ShoreFirst = FMath::Clamp(ShoreFirst, 5, 4 + int32(UE_ARRAY_COUNT(Album)));
            ShotGap = FMath::Max(ShotGap, 1.f);
        }
        // -ScenePreview=Twilight: repeatable cuts for the light album. Never change a live session.
        const bool bTwilight = SceneView == TEXT("Twilight") && GetNetMode() == NM_Standalone;
        enum class EView { Bank, Dawn, Moon, Street, Water, Sunset, North, MoonPath };
        struct FLightPose { float Hour; EView Camera = EView::Bank; float Wind = .51f, Cloud = .18f, Rain = 0; };
        static constexpr FLightPose Poses[] = {
            {1}, {4}, {5}, {6}, {19}, {20.5f}, {21.5f}, {23},
            {5, EView::Dawn}, {1, EView::Moon, .18f, .06f}, {23, EView::Street}, {23.75f, EView::Water},
            {5.5f, EView::Bank, .06f}, {22, EView::Bank, .6f, 1, .68f}, {13}, {20.5f, EView::Sunset}, {1, EView::North, .16f, .06f}, {1, EView::MoonPath, .16f, .06f}
        };
        if (bTwilight)
        {
            ShotCount = UE_ARRAY_COUNT(Poses);
            // With big jumps in time the GI history can outlive the exposure change.
            ShotGap = FMath::Max(ShotGap, 24.f);
        }
        // -ScenePreview=ShoreLight [-SceneHour=8] repeats the same sky over all album banks.
        static constexpr float Hours[] = {1, 4, 5, 6, 8, 10, 13, 16, 19, 20.5f, 21.5f, 23};
        constexpr int32 Banks = 4 + UE_ARRAY_COUNT(Album);
        float SingleHour = 0.f;
        const bool bSingleHour = bSurvey && FParse::Value(FCommandLine::Get(), TEXT("SceneHour="), SingleHour);
        if (bSurvey)
        {
            ShotCount = Banks * (bSingleHour ? 1 : int32(UE_ARRAY_COUNT(Hours)));
            ShotGap = FMath::Max(ShotGap, 8.f);
        }
        // Allow the sky and GI to settle longer on the first cut of each hour.
        const float Warmup = bSurvey ? FMath::Max(0.f, 24.f - ShotGap) : 0.f;
        const float FirstShot = (bTwilight || bSurvey) ? ShotGap : bWaterView ? 18.f : 8.f;
        auto TimeOfShot = [FirstShot, ShotGap, Warmup](int32 Shot)
        {
            return FirstShot + Shot * ShotGap + (1 + Shot / Banks) * Warmup;
        };
        for (int32 Shot = 0; Shot < ShotCount; ++Shot)
        {
            const FString File = bFrames ? FString::Printf(TEXT("WaveFrames/%s_%03d.png"), *Base, Shot)
                : ShotCount > 1 ? FString::Printf(TEXT("%s_s%d.png"), *Base, Shot + 1) : Base + TEXT(".png");
            if (bTwilight)
            {
                FTimerHandle Cut;
                const float Settle = ShotGap - .5f;
                GetWorldTimerManager().SetTimer(Cut, [this, Eye, View, Shot, Settle]
                {
                    APlayerController* PC = GetWorld()->GetFirstPlayerController();
                    ACameraActor* Cam = PC ? Cast<ACameraActor>(PC->GetViewTarget()) : nullptr;
                    ALakeWeather* Weather = ALakeWeather::Get(GetWorld());
                    if (!Cam || !Weather) return;
                    const FLightPose& Pose = Poses[Shot];
                    FLakeWeatherState State;
                    State.Wind = Pose.Wind; State.WindYaw = 40; State.Cloud = Pose.Cloud; State.Fog = 0; State.Rain = Pose.Rain;
                    Weather->SetWeatherNow(State);
                    Weather->SetHours(Pose.Hour - Settle * 24.f / (60.f * ALakeWeather::DayMinutes));
                    FVector Position = Eye;
                    FRotator Rotation = View;
                    if (Pose.Camera == EView::Street)
                    {
                        Position = FVector(11290, 7480, LakeMap::Ground(11290, 7480) + 165);
                        Rotation = FRotator(2, 94, 0);
                    }
                    else if (Pose.Camera != EView::Bank)
                    {
                        const auto& Deck = LakeMap::Pier();
                        Position = FVector(Deck.Root + Deck.Dir * (Deck.Length - 62), LakeMap::SurfaceZ + 242);
                        const FVector SunDir = Weather->SunDirection();
                        Rotation = FRotator(6, SunDir.Rotation().Yaw, 0);
                        const bool bNorth = Pose.Camera == EView::North || Pose.Camera == EView::MoonPath;
                        if (Pose.Camera == EView::Moon || bNorth)
                            Rotation = FRotator(Pose.Camera == EView::MoonPath ? 0 : 10, SunDir.Rotation().Yaw + 180, 0);
                        if (bNorth)
                        {
                            const auto& Bank = LakeMap::Spots()[8];
                            Position = FVector(Bank.Location - Bank.Outward * 150, LakeMap::SurfaceZ + 178);
                        }
                        if (Pose.Camera == EView::Water) Rotation = FRotator(-32, YawOf(Deck.Dir) + 28, 0);
                    }
                    Cam->SetActorLocationAndRotation(Position, Rotation);
                    const float Fov = Pose.Camera == EView::Bank ? 70 : Pose.Camera == EView::MoonPath ? 96 : 86;
                    Cam->GetCameraComponent()->SetFieldOfView(Fov);
                    if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
                    // Use the actual player interaction and turn it off again after the two fire shots.
                    if (APawn* Fisher = PC->GetPawn(); Fisher && (Shot == 6 || Shot == 8))
                        for (TActorIterator<ALakeCampfire> Fire(GetWorld()); Fire; ++Fire)
                        {
                            Fisher->SetActorLocation(Fire->GetActorLocation() + FVector(125,0,75), false, nullptr, ETeleportType::TeleportPhysics);
                            if (Fire->IsLit() != (Shot == 6)) Fire->ToggleFrom(*Fisher);
                            UE_LOG(LogTemp, Display, TEXT("QUIET_LIGHT_FIRE shot=%d lit=%d"), Shot, Fire->IsLit());
                            break;
                        }
                }, FirstShot + Shot * ShotGap - Settle, false);
            }
            const float CaptureTime = TimeOfShot(Shot);
            if (bCaustics && (!bFrames || Shot == 0))
            {
                const FBedView Cut = BedViews[bFrames ? BedView - 1 : Shot];
                const float Settle = (Shot == 0 ? FirstShot : ShotGap) - .5f;
                FTimerHandle Move;
                GetWorldTimerManager().SetTimer(Move, [this, Cut, Settle]
                {
                    if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
                    {
                        FLakeWeatherState State;
                        State.Wind = Cut.Wind; State.WindYaw = 40; State.Cloud = Cut.Cloud;
                        State.Fog = 0; State.Rain = Cut.Rain;
                        Weather->SetWeatherNow(State);
                        Weather->SetHours(Cut.Hour - Settle * 24.f / (60.f * ALakeWeather::DayMinutes));
                    }
                    APlayerController* PC = GetWorld()->GetFirstPlayerController();
                    ACameraActor* Cam = PC ? Cast<ACameraActor>(PC->GetViewTarget()) : nullptr;
                    if (!Cam || !LakeMap::Spots().IsValidIndex(Cut.Spot)) return;
                    const auto& Site = LakeMap::Spots()[Cut.Spot];
                    const FVector2D Dir = -Site.Outward;
                    FVector2D Target = Site.Location;
                    for (int32 N = 0; N < 180 && LakeMap::Depth(Target.X, Target.Y) < Cut.Depth; ++N)
                        Target += Dir * 10.;
                    // The casting lanes are kept clear of props. Aim at a real nearby instance.
                    if (Cut.Subject)
                    {
                        double Best = TNumericLimits<double>::Max();
                        for (const FLakeBottomGroup& Group : LakeBottom::DefaultLayout())
                        {
                            if (!FString(Group.MeshPath).Contains(Cut.Subject)) continue;
                            for (const FTransform& Instance : Group.Instances)
                            {
                                const FVector2D Q(Instance.GetLocation());
                                const float D = LakeMap::Depth(Q.X, Q.Y);
                                if (FMath::Abs(D - Cut.Depth) > 22.f) continue;
                                const double Dist = FVector2D::DistSquared(Q, Site.Location);
                                if (Dist < Best) { Best = Dist; Target = Q; }
                            }
                        }
                    }
                    const float Depth = LakeMap::Depth(Target.X, Target.Y);
                    const FVector2D P = Target - Dir * ((Cut.Height + Depth) / FMath::Tan(FMath::DegreesToRadians(-Cut.Pitch)));
                    Cam->SetActorLocationAndRotation(FVector(P, LakeMap::SurfaceZ + Cut.Height), FRotator(Cut.Pitch, YawOf(Dir), 0));
                    Cam->GetCameraComponent()->SetFieldOfView(65);
                    UE_LOG(LogTemp, Display, TEXT("QUIET_BED_VIEW %s depth %.1f"), Site.Name, Depth);
                }, CaptureTime - Settle, false);
            }
            if (bSurvey)
            {
                const float Hour = bSingleHour ? FMath::Clamp(SingleHour, 0.f, 23.999f) : Hours[Shot / Banks];
                const float Settle = ShotGap - .5f + (Shot % Banks == 0 ? Warmup : 0.f);
                FTimerHandle Sky;
                GetWorldTimerManager().SetTimer(Sky, [this, Hour, Settle]
                {
                    if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
                    {
                        FLakeWeatherState Clear;
                        Clear.Wind = .51f; Clear.WindYaw = 40; Clear.Cloud = .18f; Clear.Fog = Clear.Rain = 0.f;
                        Weather->SetWeatherNow(Clear);
                        Weather->SetHours(Hour - Settle * 24.f / (60.f * ALakeWeather::DayMinutes));
                    }
                }, CaptureTime - Settle, false);
            }
            if (bAlbum || bSurvey)
            {
                const int32 Index = bSurvey ? Shot % Banks : ShoreFirst - 1 + Shot / 4;
                const int32 Pose = bSurvey ? 0 : Shot % 4;
                FTimerHandle MoveCamera;
                GetWorldTimerManager().SetTimer(MoveCamera, [this, Index, Pose, Eye, View]
                {
                    APlayerController* PC = GetWorld()->GetFirstPlayerController();
                    ACameraActor* Cam = PC ? Cast<ACameraActor>(PC->GetViewTarget()) : nullptr;
                    if (!Cam || Index >= Banks || !LakeMap::Spots().IsValidIndex(Index)) return;
                    const auto& Site = LakeMap::Spots()[Index];
                    if (Index < 4)
                    {
                        // Use the original camp, pier, alder and outflow review cameras.
                        FVector Position = Eye;
                        FRotator Rotation = View;
                        float Fov = 70.f;
                        if (Index == 2)
                        {
                            Position = AlderViews[0].Eye;
                            Rotation = AlderViews[0].Rotation;
                            Fov = AlderViews[0].Fov;
                        }
                        else if (Index == 1 || Index == 3)
                        {
                            const auto& Deck = LakeMap::Pier();
                            const FBankView& V = Index == 1 ? PierViews[0] : OutflowViews[0];
                            const FVector2D Origin = Index == 1 ? Deck.Root : Site.Location;
                            const FVector2D Axis = Index == 1 ? Deck.Dir : Site.Outward;
                            Position = FVector(Origin + Axis * V.Along + FVector2D(-Axis.Y, Axis.X) * V.Across, LakeMap::SurfaceZ + V.Height);
                            Rotation = FRotator(V.Pitch, YawOf(Axis) + V.Yaw, 0);
                            Fov = V.Fov;
                        }
                        Cam->SetActorLocationAndRotation(Position, Rotation);
                        Cam->GetCameraComponent()->SetFieldOfView(Fov);
                    }
                    else
                    {
                        const FAlbumPose& P = Album[Index - 4];
                        const FVector2D Across(-Site.Outward.Y, Site.Outward.X);
                        const double X = Pose == 0 ? -P.Distance : Pose == 1 ? -602 : Pose == 2 ? 943 : 211;
                        const double Y = Pose == 0 ? P.Offset : Pose == 1 ? -0.45 * P.DetailSide : Pose == 2 ? P.PathSide : 0;
                        const FVector2D At = Site.Location + Site.Outward * X + Across * Y;
                        const double Z = X > 0 ? LakeMap::Ground(At.X, At.Y) + 164 : LakeMap::SurfaceZ + (Pose == 0 ? P.Elevation : 187);
                        const double Yaw = Pose == 3 ? 180. : FMath::RadiansToDegrees(FMath::Atan2((Pose == 1 ? P.DetailSide : 0.) - Y, 100. - X));
                        const double Pitch = Pose == 0 ? -7. : Pose == 1 ? -8. : Pose == 2 ? -12. : -11.;
                        Cam->SetActorLocationAndRotation(FVector(At, Z), FRotator(Pitch, YawOf(Site.Outward) + Yaw, 0));
                        Cam->GetCameraComponent()->SetFieldOfView(Pose == 0 ? 73 : Pose == 1 ? 77 : 89);
                    }
                    if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
                    UE_LOG(LogTemp, Display, TEXT("QUIET_SHORE_CUT %d %s %d"), Index + 1, Site.Name, Pose);
                }, CaptureTime - FMath::Min(ShotGap - .25f, 5.f), false);
            }
            FTimerHandle Capture;
            GetWorldTimerManager().SetTimer(Capture, [this, File]
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / File, false, false);
                const ALakeWeather* Weather = ALakeWeather::Get(GetWorld());
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_SCENE_PREVIEW %s frame=%.1f ms wind=%.2f hour=%.3f"),
                    *File, FApp::GetDeltaTime() * 1000, Weather ? Weather->Current().Wind : -1.f, Weather ? Weather->Hours() : -1.f);
            }, CaptureTime + (bFrames ? .5f * ShotGap : 0.f), false);
        }
        CaptureTimer.Invalidate();
        if (!FParse::Param(FCommandLine::Get(), TEXT("PreviewStay")))
            GetWorldTimerManager().SetTimer(ExitTimer, [] { FPlatformMisc::RequestExit(false); }, TimeOfShot(ShotCount - 1) + 1.0f, false);
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_SCENE_CAMERA %s eye=%s view=%s"), *SceneView, *Eye.ToCompactString(), *View.ToCompactString());
    }
    // Reproducible visual check; only enabled by an explicit command-line switch.
    if (FParse::Param(FCommandLine::Get(),TEXT("LakePreview")))
    {
        // Fixed viewpoints with input and HUD off, so screenshots are comparable between runs.
        // The angler stands at a spot (bCamera = false) or a free camera looks from the air.
        struct FShot { FVector Location; FRotator Rotation; const TCHAR* File; bool bCamera; };
        TArray<FShot> Shots;
        auto Stand = [](FVector2D P) { return FVector(P, LakeMap::Ground(P.X, P.Y) + 100); };
        auto SpotView = [&](const TCHAR* Name, float Turn, const TCHAR* File)
        {
            for (const LakeMap::FSpot& Spot : LakeMap::Spots())
                if (FCString::Strcmp(Spot.Name, Name) == 0)
                {
                    const FVector2D Eye = Spot.Location + Spot.Outward * 200;
                    Shots.Add({ Stand(Eye), FRotator(-6, YawOf(-Spot.Outward) + Turn, 0), File, false });
                }
        };
        {
            FVector2D Facing;
            const FVector2D StartP = LakeMap::StartSpot(&Facing);
            Shots.Add({ Stand(StartP - Facing * 250), FRotator(-6, YawOf(Facing) + 25, 0), TEXT("WorldPreview.png"), false });
            const LakeMap::FPier& Pr = LakeMap::Pier();
            Shots.Add({ FVector(Pr.Root + Pr.Dir * (Pr.Length - 60), LakeMap::SurfaceZ + 150), FRotator(-5, YawOf(Pr.Dir) - 40, 0), TEXT("WorldPreview_2.png"), false });
            // The high bluff seen from the water.
            const LakeMap::FShorePoint Bluff = LakeMap::NearestShore({ 2850, -9375 });
            const FVector BluffEye(Bluff.Location - Bluff.Outward * 4500, LakeMap::SurfaceZ + 300);
            Shots.Add({ BluffEye, (FVector(Bluff.Location + Bluff.Outward * 400, LakeMap::SurfaceZ + 400) - BluffEye).Rotation(), TEXT("WorldPreview_3.png"), true });
            SpotView(TEXT("Лесной берег"), -55, TEXT("WorldPreview_5.png"));
            // The rounded west end with its little bay, and from the water: the old weir's piles.
            SpotView(TEXT("Омут"), 30, TEXT("WorldPreview_West.png"));
            const LakeMap::FShorePoint WestTip = LakeMap::NearestShore(LakeMap::WestEnd());
            const FVector WestEye(WestTip.Location - WestTip.Outward * 3200 + FVector2D(0, 600), LakeMap::SurfaceZ + 260);
            Shots.Add({ WestEye, (FVector(WestTip.Location - WestTip.Outward * 600, LakeMap::SurfaceZ + 80) - WestEye).Rotation(), TEXT("WorldPreview_WestEnd.png"), true });
            const LakeMap::FShorePoint BayBack = LakeMap::NearestShore(LakeMap::WestBay());
            const FVector BayEye(BayBack.Location - BayBack.Outward * 2600, LakeMap::SurfaceZ + 220);
            Shots.Add({ BayEye, (FVector(BayBack.Location - BayBack.Outward * 500, LakeMap::SurfaceZ + 60) - BayEye).Rotation(), TEXT("WorldPreview_WestBay.png"), true });
            SpotView(TEXT("Отмель"), 0, TEXT("WorldPreview_Hump.png"));     // the crucian shallow, the hump beyond
            SpotView(TEXT("Коряжник"), -30, TEXT("WorldPreview_Snags.png"));   // its own fallen tree on the left
            SpotView(TEXT("Верховье"), 40, TEXT("WorldPreview_Upper.png"));
            // A low wooded bank near the camp: the shrubs and the grown spruce, from the water and
            // from the bank itself looking along the forest edge.
            {
                const FVector2D From = LakeMap::StartSpot();
                const LakeMap::FShorePoint* Best = nullptr;
                for (const LakeMap::FShorePoint& S : LakeMap::Shoreline())
                    if (LakeMap::ForestAmount(S.Location) > 0.9f && LakeMap::BluffHeight(S.Location) < 0.3f && LakeMap::SpotAmount(S.Location) < 0.02f
                        && FVector2D::Distance(S.Location, From) > 3000
                        && (!Best || FVector2D::Distance(S.Location, From) < FVector2D::Distance(Best->Location, From)))
                        Best = &S;
                if (Best)
                {
                    const FVector Eye(Best->Location - Best->Outward * 2400, LakeMap::SurfaceZ + 220);
                    Shots.Add({ Eye, (FVector(Best->Location + Best->Outward * 900, LakeMap::SurfaceZ + 350) - Eye).Rotation(), TEXT("WorldPreview_Shrubs.png"), true });
                    const FVector2D Along(-Best->Outward.Y, Best->Outward.X);
                    const FVector2D OnBank = Best->Location + Best->Outward * 400;
                    Shots.Add({ Stand(OnBank) + FVector(0, 0, 70), FRotator(-4, YawOf(Along + Best->Outward * 0.6f), 0), TEXT("WorldPreview_Edge.png"), true });
                }
            }
            // From the meadow above the bay, where the village will stand.
            const FVector2D Plateau = LakeMap::VillageCentre() + FVector2D(0, -4000);
            Shots.Add({ Stand(Plateau), FRotator(-4, YawOf(LakeMap::Landing().Location - Plateau), 0), TEXT("WorldPreview_Village.png"), false });
            // From the air: the whole lake from the south-west, and straight down.
            const FBox2D Box = LakeMap::LakeBounds();
            const FVector Air(Box.Min.X - 15000, Box.Max.Y + 32000, 16000);
            Shots.Add({ Air, (FVector(Box.GetCenter() + FVector2D(4000, -2000), LakeMap::SurfaceZ) - Air).Rotation(), TEXT("WorldPreview_6.png"), true });
            Shots.Add({ FVector(Box.GetCenter(), 82000), FRotator(-90, 0, 0), TEXT("WorldPreview_Map.png"), true });
        }
        // A clear, calm morning for the views (the game itself starts at a misty dawn).
        FTimerHandle WeatherTimer;
        GetWorldTimerManager().SetTimer(WeatherTimer, [this]
        {
            if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
            {
                FLakeWeatherState Clear;
                Clear.Cloud = 0.3f; Clear.Fog = 0.0f; Clear.Rain = 0; Clear.Wind = 0.1f; Clear.WindYaw = 40;
                Weather->SetWeather(Clear, 1);
                Weather->SetHours(9.5f);
            }
        }, 15.0f, false);
        for (int32 I = 0; I < Shots.Num(); ++I)
        {
            const float At = 26.0f + I * 7.0f;
            const FShot Shot = Shots[I];
            FTimerHandle PoseTimer, ShotTimer;
            GetWorldTimerManager().SetTimer(PoseTimer, [this, Shot]
            {
                APlayerController* PC = GetWorld()->GetFirstPlayerController();
                if (!PC || !PC->GetPawn()) return;
                PC->SetIgnoreLookInput(true);
                PC->SetIgnoreMoveInput(true);
                if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
                if (Shot.bCamera)
                {
                    auto* Cam = GetWorld()->SpawnActor<ACameraActor>(Shot.Location, Shot.Rotation);
                    Cam->GetCameraComponent()->SetFieldOfView(60);
                    PC->SetViewTarget(Cam);
                    return;
                }
                PC->SetViewTarget(PC->GetPawn());
                PC->GetPawn()->SetActorLocation(Shot.Location, false, nullptr, ETeleportType::TeleportPhysics);
                PC->SetControlRotation(Shot.Rotation);
            }, At - 5.0f, false);
            GetWorldTimerManager().SetTimer(ShotTimer, [Shot]
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Shot.File, false, false);
                if (FParse::Param(FCommandLine::Get(), TEXT("ProfileShots")) && GEngine) GEngine->Exec(nullptr, TEXT("ProfileGPU"));
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_PREVIEW %s frame=%.1f ms"), Shot.File, FApp::GetDeltaTime() * 1000.0);
            }, At, false);
        }
        // Then a free camera just above the water looking down at the shallowest fish near the start.
        const float FishShotAt = 26.0f + Shots.Num() * 7.0f;
        FTimerHandle FishPose, FishShot, ExitTimer;
        GetWorldTimerManager().SetTimer(FishPose, [this]
        {
            ALakeFish* Best = nullptr;
            const FVector2D StartP = LakeMap::StartSpot();
            for (TActorIterator<ALakeFish> It(GetWorld()); It; ++It)
                if (FVector2D::Distance(FVector2D(It->GetActorLocation()), StartP) < 8000 && (!Best || It->GetActorLocation().Z > Best->GetActorLocation().Z)) Best = *It;
            APlayerController* PC = GetWorld()->GetFirstPlayerController();
            if (!Best || !PC) return;
            const FVector Target = Best->GetActorLocation();
            FVector CamPos = Target - Best->GetActorRightVector() * 160 - Best->GetActorForwardVector() * 60;
            CamPos.Z = LakeFish::SurfaceZ + 110;
            auto* Cam = GetWorld()->SpawnActor<ACameraActor>(CamPos, (Target - CamPos).Rotation());
            Cam->GetCameraComponent()->SetFieldOfView(55);
            PC->SetViewTarget(Cam);
        }, FishShotAt - 0.6f, false);
        GetWorldTimerManager().SetTimer(FishShot, [] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("WorldPreview_4.png"), false, false); }, FishShotAt, false);
        // The angler's own preview sequence (ALakeCharacter) runs after these shots.
        GetWorldTimerManager().SetTimer(ExitTimer, [] { FPlatformMisc::RequestExit(false); }, FishShotAt + 32, false);
    }
#endif
    if (GetNetMode() != NM_DedicatedServer)
    {
        GetWorld()->SpawnActor<ALakeBirds>();
        ALakeDucks* Ducks = GetWorld()->SpawnActor<ALakeDucks>();
        if (Ducks && SceneView.Equals(TEXT("Ducks"), ESearchCase::IgnoreCase))
        {
            // Let the first shots show the family paddling, then startle it so the last ones catch it bolting.
            FTimerHandle DuckFright;
            GetWorldTimerManager().SetTimer(DuckFright, [Ducks] { Ducks->FrightenFromShore(); }, 12.0f, false);
        }
    }
    // The fish are stocked by Live Fish (ALakeLife::StockPond).
    // Diagnostic for the network test: how many fish this machine sees after replication settles.
    FTimerHandle FishCountTimer;
    GetWorldTimerManager().SetTimer(FishCountTimer, [this]
    {
        int32 Count = 0;
        TArray<int32> BySpecies;
        BySpecies.Init(0, LakeFish::NumSpecies());
        for (TActorIterator<ALakeFish> It(GetWorld()); It; ++It) { ++Count; if (BySpecies.IsValidIndex((int32)It->Species)) ++BySpecies[(int32)It->Species]; }
        FString Line;
        for (int32 Sp = 0; Sp < BySpecies.Num(); ++Sp) Line += FString::Printf(TEXT(" %s %d"), *LakeFish::Info((EFishSpecies)Sp).Id, BySpecies[Sp]);
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_FISH_VISIBLE %d (netmode %d):%s"), Count, (int32)GetNetMode(), *Line);
    }, 8.0f, false);
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WORLD_READY: terrain, lake, dam, island, forest and props in %.1f s"), FPlatformTime::Seconds() - BuildStart);
}
