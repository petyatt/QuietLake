#if WITH_DEV_AUTOMATION_TESTS
#include "LakeTestCommon.h"
#include "LakeBottom.h"
#include "LakeBiomes.h"
#include "LakeVillageFences.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "PhysicsEngine/BodySetup.h"

static bool VerifyLogHouse(FAutomationTestBase& Test, int32 Number);

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeFloatLaneTest, "QuietLake.World.LilyLanes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeFloatLaneTest::RunTest(const FString& Parameters)
{
    for (const auto& Spot : LakeMap::Spots())
    {
        const FVector2D Side(-Spot.Outward.Y, Spot.Outward.X);
        for (int32 D=100; D<=1500; D+=100)
            for (int32 Across : {-275,0,275})
                TestFalse(Spot.Name, LakeMap::LilyAllowed(Spot.Location - Spot.Outward*D + Side*Across));
    }
    int32 Yellow = 0, White = 0;
    for (const auto& Bed : LakeMap::LilyBeds())
    {
        const auto P = Bed.Centre;
        const float Depth = LakeMap::Depth(P.X,P.Y);
        if (Depth >= 20 && Depth <= Bed.MaxDepth+10 && LakeMap::LilyAllowed(P))
            (Bed.bYellow ? Yellow : White)++;
    }
    TestTrue(TEXT("Both species still have open shallow beds"), Yellow > 0 && White > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeVegetationTest, "QuietLake.World.ShorePlanting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeVegetationTest::RunTest(const FString& Parameters)
{
    for (const FVector2D P : {FVector2D(0,-37000),FVector2D(-60100,0),FVector2D(62000,0),FVector2D(0,41000)})
        TestTrue(TEXT("Beyond forest edge"), ULakeBiomeLibrary::PlantingMask(P.X,P.Y).X < 0
            && ULakeBiomeLibrary::BiomeAt(P.X,P.Y).IsEmpty());
    for (const FVector2D P : {FVector2D(-20000,10700), FVector2D(2000,13000), FVector2D(11000,14100)})
        TestTrue(TEXT("Meadow spans west field and village"), ULakeBiomeLibrary::PlantingMask(P.X,P.Y).Y > .75);
    TestEqual(TEXT("Banks to dress"), ULakeBiomeLibrary::FishingBanks().Num(), 19);
    for (const auto& Spot : LakeMap::Spots())
        TestTrue(Spot.Name, ULakeBiomeLibrary::PlantingMask(Spot.Location.X,Spot.Location.Y).X>20);
    const auto& Willow = LakeMap::Willows()[0];
    const auto Tip = Willow.Location + Willow.Facing*540;
    TestTrue(TEXT("Willow rooted on land and hanging over lake"),
        LakeMap::Ground(Willow.Location.X,Willow.Location.Y)>LakeMap::SurfaceZ+20 && LakeMap::Depth(Tip.X,Tip.Y)>40);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeBankAccessTest, "QuietLake.World.BankAccess",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeBankAccessTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("LakeGround is available"), LakeMap::HasBakedGround())) return false;
    const auto Spots = LakeMap::Spots();
    TestEqual(TEXT("Fishing places including pier"), Spots.Num(), 19);
    for (const auto& Spot : Spots)
    {
        if (!Spot.bBoards) continue;
        const FVector2D Feet = Spot.Location + Spot.Outward * 140;
        const float Height = LakeMap::Ground(Feet.X, Feet.Y) - LakeMap::SurfaceZ;
        const FVector2D Float = Feet - Spot.Outward * 550;
        const float Depth = LakeMap::Depth(Float.X, Float.Y);
        AddInfo(FString::Printf(TEXT("%s: stand %.0f cm, depth at 5.5 m %.0f cm"), Spot.Name, Height, Depth));
        TestTrue(FString::Printf(TEXT("%s: dry bank"), Spot.Name), Height > 5 && Height < 110);
        TestTrue(FString::Printf(TEXT("%s: pole lane"), Spot.Name),
            LakeMap::IsWater(Float.X, Float.Y) && Depth >= 55 && Depth <= 250);
    }
    const FVector Pits[] = {
        {-23600,0,860}, {-13900,-5400,680}, {-11600,9600,450},
        {-1200,-9600,720}, {10600,-1200,630}, {20600,-1900,550}
    };
    for (const FVector& Pit : Pits)
    {
        TestTrue(TEXT("Pit depth"), FMath::Abs(LakeMap::Depth(Pit.X, Pit.Y) - Pit.Z) < 2);
        float Best = TNumericLimits<float>::Max();
        for (const auto& Spot : Spots)
        {
            const FVector2D Feet = Spot.Location + Spot.Outward * (Spot.bBoards ? 140 : -1250);
            const FVector2D Cast = FVector2D(Pit) - Feet;
            if (FVector2D::DotProduct(Cast.GetSafeNormal(), -Spot.Outward) < 0.5) continue;
            const float Length = Cast.Size();
            if (Length >= Best) continue;
            bool bClear = true;
            for (float D = 400; D < Length; D += 100)
            {
                const FVector2D P = Feet + Cast * (D / Length);
                if (!LakeMap::IsWater(P.X, P.Y)) { bClear = false; break; }
            }
            if (bClear) Best = Length;
        }
        AddInfo(FString::Printf(TEXT("Pit %s: %.1f m"), *Pit.ToString(), Best / 100));
        TestTrue(TEXT("Pit within 55 m across open water"), Best <= 5500);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeLogHouseTest, "QuietLake.World.LogHouse01",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeLogHouseTest::RunTest(const FString& Parameters)
{
    return VerifyLogHouse(*this, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeVerandaTest, "QuietLake.World.LogHouse02",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeVerandaTest::RunTest(const FString& Parameters)
{
    return VerifyLogHouse(*this, 2);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeHipHouseTest, "QuietLake.World.LogHouse03",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeHipHouseTest::RunTest(const FString& Parameters)
{
    return VerifyLogHouse(*this, 3);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeGardenHouseTest, "QuietLake.World.LogHouse14",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeGardenHouseTest::RunTest(const FString& Parameters)
{
    return VerifyLogHouse(*this, 14);
}

static bool VerifyLogHouse(FAutomationTestBase& Test, int32 Number)
{
    const auto& Village = LakeMap::Village();
    const bool bHip = Number == 3, bVeranda = Number == 2;
    const bool bGarden = Number == 14;
    const int32 LotIndex = bGarden ? 14 : bHip ? 10 : bVeranda ? 1 : 0;
    const int32 Variant = bGarden ? LakeMap::VillageGardenHouseVariant : bHip ? LakeMap::VillageHipHouseVariant :
        bVeranda ? LakeMap::VillageVerandaVariant : LakeMap::VillageLogHouseVariant;
    Test.TestEqual(TEXT("Keep all existing lots"), Village.Plots.Num(), 15);
    if (!Test.TestTrue(TEXT("Correct plot"), Village.Plots.IsValidIndex(LotIndex) &&
        Village.Plots[LotIndex].HouseVariant == Variant)) return false;
    Test.TestEqual(TEXT("Only one replacement"), Village.Plots.FilterByPredicate(
        [Variant](const auto& Lot) { return Lot.HouseVariant == Variant; }).Num(), 1);
    const auto& Plot = Village.Plots[LotIndex];
    if (bHip)
    {
        const float Grade = LakeMap::Ground(Plot.House.X, Plot.House.Y);
        for (int32 I = -10; I <= 10; ++I)
            for (float Sign : {-1.f, 1.f})
                for (const auto& P : {Plot.At(Sign * 302 * Plot.HouseScale, I * 42.3 * Plot.HouseScale),
                                      Plot.At(I * 30.2 * Plot.HouseScale, Sign * 423 * Plot.HouseScale)})
                    Test.TestTrue(TEXT("Level grade at the stone foundation"), FMath::Abs(LakeMap::Ground(P.X,P.Y) - Grade) < 3.f);
        const float Rise = Grade - LakeMap::Ground(Plot.PorchFoot.X, Plot.PorchFoot.Y);
        Test.TestTrue(TEXT("Grade eases down to the lowest tread"), Rise > 10 && Rise < 20);
    }
    const auto Foot = bHip ? Plot.At(449.4 * Plot.HouseScale, 244 * Plot.HouseScale)
        : bVeranda ? Plot.At(401.5 * Plot.HouseScale, -320.7 * Plot.HouseScale)
        : Plot.At(419 * Plot.HouseScale, (bGarden ? -226 : 226) * Plot.HouseScale);
    Test.TestTrue(TEXT("Access path ends on the lowest tread"), Village.Paths.ContainsByPredicate(
        [Foot](const auto& Path) { return !Path.bRoad && !Path.Line.IsEmpty() && Path.Line.Last().Equals(Foot, 1.); }));
    const FString Asset = FString::Printf(TEXT("/Game/Village/Lakeside/SM_LogHouse%02d.SM_LogHouse%02d"), Number, Number);
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Asset);
    if (!Test.TestNotNull(TEXT("Log house mesh"), Mesh)) return false;
    Test.TestTrue(TEXT("Simple collision for walls, roof and steps"), Mesh->GetBodySetup()
        && Mesh->GetBodySetup()->AggGeom.ConvexElems.Num() == 12);
    const auto* Render = Mesh->GetRenderData();
    if (!Test.TestTrue(TEXT("Four render LODs"), Render && Render->LODResources.Num() == 4)) return false;
    int32 Previous = 100000;
    for (const auto& Resource : Render->LODResources)
    {
        const int32 Tris = Resource.GetNumTriangles();
        Test.AddInfo(FString::Printf(TEXT("%s %d triangles, %d UVs, %d sections"), *Mesh->GetName(), Tris,
            Resource.GetNumTexCoords(), Resource.Sections.Num()));
        Test.TestTrue(TEXT("Progressively lighter geometry"), Tris > 0 && Tris < Previous);
        Test.TestEqual(TEXT("Metric UV, colour and tile streams"), Resource.GetNumTexCoords(), 3);
        Test.TestEqual(TEXT("Three atlas sections"), Resource.Sections.Num(), 3);
        Previous = Tris;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeVillageHousesTest, "QuietLake.World.LogHouseCollection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeVillageHousesTest::RunTest(const FString& Parameters)
{
    const auto& Village = LakeMap::Village();
    TSet<int32> Houses;
    for (const auto& Lot : Village.Plots)
    {
        if (Lot.IsShop()) continue;
        const int32 No = Lot.HouseVariant;
        Houses.Add(No);
        const FString Name = FString::Printf(TEXT("SM_LogHouse%02d"), No);
        const FString Path = TEXT("/Game/Village/Lakeside/") + Name + TEXT(".") + Name;
        const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
        if (!TestNotNull(Name, Mesh)) return false;
        TestTrue(Name + TEXT(" has solid walls and steps"), Mesh->GetBodySetup() &&
            Mesh->GetBodySetup()->AggGeom.ConvexElems.Num() >= 8);
        TestTrue(Name + TEXT(" has four LODs"), Mesh->GetRenderData() && Mesh->GetRenderData()->LODResources.Num() == 4);
        TestTrue(Name + TEXT(" path reaches stairs"), Village.Paths.ContainsByPredicate([&](const auto& P)
        {
            return !P.bRoad && !P.Line.IsEmpty() && P.Line.Last().Equals(Lot.PorchFoot, 1.);
        }));
        TestTrue(Name + TEXT(" foundation inside plot"), Lot.Foundation.X*Lot.HouseScale < Lot.HalfWidth &&
            Lot.Foundation.Y*Lot.HouseScale < Lot.Back && Lot.Local(Lot.PorchFoot).X < Lot.Front);
    }
    TestEqual(TEXT("Fourteen distinct homes"), Houses.Num(), 14);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeVillageFencesTest, "QuietLake.World.VillageFences",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeVillageFencesTest::RunTest(const FString& Parameters)
{
    const auto Spans = LakeVillageFences::Layout();
    const auto& Paths = LakeMap::Village().Paths;
    TestTrue(TEXT("The village has fence spans"), Spans.Num() > 12);
    TSet<TPair<FIntPoint, FIntPoint>> Seen;
    for (const LakeVillageFences::FSpan& Span : Spans)
    {
        const FIntPoint A(FMath::RoundToInt(Span.Start.X), FMath::RoundToInt(Span.Start.Y));
        const FIntPoint B(FMath::RoundToInt(Span.End.X), FMath::RoundToInt(Span.End.Y));
        const TPair<FIntPoint, FIntPoint> Key(A, B);
        if (A == B || Seen.Contains(Key) || Seen.Contains({ B, A }))
        {
            AddError(FString::Printf(TEXT("Duplicate or empty fence at %s"), *Span.Start.ToString()));
            return false;
        }
        Seen.Add(Key);
        const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(Span.Start, Span.End) / 35.0));
        for (int32 I = 0; I <= Steps; ++I)
        {
            const FVector2D P = FMath::Lerp(Span.Start, Span.End, double(I) / Steps);
            if (LakeMap::ShoreDistance(P.X, P.Y) >= -20.0f)
            {
                AddError(FString::Printf(TEXT("Fence reaches the water at %s"), *P.ToString()));
                return false;
            }
            for (const LakeMap::FVillagePath& Path : Paths)
            {
                const float Limit = Path.Width * 0.5f + (Path.bRoad ? 50.0f : 10.0f);
                if (Path.DistanceTo(P, Limit) >= Limit) continue;
                AddError(FString::Printf(TEXT("Fence intersects a road or footpath at %s"), *P.ToString()));
                return false;
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeWeatherMoodTest, "QuietLake.Fishing.WeatherMood", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeWeatherMoodTest::RunTest(const FString& Parameters)
{
    using namespace LakeFish;
    auto Make = [](float Sun, bool bMorning, float Water, float Cloud, float Rain, float Wind)
    {
        FFishConditions C;
        C.SunElevation = Sun; C.bMorning = bMorning; C.WaterTempC = Water;
        C.Cloud = Cloud; C.Rain = Rain; C.Wind = Wind; C.StableHours = 8;
        return C;
    };
    const FFishConditions Noon = Make(50, false, 20, 0.1f, 0, 0.05f);
    const FFishConditions GreyDawn = Make(6, true, 18, 0.9f, 0.15f, 0.25f);
    const FFishConditions WarmNight = Make(-25, false, 21, 0.3f, 0, 0.05f);
    const float PikeNoon = Activity(EFishSpecies::Pike, Noon), PikeGrey = Activity(EFishSpecies::Pike, GreyDawn);
    AddInfo(FString::Printf(TEXT("Pike: bright calm noon %.2f, grey drizzly dawn %.2f"), PikeNoon, PikeGrey));
    TestTrue(TEXT("Pike bite best in grey, breezy, drizzly weather at dawn"), PikeGrey > PikeNoon * 1.8f);
    const float CrucianNight = Activity(EFishSpecies::Crucian, WarmNight), PerchNight = Activity(EFishSpecies::Perch, WarmNight);
    AddInfo(FString::Printf(TEXT("Warm night: crucian %.2f, perch %.2f"), CrucianNight, PerchNight));
    TestTrue(TEXT("Crucian feed on warm nights, perch hardly"), CrucianNight > PerchNight * 3);
    TestTrue(TEXT("Perch prefer a light rain to a downpour"),
        Activity(EFishSpecies::Perch, Make(30, true, 18, 0.9f, 0.15f, 0.2f)) > Activity(EFishSpecies::Perch, Make(30, true, 18, 1.0f, 0.9f, 0.7f)) * 1.5f);
    FFishConditions Before = Make(30, false, 22, 0.6f, 0, 0.2f), After = Before;
    Before.PressureTrend = -1.5f;
    After.PressureTrend = 1.5f;
    After.Shock = 1;
    After.StableHours = 0;
    TestTrue(TEXT("Crucian feed as the pressure falls and sulk right after a front"), Activity(EFishSpecies::Crucian, Before) > Activity(EFishSpecies::Crucian, After) * 2);
    TestTrue(TEXT("Roach dislike cold water"), Activity(EFishSpecies::Roach, Make(30, true, 9, 0.5f, 0, 0.1f)) < Activity(EFishSpecies::Roach, Make(30, true, 19, 0.5f, 0, 0.1f)) * 0.6f);
    TestTrue(TEXT("Hot bright days push fish deeper than grey ones"), DepthShiftM(EFishSpecies::Roach, Make(55, false, 26, 0.05f, 0, 0.05f)) > DepthShiftM(EFishSpecies::Roach, Make(30, false, 18, 0.9f, 0, 0.2f)) + 0.6f);
    TestTrue(TEXT("Bright sun on a glassy lake makes fish wary"), IsBrightCalm(Noon) && !IsBrightCalm(GreyDawn));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakePondLifeTest, "QuietLake.Fishing.PondLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakePondLifeTest::RunTest(const FString& Parameters)
{
    using namespace LakeFish;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ALakeLife* Life = World->SpawnActor<ALakeLife>();
    Life->SpawnFry();
    TestTrue(FString::Printf(TEXT("Fry shoals live in the shallows (%d)"), Life->Fry.Num()), Life->Fry.Num() >= 8);
    FRandomStream Random(5);
    TArray<ALakeFish*> All;
    auto Spawn = [&](EFishSpecies Species, float Weight, FVector At, int32 School = -1)
    {
        ALakeFish* Fish = SpawnFish(World, Species, Weight, At, School);
        All.Add(Fish);
        return Fish;
    };
    bool bInWater = true;
    auto Run = [&](float Seconds)
    {
        for (int32 Step = 0; Step < Seconds / 0.05f; ++Step)
        {
            Life->Step(0.05f);
            for (ALakeFish* Fish : All)
            {
                if (!IsValid(Fish)) continue;
                Fish->Simulate(0.05f);
                const FVector P = Fish->GetActorLocation();
                bInWater &= ALakeEnvironment::IsWater(P) && P.Z <= SurfaceZ && P.Z >= ALakeFish::BottomZ(P.X, P.Y);
            }
        }
    };

    // Needs drive the choice: a hungry, rested fish feeds; a tired, full one rests.
    const FVector FeedSpot = PickSpot(EFishSpecies::Crucian, Random, LakeMap::Centre, 0, nullptr, EFishGoal::Feed);
    ALakeFish* Crucian = Spawn(EFishSpecies::Crucian, 0.5f, FeedSpot);
    int32 Feeds = 0, Rests = 0;
    for (int32 I = 0; I < 20; ++I)
    {
        Crucian->TestHunger() = 1; Crucian->TestEnergy() = 1;
        Crucian->TestDecide();
        Feeds += Crucian->GetGoal() == EFishGoal::Feed;
        Crucian->TestHunger() = 0.05f; Crucian->TestEnergy() = 0.1f;
        Crucian->TestDecide();
        Rests += Crucian->GetGoal() == EFishGoal::Rest;
    }
    TestTrue(FString::Printf(TEXT("Hungry fish feed (%d/20), tired full ones rest (%d/20)"), Feeds, Rests), Feeds >= 18 && Rests >= 18);

    // A feeding crucian roots in the silt: bubbles come up, and it gets full.
    Crucian->TestHunger() = 1; Crucian->TestEnergy() = 1;
    Crucian->TestSetGoal(EFishGoal::Feed, 600);
    Run(180);   // the spot it picks may be a couple of minutes' swim away at a crucian's pace
    AddInfo(FString::Printf(TEXT("Crucian after 3 min of feeding: hunger %.2f, bubbles %d; at %s target %s, goal %d, at spot %d, water %.0f cm, state %d"),
        Crucian->GetHunger(), Life->Stats().Signs[(int32)ELakeSign::Bubbles], *Crucian->GetActorLocation().ToString(), *Crucian->TestRoamTarget().ToString(),
        (int32)Crucian->GetGoal(), Crucian->TestbAtSpot(), LakeMap::Depth(Crucian->GetActorLocation().X, Crucian->GetActorLocation().Y), (int32)Crucian->TestState()));
    TestTrue(TEXT("A rooting crucian sends up bubbles"), Life->Stats().Signs[(int32)ELakeSign::Bubbles] > 0);
    TestTrue(TEXT("Feeding fills the fish"), Crucian->GetHunger() < 0.8f);

    // Resting restores its strength.
    Crucian->TestEnergy() = 0.15f; Crucian->TestHunger() = 0;
    Crucian->TestSetGoal(EFishGoal::Rest, 600);
    Run(90);
    AddInfo(FString::Printf(TEXT("Crucian after 1.5 min of rest: energy %.2f"), Crucian->GetEnergy()));
    TestTrue(TEXT("Resting restores energy"), Crucian->GetEnergy() > 0.5f);

    // A school does what its leader does.
    const FVector RoachHome = PickSpot(EFishSpecies::Roach, Random, LakeMap::Centre, 0);
    TArray<ALakeFish*> Roach;
    for (int32 I = 0; I < 6; ++I) Roach.Add(Spawn(EFishSpecies::Roach, 0.15f, RoachHome + FVector(I * 30, 0, 0), 7));
    Life->Step(0);
    ALakeFish* Leader = Life->SchoolLeader(7);
    TestNotNull(TEXT("The school has a leader"), Leader);
    if (Leader) { Leader->TestEnergy() = 0.2f; Leader->TestSetGoal(EFishGoal::Rest, 600); }
    Run(12);
    int32 Following = 0;
    for (ALakeFish* Fish : Roach) Following += IsValid(Fish) && Fish->GetGoal() == EFishGoal::Rest;
    TestEqual(TEXT("The whole school follows the leader"), Following, 6);

    // Hungry perch drive the fry: rushes, spray, and they fill up.
    const FVector Fry = Life->FryLocation(0);
    const FVector2D Deeper = LakeMap::DeeperDirection(Fry.X, Fry.Y);
    TArray<ALakeFish*> Perch;
    for (int32 I = 0; I < 5; ++I)
    {
        const FVector2D P = FVector2D(Fry) + Deeper * (300 + I * 40);
        Perch.Add(Spawn(EFishSpecies::Perch, 0.25f, FVector(P, FMath::Max(ALakeFish::BottomZ(P.X, P.Y) + 20, SurfaceZ - 60)), 8));
    }
    for (ALakeFish* Fish : Perch) { Fish->TestHunger() = 1; Fish->TestEnergy() = 1; }
    Life->Step(0);
    if (ALakeFish* PerchLead = Life->SchoolLeader(8)) PerchLead->TestSetGoal(EFishGoal::Feed, 600);
    const int32 ScatterBefore = Life->Stats().Signs[(int32)ELakeSign::Scatter];
    Run(60);
    float PerchHunger = 0;
    for (ALakeFish* Fish : Perch) PerchHunger += Fish->GetHunger() / Perch.Num();
    AddInfo(FString::Printf(TEXT("Perch hunt: %d rushes at the fry, mean hunger %.2f"), Life->Stats().FryAttacks, PerchHunger));
    TestTrue(TEXT("Perch drive the fry"), Life->Stats().FryAttacks >= 3 && Life->Stats().Signs[(int32)ELakeSign::Scatter] > ScatterBefore);
    TestTrue(TEXT("Hunting fills the perch"), PerchHunger < 0.8f);

    // A pike in ambush strikes at a small fish swimming past its snout.
    const FVector Ambush = PickSpot(EFishSpecies::Pike, Random, LakeMap::Centre, 0, nullptr, EFishGoal::Feed);
    ALakeFish* Pike = Spawn(EFishSpecies::Pike, 2.5f, Ambush);
    Pike->TestHunger() = 1;
    Pike->TestSetGoal(EFishGoal::Feed, 600);
    for (int32 Wait = 0; Wait < 18 && !Pike->TestbAtSpot(); ++Wait)
    {
        Run(5);
    }
    AddInfo(FString::Printf(TEXT("Pike at %s target %s, water %.0f cm, shore %.0f cm, goal %d, state %d"), *Pike->GetActorLocation().ToString(), *Pike->TestRoamTarget().ToString(),
        LakeMap::Depth(Pike->GetActorLocation().X, Pike->GetActorLocation().Y), LakeMap::ShoreDistance(Pike->GetActorLocation().X, Pike->GetActorLocation().Y), (int32)Pike->GetGoal(), (int32)Pike->TestState()));
    TestTrue(TEXT("The pike settles in its ambush"), Pike->TestbAtSpot());
    const int32 StrikesBefore = Life->Stats().PikeStrikes;
    for (int32 Try = 0; Try < 6 && Life->Stats().PikeStrikes == StrikesBefore && IsValid(Pike); ++Try)
    {
        const FVector Front = Pike->MouthLocation() + Pike->GetActorForwardVector() * 90;
        Spawn(EFishSpecies::Roach, 0.12f, FVector(Front.X, Front.Y, FMath::Max(Front.Z, ALakeFish::BottomZ(Front.X, Front.Y) + 10)));
        Pike->TestNextLook() = 0;
        Run(4);
    }
    AddInfo(FString::Printf(TEXT("Pike: %d strikes, %d fish eaten"), Life->Stats().PikeStrikes, Life->Stats().Eaten));
    TestTrue(TEXT("The pike strikes from ambush"), Life->Stats().PikeStrikes > StrikesBefore);

    TestTrue(TEXT("Every fish stays in the water"), bInWater);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeWindDriftTest, "QuietLake.Fishing.WindDrift", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeWindDriftTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    FVector2D Facing;
    const FVector2D Edge = LakeMap::StartSpot(&Facing) + Facing * 90;
    const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X));
    ALakeCharacter* Fisher = World->SpawnActor<ALakeCharacter>(FVector(Edge, 100), FRotator(0, Yaw, 0));
    APlayerController* Controller = World->SpawnActor<APlayerController>();
    Controller->Possess(Fisher);
    Controller->SetControlRotation(FRotator(-12, Yaw, 0));
    ALakeWeather* Weather = World->SpawnActor<ALakeWeather>();
    FLakeWeatherState Breeze;
    Breeze.Wind = 0.5f;             // 6 m/s
    Breeze.WindYaw = Yaw + 90;      // across the cast
    Weather->SetWeatherNow(Breeze);
    const FVector Downwind = FRotator(0, Breeze.WindYaw, 0).Vector();
    auto Cast = [&](float Depth)
    {
        Fisher->FloatDepth = Depth;
        FLakeFishingFixture::ImmersedRig(Fisher);
        for (int32 Pose = 0; Pose < 60; ++Pose) Fisher->UpdateRodPose(0.05f);
    };
    auto Blow = [&](float Seconds)
    {
        for (float T = 0; T < Seconds; T += 0.1f) { Fisher->DriftFloat(0.1f); Fisher->ConstrainFloat(); }
    };
    auto LiftOut = [&]()
    {
        Fisher->ServerCancel_Implementation();
        if (Fisher->bRetrieving) { Fisher->RetrieveLift = 1; Fisher->UpdateRetrieve(0); }
    };
    // A shallow bait hangs free: the float drifts downwind, and the line holds it within reach.
    Cast(20);
    TestTrue(TEXT("Cast for the drift"), Fisher->FishingState == EFishingState::Waiting);
    const FVector Start = Fisher->FloatPosition;
    Blow(5);
    const float Early = FVector::DotProduct(Fisher->FloatPosition - Start, Downwind);
    TestTrue(FString::Printf(TEXT("A fresh breeze drifts a free float downwind (%.0f cm in 5 s)"), Early), Early > 15 && Early < 80);
    Blow(60);
    const FVector Tip = Fisher->RodTip();
    const float MainLine = ALakeRod::LineLength - Fisher->HookDepth;
    const float Reach = FMath::Sqrt(FMath::Max(0.0f, MainLine * MainLine - FMath::Square(FMath::Max(0.0f, Tip.Z - LakeFish::SurfaceZ))));
    TestTrue(FString::Printf(TEXT("The line holds the drifting float (%.0f cm from the tip, reach %.0f)"), FVector::Dist2D(Fisher->FloatPosition, Tip), Reach),
        FVector::Dist2D(Fisher->FloatPosition, Tip) <= Reach + 5 && Fisher->FishingState == EFishingState::Waiting);
    TestTrue(TEXT("The bait follows the float"), FVector::Dist2D(Fisher->BaitLocation(), Fisher->FloatPosition) < 1);
    LiftOut();
    // The bait on the bottom anchors the rig.
    Cast(ALakeCharacter::MaxDepth);
    Fisher->ConstrainFloat();       // the short line first draws the float within its reach
    const FVector Anchored = Fisher->FloatPosition;
    Blow(20);
    TestTrue(TEXT("A rig on the bottom stays put in the wind"), FVector::Dist2D(Fisher->FloatPosition, Anchored) < 1);
    LiftOut();
    // No wind, no drift.
    FLakeWeatherState Calm = Breeze;
    Calm.Wind = 0;
    Weather->SetWeatherNow(Calm);
    Cast(20);
    const FVector Still = Fisher->FloatPosition;
    Blow(20);
    TestTrue(TEXT("In a calm the float stays"), FVector::Dist2D(Fisher->FloatPosition, Still) < 1);
    LiftOut();
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeRipplesTest, "QuietLake.Fishing.Ripples", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeRipplesTest::RunTest(const FString& Parameters)
{
    auto AllWater = [](float, float) { return true; };
    constexpr float Dt = 1.0f / 60.0f;
    auto PeakAlongX = [](const FLakeRippleSim& Sim, FVector2D From, float MaxR, float* OutHeight = nullptr)
    {
        float Best = 0, BestR = 0;
        for (float R = 4; R <= MaxR; R += 1)
        {
            const float H = FMath::Abs(Sim.HeightAt(From + FVector2D(R, 0)));
            if (H > Best) { Best = H; BestR = R; }
        }
        if (OutHeight) *OutHeight = Best;
        return BestR;
    };

    // A drop sends out a ring that travels at about the wave speed and fades.
    {
        FLakeRippleSim Sim;
        Sim.Init(256, 4.0f, FVector2D::ZeroVector, AllWater);
        Sim.Push(FVector2D::ZeroVector, 4.0f, -60.0f);
        for (int32 I = 0; I < 30; ++I) Sim.Step(Dt);
        const float Early = Sim.Energy();
        for (int32 I = 0; I < 30; ++I) Sim.Step(Dt);
        float Height = 0;
        const float Radius = PeakAlongX(Sim, FVector2D::ZeroVector, 300, &Height);
        AddInfo(FString::Printf(TEXT("Ring after 1 s: radius %.0f cm (wave speed %.0f cm/s), height %.2f mm"), Radius, Sim.WaveSpeed, Height * 10));
        TestTrue(TEXT("The ring runs out at about the wave speed"), Radius > 0.55f * Sim.WaveSpeed && Radius < 1.35f * Sim.WaveSpeed);
        for (int32 I = 0; I < 120; ++I) Sim.Step(Dt);
        AddInfo(FString::Printf(TEXT("Energy 0.5 s %.4f, 3 s %.4f"), Early, Sim.Energy()));
        TestTrue(TEXT("The waves die out"), Sim.Energy() < 0.5f * Early && Sim.Energy() > 0);
    }

    // A downpour for ten seconds: the surface settles to a steady chop and never builds up.
    {
        FLakeRippleSim Sim;
        Sim.Init(128, 4.0f, FVector2D::ZeroVector, AllWater);
        FRandomStream Random(7);
        auto Rms = [&Sim] { return FMath::Sqrt(Sim.Energy() / Sim.H.Num()); };
        float Half = 0;
        for (int32 I = 0; I < 600; ++I)
        {
            // About 2.5 drops per square metre and second, as in the game.
            Sim.Drop(FVector2D(Random.FRandRange(-250, 250), Random.FRandRange(-250, 250)), 1.5f, 35.0f);
            Sim.Step(Dt);
            if (I == 299) Half = Rms();
        }
        AddInfo(FString::Printf(TEXT("Downpour: mean height %.2f mm after 5 s, %.2f mm after 10 s"), Half * 10, Rms() * 10));
        TestTrue(TEXT("Steady rain keeps the surface steady"), FMath::IsFinite(Rms()) && Rms() < 1.4f * Half && Rms() < 0.2f);
    }

    // A source faster than the waves (a fish darting just under the surface) leaves a V wake:
    // still water ahead of it, two arms opening behind at sin(a) = c / v.
    {
        FLakeRippleSim Sim;
        Sim.Init(256, 4.0f, FVector2D::ZeroVector, AllWater);
        const float Speed = 80.0f;
        FVector2D Src(-300, 0);
        for (int32 I = 0; I < 240; ++I)
        {
            Src.X += Speed * Dt;
            Sim.Push(Src + FVector2D(4, 0), 3.0f, 400.0f * Dt);
            Sim.Push(Src - FVector2D(2, 0), 4.0f, -400.0f / 1.78f * Dt);
            Sim.Step(Dt);
        }
        const float Behind = 80.0f;
        float ArmY = 0, Arm = 0, Ahead = 0;
        for (float Y = 12; Y <= 150; Y += 1)
        {
            const float H = FMath::Max(FMath::Abs(Sim.HeightAt(Src + FVector2D(-Behind, Y))), FMath::Abs(Sim.HeightAt(Src + FVector2D(-Behind, -Y))));
            if (H > Arm) { Arm = H; ArmY = Y; }
        }
        for (float X = 20; X <= 80; X += 2)
            for (float Y = -60; Y <= 60; Y += 4)
                Ahead = FMath::Max(Ahead, FMath::Abs(Sim.HeightAt(Src + FVector2D(X, Y))));
        const float Expected = Behind * FMath::Tan(FMath::Asin(Sim.WaveSpeed / Speed));
        AddInfo(FString::Printf(TEXT("Wake 80 cm behind: arm at %.0f cm (expected %.0f), %.2f mm; ahead %.2f mm"), ArmY, Expected, Arm * 10, Ahead * 10));
        TestTrue(TEXT("The wake opens in a V behind a fast source"), ArmY > 0.6f * Expected && ArmY < 1.5f * Expected);
        TestTrue(TEXT("Water ahead of a fast source stays still"), Ahead < 0.3f * Arm);
    }

    // Moving the window keeps every wave where it was in the world.
    {
        FLakeRippleSim Sim;
        Sim.Init(128, 4.0f, FVector2D::ZeroVector, AllWater);
        Sim.Push(FVector2D(20, -10), 4.0f, -60.0f);
        for (int32 I = 0; I < 40; ++I) Sim.Step(Dt);
        const FVector2D Probe[] = { FVector2D(30, 0), FVector2D(0, 35), FVector2D(-20, -40) };
        float Before[3];
        for (int32 I = 0; I < 3; ++I) Before[I] = Sim.HeightAt(Probe[I]);
        Sim.Recentre(FVector2D(83, -47), AllWater);
        float Worst = 0;
        for (int32 I = 0; I < 3; ++I) Worst = FMath::Max(Worst, FMath::Abs(Sim.HeightAt(Probe[I]) - Before[I]));
        TestTrue(TEXT("The window moves without moving the waves"), Worst < 1e-5f && FMath::Abs(Before[0]) > 1e-4f);
    }

    // The bank: the water ends at X = 100; it stays flat there and the waves turn back.
    {
        auto Bank = [](float X, float) { return X < 100; };
        FLakeRippleSim Sim;
        Sim.Init(128, 4.0f, FVector2D::ZeroVector, Bank);
        Sim.Push(FVector2D(40, 0), 4.0f, -60.0f);
        float Land = 0;
        for (int32 I = 0; I < 120; ++I)
        {
            Sim.Step(Dt);
            for (float X = 110; X < 200; X += 8) Land = FMath::Max(Land, FMath::Abs(Sim.HeightAt(FVector2D(X, 0))));
        }
        TestTrue(TEXT("No waves on the land"), Land == 0);
    }

    // A fish just under the surface leaves a small wake that grows with the fish, much smaller than
    // the old one (12 * sqrt(length / 20), fading over 12 cm); 25 cm down it leaves none.
    {
        auto Wake = [&](float Length, float Over, float Speed, bool bOld)
        {
            FLakeRippleSim Sim;
            Sim.Init(256, 4.0f, FVector2D::ZeroVector, AllWater);
            FVector2D Src(-300, 0);
            float Peak = 0;
            const float Push = bOld ? FMath::Exp(-Over / 12.0f) * Speed * FMath::Sqrt(Length / 20.0f) * 12.0f : LakeRipples::FishWake(Length, Over, Speed);
            for (int32 I = 0; I < 180; ++I)
            {
                Src.X += Speed * Dt;
                const float Width = FMath::Max(0.18f * Length, 2.5f);
                Sim.Push(Src + FVector2D(0.35f * Length, 0), Width, Push * Dt);
                Sim.Push(Src - FVector2D(0.1f * Length, 0), Width * 1.3f, -Push / 1.69f * Dt);
                Sim.Step(Dt);
                for (float X = -100; X <= 40; X += 4)
                    for (float Y = -60; Y <= 60; Y += 4) Peak = FMath::Max(Peak, FMath::Abs(Sim.HeightAt(Src + FVector2D(X, Y))));
            }
            return Peak;
        };
        const float Small = Wake(10, 2, 30, false), Mid = Wake(25, 2, 30, false), Big = Wake(50, 2, 30, false), Old = Wake(25, 2, 30, true);
        const float Dash = Wake(20, 0, 160, false), OldDash = Wake(20, 0, 160, true);
        AddInfo(FString::Printf(TEXT("Fish wakes 2 cm under at 30 cm/s: 10 cm fish %.2f mm, 25 cm %.2f mm (old %.2f mm), 50 cm %.2f mm; a 20 cm perch dashing at the top %.2f mm (old %.2f mm)"),
            Small * 10, Mid * 10, Old * 10, Big * 10, Dash * 10, OldDash * 10));
        TestTrue(TEXT("A fish's wake grows with the fish"), Small < 0.6f * Mid && Mid < 0.6f * Big);
        TestTrue(TEXT("A fish's wake is many times smaller than it was"), Mid < 0.1f * Old && Dash < 0.1f * OldDash);
        TestTrue(TEXT("A fish's wake is millimetres high"), Mid < 0.35f && Big < 1.0f && Dash < 0.35f);
        TestTrue(TEXT("25 cm down a fish leaves no wake"), LakeRipples::FishWake(40, 26, 100) == 0);
    }
    return true;
}

// The water by depth: steady calm warm weather layers it (a thermocline, cold stale water under
// it), wind mixes it; dense weed is short of oxygen at dawn after a warm calm night and rich in it
// in the afternoon; fish keep to water they can live in (a roach rises out of the stale bottom
// layer, leaves the lilies at such a dawn while a crucian stays), and the worst off gulp air.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeWaterTest, "QuietLake.Fishing.Water", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeWaterTest::RunTest(const FString& Parameters)
{
    // The deepest water, dense lilies, and the shallowest open water (for the sun-warmed shallows).
    FVector2D Deep = FVector2D::ZeroVector, Lily = FVector2D::ZeroVector, Shallow = FVector2D::ZeroVector;
    {
        const FBox2D B = LakeMap::LakeBounds();
        float Most = 0, MostWeed = 0, Least = 1e9f;
        for (float Y = B.Min.Y; Y < B.Max.Y; Y += 500)
            for (float X = B.Min.X; X < B.Max.X; X += 500)
            {
                if (!LakeMap::IsWater(X, Y)) continue;
                const float D = LakeMap::Depth(X, Y), W = LakeWater::WeedAt(X, Y);
                if (D > Most) { Most = D; Deep = FVector2D(X, Y); }
                if (W > MostWeed && D > 70) { MostWeed = W; Lily = FVector2D(X, Y); }
                if (D > 60 && D < Least) { Least = D; Shallow = FVector2D(X, Y); }
            }
    }
    const float DeepM = LakeMap::Depth(Deep.X, Deep.Y) / 100, LilyM = LakeMap::Depth(Lily.X, Lily.Y) / 100;
    FFishConditions Hot;   // a steady calm hot afternoon
    Hot.Hour = 15; Hot.SunElevation = 40; Hot.Cloud = 0.1f; Hot.Wind = 0.05f; Hot.WaterTempC = 23; Hot.StableHours = 24;
    FFishConditions Windy = Hot; Windy.Wind = 0.6f;
    FFishConditions Dawn = Hot; Dawn.Hour = 5; Dawn.SunElevation = -3; Dawn.bMorning = true;
    FFishConditions WindyDawn = Dawn; WindyDawn.Wind = 0.6f;
    // 1. Layers.
    const float Thermo = LakeWater::ThermoclineM(Hot);
    AddInfo(FString::Printf(TEXT("Calm hot day: layered %.2f, thermocline %.1f m; %.1f C at 1 m, %.1f C at %.1f m; %.1f mg/l at 1 m, %.1f at the bottom. Windy: layered %.2f, %.1f C and %.1f mg/l at the bottom"),
        LakeWater::Stratification(Hot), Thermo, LakeWater::TempC(Hot, 1), LakeWater::TempC(Hot, DeepM - 0.2f), DeepM - 0.2f,
        LakeWater::OxygenMgL(Hot, Deep.X, Deep.Y, 1), LakeWater::OxygenMgL(Hot, Deep.X, Deep.Y, DeepM - 0.2f),
        LakeWater::Stratification(Windy), LakeWater::TempC(Windy, DeepM - 0.2f), LakeWater::OxygenMgL(Windy, Deep.X, Deep.Y, DeepM - 0.2f)));
    TestTrue(TEXT("Steady calm heat layers the water: cold, stale water under a thermocline at 2-3 m"), LakeWater::Stratification(Hot) > 0.7f && Thermo > 2 && Thermo < 3
        && LakeWater::TempC(Hot, 1) - LakeWater::TempC(Hot, DeepM - 0.2f) > 4 && LakeWater::OxygenMgL(Hot, Deep.X, Deep.Y, DeepM - 0.2f) < 3 && LakeWater::OxygenMgL(Hot, Deep.X, Deep.Y, 1) > 7);
    TestTrue(TEXT("Wind mixes it"), LakeWater::Stratification(Windy) < 0.2f && LakeWater::OxygenMgL(Windy, Deep.X, Deep.Y, DeepM - 0.2f) > 6);
    // 2. The shallows take the sun: a shallow bay is a few degrees warmer than the open lake in the
    // afternoon, and colder than it before dawn, which is what draws fish into the shallows to feed.
    const float ShallowM = LakeMap::Depth(Shallow.X, Shallow.Y) / 100;
    const float ShallowDay = LakeWater::TempAt(Hot, Shallow.X, Shallow.Y, FMath::Max(0.2f, ShallowM - 0.2f));
    const float OpenDay = LakeWater::TempC(Hot, FMath::Max(0.2f, ShallowM - 0.2f));
    const float ShallowDawn = LakeWater::TempAt(Dawn, Shallow.X, Shallow.Y, FMath::Max(0.2f, ShallowM - 0.2f));
    const float OpenDawn = LakeWater::TempC(Dawn, FMath::Max(0.2f, ShallowM - 0.2f));
    AddInfo(FString::Printf(TEXT("Shallows (%.1f m deep): %.1f C against open water %.1f C in the afternoon, %.1f against %.1f C before dawn"),
        ShallowM, ShallowDay, OpenDay, ShallowDawn, OpenDawn));
    TestTrue(TEXT("A shallow bay takes the sun by afternoon and gives it back before dawn"), ShallowDay > OpenDay + 0.6f && ShallowDawn < OpenDawn - 0.3f);
    // 3. Weed.
    const float LilyDawn = LakeWater::OxygenMgL(Dawn, Lily.X, Lily.Y, LilyM - 0.1f), LilyDay = LakeWater::OxygenMgL(Hot, Lily.X, Lily.Y, LilyM - 0.1f), LilyWind = LakeWater::OxygenMgL(WindyDawn, Lily.X, Lily.Y, LilyM - 0.1f);
    AddInfo(FString::Printf(TEXT("Lilies (%.1f m deep, weed %.2f) near the bottom: %.1f mg/l at a calm dawn, %.1f in the afternoon, %.1f at a windy dawn"), LilyM, LakeWater::WeedAt(Lily.X, Lily.Y), LilyDawn, LilyDay, LilyWind));
    TestTrue(TEXT("Dense weed is short of oxygen at dawn after a warm calm night, rich in it in the afternoon"), LilyDawn < 3 && LilyDay > 9 && LilyWind > LilyDawn + 2);
    // 3. Fish.
    const float BottomZ = ALakeFish::BottomZ(Deep.X, Deep.Y) + 10;
    const float RoachZ = LakeWater::ToLivable(EFishSpecies::Roach, Hot, Deep.X, Deep.Y, BottomZ);
    const float RoachLily = LakeWater::Livable(EFishSpecies::Roach, Dawn, Lily.X, Lily.Y), CrucianLily = LakeWater::Livable(EFishSpecies::Crucian, Dawn, Lily.X, Lily.Y);
    AddInfo(FString::Printf(TEXT("Roach sent to the bottom of the deep water on a calm hot day keeps at %.1f m; at a calm dawn the lilies suit a roach %.2f, a crucian %.2f; gasping there: bleak %d, crucian %d"),
        (LakeFish::SurfaceZ - RoachZ) / 100, RoachLily, CrucianLily, LakeWater::IsGasping(EFishSpecies::Bleak, LilyDawn), LakeWater::IsGasping(EFishSpecies::Crucian, LilyDawn)));
    TestTrue(TEXT("A roach keeps above the stale bottom layer"), (LakeFish::SurfaceZ - RoachZ) / 100 < Thermo + 0.8f);
    TestTrue(TEXT("At such a dawn a roach leaves the lilies, a crucian stays"), RoachLily < 0.5f && CrucianLily > 0.8f);
    TestTrue(TEXT("A bleak there gulps air, a crucian does not"), LakeWater::IsGasping(EFishSpecies::Bleak, LilyDawn) && !LakeWater::IsGasping(EFishSpecies::Crucian, LilyDawn));
    return true;
}

// Wind waves on the lake (engine Water Gerstner waves): their energy matches the sea state a wind
// raises over the lake's fetch, a calm leaves no waves, and the big waves run with the wind.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeWavesTest, "QuietLake.Fishing.Waves", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeWavesTest::RunTest(const FString& Parameters)
{
    auto Energy = [](const TArray<FGerstnerWave>& Waves)
    {
        float Sum = 0;
        for (const FGerstnerWave& W : Waves) Sum += W.Amplitude * W.Amplitude;
        return FMath::Sqrt(8 * Sum);   // the significant height these waves make
    };
    TArray<FGerstnerWave> Calm, Breeze, Strong;
    ULakeWaveGenerator::MakeWaves(0.5f, 0, Calm);
    ULakeWaveGenerator::MakeWaves(5.0f, 90, Breeze);
    ULakeWaveGenerator::MakeWaves(12.0f, 90, Strong);
    float CalmMax = 0;
    for (const FGerstnerWave& W : Calm) CalmMax = FMath::Max(CalmMax, W.Amplitude);
    TestTrue(TEXT("A calm raises no waves"), CalmMax < 0.01f);
    TestTrue(FString::Printf(TEXT("A breeze: waves a few cm high (%.1f cm)"), Energy(Breeze)), Energy(Breeze) > 1.5f && Energy(Breeze) < 4.5f);
    TestTrue(FString::Printf(TEXT("A strong wind on a sheltered pond: under a hand high (%.1f cm)"), Energy(Strong)), Energy(Strong) > 4.5f && Energy(Strong) < 10);
    TestTrue(TEXT("The energy is the sea state's"), FMath::IsNearlyEqual(Energy(Strong), ULakeWaveGenerator::SignificantHeight(12), 0.1f));
    TestTrue(TEXT("Stronger wind, longer waves"), ULakeWaveGenerator::PeakWavelength(12) > ULakeWaveGenerator::PeakWavelength(5));
    // The heights only: the same wavelengths and directions whatever the wind, so it can change
    // without the surface jumping.
    bool bSameSet = Breeze.Num() == Strong.Num();
    for (int32 I = 0; bSameSet && I < Breeze.Num(); ++I)
        bSameSet = Breeze[I].WaveLength == Strong[I].WaveLength && Breeze[I].Direction.Equals(Strong[I].Direction);
    TestTrue(TEXT("A change of wind only changes the heights"), bSameSet);
    TestTrue(TEXT("Capillary ripple vanishes in a calm"), ULakeWaveGenerator::Ripple(0) == 0);
    for (const float Speed : {1.f, 3.f, 6.f, 9.f})
        TestTrue(TEXT("Wind ripple grows through the preview range"),
            ULakeWaveGenerator::Ripple(Speed) > ULakeWaveGenerator::Ripple(Speed - 1));
    for (int32 Yaw = 0; Yaw < 360; Yaw += 15)
    {
        TArray<FGerstnerWave> Set;
        ULakeWaveGenerator::MakeWaves(9, Yaw, Set);
        const FVector Downwind = FRotator(0, Yaw, 0).Vector();
        float Short = 0, Long = 0, Total = 0;
        for (const auto& W : Set)
        {
            const float E = W.Amplitude * W.Amplitude;
            Total += E;
            if (FVector::DotProduct(W.Direction, Downwind) < 0.707) continue;
            if (W.WaveLength < 140) Short += E;
            if (W.WaveLength > 185) Long += E;
        }
        TestTrue(FString::Printf(TEXT("Short and long waves travel downwind at %d deg"), Yaw),
            Short > Total * .05f && Long > Total * .05f);
        TestTrue(TEXT("Turning the wind preserves energy"), FMath::IsNearlyEqual(
            Energy(Set), ULakeWaveGenerator::SignificantHeight(9), .01f));
        // The visible slope, unlike the height, is weighted by wave number.
        // Check its expected autocorrelation across independent wave phases.
        double PeakRepeat = 0;
        for (int Step = 12; Step <= 160; ++Step)
        {
            const double Lag = Step * .05;
            double Power = 0, Correlated = 0;
            for (const auto& W : Set)
            {
                const double K = 2 * UE_DOUBLE_PI / W.WaveLength;
                const double E = FMath::Square(W.Amplitude * K);
                Power += E;
                Correlated += E * FMath::Cos(Lag * FMath::Sqrt(980. * K));
            }
            PeakRepeat = FMath::Max(PeakRepeat, Correlated / Power);
        }
        TestTrue(FString::Printf(TEXT("No strong recurring slope pattern at %d deg (%.3f)"), Yaw, PeakRepeat), PeakRepeat < .32);
    }
    // Most of the energy runs with the wind (towards +Y here); none against it.
    float With = 0, Against = 0;
    for (const FGerstnerWave& W : Strong)
        (W.Direction.Y > 0 ? With : Against) += W.Amplitude * W.Amplitude;
    TestTrue(TEXT("The waves run with the wind"), With > 20 * Against);
    for (const FGerstnerWave& W : Strong)
        TestTrue(TEXT("Crests stay waves (no loops)"), W.Steepness <= 0.5f && W.Amplitude * 2 * PI / W.WaveLength < 0.4f);
    // Without a Water lake (the procedural world) the surface is the still level.
    TestEqual(TEXT("No Water lake: flat"), ULakeWaves::SurfaceAt(nullptr, FVector2D(0, 0)), LakeFish::SurfaceZ);
    return true;
}

// The underwater beds: what ALakeEnvironment turns into HISM groups on the lake bed.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeBottomBedsTest, "QuietLake.World.BottomBeds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeBottomBedsTest::RunTest(const FString& Parameters)
{
    const TArray<FLakeBottomGroup>& Groups = LakeBottom::DefaultLayout();
    // How steep the floor is under a plant/prop, in cm of fall per 80 cm: the beds must not sit on
    // a scarp (the flat base would float on one side and sink on the other).
    auto Slope = [](const FVector2D& P)
    {
        const float Dx = FMath::Abs(LakeMap::Ground(P.X + 40.0f, P.Y) - LakeMap::Ground(P.X - 40.0f, P.Y));
        const float Dy = FMath::Abs(LakeMap::Ground(P.X, P.Y + 40.0f) - LakeMap::Ground(P.X, P.Y - 40.0f));
        return FMath::Max(Dx, Dy);
    };
    int32 Total = 0, Tall = 0, NonEmpty = 0;
    bool bPlacement = true, bMeshes = true, bTallDepth = true, bTops = true, bSlope = true, bReach = true;
    for (const FLakeBottomGroup& Group : Groups)
    {
        UStaticMesh* Mesh = Group.MeshPath ? LoadObject<UStaticMesh>(nullptr, Group.MeshPath) : nullptr;
        if (!Mesh)
        {
            AddError(FString::Printf(TEXT("Missing bed mesh: %s"), Group.MeshPath ? Group.MeshPath : TEXT("<null>")));
            bMeshes = false;
        }
        const float MeshHeight = Mesh ? 2.0f * Mesh->GetBounds().BoxExtent.Z : 0.0f;
        if (Group.Instances.Num() > 0 && Group.MeshPath && FString(Group.MeshPath).Contains(TEXT("/Weeds/"))) ++NonEmpty;
        Total += Group.Instances.Num();
        const bool bTallMesh = Group.MeshPath && FString(Group.MeshPath).Contains(TEXT("Tall"));
        for (const FTransform& Instance : Group.Instances)
        {
            const FVector P = Instance.GetLocation();
            const float Depth = LakeMap::SurfaceZ - P.Z;
            if (!LakeMap::IsWater(P.X, P.Y) || Depth < 25.0f || Depth > 260.0f
                || FMath::Abs(P.Z - LakeMap::Ground(P.X, P.Y)) > 10.0f
                || LakeMap::SpotAmount(FVector2D(P.X, P.Y)) > 0.2f)
            {
                AddError(FString::Printf(TEXT("Bad bed instance at %s depth %.0f"), *P.ToString(), Depth));
                bPlacement = false;
            }
            if (Slope(FVector2D(P.X, P.Y)) > 15.0f)
            {
                AddError(FString::Printf(TEXT("Bed instance on a scarp at %s: slope %.0f cm"), *P.ToString(), Slope(FVector2D(P.X, P.Y))));
                bSlope = false;
            }
            const float Top = P.Z + MeshHeight * Instance.GetScale3D().Z;
            if (Top > LakeMap::SurfaceZ + 6.0f)
            {
                AddError(FString::Printf(TEXT("Bed plant pokes out of the water at %s: top %.0f cm above the surface"), *P.ToString(), Top - LakeMap::SurfaceZ));
                bTops = false;
            }
            if (bTallMesh)
            {
                ++Tall;
                if (Depth < 60.0f || Depth > 150.0f) bTallDepth = false;
                if (Top < LakeMap::SurfaceZ - 35.0f) bReach = false;
            }
        }
    }
    AddInfo(FString::Printf(TEXT("Bed layout: %d groups (%d non-empty), %d instances, %d tall"), Groups.Num(), NonEmpty, Total, Tall));
    TestTrue(TEXT("Every bed mesh loads"), bMeshes);
    TestTrue(TEXT("Every instance lies on the lake floor, 25-260 cm deep, clear of the fishing spots"), bPlacement);
    TestTrue(TEXT("All eight species groups grow"), NonEmpty == 8);
    TestTrue(TEXT("The beds hold 2400-9000 instances"), Total >= 2400 && Total <= 9000);
    TestTrue(TEXT("Tall weeds grow in 60-150 cm of water"), bTallDepth && Tall >= 300);
    TestTrue(TEXT("Tall weeds reach the surface but do not poke out"), bReach && bTops);
    TestTrue(TEXT("Nothing stands on the steep scarps"), bSlope);

    // Bottom litter (Task 6): pebbles, sunken wood, shells and crayfish on the floor.
    int32 Pebbles = 0, Wood = 0, Shells = 0, Crayfish = 0;
    for (const FLakeBottomGroup& Group : Groups)
    {
        const FString Path = Group.MeshPath ? Group.MeshPath : TEXT("");
        if (Path.Contains(TEXT("SM_Pebble"))) Pebbles += Group.Instances.Num();
        if (Path.Contains(TEXT("SM_BottomLog")) || Path.Contains(TEXT("SM_BottomBranch"))) Wood += Group.Instances.Num();
        if (Path.Contains(TEXT("SM_BottomShell"))) Shells += Group.Instances.Num();
        if (Path.Contains(TEXT("SM_BottomCrayfish"))) Crayfish += Group.Instances.Num();
    }
    AddInfo(FString::Printf(TEXT("Bottom litter: pebbles %d, wood %d, shells %d, crayfish %d"), Pebbles, Wood, Shells, Crayfish));
    TestTrue(TEXT("Pebbles scatter over the shallows"), Pebbles >= 250);
    TestTrue(TEXT("Sunken logs and branches lie on the bed"), Wood >= 40 && Wood <= 200);
    TestTrue(TEXT("Shells and crayfish are rare"), Shells >= 10 && Shells <= 80 && Crayfish >= 5 && Crayfish <= 30);

    // The same seed gives the same layout, down to where each group starts and ends.
    TArray<FLakeBottomGroup> Again;
    FRandomStream Same(29112026);
    LakeBottom::BuildLayout(Same, Again);
    bool bSame = Again.Num() == Groups.Num();
    int32 AgainTotal = 0;
    for (int32 Index = 0; Index < Again.Num() && Index < Groups.Num(); ++Index)
    {
        AgainTotal += Again[Index].Instances.Num();
        bSame &= Again[Index].Instances.Num() == Groups[Index].Instances.Num();
        bSame &= Again[Index].MeshPath == Groups[Index].MeshPath;
        if (Again[Index].Instances.Num() > 0 && Groups[Index].Instances.Num() > 0)
        {
            bSame &= Again[Index].Instances[0].Equals(Groups[Index].Instances[0], 0.01f);
            bSame &= Again[Index].Instances.Last().Equals(Groups[Index].Instances.Last(), 0.01f);
        }
    }
    TestTrue(TEXT("The beds are deterministic"), bSame && AgainTotal == Total);
    return true;
}

// A low pass of the birds puts the fish down: the clients draw the flocks from a schedule that needs
// only the world time (LakeBirds::Swoop), while the server frightens the fish with ALakeLife::Disturb.
// Here the fright itself is checked: a fish nearby bolts, one out of reach stays calm.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeFrightSourcesTest, "QuietLake.World.FrightSources",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeFrightSourcesTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ALakeLife* Life = World->SpawnActor<ALakeLife>();
    FRandomStream Random(11);
    const FVector Spot = LakeFish::PickSpot(EFishSpecies::Roach, Random, LakeMap::Centre, 0, nullptr, EFishGoal::Feed);
    ALakeFish* Near = SpawnFish(World, EFishSpecies::Roach, 0.15f, Spot, -1);
    ALakeFish* Far = SpawnFish(World, EFishSpecies::Roach, 0.15f, Spot + FVector(900, 0, 0), -1);
    Life->Step(0.05f);   // the fish grid is built in the step
    TestTrue(TEXT("Both fish start free"), Near && Far && Near->IsFree() && Far->IsFree());
    Life->Disturb(Spot + FVector(100, 0, 0), 480, 0.9f);
    TestTrue(TEXT("A fright nearby sends a fish bolting"), Near->TestState() == ALakeFish::EState::Flee);
    TestTrue(TEXT("A fish out of reach is not disturbed"), Far->TestState() == ALakeFish::EState::Roam);
    World->DestroyWorld(false);
    return true;
}

#endif
