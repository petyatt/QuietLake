#include "LakeVillage.h"
#include "LakeVillageFences.h"
#include "LakeMap.h"
#include "LakePier.h"
#include "LakeWeather.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "Components/SceneComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
    constexpr int32 WoodDetailPilotPlot = 2;

    float Ground(const FVector2D& P) { return LakeMap::Ground(P.X, P.Y); }
    float YawOf(const FVector2D& Dir) { return FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)); }

    FString VillageMesh(const TCHAR* Name)
    {
        return FString::Printf(TEXT("/Game/Village/Lakeside/SM_%s.SM_%s"), Name, Name);
    }

    // Order matches the reference plate. Radii include eaves and some room to walk.
    enum class EYard : uint8 { Barn, Privy, Kennel, Stack, Woodshed, Well };
    constexpr const TCHAR* YardMeshes[] = {TEXT("YardBarn"), TEXT("YardPrivy"), TEXT("YardKennel"),
        TEXT("YardStack"), TEXT("YardWoodshed"), TEXT("YardWell")};
    struct FYardItem
    {
        EYard Kind;
        int32 House;
        FVector2D Centre;
        FVector2D Facing;
        double Radius;
        float Base;
    };

    TArray<FYardItem> PlanYards(const LakeMap::FVillage& Village)
    {
        TArray<FYardItem> Items;
        for (int32 Index = 0; Index < Village.Plots.Num(); ++Index)
        {
            const auto& Lot = Village.Plots[Index];
            if (Lot.IsShop()) continue;
            const int32 No = Lot.HouseVariant;
            const double W = Lot.HalfWidth;
            auto Add = [&](EYard Kind, double Along, double Across, double Depth, double Width, double Turn)
            {
                const FVector2D P = Lot.At(Along, Across);
                const FVector2D Forward = Lot.Facing.GetRotated(Turn);
                const FVector2D Side(-Forward.Y, Forward.X);
                const double Radius = FMath::Sqrt(Width*Width + Depth*Depth);
                if (LakeVillageFences::IsNear(P, Radius+23)) return false;
                if (Items.ContainsByPredicate([&](const auto& Other)
                    { return FVector2D::Distance(P, Other.Centre) < Radius + Other.Radius + 62; })) return false;
                for (const auto& Path : Village.Paths)
                {
                    const float Limit = Radius + Path.Width*.5f + 50.f;
                    if (Path.DistanceTo(P, Limit) < Limit) return false;
                }
                if (Kind != EYard::Barn && !Lot.IsGardenHouse() &&
                    FVector2D::Distance(P, Lot.Shed()) < 300+Radius) return false;
                if (Index%3 != 1 && Lot.Back > 1200 &&
                    FVector2D::Distance(P, Lot.At(-Lot.Back+170,-210)) < 205+Radius) return false;
                float Low = Ground(P), High = Low;
                for (double I : {-1.,0.,1.})
                    for (double J : {-1.,0.,1.})
                    {
                        const FVector2D Q = P+I*Depth*Forward+J*Width*Side;
                        const FVector2D Local = Lot.Local(Q);
                        if (!Lot.Lot().ExpandBy(-15).IsInside(Local) || Lot.Garden().ExpandBy(30).IsInside(Local)
                            || (FMath::Abs(Local.X)<Lot.HouseHalfSize.X+45 && FMath::Abs(Local.Y)<Lot.HouseHalfSize.Y+45)
                            || LakeMap::IsWater(Q.X,Q.Y)) return false;
                        Low = FMath::Min(Low,Ground(Q));
                        High = FMath::Max(High,Ground(Q));
                    }
                if (High-Low > (Kind==EYard::Barn ? 38 : Kind==EYard::Woodshed ? 25 : 16)) return false;
                Items.Add({Kind,No,P,Forward,Radius,(High+Low)*.5f-2});
                return true;
            };
            if (No==2 || No==4 || No==6 || No==9 || No==12 || No==13)
                Add(EYard::Barn,275-Lot.Back,250-W,196,168,0);
            // Privies go towards the rear, facing the yard. No wells on those plots.
            if (No==2 || No==4 || No==7 || No==8 || No==10 || No==12 || No==14)
                for (double Along : {-540.,-710.,-890.,-1060.,-390.,-240.})
                    if (Add(EYard::Privy, Along, 216-W, 84,68,16)) break;
            if (No==1 || No==5 || No==9 || No==11 || No==13)
                for (double Along : {-160.,-320.,20.,175.,-510.})
                    if (Add(EYard::Woodshed,Along,W-203,88,193,-90)) break;
            if (No%2==0 || No==3 || No==13)
                for (double Along : {-260.,-55.,115.,-420.,270.})
                    if (Add(EYard::Stack,Along,W-169,45,122,-90)) break;
            if (No==1 || No==4 || No==5 || No==8 || No==11 || No==12 || No==13 || No==14)
                for (double Along : {365.,195.,525.,45.,-145.})
                    if (Add(EYard::Kennel,Along,240-W,75,66,37)) break;
            if (No==3 || No==6 || No==9 || No==13)
                for (double Along : {440.,230.,630.,25.})
                    if (Add(EYard::Well,Along,340-W,96,104,24)) break;
        }
        return Items;
    }

    FString PlantMesh(const TCHAR* Name)
    {
        return FString::Printf(TEXT("/Game/Plants/PV/SM_PV_%s.SM_PV_%s"), Name, Name);
    }
}

TArray<FVector> ALakeVillage::YardExclusions()
{
    TArray<FVector> Result;
    for (const auto& Item : PlanYards(LakeMap::Village()))
        Result.Emplace(Item.Centre, Item.Radius);
    return Result;
}

ALakeVillage::ALakeVillage()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALakeVillage::BeginPlay()
{
    Super::BeginPlay();
    Build();
    PlantWillow();
    BuildPowerLines();
    if (GetNetMode() != NM_DedicatedServer)
    {
        UpdateLights();
        GetWorldTimerManager().SetTimer(LightTimer, this, &ALakeVillage::UpdateLights, .5f, true);
    }
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("VillagePreview"))) RunPreview();
#endif
}

void ALakeVillage::PlantWillow()
{
    auto* Tree = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Plants/PV/Willow/SM_BankWillow.SM_BankWillow"));
    if (!Tree) return;

    // Retire the old planting pass after Build so the seed and placement of reeds,
    // grass and the other trees remain identical. Remove collision with the old trunks too.
    int32 Removed = 0;
    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Groups(this);
    for (auto* Group : Groups)
    {
        if (!Group->GetStaticMesh() || Group->GetStaticMesh()->GetName() != TEXT("SM_Willow")) continue;
        Removed += Group->GetInstanceCount();
        Group->ClearInstances();
        Group->DestroyComponent();
    }
    const auto& Site = LakeMap::Willows()[0];
    const FVector2D Base = Site.Location;
    const FRotator Rotation(0, YawOf(-Site.Facing), 0);
    WillowBase = FVector(Base, Ground(Base) - 12);
    // The long limb faces the lake. Only the flexible shoots respond to MPC_Weather.
    auto* Willow = NewObject<UStaticMeshComponent>(this);
    Willow->SetupAttachment(RootComponent);
    Willow->SetStaticMesh(Tree);
    // Local foliage tint for the open, sunlit camp. Other willows keep the shared finish.
    const int32 Shoots=Willow->GetMaterialIndex(TEXT("Shoots"));
    if (ensure(Shoots!=INDEX_NONE))
    {
        if (auto* Leaves=LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Plants/PV/Willow/M_CampWillowShoots.M_CampWillowShoots")))
            Willow->SetMaterial(Shoots,Leaves);
    }
    Willow->SetRelativeLocationAndRotation(WillowBase, Rotation);
    Willow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AddInstanceComponent(Willow);
    Willow->RegisterComponent();

    auto* Trunk = NewObject<UCapsuleComponent>(this);
    Trunk->SetupAttachment(Willow);
    Trunk->InitCapsuleSize(49, 147);
    Trunk->SetRelativeLocationAndRotation(FVector(-21,0,115),
        FQuat::FindBetweenNormals(FVector::UpVector, FVector(-.21,0,1).GetSafeNormal()));
    Trunk->SetCollisionProfileName(TEXT("BlockAll"));
    AddInstanceComponent(Trunk);
    Trunk->RegisterComponent();
    const FVector2D Fringe = Base + Site.Facing * 540;
    UE_LOG(LogTemp, Display, TEXT("LAKE_WILLOW removed %d old, planted %s at %s, shore cm %.1f, water depth under fringe %.1f cm"),
        Removed, *Tree->GetName(), *WillowBase.ToString(), LakeMap::ShoreDistance(Base.X, Base.Y),
        LakeMap::Depth(Fringe.X, Fringe.Y));
}

void ALakeVillage::Build()
{
    const LakeMap::FVillage& V = LakeMap::Village();
    const auto Yards = PlanYards(V);
    auto NearOutbuilding = [&Yards](FVector2D P, float Extra)
    {
        return Yards.ContainsByPredicate([&](const auto& Item)
        {
            return FVector2D::DistSquared(P, Item.Centre) < FMath::Square(Item.Radius + Extra);
        });
    };
    FRandomStream Random(20261109);
    UMaterialInterface* Road = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_VillageRoad.M_VillageRoad"));
    UMaterialInterface* RoadSample = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/RoadScans/M_VillageRoadSample.M_VillageRoadSample"));
    UMaterialInterface* Footpath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Path.M_Path"));
    UMaterialInterface* PierTrail = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Village/Lakeside/Pier/M_PierTrail.M_PierTrail"));
    UMaterialInterface* Soil = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/M_GardenSoil.M_GardenSoil"));
    auto GroundMesh = [this](UMaterialInterface* Material, const TArray<FVector>& Verts, const TArray<int32>& Tris,
        const TArray<FVector>& Normals, const TArray<FVector2D>& UVs, const TArray<FProcMeshTangent>& Tangents,
        const TArray<FLinearColor>& Colours = TArray<FLinearColor>(), const TArray<FVector2D>& LaneUV = {})
    {
        auto* Component = NewObject<UProceduralMeshComponent>(this);
        Component->SetupAttachment(RootComponent);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCastShadow(false);
        Component->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, LaneUV, {}, {}, Colours, Tangents, false);
        Component->SetMaterial(0, Material);
        AddInstanceComponent(Component);
        Component->RegisterComponent();
    };
    auto Quad = [](TArray<int32>& Tris, int32 Index, int32 Stride)
    {
        const int32 A = Index - Stride - 1;
        const int32 B = A + 1, C = A + Stride, D = C + 1;
        Tris.Append({ A, B, C, B, D, C });
    };
    // Independent stream: adding road detail must not move trees or change the gardens.
    FRandomStream StreetRandom(63179);
    TArray<FTransform> Tufts, Pebbles;
    for (const LakeMap::FVillagePath& Path : V.Paths)
    {
        const auto& Line = Path.Line;
        // Trial on the outer lane through the east row of houses. Keep the shared spline,
        // grass/stone sequence, footpaths and terrain collision exactly as on the other roads.
        const bool bSample = RoadSample && Path.bRoad && Path.DistanceTo({11270,9950}, 200.f) < 200.f;
        TArray<FVector2D> LaneUV;
        if (PierTrail && LakePier::IsApproach(Path))
        {
            LakePier::LayTrail(this, PierTrail, Path);
            continue;
        }
        const int32 Columns = Path.bRoad ? 33 : 7;
        TArray<FVector> Verts, Normals;
        TArray<FVector2D> UVs;
        TArray<FLinearColor> Profile;
        TArray<int32> Tris;
        TArray<FProcMeshTangent> Tangents;
        float Distance = 0;
        for (int32 I = 0; I < Line.Num(); ++I)
        {
            const FVector2D Dir = (Line[FMath::Min(I + 1, Line.Num() - 1)] - Line[FMath::Max(0, I - 1)]).GetSafeNormal();
            const FVector2D Across(-Dir.Y, Dir.X);
            if (I > 0) Distance += FVector2D::Distance(Line[I], Line[I - 1]);
            float Junction = 0, Access = 0;
            if (Path.bRoad)
            {
                for (const auto& Other : V.Paths)
                {
                    if (&Path == &Other) continue;
                    const float Limit = Other.bRoad ? 740.f : 240.f;
                    const float Gap = Other.DistanceTo(Line[I], Limit);
                    const float Wear = 1 - FMath::SmoothStep(Other.Width*.66f, Limit, Gap);
                    if (Other.bRoad) Junction = FMath::Max(Junction, Wear);
                    else Access = FMath::Max(Access, Wear);
                }
            }
            // Keep wheel gauge independent of road width. Each pass wanders by a few cm.
            const float D = Distance + Path.Width * 37;
            const float Drift = 27*FMath::PerlinNoise1D(D/670) + 9*FMath::PerlinNoise1D(D/245);
            const float Gauge = 79 + 8*FMath::PerlinNoise1D(D/418);
            const float Grass = FMath::Clamp(.44f + .78f*FMath::PerlinNoise1D(D/456)
                + .47f*FMath::PerlinNoise1D(D/219) + (410.f-Path.Width)*.002f, 0.f, 1.f);
            const float Depth = 3.8f + 2.1f*FMath::PerlinNoise1D(D/305);
            const float Sample = bSample ? FMath::SmoothStep(6000.f, 7100.f, float(Line[I].Y))
                * (1 - FMath::SmoothStep(11800.f, 13100.f, float(Line[I].Y))) * (1 - Junction) : 0.f;
            auto Hollow = [&](float Offset)
            {
                const float Side = Offset < Drift ? -1.f : 1.f;
                const float Centre = Drift + Side*Gauge + 9*FMath::PerlinNoise1D(D/134 + Side*13);
                const float Low = FMath::PerlinNoise1D(D/191 + Side*79);
                return FMath::SmoothStep(-.16f, .55f, Low)
                    * (1 - FMath::SmoothStep(5.f, 34.f, FMath::Abs(Offset - Centre)));
            };
            auto Elevation = [&](float Offset)
            {
                const float Rut = 1 - FMath::SmoothStep(6.f, 43.f, FMath::Abs(FMath::Abs(Offset-Drift)-Gauge));
                const float Edge = FMath::SmoothStep(.51f, .97f, FMath::Abs(Offset)*2/Path.Width);
                const float Crown = 7.1f - 4.9f*Edge - Depth*Rut
                    + 1.1f*FMath::PerlinNoise2D(FVector2D(Offset/53, D/130));
                const float Z = FMath::Lerp(Crown, 3.5f + Path.Height*.39f, Junction);
                return Sample > 0 ? Z - Sample*FMath::Min(1.9f, FMath::Max(0.f, Z-1.15f))*Hollow(Offset) : Z;
            };
            for (int32 J = 0; J < Columns; ++J)
            {
                const float U = float(J) / (Columns - 1);
                const float Offset = (U-.5f)*Path.Width;
                const FVector2D P = Line[I] + Across * Offset;
                Verts.Add(FVector(P, Ground(P) + (Path.bRoad ? Elevation(Offset) : Path.Height)));
                if (Path.bRoad)
                {
                    UVs.Add(FVector2D(Offset-Drift, Gauge));
                    Profile.Emplace(Junction, Grass*(1-.57f*Access), FMath::Abs(2*U-1),
                        bSample ? Hollow(Offset) : 1.f);
                    if (bSample) LaneUV.Emplace(Distance, Sample);
                }
                else
                {
                    UVs.Add(FVector2D(U, Distance / 100.0f));
                    Normals.Add(FVector::UpVector);
                    Tangents.Add(FProcMeshTangent(FVector(Across, 0), false));
                }
                if (I > 0 && J > 0) Quad(Tris, I * Columns + J, Columns);
            }
            if (!Path.bRoad || I==0 || I+1==Line.Num()) continue;
            auto Scatter = [&](float Offset, float Advance, bool bGrass)
            {
                const auto P = Line[I] + Across*Offset + Dir*Advance;
                const float Yaw = StreetRandom.FRandRange(-180,180);
                const float Scale = bGrass ? StreetRandom.FRandRange(.39f,.88f) : StreetRandom.FRandRange(.105f,.32f);
                const FVector Size = bGrass ? FVector(Scale) : FVector(Scale,Scale,Scale*.54);
                const float Sink = bGrass ? 2.2f : .35f;
                (bGrass ? Tufts : Pebbles).Emplace(FRotator(0,Yaw,0),FVector(P,Ground(P)+Elevation(Offset)-Sink),Size);
            };
            for (int32 K=0; K<4; ++K)
            {
                const float Advance = StreetRandom.FRandRange(-43,43);
                const float Sign = K%2 ? -1.f : 1.f;
                if (Junction < .17f && Access < .31f)
                {
                    if (Grass > .36f && StreetRandom.FRand() < Grass*.91f)
                        Scatter(Drift+StreetRandom.FRandRange(-18,18),Advance,true);
                    if (StreetRandom.FRand() < .74f)
                        Scatter(Sign*Path.Width*StreetRandom.FRandRange(.38f,.465f),Advance,true);
                }
                if (StreetRandom.FRand() < .24f)
                {
                    const float LooseEdge = Sign*StreetRandom.FRandRange(99,Path.Width*.355f);
                    const int32 Count = StreetRandom.RandRange(2,5);
                    for (int32 Stone=0; Stone<Count; ++Stone)
                    {
                        const float Offset = LooseEdge + StreetRandom.FRandRange(-15,15);
                        Scatter(Offset, Advance+StreetRandom.FRandRange(-17,17), false);
                    }
                }
            }
        }
        if (Path.bRoad)
        {
            // Normals follow the depressions. Project world X into the tangent plane for world XY textures.
            for (int32 I=0; I<Line.Num(); ++I)
                for (int32 J=0; J<Columns; ++J)
                {
                    const int32 K = I*Columns+J;
                    const FVector Along = Verts[K+(I+1<Line.Num()?Columns:0)] - Verts[K-(I?Columns:0)];
                    const FVector Side = Verts[K+(J+1<Columns?1:0)] - Verts[K-(J?1:0)];
                    const FVector N = FVector::CrossProduct(Along, Side).GetSafeNormal();
                    Normals.Add(N);
                    Tangents.Add(FProcMeshTangent(FVector::VectorPlaneProject(FVector::ForwardVector,N).GetSafeNormal(), false));
                }
        }
        GroundMesh(bSample ? RoadSample : (Path.bRoad ? Road : Footpath),
            Verts, Tris, Normals, UVs, Tangents, Profile, LaneUV);
    }

    // Repeated fences, plants and small props use one component per mesh.
    TMap<FString, UHierarchicalInstancedStaticMeshComponent*> Groups;
    auto Group = [this, &Groups](const FString& Path, bool bCollision, UMaterialInterface* Material = nullptr)
    {
        const FString Key = Material ? Path + TEXT("|") + Material->GetPathName() : Path;
        if (auto* const* Existing = Groups.Find(Key)) return *Existing;
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
        if (!Mesh)
        {
            UE_LOG(LogTemp, Error, TEXT("QUIET_LAKE_LAKESIDE missing mesh %s"), *Path);
            Groups.Add(Key, nullptr);
            return static_cast<UHierarchicalInstancedStaticMeshComponent*>(nullptr);
        }
        auto* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        C->SetupAttachment(RootComponent);
        C->SetStaticMesh(Mesh);
        if (Material) C->SetMaterial(0, Material);
        C->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
        AddInstanceComponent(C);
        C->RegisterComponent();
        Groups.Add(Key, C);
        return C;
    };
    if (auto* Grass = Group(TEXT("/Game/Plants/Shore/SM_Lawn_A.SM_Lawn_A"),false))
        Grass->AddInstances(Tufts,false,true,false);
    if (auto* Gravel = Group(TEXT("/Game/Bottom/SM_Pebble_FlatOval.SM_Pebble_FlatOval"),false))
    {
        Gravel->SetCullDistances(2700,3500);
        Gravel->AddInstances(Pebbles,false,true,false);
    }
    auto Prop = [&Group](const TCHAR* Name, const FVector2D& P, float Yaw, float Scale = 1.0f, bool bCollision = false)
    {
        if (auto* C = Group(VillageMesh(Name), bCollision))
            C->AddInstance(FTransform(FRotator(0, Yaw, 0), FVector(P, Ground(P) - 3.0f), FVector(Scale)), true);
    };
    auto Plant = [&Group, &Random](const TCHAR* Name, const FVector2D& P, float Scale, bool bTree = false)
    {
        if (auto* C = Group(PlantMesh(Name), bTree))
        {
            C->AddInstance(FTransform(FRotator(0, Random.FRandRange(0, 360), 0),
                FVector(P, Ground(P) - 5.0f), FVector(Scale)), true);
            return true;
        }
        return false;
    };
    auto Fence = [&Group](const TCHAR* Name, const FVector2D& A, const FVector2D& B)
    {
        auto* C = Group(VillageMesh(Name), true);
        if (!C) return;
        const float Section = C->GetStaticMesh()->GetBounds().BoxExtent.X * 2.0f;
        const int32 Count = FMath::Max(1, FMath::RoundToInt(FVector2D::Distance(A, B) / Section));
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector2D P = FMath::Lerp(A, B, float(I) / Count);
            const FVector2D Q = FMath::Lerp(A, B, float(I + 1) / Count);
            const FVector Start(P, Ground(P) - 4.0f), End(Q, Ground(Q) - 4.0f);
            C->AddInstance(FTransform((End - Start).Rotation(), (Start + End) * 0.5f,
                FVector(FVector::Dist(Start, End) / Section, 1.0f, 0.78f)), true);
        }
    };

    UHierarchicalInstancedStaticMeshComponent* Footings = nullptr;
    auto Support = [&Group](const FVector2D& A, const FVector2D& B, float Top)
    {
        const float Length = FVector2D::Distance(A, B);
        const int32 Count = FMath::Max(1, FMath::CeilToInt(Length / 72.0f));
        const float Yaw = YawOf(B - A);
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector2D Point = FMath::Lerp(A, B, (I + 0.5f) / Count);
            const float Bottom = Ground(Point) - 13.0f;
            if (Top - Bottom < 16.0f) continue;
            if (auto* Stone = Group(VillageMesh(TEXT("FlatRock")), true))
            {
                const FVector Size = Stone->GetStaticMesh()->GetBounds().BoxExtent * 2;
                Stone->AddInstance(FTransform(FRotator(0, Yaw + (I % 3 - 1) * 8, 0), FVector(Point, Bottom),
                    FVector((Length / Count + 14.0f) / Size.X, 49.0f / Size.Y, (Top - Bottom + 8.0f) / Size.Z)), true);
            }
        }
    };
    auto Building = [&](const TCHAR* Name, const FVector2D& P, float Yaw, const FVector& Scale,
        const FVector2D* PorchFoot = nullptr, float FrontWall = 0.86f, UMaterialInterface* Material = nullptr,
        FVector2D Foundation = FVector2D::ZeroVector)
    {
        auto* C = Group(VillageMesh(Name), true, Material);
        if (!C) return;
        const FBoxSphereBounds Bounds = C->GetStaticMesh()->GetBounds();
        const FVector Half = Bounds.BoxExtent * Scale;
        // The log houses have measured foundations independent of the eaves and stairs.
        const bool bMeasured = Foundation.X > 0;
        const float Back = bMeasured ? -Foundation.Y * Scale.Y : -0.88f * Half.Y;
        const float Front = bMeasured ? -Back : FrontWall * Half.Y;
        const float Across = bMeasured ? Foundation.X * Scale.X : 0.86f * Half.X;
        auto World = [&](float X, float Y) { return P + FVector2D(X, Y).GetRotated(Yaw); };
        float Low = Ground(P), High = Low;
        for (float X : { -Across, 0.0f, Across })
            for (float Y : { Back, (Back + Front) * 0.5f, Front })
            {
                const float Z = Ground(World(X, Y));
                Low = FMath::Min(Low, Z);
                High = FMath::Max(High, Z);
            }
        // Put the lowest porch step at path grade; the downhill side gets a stone plinth.
        const float Base = PorchFoot ? Ground(*PorchFoot) - (bMeasured ? 2.0f : 7.0f) : Low - 4.0f;
        C->AddInstance(FTransform(FRotator(0, Yaw, 0), FVector(P, Base), Scale), true);
        const float Top = Base + 14.0f;
        const double StoneBottom = Base + (Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale.Z;
        if (Top - Low > 9.0f && !(bMeasured && StoneBottom < Base - 10 && StoneBottom <= Low - 2))
        {
            if (!Footings)
            {
                Footings = Group(TEXT("/Engine/BasicShapes/Cube.Cube"), true);
                if (Footings)
                    Footings->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Stone.M_Stone")));
            }
            const float Bottom = Low - 24.0f;
            const FVector2D Centre = World(0, (Back + Front) * 0.5f);
            if (Footings)
                Footings->AddInstance(FTransform(FRotator(0, Yaw, 0), FVector(Centre, (Top + Bottom) * 0.5f),
                    FVector((Across * 2 - 18.0f) / 100.0f, (Front - Back - 18.0f) / 100.0f, (Top - Bottom) / 100.0f)), true);
            Support(World(-Across, Back), World(Across, Back), Top);
            Support(World(-Across, Back), World(-Across, Front), Top);
            Support(World(Across, Back), World(Across, Front), Top);
            Support(World(-Across, Front), World(Across, Front), Top);
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE building %s at %.0f %.0f, grade %.0f cm"),
            Name, P.X, P.Y, High - Low);
    };

    auto Garden = [&](const LakeMap::FVillagePlot& Plot, int32 Index)
    {
        const FBox2D Bed = Plot.Garden();
        const FVector2D Size = Bed.GetSize();
        const int32 Rows = FMath::FloorToInt(Size.Y / 145.0f);
        const float Spacing = Size.Y / Rows;
        const float RowYaw = YawOf(Plot.Facing);
        auto Height = [&](float Along, float Side)
        {
            const float Phase = (Side - Bed.Min.Y) / Spacing;
            const float Crown = FMath::Square(FMath::Sin(PI * Phase));
            const float Ends = FMath::SmoothStep(0.0, 55.0, FMath::Min(Along - Bed.Min.X, Bed.Max.X - Along));
            return Ground(Plot.At(Along, Side)) + 3.0f + 12.0f * Crown * Ends;
        };

        const int32 Columns = Rows * 8 + 1;
        const int32 LengthSteps = FMath::CeilToInt(Size.X / 32.0f);
        TArray<FVector> Verts, Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Tris;
        TArray<FProcMeshTangent> Tangents;
        for (int32 I = 0; I <= LengthSteps; ++I)
        {
            const float Along = FMath::Lerp(Bed.Min.X, Bed.Max.X, float(I) / LengthSteps);
            for (int32 J = 0; J < Columns; ++J)
            {
                const float Side = FMath::Lerp(Bed.Min.Y, Bed.Max.Y, float(J) / (Columns - 1));
                const float Slope = (Height(Along, Side + 3) - Height(Along, Side - 3)) / 6;
                const float Grade = (Height(Along + 3, Side) - Height(Along - 3, Side)) / 6;
                const FVector Tangent(Plot.Across(), Slope);
                const FVector Forward(Plot.Facing, Grade);
                Verts.Add(FVector(Plot.At(Along, Side), Height(Along, Side)));
                Normals.Add(FVector::CrossProduct(Forward, Tangent).GetSafeNormal());
                UVs.Add(FVector2D(float(J) / 8, (Along - Bed.Min.X) / 100));
                Tangents.Add(FProcMeshTangent(Tangent.GetSafeNormal(), false));
                if (I > 0 && J > 0) Quad(Tris, I * Columns + J, Columns);
            }
        }
        GroundMesh(Soil, Verts, Tris, Normals, UVs, Tangents);

        for (int32 Row = 0; Row < Rows; ++Row)
        {
            // Some rows have just been sown. The remaining crops sit along the raised soil.
            if ((Row + Index) % 5 == 3) continue;
            const bool bBox = Index % 3 == 0 && Row == Rows - 1;
            auto* Crops = Group(VillageMesh(bBox ? TEXT("Vegetables") : TEXT("GardenCrops")), false);
            if (!Crops) continue;
            const FVector SizeCm = Crops->GetStaticMesh()->GetBounds().BoxExtent * 2.0f;
            const float Side = Bed.Min.Y + (Row + 0.5f) * Spacing;
            const int32 Count = FMath::Max(1, FMath::FloorToInt(Size.X / 230.0f));
            const float Pitch = Size.X / Count;
            for (int32 I = 0; I < Count; ++I)
            {
                const float Along = Bed.Min.X + (I + 0.5f) * Pitch + Random.FRandRange(-16, 16);
                const float HeightScale = Random.FRandRange(0.75f, 1.05f) * (bBox ? 0.48f : 1.0f);
                const FVector Scale(0.84f * Pitch / SizeCm.X, 0.71f * Spacing / SizeCm.Y, HeightScale);
                Crops->AddInstance(FTransform(FRotator(0, RowYaw + Random.FRandRange(-8, 8) + (I % 2) * 180, 0),
                    FVector(Plot.At(Along, Side), Height(Along, Side) - 4), Scale), true);
            }
        }
    };

    for (const FYardItem& Item : Yards)
    {
        const TCHAR* Name = YardMeshes[int32(Item.Kind)];
        if (auto* C = Group(VillageMesh(Name), true))
            C->AddInstance(FTransform(FRotator(0, YawOf(Item.Facing)-90, 0), FVector(Item.Centre, Item.Base)), true);
        if (FParse::Param(FCommandLine::Get(), TEXT("VillagePreview")))
            UE_LOG(LogTemp, Display, TEXT("COURTYARD_ITEM %s house %02d at %.0f %.0f"), Name, Item.House, Item.Centre.X, Item.Centre.Y);
    }
    const TCHAR* Sheds[] = { TEXT("PlankShed"), TEXT("LeanTo"), TEXT("LowShed"), TEXT("WoodShed") };
    for (int32 I = 0; I < V.Plots.Num(); ++I)
    {
        const LakeMap::FVillagePlot& Plot = V.Plots[I];
        const FVector2D F = Plot.Facing;
        const float Yaw = YawOf(F);
        auto At = [&](float Ahead, float Across) { return Plot.At(Ahead, Across); };
        const FString Name = Plot.IsShop() ? TEXT("Shop") : FString::Printf(TEXT("LogHouse%02d"), Plot.HouseVariant);
        Building(*Name, Plot.House, Yaw - 90.f, FVector(Plot.HouseScale), &Plot.PorchFoot,
            .47f, nullptr, Plot.Foundation);
        if (!Plot.IsShop() && GetNetMode() != NM_DedicatedServer)
            InstallWindows(Plot.HouseVariant, Group(VillageMesh(*Name), true));
        if (Plot.IsGardenHouse())
        {
            Garden(Plot, I);
            continue;
        }
        auto FlowerBed = [&](float Along, float Side)
        {
            const FVector2D P = At(Along, Side);
            return LakeMap::VillagePaved(P, 100)
                ? At(Plot.Front - 110, FMath::Sign(Side) * (Plot.HalfWidth - 320)) : P;
        };
        Prop(TEXT("Flowers"), FlowerBed(Plot.Front - 210, 330), Yaw, 0.85f);
        Prop(TEXT("FlowerBush"), FlowerBed(Plot.Front - 270, -455), Yaw + 12, 0.9f);
        if (Plot.IsShop())
        {
            Building(TEXT("WoodShed"), At(-620, 560), Yaw - 70, FVector(0.46f));
            Plant(TEXT("Alder_A"), At(-720, -640), 0.36f, true);
            Plant(TEXT("Shrub_B"), At(380, 640), 0.29f);
            continue;
        }

        const float W = Plot.HalfWidth;
        Garden(Plot, I);
        const int32 Kind = I % UE_ARRAY_COUNT(Sheds);
        if (!Yards.ContainsByPredicate([&](const auto& Item)
            { return Item.Kind == EYard::Barn && Item.House == Plot.HouseVariant; }))
            Building(Sheds[Kind], Plot.Shed(), Yaw - 90, FVector(Kind == 3 ? 0.38f : 0.90f));
        if (I % 3 != 1 && Plot.Back > 1200)
            Prop(TEXT("Clothesline"), At(-Plot.Back + 170, -210), Yaw, 0.95f);

        FVector2D YardTree = At(Plot.Front - 425, W - 280);
        if (LakeMap::VillagePaved(YardTree, 280) || NearOutbuilding(YardTree,165))
            YardTree = At(Plot.Front - 180, W - 150);
        Plant(I % 2 ? TEXT("Birch_A") : TEXT("Alder_A"), YardTree,
            Random.FRandRange(0.31f, 0.40f), true);
        Plant(TEXT("Shrub_A"), At(Plot.Front - 275, -W + 135), 0.31f);
        Plant(TEXT("Shrub_B"), At(-Plot.Back + 105, -W + 105), 0.23f);
        for (float Along = 20; Along < Plot.Front - 360; Along += 300)
        {
            const float Side = (I % 2 ? -1 : 1) * (W - 140);
            Prop(TEXT("Flowers"), At(Along, Side), Yaw + Random.FRandRange(-30, 30), 0.54f);
        }
    }

    for (const LakeVillageFences::FSpan& Span : LakeVillageFences::Layout())
    {
        FVector2D House;
        if (!LakeVillageFences::Style(Span, House))
            Fence(Span.bStreetSide ? TEXT("Fence") : TEXT("RailFence"), Span.Start, Span.End);
    }
    LakeVillageFences::BuildTimberFences(*this);

    // Irregular verge planting stays away from junctions, gates, and the fenced lots.
    TArray<FVector2D> VergePlants;
    for (const LakeMap::FVillagePath& Path : V.Paths)
    {
        if (!Path.bRoad) continue;
        for (int32 I = 5; I + 5 < Path.Line.Num(); I += 6)
        {
            const FVector2D Direction = (Path.Line[I + 1] - Path.Line[I - 1]).GetSafeNormal();
            const FVector2D Across(-Direction.Y, Direction.X);
            for (float Sign : { -1.0f, 1.0f })
            {
                if (Random.FRand() < 0.26f) continue;
                const FVector2D P = Path.Line[I] + Across * (Sign * (Path.Width * 0.5f + Random.FRandRange(145, 310)));
                if (P.X < -3800 || P.Y > 18800 || LakeMap::VillageYard(P, 155)
                    || LakeMap::VillagePaved(P, 90) || LakeVillageFences::IsNear(P, 155)
                    || LakeMap::ShoreDistance(P.X, P.Y) > -550) continue;
                if (VergePlants.ContainsByPredicate([&P](const FVector2D& Other) { return FVector2D::DistSquared(P, Other) < FMath::Square(405.0f); }))
                    continue;
                VergePlants.Add(P);
                if (Random.FRand() < 0.22f && !LakeMap::VillageYard(P, 380) && !LakeMap::VillagePaved(P, 215)
                    && !LakeVillageFences::IsNear(P, 240))
                    Plant(TEXT("Birch_B"), P, Random.FRandRange(0.27f, 0.40f), true);
                Prop(TEXT("Flowers"), P + Across * (Sign * 55), Random.FRandRange(0, 360), 0.42f);
            }
        }
    }
    Plant(TEXT("Birch_A"), { 9510, 6670 }, 0.49f, true);
    Plant(TEXT("Birch_B"), { 9900, 6900 }, 0.39f, true);
    Plant(TEXT("Shrub_A"), { 9100, 6510 }, 0.41f);
    Plant(TEXT("Shrub_B"), { 9290, 6350 }, 0.34f);

    Building(TEXT("WoodShed"), FVector2D(-8500, 15650), -25, FVector(1));

    // A few rocks and reeds away from the pier approach and casting lanes.
    const FVector2D ShoreSamples[] = { { 7300, 2700 }, { 6200, 3100 }, { 1400, 2800 },
        { -1500, 3950 }, { -4000, 6250 }, { -6000, 9800 }, { -9200, 13600 }, { -13800, 13400 } };
    for (int32 I = 0; I < UE_ARRAY_COUNT(ShoreSamples); ++I)
    {
        const LakeMap::FShorePoint Shore = LakeMap::NearestShore(ShoreSamples[I]);
        const FVector2D Bank = Shore.Location + Shore.Outward * (130.0f + 35.0f * (I % 3));
        if (LakeMap::IsWater(Bank.X, Bank.Y) || LakeMap::SpotAmount(Bank) > 0.20f) continue;
        const float Yaw = Random.FRandRange(0, 360);
        Prop(I % 2 ? TEXT("FlatRock") : TEXT("Boulders"), Bank, Yaw, 0.66f + 0.15f * (I % 3), true);
        Prop(TEXT("Reeds"), Shore.Location + Shore.Outward * 45, Yaw + 90, 0.94f);
        if (I % 3 == 0) Prop(TEXT("Branch"), Bank + Shore.Outward * 140, Yaw, 0.85f);
        const FVector2D Water = Shore.Location - Shore.Outward * 130.0f;
        if (LakeMap::IsWater(Water.X, Water.Y) && LakeMap::Depth(Water.X, Water.Y) < 85.0f)
            if (auto* Lilies = Group(VillageMesh(TEXT("Lilies")), false))
                Lilies->AddInstance(FTransform(FRotator(0, Yaw, 0), FVector(Water, LakeMap::SurfaceZ + 1.0f), FVector(0.68f)), true);
    }

    // ---------------- Village greenery ----------------
    // A dense second pass over the bare lawns: hedges along the fences, shrubs under the windows,
    // grass around the sheds and beds, a thicker road verge, willows and reeds on the bank, and
    // lone trees and flower patches on the open lawns.
    int32 Greenery = 0;
    auto PutPlant = [&](const TCHAR* Path, const FVector2D& P, float Scale, bool bCollision, float Sink)
    {
        if (auto* C = Group(Path, bCollision))
        {
            C->AddInstance(FTransform(FRotator(0, Random.FRandRange(0, 360), 0), FVector(P, Ground(P) - Sink),
                FVector(Scale)), true);
            ++Greenery;
        }
    };
    auto ShorePlant = [&PutPlant](const TCHAR* Name, const FVector2D& P, float Scale)
    {
        const FString Path = FString::Printf(TEXT("/Game/Plants/Shore/SM_%s.SM_%s"), Name, Name);
        PutPlant(*Path, P, Scale, false, 4.0f);
    };
    auto WildPlant = [&PutPlant](const TCHAR* Name, const FVector2D& P, float Scale)
    {
        const FString Path = FString::Printf(TEXT("/Game/Plants/SM_%s.SM_%s"), Name, Name);
        PutPlant(*Path, P, Scale, false, 4.0f);
    };
    auto TreePlant = [&](const TCHAR* Path, const FVector2D& P, float Scale)
    {
        PutPlant(Path, P, Scale, true, 12.0f);
    };
    auto Bush = [&](const FVector2D& P, float Scale)
    {
        if (Plant(Random.FRand() < 0.5f ? TEXT("Shrub_A") : TEXT("Shrub_B"), P, Scale, false)) ++Greenery;
    };
    auto NearWalls = [&V](const FVector2D& P, float Margin)
    {
        for (const LakeMap::FVillagePlot& Plot : V.Plots)
        {
            const FVector2D L = Plot.Local(P);
            if (FMath::Abs(L.X) < Plot.HouseHalfSize.X + Margin
                && FMath::Abs(L.Y) < Plot.HouseHalfSize.Y + Margin) return true;
        }
        return false;
    };
    auto InBed = [&V](const FVector2D& P)
    {
        for (const LakeMap::FVillagePlot& Plot : V.Plots)
            if (Plot.Garden().ExpandBy(35).IsInside(Plot.Local(P))) return true;
        return false;
    };
    auto Free = [&](const FVector2D& P, float PathMargin, float WallMargin)
    {
        return !NearOutbuilding(P, WallMargin) && !LakeMap::IsWater(P.X, P.Y) && !LakeMap::VillagePaved(P, PathMargin)
            && !NearWalls(P, WallMargin) && !InBed(P) && LakeMap::ShoreDistance(P.X, P.Y) < -60;
    };
    auto Flower = [&](const FVector2D& P, float Scale)
    {
        if (Random.FRand() < 0.55f)
            WildPlant(TEXT("Meadow_Flowers"), P, Scale * Random.FRandRange(0.9f, 1.3f));
        else
            ShorePlant(TEXT("Flowers_A"), P, Scale * Random.FRandRange(0.8f, 1.2f));
    };

    // 1. Hedge along every fence: shrubs, tall grass and flowers in the yard, weeds on the street side.
    for (const LakeVillageFences::FSpan& Span : LakeVillageFences::Layout())
    {
        const FVector2D Dir = (Span.End - Span.Start).GetSafeNormal();
        const FVector2D Side(-Dir.Y, Dir.X);
        const int32 Steps = FMath::Max(1, FMath::FloorToInt(FVector2D::Distance(Span.Start, Span.End) / 70.0f));
        for (int32 I = 0; I < Steps; ++I)
        {
            const FVector2D P = FMath::Lerp(Span.Start, Span.End, (I + 0.5f) / Steps);
            for (const float Sign : { -1.0f, 1.0f })
            {
                const FVector2D Q = P + Side * (Sign * Random.FRandRange(45, 150));
                const bool bYard = LakeMap::VillageYard(Q, 0);
                if (!Free(Q, bYard ? 20 : 80, 60)) continue;
                if (bYard)
                {
                    if (Random.FRand() < 0.85f) Bush(Q, Random.FRandRange(0.5f, 0.85f));
                    if (Random.FRand() < 0.72f) WildPlant(TEXT("Grass_Tall"), Q + Side * Sign * 40,
                        Random.FRandRange(0.55f, 0.95f));
                    if (Random.FRand() < 0.34f) WildPlant(TEXT("Grass_Waist"), Q - Side * Sign * 35,
                        Random.FRandRange(0.5f, 0.8f));
                    if (Random.FRand() < 0.40f) Flower(Q + Side * Sign * 65, 0.5f);
                }
                else
                {
                    if (Random.FRand() < 0.62f) WildPlant(TEXT("Grass_Waist"), Q, Random.FRandRange(0.55f, 0.9f));
                    if (Random.FRand() < 0.45f) ShorePlant(TEXT("Sedge_B"), Q, Random.FRandRange(0.45f, 0.8f));
                    if (Random.FRand() < 0.50f) Flower(Q, Random.FRandRange(0.4f, 0.6f));
                    if (Random.FRand() < 0.18f) Bush(Q, Random.FRandRange(0.3f, 0.45f));
                }
            }
        }
    }

    // 2. Yards: a second tree, bushes under the windows, flowers by the facade, grass behind the shed.
    for (int32 I = 0; I < V.Plots.Num(); ++I)
    {
        const LakeMap::FVillagePlot& Plot = V.Plots[I];
        const float W = Plot.HalfWidth;
        const FVector2D TreeSpots[] = { Plot.At(-Plot.Back + 330, W - 270), Plot.At(-Plot.Back + 360, -W + 260),
            Plot.At(Plot.Front - 560, W - 310), Plot.At(Plot.Front - 560, -W + 310) };
        int32 YardTrees = 0;
        for (const FVector2D& P : TreeSpots)
        {
            if (YardTrees >= 2) break;
            if (!Free(P, 240, 260) || !LakeMap::VillageYard(P, 0)) continue;
            if (Random.FRand() < 0.30f) continue;
            const TCHAR* Names[] = { TEXT("Birch_A"), TEXT("Birch_B"), TEXT("Alder_A"), TEXT("Spruce_A") };
            if (Plant(Names[Random.RandRange(0, UE_ARRAY_COUNT(Names) - 1)], P,
                Random.FRandRange(0.28f, 0.40f), true)) ++Greenery;
            ++YardTrees;
        }
        for (const float Sign : { -1.0f, 1.0f })
        {
            const FVector2D UnderWindow = Plot.At(Plot.Front - Random.FRandRange(130, 220),
                Sign * (W - Random.FRandRange(330, 480)));
            if (Free(UnderWindow, 70, 55))
            {
                if (Random.FRand() < 0.85f) Bush(UnderWindow, Random.FRandRange(0.28f, 0.42f));
                if (Random.FRand() < 0.55f) Flower(UnderWindow + Plot.Across() * Sign * 55, 0.45f);
            }
            const FVector2D Facade = Plot.At(Plot.Front - Random.FRandRange(220, 320),
                Sign * (W - Random.FRandRange(150, 300)));
            if (Free(Facade, 55, 70))
            {
                if (Random.FRand() < 0.75f) Flower(Facade, Random.FRandRange(0.45f, 0.62f));
                if (Random.FRand() < 0.30f) WildPlant(TEXT("Meadowsweet"), Facade, 0.5f);
            }
            const FVector2D Back = Plot.At(-Plot.Back + Random.FRandRange(90, 260),
                Sign * (W - Random.FRandRange(150, 320)));
            if (Free(Back, 70, 70))
            {
                if (Random.FRand() < 0.7f) WildPlant(TEXT("Grass_Tall"), Back, Random.FRandRange(0.5f, 0.8f));
                if (Random.FRand() < 0.30f) Bush(Back, Random.FRandRange(0.22f, 0.34f));
            }
        }
    }

            // 2b. The lawns themselves: clumps of grass and wildflowers in every yard, so no bare green
    // carpet is left between the paths.
    for (const LakeMap::FVillagePlot& Plot : V.Plots)
    {
        for (float Along = -Plot.Back - 40; Along < Plot.Front + 40; Along += 100.0f)
        {
            for (float Side = -Plot.HalfWidth; Side < Plot.HalfWidth; Side += 100.0f)
            {
                const FVector2D P = Plot.At(Along + Random.FRandRange(-55, 55), Side + Random.FRandRange(-55, 55));
                if (!LakeMap::VillageYard(P, -60)) continue;
                if (!Free(P, 35, 95) || Random.FRand() < 0.12f) continue;
                const float Roll = Random.FRand();
                if (Roll < 0.58f)
                    ShorePlant(Random.FRand() < 0.5f ? TEXT("Lawn_A") : TEXT("Lawn_B"), P,
                        Random.FRandRange(1.0f, 1.8f));
                else if (Roll < 0.80f)
                    WildPlant(Random.FRand() < 0.5f ? TEXT("Grass_Short") : TEXT("Grass_Tall"), P,
                        Random.FRandRange(0.55f, 0.95f));
                else if (Roll < 0.92f)
                    Flower(P, Random.FRandRange(0.45f, 0.7f));
                else
                    WildPlant(TEXT("Meadow_Flowers"), P, Random.FRandRange(0.5f, 0.7f));
            }
        }
    }

    // 3. Garden beds: flowers and tall grass along the edges, a bush at the far corner.
            for (int32 I = 0; I < V.Plots.Num(); ++I)
            {
                const LakeMap::FVillagePlot& Plot = V.Plots[I];
                if (Plot.IsShop()) continue;
                const FBox2D Bed = Plot.Garden();
                const float AcrossEdge[] = { Bed.Min.Y - 48.0f, Bed.Max.Y + 48.0f };
                for (const float Side : AcrossEdge)
                {
                    for (float Along = Bed.Min.X + 60; Along < Bed.Max.X - 40; Along += 85.0f)
                    {
                        const FVector2D P = Plot.At(Along + Random.FRandRange(-22, 22),
                            Side + Random.FRandRange(-18, 18));
                        if (!Free(P, 55, 70)) continue;
                        if (Random.FRand() < 0.30f) continue;
                        Flower(P, Random.FRandRange(0.40f, 0.58f));
                        if (Random.FRand() < 0.35f) WildPlant(TEXT("Grass_Waist"), P, 0.55f);
                    }
                }
                for (float Side = Bed.Min.Y + 80; Side < Bed.Max.Y - 60; Side += 110.0f)
                {
                    const FVector2D P = Plot.At(Bed.Max.X + Random.FRandRange(35, 80), Side);
                    if (!Free(P, 55, 70)) continue;
                    if (Random.FRand() < 0.55f) Flower(P, 0.45f);
                }
            }

    // 4. Road verges: a thick band of grass and wildflowers at the very edge, and a second row
    // further out, with bushes by the fences.
    for (const LakeMap::FVillagePath& Path : V.Paths)
    {
        if (!Path.bRoad) continue;
        for (int32 I = 1; I + 1 < Path.Line.Num(); ++I)
        {
            const FVector2D Direction = (Path.Line[I + 1] - Path.Line[I - 1]).GetSafeNormal();
            const FVector2D Across(-Direction.Y, Direction.X);
            for (const float Sign : { -1.0f, 1.0f })
            {
                const FVector2D Edge = Path.Line[I] + Across * (Sign * (Path.Width * 0.5f + Random.FRandRange(20, 150)));
                if (Free(Edge, 20, 70) && Random.FRand() > 0.10f)
                {
                    const float Roll = Random.FRand();
                    if (Roll < 0.30f) ShorePlant(TEXT("Lawn_A"), Edge, Random.FRandRange(1.0f, 1.6f));
                    else if (Roll < 0.62f) WildPlant(TEXT("Grass_Tall"), Edge, Random.FRandRange(0.75f, 1.15f));
                    else if (Roll < 0.84f) Flower(Edge, Random.FRandRange(0.5f, 0.75f));
                    else ShorePlant(TEXT("Sedge_A"), Edge, Random.FRandRange(0.6f, 0.9f));
                }
                const FVector2D Outer = Path.Line[I] + Across * (Sign * (Path.Width * 0.5f + Random.FRandRange(220, 520)));
                if (Free(Outer, 55, 90) && Random.FRand() < 0.55f)
                {
                    if (Random.FRand() < 0.55f) WildPlant(TEXT("Grass_Waist"), Outer, Random.FRandRange(0.5f, 0.85f));
                    else Flower(Outer, Random.FRandRange(0.4f, 0.6f));
                }
            }
        }
    }

    // 5. The village bank: willows over the water and reed clumps between the pier and the shop.
    FVector2D BoundsMin(TNumericLimits<float>::Max(), TNumericLimits<float>::Max());
    FVector2D BoundsMax(-TNumericLimits<float>::Max(), -TNumericLimits<float>::Max());
    for (const LakeMap::FVillagePlot& Plot : V.Plots)
    {
        BoundsMin.X = FMath::Min(BoundsMin.X, Plot.House.X);
        BoundsMin.Y = FMath::Min(BoundsMin.Y, Plot.House.Y);
        BoundsMax.X = FMath::Max(BoundsMax.X, Plot.House.X);
        BoundsMax.Y = FMath::Max(BoundsMax.Y, Plot.House.Y);
    }
    const LakeMap::FPier& BankPier = LakeMap::Pier();
    TArray<FVector2D> BankPoints;
    for (float X = BoundsMin.X - 3000; X <= BoundsMax.X + 3000; X += 450)
    {
        for (float Y = BoundsMin.Y - 3000; Y <= BoundsMax.Y + 3000; Y += 450)
        {
            const FVector2D Probe(X, Y);
            const LakeMap::FShorePoint Shore = LakeMap::NearestShore(Probe);
            if (FVector2D::Distance(Shore.Location, Probe) > 2400) continue;
            if (LakeMap::VillagePaved(Shore.Location, 260) || LakeMap::VillageYard(Shore.Location, 220)) continue;
            if (FVector2D::Distance(Shore.Location, BankPier.Root) < 700) continue;
            if (BankPoints.ContainsByPredicate([&Shore](const FVector2D& Other)
                { return FVector2D::DistSquared(Other, Shore.Location) < FMath::Square(430.0f); })) continue;
            BankPoints.Add(Shore.Location);
        }
    }
    int32 Willows = 0;
    for (const FVector2D& Bank : BankPoints)
    {
        const LakeMap::FShorePoint Shore = LakeMap::NearestShore(Bank);
        const FVector2D Shallow = Shore.Location - Shore.Outward * Random.FRandRange(5, 70);
        if (LakeMap::IsWater(Shallow.X, Shallow.Y) && LakeMap::Depth(Shallow.X, Shallow.Y) < 60.0f
            && LakeMap::SpotAmount(Shallow) < 0.20f && !LakeMap::VillagePaved(Shallow, 140))
        {
            if (Random.FRand() < 0.92f) ShorePlant(TEXT("Reed_A"), Shallow, Random.FRandRange(0.7f, 1.1f));
            if (Random.FRand() < 0.55f) ShorePlant(TEXT("Reed_B"), Shallow + Shore.Outward * 30, Random.FRandRange(0.55f, 0.9f));
            if (Random.FRand() < 0.7f) ShorePlant(TEXT("Bulrush"), Shallow, Random.FRandRange(0.6f, 1.0f));
            if (Random.FRand() < 0.7f) ShorePlant(TEXT("Sedge_B"), Shallow, Random.FRandRange(0.55f, 0.9f));
        }
        if (Willows < 14 && Random.FRand() < 0.45f)
        {
            const FVector2D Spot = Shore.Location + Shore.Outward * Random.FRandRange(210, 620);
            if (Free(Spot, 260, 320) && LakeMap::ShoreDistance(Spot.X, Spot.Y) < -180)
            {
                TreePlant(TEXT("/Game/Plants/Trees/SM_Willow.SM_Willow"), Spot, Random.FRandRange(0.34f, 0.52f));
                ++Willows;
            }
        }
    }

    // 6. Open lawns: a few lone trees and patches of flowers and grass, kept clear of the paths and yards.
    for (float X = BoundsMin.X - 1200; X <= BoundsMax.X + 1200; X += 900)
    {
        for (float Y = BoundsMin.Y - 1200; Y <= BoundsMax.Y + 1200; Y += 900)
        {
            const FVector2D P(X + Random.FRandRange(-450, 450), Y + Random.FRandRange(-450, 450));
            if (!Free(P, 320, 320) || LakeMap::VillageYard(P, 120)) continue;
            if (LakeMap::ShoreDistance(P.X, P.Y) > -750 || LakeVillageFences::IsNear(P, 250)) continue;
            const float Roll = Random.FRand();
            if (Roll < 0.12f)
            {
                const TCHAR* Names[] = { TEXT("Birch_A"), TEXT("Birch_B"), TEXT("Alder_A") };
                if (Plant(Names[Random.RandRange(0, UE_ARRAY_COUNT(Names) - 1)], P,
                    Random.FRandRange(0.30f, 0.42f), true)) ++Greenery;
            }
            else if (Roll < 0.60f)
            {
                for (int32 K = 0; K < 6; ++K)
                    Flower(P + FVector2D(Random.FRandRange(-170, 170), Random.FRandRange(-170, 170)), 0.42f);
            }
            else if (Roll < 0.90f)
            {
                WildPlant(TEXT("Grass_Tall"), P, Random.FRandRange(0.55f, 0.9f));
                if (Random.FRand() < 0.5f) WildPlant(TEXT("Grass_Short"), P + FVector2D(Random.FRandRange(-90, 90), Random.FRandRange(-90, 90)), Random.FRandRange(0.55f, 0.9f));
                if (Random.FRand() < 0.4f) WildPlant(TEXT("Meadowsweet"), P, 0.5f);
            }
            else
            {
                for (int32 K = 0; K < 4; ++K)
                    ShorePlant(Random.FRand() < 0.5f ? TEXT("Lawn_A") : TEXT("Lawn_B"),
                        P + FVector2D(Random.FRandRange(-220, 220), Random.FRandRange(-220, 220)),
                        Random.FRandRange(1.1f, 1.9f));
            }
        }
    }
    // 6b. The common land between the yards: mown grass patches, wildflowers and the odd roadside
    // weed, so the lawns between the fences do not read as a flat green carpet.
    for (float X = BoundsMin.X - 2600; X <= BoundsMax.X + 2600; X += 190)
    {
        for (float Y = BoundsMin.Y - 2600; Y <= BoundsMax.Y + 2600; Y += 190)
        {
            const FVector2D P(X + Random.FRandRange(-90, 90), Y + Random.FRandRange(-90, 90));
            if (LakeMap::VillageYard(P, -60)) continue;
            if (!Free(P, 45, 110)) continue;
            if (Random.FRand() < 0.22f) continue;
            const float Roll = Random.FRand();
            if (Roll < 0.55f)
                ShorePlant(Random.FRand() < 0.5f ? TEXT("Lawn_A") : TEXT("Lawn_B"), P,
                    Random.FRandRange(1.2f, 2.2f));
            else if (Roll < 0.82f)
                WildPlant(Random.FRand() < 0.5f ? TEXT("Grass_Tall") : TEXT("Grass_Waist"), P,
                    Random.FRandRange(0.55f, 0.95f));
            else if (Roll < 0.95f)
                Flower(P, Random.FRandRange(0.45f, 0.65f));
            else
                ShorePlant(TEXT("Sedge_A"), P, Random.FRandRange(0.55f, 0.8f));
        }
    }

    for (int32 Attempt = 0; Attempt < 6; ++Attempt)
    {
        const FVector2D Spot(Random.FRandRange(BoundsMin.X, BoundsMax.X), Random.FRandRange(BoundsMin.Y, BoundsMax.Y));
        if (!Free(Spot, 380, 380) || LakeMap::VillageYard(Spot, 200)) continue;
        TreePlant(TEXT("/Game/Plants/Trees/SM_Oak.SM_Oak"), Spot, 0.40f);
        break;
    }

    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE %d village plots, %d paths"), V.Plots.Num(), V.Paths.Num());
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE greenery %d plants, %d bank points, %d willows"),
        Greenery, BankPoints.Num(), Willows);
}

#if !UE_BUILD_SHIPPING
void ALakeVillage::RunPreview()
{
    const LakeMap::FVillage& V = LakeMap::Village();
    // The game mode creates the weather actor after the environment and village.
    FTimerHandle Light;
    GetWorldTimerManager().SetTimer(Light, [this]
    {
        if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
        {
            FLakeWeatherState State;
            State.Cloud = 0.30f; State.Fog = 0; State.Rain = 0; State.Wind = 0.12f; State.WindYaw = 40;
            if (FParse::Param(FCommandLine::Get(), TEXT("VillageRoadRain")))
            {
                State.Cloud = 1;
                State.Rain = .9f;
                State.Wind = .4f;
            }
            Weather->SetWeatherNow(State);
            Weather->SetHours(11.0f);
        }
    }, 1.0f, false);
    // Local inspection only. Leave the regular lakeside spawn and multiplayer starts alone.
    const bool bLogHouseShots = FParse::Param(FCommandLine::Get(), TEXT("LogHousePreview"));
    const bool bWillowWalk = FParse::Param(FCommandLine::Get(), TEXT("WillowWalk"));
    const bool bVeranda = FParse::Param(FCommandLine::Get(), TEXT("VerandaHouse"));
    const bool bHip = FParse::Param(FCommandLine::Get(), TEXT("HipHouse"));
    const bool bGarden = FParse::Param(FCommandLine::Get(), TEXT("GardenHouse"));
    const int32 HouseIndex = bGarden ? 14 : bHip ? 10 : bVeranda ? 1 : 0;
    if ((bWillowWalk || bLogHouseShots || FParse::Param(FCommandLine::Get(), TEXT("LogHouseWalk")))
        && GetNetMode() == NM_Standalone)
    {
        FTimerHandle Walk;
        GetWorldTimerManager().SetTimer(Walk, [this, bLogHouseShots, HouseIndex, bWillowWalk]
        {
            APlayerController* PC = GetWorld()->GetFirstPlayerController();
            APawn* Fisher = PC ? PC->GetPawn() : nullptr;
            if (!Fisher) return;
            if (bLogHouseShots)
            {
                // The rod case is a separate actor. Move the player and their gear
                // back together once the first-person shot has been captured.
                FTimerHandle ReturnToShore;
                GetWorldTimerManager().SetTimer(ReturnToShore,
                    [Player = TWeakObjectPtr<APawn>(Fisher), Start = Fisher->GetActorTransform()]
                    {
                        if (Player.IsValid())
                            Player->SetActorTransform(Start, false, nullptr, ETeleportType::TeleportPhysics);
                    }, 4.6f, false);
            }
            const auto& Lot = LakeMap::Village().Plots[HouseIndex];
            const auto P = bWillowWalk ? FVector2D(WillowBase) + FVector2D(110,1120) : Lot.At(Lot.Front - 90, 0);
            float Radius, HalfHeight;
            Fisher->GetSimpleCollisionCylinder(Radius, HalfHeight);
            const float Yaw = YawOf(bWillowWalk ? FVector2D(WillowBase) + FVector2D(-150,-48) - P : -Lot.Facing);
            Fisher->SetActorLocationAndRotation(FVector(P, Ground(P) + HalfHeight + 15),
                FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(7, Yaw, 0));
            UE_LOG(LogTemp, Display, TEXT("%s walk start %s"), bWillowWalk ? TEXT("LAKE_WILLOW") : TEXT("QUIET_LAKE_LOG_HOUSE"),
                *Fisher->GetActorLocation().ToString());
        }, 0.7f, false);
        if (!bLogHouseShots) return;
    }
    const auto Shot = [this](const TCHAR* File, const FVector& Eye, const FVector& Target, float Fov, float At)
    {
        FTimerHandle Position;
        GetWorldTimerManager().SetTimer(Position, [this, Eye, Target, Fov]
        {
            const FRotator View = Eye.X == Target.X && Eye.Y == Target.Y
                ? FRotator(-90, 90, 0) : (Target - Eye).Rotation();
            if (auto* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, View))
            {
                Cam->GetCameraComponent()->SetFieldOfView(Fov);
                if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
                {
                    PC->SetViewTarget(Cam);
                    if (PC->MyHUD) PC->MyHUD->bShowHUD = false;
                }
            }
        }, At, false);
        FTimerHandle Capture;
        const FString Output = FPaths::ProjectSavedDir() / File;
        GetWorldTimerManager().SetTimer(Capture, [Output]
        {
            FScreenshotRequest::RequestScreenshot(Output, false, false);
        }, At + 2.0f, false);
    };
    if (FParse::Param(FCommandLine::Get(), TEXT("MeadowPreview")))
    {
        int32 Instances = 0, Blocking = 0, Actors = 0;
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("QuietLake_VillageMeadow"))) continue;
            ++Actors;
            TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Plants(*It);
            for (const auto* Plant : Plants)
            {
                Instances += Plant->GetInstanceCount();
                if (Plant->GetCollisionEnabled() != ECollisionEnabled::NoCollision) ++Blocking;
            }
        }
        UE_LOG(LogTemp, Display, TEXT("MEADOW_CHECK actors %d instances %d collision groups %d"), Actors, Instances, Blocking);
        float At = 5;
        auto View = [&](const TCHAR* Name,FVector2D Eye,FVector2D Target,float Height,float Aim,float Fov)
        {
            Shot(Name,FVector(Eye,Ground(Eye)+Height),FVector(Target,Ground(Target)+Aim),Fov,At);
            At+=4;
        };
        View(TEXT("MeadowLane.png"),{11290,7480},{11260,10800},165,32,74);
        View(TEXT("MeadowFences.png"),{11280,7760},{11050,8370},112,32,70);
        View(TEXT("MeadowFork.png"),{10960,19650},{11100,18100},295,12,74);
        View(TEXT("MeadowStreet.png"),{5200,9900},{2300,8900},161,25,74);
        View(TEXT("MeadowFields.png"),{4620,11020},{7250,13460},186,35,78);
        View(TEXT("MeadowHill.png"),{6620,15740},{4160,15300},174,28,78);
        for (const auto& Plot : V.Plots)
        {
            if (Plot.HouseVariant==5 || Plot.HouseVariant==14)
                View(*FString::Printf(TEXT("MeadowGarden%d.png"),Plot.HouseVariant),Plot.At(1050,520),
                    Plot.House,163,152,78);
        }
        View(TEXT("MeadowDaisies.png"),{4705,3560},{4750,3725},94,50,57);
        View(TEXT("MeadowBlue.png"),{7940,3330},{7982,3520},101,51,57);
        View(TEXT("MeadowFlowers.png"),{7390,3610},{7410,3760},90,49,60);
        View(TEXT("MeadowClover.png"),{7405,3890},{7474,4015},75,28,57);
        View(TEXT("MeadowGold.png"),{3200,3780},{3340,3870},92,35,60);
        View(TEXT("MeadowOverview.png"),{5600,12000},{5610,12100},10100,0,75);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); },At+1,false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("VillageRoadPreview")))
    {
        const auto StreetView = [&](const TCHAR* Name, FVector2D Eye, FVector2D Target, float Height, float Time)
        {
            Shot(Name, FVector(Eye,Ground(Eye)+Height), FVector(Target,Ground(Target)+32), 74, Time);
        };
        const bool bRain = FParse::Param(FCommandLine::Get(), TEXT("VillageRoadRain"));
        if (!bRain)
        {
            StreetView(TEXT("VillageLane.png"), {11290,7480}, {11260,10800}, 165, 5);
            StreetView(TEXT("VillageRuts.png"), {11270,9950}, {11220,10510}, 158, 9);
            StreetView(TEXT("VillageFork.png"), {10960,19650}, {11100,18100}, 410, 13);
            StreetView(TEXT("VillageStreet.png"), {5200,9900}, {2300,8900}, 178, 17);
            StreetView(TEXT("VillageTurn.png"), {2900,7660}, {3900,6740}, 410, 21);
            StreetView(TEXT("VillageLaneTop.png"), {5900,11500}, {5920,12000}, 12100, 25);
        }
        else
        {
            // Let the existing wetness accumulator fill before inspecting reflected light in the tracks.
            FTimerHandle Clearing;
            GetWorldTimerManager().SetTimer(Clearing, [this]
            {
                if (ALakeWeather* Weather = ALakeWeather::Get(GetWorld()))
                {
                    FLakeWeatherState Fair;
                    Fair.Cloud = .30f; Fair.Fog = 0; Fair.Rain = 0; Fair.Wind = .12f; Fair.WindYaw = 40;
                    Weather->SetWeatherNow(Fair);
                    Weather->SetHours(11.0f);
                }
            }, 58.f, false);
            StreetView(TEXT("VillageLaneRain.png"), {11290,7480}, {11260,10800}, 165, 62);
            StreetView(TEXT("VillageRutsRain.png"), {11270,9950}, {11220,10510}, 158, 66);
        }
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); },
            bRain ? 70.f : 29.f, false);
        return;
    }
    const bool bWoodReview = FParse::Param(FCommandLine::Get(), TEXT("YardWoodPreview"));
    if (bWoodReview || FParse::Param(FCommandLine::Get(), TEXT("CourtyardPreview")))
    {
        float Time = 5;
        const auto Items = PlanYards(V);
        TSet<int32> SeenSheds;
        for (int32 PlotIndex = 0; PlotIndex < V.Plots.Num(); ++PlotIndex)
        {
            const auto& Lot = V.Plots[PlotIndex];
            if (Lot.IsShop()) continue;
            if (bWoodReview)
            {
                const int32 Kind = PlotIndex % 4;
                if (Lot.IsGardenHouse() || SeenSheds.Contains(Kind) ||
                    Items.ContainsByPredicate([&](const auto& Item)
                    { return Item.Kind == EYard::Barn && Item.House == Lot.HouseVariant; })) continue;
                const auto P = Lot.Shed();
                const double Range = Kind == 3 ? 331. : Kind == 1 ? 285. : 560.;
                const FVector2D Eye = P + Lot.Facing*Range + Lot.Across()*(Kind == 1 ? 415. : 155.);
                Shot(*FString::Printf(TEXT("YardShed_%d.png"),Kind+1),FVector(Eye,Ground(Eye)+190),
                    FVector(P,Ground(P)+(Kind == 3 ? 88. : 122.)),68,Time);
                Time += 3;
                SeenSheds.Add(Kind);
                continue;
            }
            const int32 No = Lot.HouseVariant;
            const float Base = Ground(Lot.PorchFoot);
            auto View = [&](const TCHAR* Angle, double Along, double Across, double Height, double TargetZ, float Fov)
            {
                const auto P = Lot.At(Along, Across);
                Shot(*FString::Printf(TEXT("Courtyard_%02d_%s.png"), No, Angle),
                    FVector(P, Base+Height), FVector(Lot.House, Base+TargetZ), Fov, Time);
                Time += 3;
            };
            const double Side = No == 8 ? 940 : (No == 2 || No == 3 || No == 12 || No == 10) ? -495 : 551;
            View(TEXT("Front"), 1330, Side, 322, 263, No == 5 || No == 10 || No == 2 ? 65 : 60);
            View(TEXT("Back"), -1340, -680, 450, 219, 64);
        }
        for (int32 Design = bWoodReview ? 0 : 1; Design <= (bWoodReview ? 7 : 6); ++Design)
        {
            const LakeVillageFences::FSpan* Best = nullptr;
            FVector2D Centre;
            double Score = 0;
            for (const auto& Span : LakeVillageFences::Layout())
            {
                FVector2D Home;
                if (LakeVillageFences::Style(Span, Home) != Design) continue;
                if (Design == 0)
                {
                    if (!Span.bStreetSide) continue;
                    const auto* Shop = V.Plots.FindByPredicate([](const auto& Plot){return Plot.IsShop();});
                    if (!Shop) continue;
                    Home = Shop->House;
                }
                if (Design == 7 && !Span.bStreetSide) continue;
                const double Len = FVector2D::Distance(Span.Start, Span.End);
                if (Len > Score) { Score = Len; Best = &Span; Centre = Home; }
            }
            if (!Best) continue;
            const FVector2D P = (Best->Start + Best->End)*.5;
            const FVector2D Dir = (Best->End - Best->Start).GetSafeNormal();
            const FVector2D Side(-Dir.Y, Dir.X);
            const FVector2D Eye = P + Side * (FVector2D::DotProduct(Side, Centre-P) > 0 ? -410. : 410.) + Dir*127;
            if (bWoodReview && Design == 7)
            {
                const FVector2D NearEye = P + (Eye-P)*.285;
                Shot(TEXT("YardGrain.png"),FVector(NearEye,Ground(NearEye)+115),FVector(P,Ground(P)+87),57,Time);
                Time += 3;
            }
            Shot(*FString::Printf(TEXT("YardFence_%d.png"), Design), FVector(Eye, Ground(Eye)+138),
                FVector(P, Ground(P)+65), 67, Time);
            Time += 3;
        }
        for (int32 Type = 0; Type < UE_ARRAY_COUNT(YardMeshes); ++Type)
        {
            const auto* Item = Items.FindByPredicate([Type](const auto& Entry) { return int32(Entry.Kind)==Type; });
            if (!Item) continue;
            const FVector2D Side(-Item->Facing.Y, Item->Facing.X);
            const double Distance = Type == 0 ? 781 : Type == 2 ? 297 : Type == 3 ? 367 : Type == 4 ? 262 : Type == 5 ? 552 : 480;
            const FVector2D Eye = Item->Centre + Distance*Item->Facing + (Type==4 ? -443. : .52*Distance)*Side;
            Shot(*FString::Printf(TEXT("YardProp_%d.png"),Type+1), FVector(Eye,Item->Base + 85 + Distance*.255),
                FVector(Item->Centre, Item->Base+(Type==0 ? 150 : Type==2 || Type==3 ? 60 : Type==5 ? 142 : 121)), Type==4 ? 68 : 57, Time);
            Time += 3;
        }
        if (!bWoodReview) Shot(TEXT("Courtyard_Overview.png"), FVector(3400,12050,29400), FVector(3400,12050,0), 69, Time);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, Time+4, false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WillowPreview")))
    {
        const FVector Base = WillowBase;
        Shot(TEXT("Willow_Lake.png"), Base + FVector(85, 1250, 304), Base + FVector(-148,-32,315), 63, 6);
        Shot(TEXT("Willow_Wind.png"), Base + FVector(85, 1250, 304), Base + FVector(-148,-32,315), 63, 9);
        Shot(TEXT("Willow_Bank.png"), Base + FVector(-285, 1300, 505), Base + FVector(-158,-30,270), 62, 13);
        Shot(TEXT("Willow_Leaves.png"), Base + FVector(75, 622, 158), Base + FVector(-139,-47,186), 67, 17);
        Shot(TEXT("Willow_Water.png"), Base + FVector(-380,-1470,300), Base + FVector(-145,-35,310), 61, 21);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 26.f, false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("TimberFencePreview")))
    {
        // The reviewed fence line is quite a way out from the nominal plot fronts.
        const FVector2D Gates[] = {{10839,16131}, {7953.5,13765}, {-3210.5,13581.5}};
        for (const auto& Lot : V.Plots)
        {
            if (!Lot.IsLogHouse() && !Lot.IsVerandaHouse() && !Lot.IsHipHouse()) continue;
            const int32 HouseNumber = Lot.IsLogHouse() ? 1 : Lot.IsVerandaHouse() ? 2 : 3;
            const FVector2D Gate = Gates[HouseNumber-1];
            const FVector2D Eye = Gate + Lot.Facing*465 + Lot.Across()*335;
            const FVector2D Close = Gate + Lot.Facing*185 - Lot.Across()*220;
            const FVector2D Boards = Gate - Lot.Across()*395;
            const float Time = 6 + 8*(HouseNumber-1);
            Shot(*FString::Printf(TEXT("Timber_House%02d.png"), HouseNumber), FVector(Eye, Ground(Eye)+176),
                FVector(Lot.House, Ground(Lot.House)+105), 76, Time);
            Shot(*FString::Printf(TEXT("Timber_Detail%02d.png"), HouseNumber), FVector(Close, Ground(Close)+134),
                FVector(Boards, Ground(Boards)+91), 62, Time+4);
        }
        FTimerHandle Check;
        GetWorldTimerManager().SetTimer(Check, [this]
        {
            int32 Samples = 0, Missing = 0, Blocked = 0;
            auto TouchesFence = [this](FVector2D P, double Radius)
            {
                TArray<FOverlapResult> Hits;
                GetWorld()->OverlapMultiByChannel(Hits, FVector(P, Ground(P)+80), FQuat::Identity,
                    ECC_Pawn, FCollisionShape::MakeCapsule(Radius, 55));
                return Hits.ContainsByPredicate([](const FOverlapResult& Hit)
                {
                    return Hit.bBlockingHit && Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("TimberFence"));
                });
            };
            for (const auto& Span : LakeVillageFences::Layout())
            {
                FVector2D House;
                if (!LakeVillageFences::Style(Span, House)) continue;
                const int32 N = FMath::CeilToInt((Span.End-Span.Start).Size()/40.);
                for (int32 I = 0; I < N; ++I)
                {
                    ++Samples;
                    if (!TouchesFence(FMath::Lerp(Span.Start,Span.End,(I+.5)/N), 5)) ++Missing;
                }
            }
            for (const auto& Path : LakeMap::Village().Paths)
                for (int32 I = 1; I < Path.Line.Num(); ++I)
                {
                    const FVector2D A = Path.Line[I-1], B = Path.Line[I];
                    const int32 N = FMath::CeilToInt((B-A).Size()/20.);
                    for (int32 J = 0; J < N; ++J)
                        if (TouchesFence(FMath::Lerp(A,B,double(J)/N), 34)) ++Blocked;
                }
            UE_LOG(LogTemp, Display, TEXT("TIMBER_FENCE samples %d missing %d paths blocked %d"), Samples, Missing, Blocked);
        }, 4.f, false);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 31.f, false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("VillageFencesPreview")))
    {
        const FVector2D Street(4950, 15800), Houses(4950, 19850);
        Shot(TEXT("Village_Fences_Top.png"), FVector(2700, 12800, 30800), FVector(2700, 12800, 0), 77, 6);
        Shot(TEXT("Village_Fences_Street.png"), FVector(Street, Ground(Street) + 780),
            FVector(Houses, Ground(Houses) + 140), 81, 10);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 15.0f, false);
        return;
    }
    const LakeMap::FPier& Pier = LakeMap::Pier();
    const auto& Shop = *V.Plots.FindByPredicate([](const LakeMap::FVillagePlot& Plot) { return Plot.IsShop(); });
    if (FParse::Param(FCommandLine::Get(), TEXT("VillageLawnPreview")))
    {
        const auto& Yard = V.Plots[1];
        const FVector2D Eye = Yard.At(-Yard.Back + 95, -25), Target = Yard.At(-680, 335);
        Shot(TEXT("VillageLawn_Ground.png"), FVector(Eye, Ground(Eye) + 165),
            FVector(Target, Ground(Target) + 70), 69, 4);
        const FVector2D RoadEye(11290, 7480), RoadTarget(11260, 10800);
        Shot(TEXT("VillageLawn_Road.png"), FVector(RoadEye, Ground(RoadEye) + 165),
            FVector(RoadTarget, Ground(RoadTarget) + 60), 71, 8);
        Shot(TEXT("VillageLawn_Overview.png"), FVector(6400, -5850, 14500), FVector(6400, 11500, 220), 67, 12);
        FTimerHandle Check;
        GetWorldTimerManager().SetTimer(Check, [this]
        {
            const auto& Village = LakeMap::Village();
            int32 Checked = 0, Blocked = 0, Wet = 0;
            for (const auto& Path : Village.Paths)
            {
                // The footpath ends on the bottom step itself.
                for (int32 I = 1; I + (Path.bRoad ? 0 : 1) < Path.Line.Num(); ++I)
                {
                    const FVector2D& P = Path.Line[I];
                    ++Checked;
                    if (LakeMap::IsWater(P.X, P.Y)) ++Wet;
                    TArray<FOverlapResult> Hits;
                    if (GetWorld()->OverlapMultiByChannel(Hits, FVector(P, Ground(P) + 94), FQuat::Identity,
                        ECC_Pawn, FCollisionShape::MakeCapsule(34, 64)))
                    {
                        ++Blocked;
                        for (const auto& Hit : Hits)
                        {
                            if (!Hit.bBlockingHit) continue;
                            const auto* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
                            UE_LOG(LogTemp, Warning, TEXT("QUIET_LAKE_LAKESIDE blocked path at %.0f %.0f by %s / %s"),
                                P.X, P.Y, *GetNameSafe(Hit.GetActor()),
                                Mesh ? *GetNameSafe(Mesh->GetStaticMesh()) : *GetNameSafe(Hit.GetComponent()));
                        }
                    }
                }
            }
            int32 Steps = 0, Props = 0;
            for (const auto& Lot : Village.Plots)
            {
                if (Lot.HouseVariant < 4 || Lot.HouseVariant > 13) continue;
                const FVector2D Out = Lot.HouseVariant == 6 ? Lot.Across() : Lot.Facing;
                for (int32 I=0; I<3; ++I)
                {
                    const FVector2D P = Lot.PorchFoot - Out * (29*I*Lot.HouseScale);
                    const double Z = Ground(Lot.PorchFoot)-2 + (I+1)*17*Lot.HouseScale;
                    FHitResult Hit;
                    if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(P,Z+9), FVector(P,Z-8), ECC_Pawn)
                        && Hit.GetActor()==this) ++Steps;
                    else UE_LOG(LogTemp, Warning, TEXT("COURTYARD_MISSING stair %d house %d"), I, Lot.HouseVariant);
                }
            }
            const auto Items = PlanYards(Village);
            for (const auto& Item : Items)
            {
                TArray<FOverlapResult> Hits;
                GetWorld()->OverlapMultiByChannel(Hits, FVector(Item.Centre,Item.Base+40), FQuat::Identity,
                    ECC_Pawn, FCollisionShape::MakeSphere(15));
                const FString Expected = FString(TEXT("SM_")) + YardMeshes[int32(Item.Kind)];
                if (Hits.ContainsByPredicate([&](const auto& Hit)
                {
                    const auto* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
                    return Hit.bBlockingHit && Mesh && GetNameSafe(Mesh->GetStaticMesh())==Expected;
                })) ++Props;
                else UE_LOG(LogTemp, Warning, TEXT("COURTYARD_MISSING %s house %d"), *Expected, Item.House);
            }
            UE_LOG(LogTemp, Display, TEXT("COURTYARD_CHECK steps %d/30 items %d/%d"), Steps, Props, Items.Num());
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE checked %d path points, %d blocked, %d underwater"),
                Checked, Blocked, Wet);
        }, 3.0f, false);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 16.0f, false);
        return;
    }
    FTimerHandle CollisionCheck;
    GetWorldTimerManager().SetTimer(CollisionCheck, [this]
    {
        const LakeMap::FPier& P = LakeMap::Pier();
        const float DeckZ = LakeMap::SurfaceZ + 85.0f;
        int32 DeckHits = 0, BuildingHits = 0;
        FHitResult Hit;
        for (float Along : { 50.0f, P.Length * 0.5f, P.Length - 50.0f })
        {
            const FVector2D XY = P.Root + P.Dir * Along;
            if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(XY, DeckZ + 8), FVector(XY, DeckZ - 8), ECC_Visibility)
                && Hit.GetComponent() && Hit.GetComponent()->GetFName() == TEXT("VillagePierWalkSurface")) ++DeckHits;
        }
        for (const LakeMap::FVillagePlot& Plot : LakeMap::Village().Plots)
        {
            const float Z = Ground(Plot.House);
            if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Plot.House, Z + 1200), FVector(Plot.House, Z + 60), ECC_Visibility)
                && Hit.GetActor() == this) ++BuildingHits;
        }
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE collision pier %d/3, buildings %d/%d"),
            DeckHits, BuildingHits, LakeMap::Village().Plots.Num());
    }, 3.0f, false);
    if (bLogHouseShots)
    {
        const auto& House = V.Plots[HouseIndex];
        const double Base = Ground(House.PorchFoot) - 2;
        FTimerHandle Steps;
        GetWorldTimerManager().SetTimer(Steps, [this, Base, HouseIndex, bVeranda, bHip]
        {
            const auto& Plot = LakeMap::Village().Plots[HouseIndex];
            const float S = Plot.HouseScale;
            int32 Hits = 0;
            const int32 Count = (bHip || bVeranda) ? 3 : 4;
            for (int32 I = 0; I < Count; ++I)
            {
                const auto P = bHip ? Plot.At((I == 2 ? 353.f : 449.4f - 29.f * I) * S, 244.f * S)
                    : bVeranda ? Plot.At((401.5f - 28.2f * I) * S, -320.7f * S)
                    : Plot.At((I == 3 ? 302.f : 419.2f - 27.6f * I) * S, (Plot.IsGardenHouse() ? -226 : 226) * S);
                FHitResult Hit;
                const double Z = Base + S * (bHip ? 21.75 * (I + 1) :
                    bVeranda ? 20.1 * (I + 1) : I == 3 ? 68.4 : 16.95 * (I + 1));
                if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(P, Z + 40), FVector(P, Z - 10), ECC_Pawn)
                    && Hit.GetActor() == this && FMath::Abs(Hit.ImpactPoint.Z - Z) < 2.0) ++Hits;
            }
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LOG_HOUSE porch floor hits %d/%d"), Hits, Count);
            if (bHip)
            {
                int32 Samples = 0;
                double Low = 1.e6, High = -1.e6;
                for (int32 I = -8; I <= 8; ++I)
                {
                    if (I >= 3 && I <= 7) continue; // Porch and stairs
                    const auto Point = Plot.At(319 * S, I * 50 * S);
                    FHitResult Hit;
                    if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Point, Base + 51), FVector(Point, Base - 90), ECC_Pawn))
                    {
                        ++Samples;
                        Low = FMath::Min(Low, Hit.ImpactPoint.Z);
                        High = FMath::Max(High, Hit.ImpactPoint.Z);
                    }
                }
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LOG_HOUSE grade hits %d/12 spread %.1f cm, exposed stone %.1f..%.1f cm"),
                    Samples, High - Low, Base + 54.8 * S - High, Base + 54.8 * S - Low);
            }
        }, 3.5f, false);
        auto View = [&](const TCHAR* File, FVector Eye, FVector Aim, float Fov, float Time)
        {
            const FVector2D P = House.At(Eye.X, Eye.Y);
            Shot(File, FVector(P, Ground(P) + Eye.Z), FVector(House.At(Aim.X, Aim.Y), Base + Aim.Z), Fov, Time);
        };
        FTimerHandle FirstPerson;
        GetWorldTimerManager().SetTimer(FirstPerson, [bVeranda, bHip, bGarden]
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() /
                (bGarden ? TEXT("House14_Walk.png") : bHip ? TEXT("HipHouse_Walk.png") :
                bVeranda ? TEXT("Veranda_Walk.png") : TEXT("LogHouse_Walk.png")), false, false);
        }, 4.0f, false);
        if (bGarden)
        {
            View(TEXT("House14_Street.png"), {1440,520,245}, {0,0,258}, 56, 5);
            View(TEXT("House14_Yard.png"), {1110,-544,175}, {65,0,246}, 68, 9);
            View(TEXT("House14_Porch.png"), {740,-306,169}, {307,-207,170}, 68, 13);
            View(TEXT("House14_Above.png"), {1390,667,1390}, {0,0,121}, 69, 17);
            View(TEXT("House14_Rear.png"), {-1010,427,187}, {-65,0,250}, 75, 21);
        }
        else if (bHip)
        {
            View(TEXT("HipHouse_Street.png"), {1570,-604,228}, {0,0,295}, 59, 5);
            View(TEXT("HipHouse_Yard.png"), {897,65,170}, {150,0,264}, 91, 9);
            View(TEXT("HipHouse_Porch.png"), {811,360,167}, {345,246,184}, 69, 13);
            View(TEXT("HipHouse_Window.png"), {580,-52,178}, {323,-111,204}, 74, 17);
            View(TEXT("HipHouse_Above.png"), {1370,-1050,1130}, {0,0,190}, 68, 21);
            View(TEXT("HipHouse_Rear.png"), {-1160,-598,210}, {-50,0,276}, 76, 25);
            View(TEXT("HipHouse_Corner.png"), {1380,-932,474}, {20,0,269}, 59, 29);
            View(TEXT("HipHouse_Roof.png"), {610,-179,655}, {148,2,468}, 56, 33);
            View(TEXT("HipHouse_Rail.png"), {597,57,157}, {388,229,133}, 63, 37);
            View(TEXT("HipHouse_Front.png"), {1120,-362,192}, {267,-12,272}, 70, 41);
            View(TEXT("HipHouse_Sash.png"), {463,-18,164}, {312,-129,201}, 73, 45);
            View(TEXT("HipHouse_Handle.png"), {373,256,177}, {316,296,172}, 59, 49);
        }
        else if (bVeranda)
        {
            View(TEXT("Veranda_Street.png"), {1500,-565,230}, {0,0,299}, 56, 5);
            View(TEXT("Veranda_Yard.png"), {1040,-315,179}, {110,0,278}, 78, 9);
            View(TEXT("Veranda_Porch.png"), {744,-454,169}, {340,-276,161}, 68, 13);
            View(TEXT("Veranda_Window.png"), {602,-34,175}, {336,110,209}, 74, 17);
            View(TEXT("Veranda_Above.png"), {1720,-286,1160}, {0,0,190}, 70, 21);
            View(TEXT("Veranda_Rear.png"), {-1280,510,215}, {-60,0,287}, 75, 25);
            View(TEXT("Veranda_Corner.png"), {1310,-845,493}, {60,0,282}, 61, 29);
        }
        else
        {
            View(TEXT("LogHouse_Street.png"), {1280,-375,185}, {0,0,260}, 65, 5);
            View(TEXT("LogHouse_Yard.png"), {810,-240,177}, {65,0,249}, 87, 9);
            View(TEXT("LogHouse_Porch.png"), {657,307,167}, {307,207,170}, 69, 13);
            View(TEXT("LogHouse_Window.png"), {537,-132,184}, {252,-205,224}, 70, 17);
            View(TEXT("LogHouse_Above.png"), {1570,855,802}, {0,0,190}, 66, 21);
            View(TEXT("LogHouse_Rear.png"), {-811,205,183}, {-70,0,241}, 83, 25);
            View(TEXT("LogHouse_Corner.png"), {1160,704,492}, {65,0,245}, 57, 29);
        }
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, bHip ? 53.0f : 33.0f, false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("VillageTexturePreview")))
    {
        const auto& Plot = V.Plots[0];
        const FVector2D Fence = Plot.At(Plot.Front, Plot.HalfWidth * 0.55f);
        const FVector2D FenceEye = Fence + Plot.Facing * 190 + Plot.Across() * 35;
        Shot(TEXT("VillageTextures_Fence.png"), FVector(FenceEye, Ground(FenceEye) + 145),
            FVector(Fence, Ground(Fence) + 95), 65, 4);
        const FVector2D Shed = Plot.Shed();
        const FVector2D ShedEye = Shed + Plot.Facing * 470 - Plot.Across() * 185;
        Shot(TEXT("VillageTextures_Shed.png"), FVector(ShedEye, Ground(ShedEye) + 170),
            FVector(Shed, Ground(Shed) + 150), 65, 8);
        const auto& House = V.Plots[WoodDetailPilotPlot];
        const FVector2D HouseEye = House.At(-120, 780);
        Shot(TEXT("VillageTextures_House.png"), FVector(HouseEye, Ground(HouseEye) + 190),
            FVector(House.House, Ground(House.House) + 215), 65, 12);
        const FVector2D RoofEye = House.At(-480, 360);
        Shot(TEXT("VillageTextures_Roof.png"), FVector(RoofEye, Ground(RoofEye) + 640),
            FVector(House.At(-60, 0), Ground(House.House) + 460), 67, 16);
        const FVector2D StreetEye = House.At(1380, -460);
        Shot(TEXT("VillageTextures_Street.png"), FVector(StreetEye, Ground(StreetEye) + 170),
            FVector(House.House, Ground(House.House) + 200), 61, 20);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 25.0f, false);
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("VillageDetails")))
    {
        auto Porch = [&Shot, &V](int32 PlotIndex, const TCHAR* File, float At, float Lateral)
        {
            const LakeMap::FVillagePlot& Plot = V.Plots[PlotIndex];
            const FVector2D Side(-Plot.Facing.Y, Plot.Facing.X);
            const FVector2D Eye = Plot.House + Plot.Facing * 770 + Side * Lateral;
            Shot(File, FVector(Eye, Ground(Eye) + 160), FVector(Plot.House, Ground(Plot.House) + 165), 74, At);
        };
        Porch(6, TEXT("LakesideVillage_PorchRepair.png"), 4, -210);
        Porch(5, TEXT("LakesideVillage_FoundationRepair.png"), 8, 465);
        Porch(0, TEXT("LakesideVillage_HouseDetail.png"), 12, -440);
        const FVector2D Shed = V.Plots[0].Shed();
        const FVector2D Eye = Shed - V.Plots[0].Facing * 400 + FVector2D(90, 210);
        Shot(TEXT("LakesideVillage_ShedDetail.png"), FVector(Eye, Ground(Eye) + 160), FVector(Shed, Ground(Shed) + 130), 65, 16);
        const LakeMap::FVillagePlot& FirstHouse = V.Plots[0];
        auto ShowFisher = [this, Facing = FirstHouse.Facing](FVector2D Point, float Time)
        {
            FTimerHandle Move;
            GetWorldTimerManager().SetTimer(Move, [this, Point, Facing]
            {
                APlayerController* PC = GetWorld()->GetFirstPlayerController();
                APawn* Fisher = PC ? PC->GetPawn() : nullptr;
                if (!Fisher) return;
                float Radius, HalfHeight;
                Fisher->GetSimpleCollisionCylinder(Radius, HalfHeight);
                FHitResult Floor;
                const float Z = Ground(Point);
                const bool bHit = GetWorld()->LineTraceSingleByChannel(Floor, FVector(Point, Z + 150),
                    FVector(Point, Z - 50), ECC_Visibility, FCollisionQueryParams(NAME_None, true, Fisher));
                Fisher->SetActorLocationAndRotation(FVector(Point, (bHit ? Floor.ImpactPoint.Z : Z) + HalfHeight + 3),
                    FRotator(0, YawOf(Facing) + 20, 0), false, nullptr, ETeleportType::TeleportPhysics);
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LAKESIDE fisher capsule %.0f cm, floor %.0f cm above grade"),
                    2 * HalfHeight, bHit ? Floor.ImpactPoint.Z - Z : 0.0);
            }, Time, false);
        };
        ShowFisher(FirstHouse.At(410, 45), 19);
        const FVector2D Street = FirstHouse.At(1250, 120);
        Shot(TEXT("LakesideVillage_FisherScale.png"), FVector(Street, Ground(Street) + 175),
            FVector(FirstHouse.House, Ground(FirstHouse.House) + 300), 72, 20);
        const FVector2D Landing = FirstHouse.At(302 * FirstHouse.HouseScale, 226 * FirstHouse.HouseScale);
        ShowFisher(Landing, 23);
        const FVector2D SideEye = FirstHouse.At(620, 600);
        Shot(TEXT("LakesideVillage_FisherDoor.png"), FVector(SideEye, Ground(SideEye) + 180),
            FVector(Landing, Ground(Landing) + 170), 58, 24);
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 28.0f, false);
        return;
    }
    Shot(TEXT("LakesideVillage_Air.png"), FVector(4200, -9100, 13400), FVector(1500, 10300, 220), 74, 4);
    Shot(TEXT("LakesideVillage_Lane.png"), FVector(4300, 8780, Ground({4300, 8780}) + 165),
        FVector(7900, 12100, Ground({7900, 12100}) + 240), 72, 8);
    const FVector2D From = Shop.House + Shop.Facing * 1080 + FVector2D(-Shop.Facing.Y, Shop.Facing.X) * 420;
    Shot(TEXT("LakesideVillage_Shop.png"), FVector(From, Ground(From) + 165),
        FVector(Shop.House, Ground(Shop.House) + 230), 69, 12);
    const FVector2D PierEye = Pier.Root + Pier.Dir * 1100 + FVector2D(-Pier.Dir.Y, Pier.Dir.X) * 480;
    Shot(TEXT("LakesideVillage_Pier.png"), FVector(PierEye, LakeMap::SurfaceZ + 255),
        FVector(Pier.Root - Pier.Dir * 490, LakeMap::SurfaceZ + 180), 71, 16);
    FTimerHandle Exit;
    GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 21.0f, false);
}
#endif
