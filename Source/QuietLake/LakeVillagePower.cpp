#include "LakeVillage.h"
#include "LakeMap.h"
#include "LakeVillageFences.h"
#include "ProceduralMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"
#endif
#include "LakeWeather.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void ALakeVillage::InstallWindows(int32 House, UHierarchicalInstancedStaticMeshComponent* Mesh)
{
    if (!Mesh || Mesh->GetNumMaterials() < 3) return;
    // The other elevations share the first log house's detail atlas.
    const int32 Atlas = (House == 2 || House == 3) ? House : 1;
    const FString Path = FString::Printf(TEXT("/Game/Village/Power/M_Window%02d.M_Window%02d"), Atlas, Atlas);
    if (auto* Detail = LoadObject<UMaterialInterface>(nullptr, *Path))
    {
        auto* Glass = UMaterialInstanceDynamic::Create(Detail, this);
        Mesh->SetMaterial(2, Glass);
        Windows.Add(House, Glass);
    }
}

namespace
{
    // Surveyed verges in world cm, as in LakeVillageFences. +X faces the road.
    // Fixed stations keep junctions, driveway gaps and the service pairs stable across clients.
    struct FStation
    {
        int32 X, Y, Yaw;
        bool bLantern = false;

        FTransform Placement() const
        {
            return FTransform(FRotator(0,Yaw,0), FVector(X,Y,LakeMap::Ground(X,Y)));
        }
    };

    constexpr FStation Stations[] = {
        // Main street, south entrance to western meadow (0–12).
        {10695,21231,-5}, {10790,18891,3,true}, {9999,16353,-30}, {8430,14558,-44},
        {7127,12321,-31,true}, {5545,10724,-52}, {4058,9707,-67,true}, {1504,9644,-105},
        {-1013,10352,-113,true}, {-3089,11566,-125}, {-4932,13049,-129},
        {-7210,14634,-119,true}, {-9692,15433,-102},
        // Outer street (13–23), back lane (24–29), link lane (30).
        {13459,17298,-129}, {13950,15085,162,true}, {12774,12898,144},
        {11612,10916,175}, {11777,8760,-173,true}, {11661,6326,165},
        {9703,4704,104}, {6998,4588,82,true}, {4878,5146,65}, {2962,6481,42}, {2056,7791,38},
        {8676,18710,-73,true}, {6325,18217,-89}, {4059,17401,-45},
        {2118,15813,-68,true}, {-431,15076,-76}, {-2957,13987,-44},
        {4176,7848,164}
    };
    constexpr FStation Kiosk{-10800,15935,-90};
    constexpr FStation Feeder{-13000,15680,-90};

    struct FRoute
    {
        int32 First, Last, StartJunction, EndJunction;
    };
    constexpr FRoute Routes[] = {
        {0,12,INDEX_NONE,INDEX_NONE}, {13,23,1,7}, {24,29,1,9}, {30,30,6,22}
    };

    // Only the mounting point scales with the building. The fittings are identical on all lots.
    // X/Y/Z in unscaled house mesh cm (the street is +Y). Z is the seat on the roof,
    // or the top of an offset bracket fixed to the boarding on front-facing gables.
    struct FService
    {
        int32 Pole;
        float X, Y, Z;
        float BracketScale = 0; // deeper eaves on the veranda
    };
    constexpr FService Services[] = {
        {8,110,140,465}, // shop
        {2,-175,110,454}, {3,-38,374,572,1.25f}, {10,180,110,463},
        {6,175,110,454}, {16,-175,110,452}, {5,175,110,479},
        {7,70,110,474}, {18,180,110,485}, {17,-175,110,458},
        {15,-78,440,565,1}, {20,73,380,503,1},
        {24,180,110,473}, {26,-175,110,458}, {9,175,110,454}
    };
    static_assert(UE_ARRAY_COUNT(Services) == LakeMap::VillageGardenHouseVariant + 1);

    FTransform Seat(const LakeMap::FVillagePlot& Plot, const FService& S)
    {
        const float Base = LakeMap::Ground(Plot.PorchFoot.X,Plot.PorchFoot.Y) - (Plot.IsShop() ? 7.f : 2.f);
        const auto XY = Plot.At(S.Y*Plot.HouseScale,-S.X*Plot.HouseScale);
        return FTransform(FVector(Plot.Facing,0).Rotation(),FVector(XY,Base+S.Z*Plot.HouseScale));
    }

    FVector Pin(const FTransform& Arm, int32 I, bool bBranch)
    {
        return Arm.TransformPosition(FVector((I-1.5)*(bBranch ? 48. : 56.), bBranch ? 12.4 : 12., bBranch ? 0. : 790.));
    }

    struct FWireMesh
    {
        TArray<FVector> Positions, Normals;
        TArray<int32> Indices;
        TArray<FVector2D> Motion;

        // A shared phase per span and a zero displacement at both ends keep each group taut.
        // UV0 feeds M_OverheadLine. The shader handles the breeze without CPU re-tessellation.
        void Connect(FVector A, FVector B, double Radius, double SagRatio, double Phase = 0.)
        {
            const FVector D = B-A;
            const double Length = D.Size2D();
            const double Sag = Length*SagRatio;
            const int32 Steps = FMath::Clamp(FMath::CeilToInt(Length/170.), 2, 24);
            constexpr int32 Sides = 5;
            const FVector Side = FVector::CrossProduct(D, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
            for (int32 K=0; K<=Steps; ++K)
            {
                const double T = double(K)/Steps;
                const double Weight = 4.*T*(1.-T);
                const FVector Centre = A+D*T-FVector::UpVector*(Sag*Weight);
                const FVector Axis = (D-FVector::UpVector*(4.*Sag*(1.-2.*T))).GetSafeNormal();
                const FVector Up = FVector::CrossProduct(Axis,Side);
                const int32 Ring = Positions.Num();
                for (int32 J=0; J<Sides; ++J)
                {
                    const double Angle = J*2.*UE_DOUBLE_PI/Sides;
                    const FVector N = Side*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
                    Positions.Add(Centre+N*Radius);
                    Normals.Add(N);
                    Motion.Emplace(Weight*FMath::Min(Length/2500.,1.),Phase);
                    if (K==0) continue;
                    const int32 L=Ring+J, R=Ring+(J+1)%Sides;
                    Indices.Append({L-Sides,L,R, L-Sides,R,R-Sides});
                }
            }
        }

        // Compare both arms in the plane perpendicular to this run. At sharp turns
        // comparing just their yaw can reverse the order of the conductors.
        void Span(const FTransform& A, const FTransform& B, bool bFromBranch=false, bool bToBranch=false)
        {
            const FVector D = B.GetLocation()-A.GetLocation();
            const FVector Normal(-D.Y,D.X,0);
            const bool bReverse = FVector::DotProduct(A.GetUnitAxis(EAxis::X),Normal)
                * FVector::DotProduct(B.GetUnitAxis(EAxis::X),Normal) < 0;
            for (int32 I=0; I<4; ++I)
                Connect(Pin(A,I,bFromBranch),Pin(B,bReverse ? 3-I : I,bToBranch),1.05,.028,D.X*.003);
        }
    };

    float HouseLight(int32 House, float Hours)
    {
        // Same local time and house number on every client. A few early risers and one night light.
        const float Evening = 19.65f + (House * 7 % 15) * .123f;
        const float Bedtime = 22.45f + (House * 11 % 15) * .245f;
        const float Morning = 4.15f + (House * 5 % 13) * .16f;
        const float H = Hours < 12.f ? Hours + 24.f : Hours;
        auto On = [](float A, float B, float T)
        {
            return FMath::SmoothStep(A, A + .035f, T) * (1.f - FMath::SmoothStep(B, B + .035f, T));
        };
        float Lit = On(Evening, Bedtime, H);
        if (House % 3 != 0) Lit += On(Morning, Morning + 1.35f, Hours);
        if (House == 7) Lit = FMath::Max(Lit, .22f * On(21, 29, H));
        return Lit;
    }
}

void ALakeVillage::UpdateLights()
{
    const auto* Weather = ALakeWeather::Get(GetWorld());
    if (!Weather) return;
    if (WireMaterial)
    {
        const FVector Gust = Weather->WindVelocity() / 1200.;
        WireMaterial->SetVectorParameterValue(TEXT("Breeze"), FLinearColor(Gust.X,Gust.Y,0,0));
    }
    const float H = Weather->Hours();
    const float Dark = 1.f - FMath::SmoothStep(.13f, .95f, Weather->Daylight());
    for (const auto& Pair : Windows)
    {
        const float Warmth = .36f + .045f * (Pair.Key % 5);
        const float Level = HouseLight(Pair.Key, H) * (.22f + .78f * Dark) * (1.15f + .53f * (Pair.Key % 4));
        Pair.Value->SetVectorParameterValue(TEXT("WindowLight"), FLinearColor(1, Warmth, Warmth*.38f) * Level);
    }
    if (LanternGlass)
        LanternGlass->SetVectorParameterValue(TEXT("WindowLight"), FLinearColor(1,.58f,.26f) * (Dark * 6.f));
    for (USpotLightComponent* Light : StreetLights)
    {
        Light->SetVisibility(Dark > .01f);
        Light->SetIntensity(Dark * 790.f);
    }
}

void ALakeVillage::BuildPowerLines()
{
    using FBatch = UHierarchicalInstancedStaticMeshComponent;
    const bool bServer = GetNetMode() == NM_DedicatedServer;
    TArray<FBatch*> Groups;
    auto Batch = [&](const TCHAR* Name, bool bSolid=false)
    {
        const FString Path = FString::Printf(TEXT("/Game/Village/Power/SM_%s.SM_%s"),Name,Name);
        auto* Mesh = LoadObject<UStaticMesh>(nullptr,*Path);
        if (!ensureMsgf(Mesh,TEXT("Missing grid mesh %s"),*Path)) return static_cast<FBatch*>(nullptr);
        auto* C = NewObject<FBatch>(this);
        C->SetupAttachment(RootComponent);
        C->SetStaticMesh(Mesh);
        C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
        C->SetCastShadow(bSolid);
        C->SetVisibleInRayTracing(bSolid);
        C->SetCullDistances(28500,33000);
        AddInstanceComponent(C);
        C->RegisterComponent();
        C->bAutoRebuildTreeOnInstanceChanges = false;
        Groups.Add(C);
        return C;
    };

    const FTransform Station = Kiosk.Placement();
    const FTransform Input = Feeder.Placement();
    if (auto* Posts = Batch(TEXT("LinePole"),true))
        for (const auto& P : Stations) Posts->AddInstance(P.Placement(),true);
    if (auto* Cabinet = Batch(TEXT("TransformerKiosk"),true)) Cabinet->AddInstance(Station,true);
    if (auto* Pole = Batch(TEXT("FeederPole"),true)) Pole->AddInstance(Input,true);
    for (auto* C : Groups)
    {
        C->bAutoRebuildTreeOnInstanceChanges=true;
        C->BuildTreeIfOutdated(true,true);
    }
    if (bServer) return;
    Groups.Reset();

    if (auto* Sound = LoadObject<USoundWave>(nullptr,TEXT("/Game/Village/Power/A_KioskHum.A_KioskHum")))
    {
        auto* Hum = NewObject<UAudioComponent>(this);
        Hum->SetupAttachment(RootComponent);
        Hum->bAutoActivate=false;
        Hum->SetSound(Sound);
        FSoundAttenuationSettings Falloff;
        Falloff.bAttenuate=true;
        Falloff.bSpatialize=true;
        Falloff.AttenuationShapeExtents=FVector(210,0,0);
        Falloff.FalloffDistance=1450;
        Hum->AdjustAttenuation(Falloff);
        Hum->SetVolumeMultiplier(.145f);
        AddInstanceComponent(Hum);
        Hum->RegisterComponent();
        Hum->SetWorldLocation(Station.TransformPosition(FVector(-48,0,155)));
        Hum->Play();
    }

    auto* Lights = Batch(TEXT("VergeLamp"));
    auto* Arms = Batch(TEXT("BranchArm"));
    auto* Taps = Batch(TEXT("ServiceTap"));
    auto* Heads = Batch(TEXT("Gooseneck"));
    auto* Stands = Batch(TEXT("GableStand"));
    auto* Seals = Batch(TEXT("RoofSeal"));
    auto* Line = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Village/Power/M_OverheadLine.M_OverheadLine"));
    if (!ensure(Lights && Arms && Taps && Heads && Stands && Seals && Line)) return;
    LanternGlass = Lights->CreateDynamicMaterialInstance(Lights->GetMaterialIndex(TEXT("Globe")));
    for (const auto& P : Stations)
    {
        if (!P.bLantern) continue;
        const FTransform Post=P.Placement();
        Lights->AddInstance(Post,true);
        auto* Lamp = NewObject<USpotLightComponent>(this);
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetWorldLocationAndRotation(Post.TransformPosition(FVector(167,0,580)),FRotator(-90,0,0));
        Lamp->SetCastShadows(false);
        Lamp->SetIntensityUnits(ELightUnits::Lumens);
        Lamp->SetIntensity(0.f);
        Lamp->SetLightColor(FLinearColor(1,.56f,.24f));
        Lamp->SetInnerConeAngle(23.f);
        Lamp->SetOuterConeAngle(60.f);
        Lamp->SetAttenuationRadius(1230.f);
        Lamp->MaxDrawDistance = 10400.f;
        Lamp->MaxDistanceFadeRange = 2200.f;
        Lamp->SetVisibility(false);
        StreetLights.Add(Lamp);
        AddInstanceComponent(Lamp);
        Lamp->RegisterComponent();
    }

    FWireMesh Wires;
    // The western feeder comes up out of the ground inside the riser on the end post.
    for (int32 I=-1; I<=1; ++I)
        Wires.Connect(Input.TransformPosition(FVector(I*78,12,799)),
                      Station.TransformPosition(FVector(I*61-83,-109,461)),1.24,.024);
    for (int32 I=0; I<4; ++I)
        Wires.Connect(Station.TransformPosition(FVector(I*61-144,164,325)),
                      Pin(Stations[12].Placement(),I,false),1.05,.019);
    // A second, lower crossarm takes the side roads without twisting the straight run.
    TMap<int32,FTransform> Branches;
    auto Branch = [&](int32 K, int32 Neighbour)
    {
        if (auto* Found=Branches.Find(K)) return *Found;
        const FTransform Post=Stations[K].Placement();
        FVector Out=Stations[Neighbour].Placement().GetLocation()-Post.GetLocation();
        Out.Z=0;
        FVector Across(-Out.Y,Out.X,0);
        if (FVector::DotProduct(Across,Post.GetUnitAxis(EAxis::X))<0) Across=-Across;
        const FTransform Arm(Across.Rotation(),Post.GetLocation()+FVector::UpVector*726.);
        Arms->AddInstance(Arm,true);
        Branches.Add(K,Arm);
        for (int32 I=0; I<4; ++I)
            Wires.Connect(Pin(Post,I,false),Pin(Arm,I,true),.82,.12);
        return Arm;
    };
    for (const auto& Route : Routes)
    {
        for (int32 K=Route.First; K<Route.Last; ++K)
            Wires.Span(Stations[K].Placement(),Stations[K+1].Placement());
        if (Route.StartJunction!=INDEX_NONE)
            Wires.Span(Branch(Route.StartJunction,Route.First),Stations[Route.First].Placement(),true);
        if (Route.EndJunction!=INDEX_NONE)
            Wires.Span(Stations[Route.Last].Placement(),Branch(Route.EndJunction,Route.Last),false,true);
    }

    for (const auto& Plot : LakeMap::Village().Plots)
    {
        if (!ensure(Plot.HouseVariant>=0 && Plot.HouseVariant<int32(UE_ARRAY_COUNT(Services)))) continue;
        const FService& S = Services[Plot.HouseVariant];
        const FTransform Base=Seat(Plot,S);
        if (S.BracketScale > 0)
        {
            FTransform Bracket=Base;
            Bracket.SetScale3D(FVector(S.BracketScale,1,1));
            Stands->AddInstance(Bracket,true);
        }
        else Seals->AddInstance(Base,true);
        const FTransform Post=Stations[S.Pole].Placement();
        const FVector Start=Post.GetLocation()+FVector::UpVector*678.;
        const FVector End=Base.GetLocation();
        const FRotator Aim(0,(End-Start).Rotation().Yaw,0);
        const FTransform Tap(Aim,Start);
        const FTransform Neck(FRotator(0,Aim.Yaw+180.,0),End);
        Heads->AddInstance(Neck,true);
        Taps->AddInstance(Tap,true);
        const FVector LocalAim = Post.InverseTransformVector(Tap.GetUnitAxis(EAxis::X));
        const int32 FirstPin = LocalAim.X > .45 ? 2 : (LocalAim.X < -.45 ? 0 : 1);
        for (int32 Side : {-1,1})
        {
            const FVector A=Tap.TransformPosition(FVector(29,Side*15.5,0));
            const FVector B=Neck.TransformPosition(FVector(21.8,-Side*15.5,72.7));
            Wires.Connect(A,B,.91,.021,S.Pole*2.43);
            const int32 Index = FirstPin + (LocalAim.Y*Side < 0 ? 1 : 0);
            const FVector Tie = Pin(Post,Index,false);
            Wires.Connect(Tie,A,.72,.08);
        }
#if !UE_BUILD_SHIPPING
        UE_LOG(LogTemp,Display,TEXT("GRID_DROP home=%d post=%d %.2fm mast=%s pole=%s"),
            Plot.HouseVariant,S.Pole,FVector::Dist2D(Start,End)*.01,*End.ToString(),*Start.ToString());
#endif
    }
    for (auto* C : Groups)
    {
        C->bAutoRebuildTreeOnInstanceChanges=true;
        C->BuildTreeIfOutdated(true,true);
    }
    auto* Lines = NewObject<UProceduralMeshComponent>(this);
    Lines->SetupAttachment(RootComponent);
    Lines->SetAbsolute(true,true,true);
    Lines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Lines->SetCastShadow(false);
    Lines->SetVisibleInRayTracing(false);
    Lines->SetCullDistance(33000);
    Lines->CreateMeshSection(0,Wires.Positions,Wires.Indices,Wires.Normals,Wires.Motion,{}, {},false);
    WireMaterial=UMaterialInstanceDynamic::Create(Line,this);
    Lines->SetMaterial(0,WireMaterial);
    AddInstanceComponent(Lines);
    Lines->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("QUIET_LAKE_POWER poles=%d junctions=%d services=%d windows=%d lamps=%d wireTriangles=%d"),
        int32(UE_ARRAY_COUNT(Stations))+1,Branches.Num(),Heads->GetInstanceCount(),Windows.Num(),StreetLights.Num(),Wires.Indices.Num()/3);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVillageGridTest, "QuietLake.World.PowerLines",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVillageGridTest::RunTest(const FString& Parameters)
{
    const auto& Village=LakeMap::Village();
    const int32 Count=UE_ARRAY_COUNT(Stations);
    TSet<int32> Network;
    for (const auto& Route : Routes)
    {
        if (Route.StartJunction!=INDEX_NONE)
            TestTrue(TEXT("Side street starts on an existing circuit"),Network.Contains(Route.StartJunction));
        if (Route.EndJunction!=INDEX_NONE)
            TestTrue(TEXT("Side street rejoins the circuit"),Network.Contains(Route.EndJunction));
        for (int32 I=Route.First; I<=Route.Last; ++I)
        {
            const FVector2D P(Stations[I].X,Stations[I].Y);
            const FString Label=FString::Printf(TEXT("Station %d"),I);
            TestFalse(Label+TEXT(" clear of paths and yards"),LakeMap::VillagePaved(P,50));
            TestFalse(Label+TEXT(" clear of fences"),LakeVillageFences::IsNear(P,55));
            TestTrue(Label+TEXT(" on verge"),Village.Paths.ContainsByPredicate([&](const auto& Road){
                return Road.bRoad && Road.DistanceTo(P,600) < Road.Width*.5f+225;
            }));
            TestFalse(Label+TEXT(" unique"),Network.Contains(I));
            Network.Add(I);
        }
    }
    TestEqual(TEXT("All street poles connected"),Network.Num(),Count);
    TestEqual(TEXT("Each building has a service"),Village.Plots.Num(),int32(UE_ARRAY_COUNT(Services)));
    for (const auto& Plot : Village.Plots)
    {
        const int32 N=Plot.HouseVariant;
        if (!TestTrue(TEXT("Valid building number"),N>=0 && N<int32(UE_ARRAY_COUNT(Services)))) continue;
        const auto& S=Services[N];
        if (!TestTrue(TEXT("Service reaches connected pole"),Network.Contains(S.Pole))) continue;
        const FVector A=Stations[S.Pole].Placement().GetLocation()+FVector::UpVector*678.;
        const FVector B=Seat(Plot,S).GetLocation()+FVector::UpVector*72.7;
        const double Distance=FVector::Dist2D(A,B);
        const FString Label=FString::Printf(TEXT("Building %02d"),N);
        TestTrue(Label+TEXT(" local drop"),Distance>500 && Distance<3100);
        double MinHeight=DBL_MAX;
        for (int32 J=0; J<=40; ++J)
        {
            const double T=J/40.;
            const FVector Point=FMath::Lerp(A,B,T);
            MinHeight=FMath::Min(MinHeight,Point.Z-LakeMap::Ground(Point.X,Point.Y)-Distance*.084*T*(1.-T));
        }
        TestTrue(Label+TEXT(" clears walking routes"),MinHeight>400.);
#if WITH_EDITOR
        // Check against actual LOD0 triangles, including the shop. Simple collision omits the eaves.
        const FString Name=Plot.IsShop() ? TEXT("SM_Shop") : FString::Printf(TEXT("SM_LogHouse%02d"),N);
        const FString Path=TEXT("/Game/Village/Lakeside/")+Name+TEXT(".")+Name;
        const auto* House=LoadObject<UStaticMesh>(nullptr,*Path);
        if (!TestTrue(Label+TEXT(" geometry"),House && House->GetRenderData() && House->GetNumLODs()>0)) continue;
        const auto& Lod=House->GetRenderData()->LODResources[0];
        const auto& VB=Lod.VertexBuffers.PositionVertexBuffer;
        const FIndexArrayView Idx=Lod.IndexBuffer.GetArrayView();
        auto Vertex=[&](int32 I){return FVector(VB.VertexPosition(Idx[I]));};
        auto Reach=[&](FVector From,FVector To)
        {
            double D=DBL_MAX;
            FVector Hit,Normal;
            for (int32 I=0; I+2<Idx.Num(); I+=3)
                if (FMath::SegmentTriangleIntersection(From,To,Vertex(I),Vertex(I+1),Vertex(I+2),Hit,Normal))
                    D=FMath::Min(D,FVector::Distance(From,Hit)*Plot.HouseScale);
            return D;
        };
        const FVector SeatPoint(S.X,S.Y,S.Z);
        if (S.BracketScale > 0)
        {
            for (double H : {88.6,161.6})
            {
                const FVector P=SeatPoint-FVector::UpVector*(H/Plot.HouseScale);
                const double Gap=Reach(P,P-FVector::RightVector*80.);
                AddInfo(FString::Printf(TEXT("%s bracket reach %.2f cm"),*Label,Gap));
                TestTrue(Label+TEXT(" mounted on gable"),Gap>=48*S.BracketScale && Gap<54.5*S.BracketScale);
            }
        }
        else
        {
            const double Gap=Reach(SeatPoint+FVector::UpVector*70,SeatPoint-FVector::UpVector*40)-70.*Plot.HouseScale;
            AddInfo(FString::Printf(TEXT("%s seal offset %.2f cm"),*Label,Gap));
            TestTrue(Label+TEXT(" seal sits on roof"),FMath::Abs(Gap)<2.);
        }
#endif
    }
    FWireMesh Check;
    Check.Span(Stations[0].Placement(),Stations[1].Placement());
    TestTrue(TEXT("Cable geometry emitted"),Check.Positions.Num()>0 && Check.Indices.Num()>0);
    for (int32 I=0; I<4; ++I)
    {
        const int32 Size=Check.Motion.Num()/4;
        TestTrue(TEXT("Wind cannot detach a span"),Check.Motion[I*Size].X==0 && Check.Motion[(I+1)*Size-1].X==0);
    }
    return true;
}
#endif
