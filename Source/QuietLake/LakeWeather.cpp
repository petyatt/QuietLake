#include "LakeWeather.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "LakeCampfire.h"
#include "LakeGame.h"
#include "LakeMap.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "HAL/IConsoleManager.h"
#include "RenderUtils.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "DynamicWindParameters.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

namespace
{
    float S(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
    constexpr float HazeThreshold = 0.32f;
    constexpr float FogThreshold = 0.55f;
    constexpr float DrizzleThreshold = 0.08f;

    // Only soften clear mornings near the bank, fading out on dives and aerial views.
    float MorningLight(const FVector& Eye, float Elevation, const FLakeWeatherState& W, float Fog)
    {
        const float Height = Eye.Z - LakeMap::SurfaceZ;
        const float Bank = S(0.f, 50.f, Height) * (1.f - S(650.f, 1800.f, Height));
        const float Morning = S(6.f, 15.f, Elevation) * (1.f - S(28.f, 45.f, Elevation));
        const float Clear = (1.f - S(.35f, .75f, W.Cloud)) * (1.f - S(.01f, DrizzleThreshold, W.Rain)) * (1.f - S(.2f, FogThreshold, Fog));
        return Bank * Morning * Clear;
    }

    float AlderInfluence(const FVector& Eye)
    {
        const float Distance = FVector2D::Distance(FVector2D(Eye), LakeMap::Spots()[2].Location);
        return 1.f - S(1750.f, 3150.f, Distance);
    }

    float OutflowInfluence(const FVector& Eye)
    {
        const float Distance = FVector2D::Distance(FVector2D(Eye), LakeMap::Spots()[3].Location);
        return 1.f - S(1650.f, 2950.f, Distance);
    }

    // Match the other four banks' morning response. The maximum is continuous
    // between adjacent sites. Do not accumulate additional exposure in overlaps.
    float ShoreInfluence(const FVector& Eye)
    {
        static constexpr float Weights[] = {
            1.f,.78f,.94f,.96f,.87f, .97f,.36f,.74f,.92f,.83f, 1.f,.81f,.09f,.69f,.69f
        };
        const auto& Spots = LakeMap::Spots();
        float Weight = 0.f;
        for (int32 I=0; I<int32(UE_ARRAY_COUNT(Weights)) && Spots.IsValidIndex(I+4); ++I)
        {
            const double D2 = FVector2D::DistSquared(FVector2D(Eye), Spots[I+4].Location);
            if (D2 < 2950.*2950.)
                Weight = FMath::Max(Weight, Weights[I] * (1.f - S(1650.f, 2950.f, FMath::Sqrt(D2))));
        }
        return Weight;
    }

    float CampInfluence(const FVector& Eye)
    {
        const float Distance = FVector2D::Distance(FVector2D(Eye), LakeMap::Spots()[0].Location);
        return 1.f - S(1500.f, 3600.f, Distance);
    }

    // Follow the entire deck, so walking from the lane to the last post keeps
    // the same exposure. The camp's local fill lights are independent of this.
    float PierInfluence(const FVector& Eye)
    {
        const auto& Pier = LakeMap::Pier();
        const FVector2D Delta = FVector2D(Eye) - Pier.Root;
        const double Along = FMath::Clamp(Delta.Dot(Pier.Dir), 0., double(Pier.Length));
        return 1.f - S(1600.f, 3200.f, (Delta - Pier.Dir * Along).Size());
    }

    /** Typical weathers with ranges for each value; the server rolls one and blends towards it. */
    struct FPreset { const TCHAR* Name; float Weight; FVector2f Cloud, Fog, Rain, Wind; bool bFoggy, bRainy; };
    const FPreset GPresets[] = {
        { TEXT("Clear calm"),   1.2f, { 0.0f, 0.25f }, { 0.0f, 0.08f }, { 0, 0 },          { 0.0f, 0.12f }, false, false },
        { TEXT("Clear breezy"), 1.0f, { 0.1f, 0.35f }, { 0.0f, 0.03f }, { 0, 0 },          { 0.25f, 0.5f }, false, false },
        { TEXT("Cloudy"),       1.2f, { 0.45f, 0.7f }, { 0.0f, 0.2f },  { 0, 0 },          { 0.15f, 0.45f }, false, false },
        { TEXT("Overcast"),     0.9f, { 0.8f, 1.0f },  { 0.1f, 0.3f },  { 0, 0 },          { 0.1f, 0.4f }, false, false },
        { TEXT("Windy"),        0.5f, { 0.3f, 0.6f },  { 0.0f, 0.1f },  { 0, 0 },          { 0.6f, 0.9f }, false, false },
        { TEXT("Mist"),         0.8f, { 0.2f, 0.6f },  { 0.55f, 0.8f }, { 0, 0 },          { 0.0f, 0.1f }, true, false },
        { TEXT("Dense fog"),    0.4f, { 0.5f, 0.8f },  { 0.85f, 1.0f }, { 0, 0 },          { 0.0f, 0.06f }, true, false },
        { TEXT("Drizzle"),      0.7f, { 0.85f, 1.0f }, { 0.25f, 0.45f },{ 0.1f, 0.3f },   { 0.05f, 0.3f }, false, true },
        { TEXT("Rain"),         0.6f, { 0.9f, 1.0f },  { 0.2f, 0.35f }, { 0.35f, 0.65f }, { 0.2f, 0.5f }, false, true },
        { TEXT("Downpour"),     0.3f, { 1.0f, 1.0f },  { 0.25f, 0.4f }, { 0.75f, 1.0f },  { 0.5f, 0.9f }, false, true },
    };
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeCampLightTest, "QuietLake.World.CampMorningLight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeCampLightTest::RunTest(const FString& Parameters)
{
    const FVector Eye(LakeMap::Spots()[0].Location, LakeMap::SurfaceZ + 165.f);
    FLakeWeatherState Clear;
    Clear.Cloud = .08f;
    Clear.Fog = 0.f;
    auto Weight = [&](float Radius, float Altitude = 25.f)
    {
        const FVector View = Eye + FVector(Radius, 0, 0);
        return MorningLight(View, Altitude, Clear, Clear.Fog) * CampInfluence(View);
    };
    TestEqual(TEXT("Boardwalk"), Weight(0.f), 1.f);
    TestEqual(TEXT("From the lake"), Weight(905.f), 1.f);
    TestEqual(TEXT("Halfway through the bank transition"), Weight(2550.f), .5f);
    TestEqual(TEXT("Outside the camp"), Weight(3600.f), 0.f);
    TestEqual(TEXT("Below the surface"), MorningLight(Eye - FVector(0,0,200), 25.f, Clear, 0.f), 0.f);
    TestEqual(TEXT("Dawn"), Weight(0.f, 3.f), 0.f);
    TestEqual(TEXT("Noon"), Weight(0.f, 51.f), 0.f);
    TestEqual(TEXT("Thick fog"), MorningLight(Eye, 25.f, Clear, .75f), 0.f);
    const auto& Pier = LakeMap::Pier();
    const FVector Root(Pier.Root, LakeMap::SurfaceZ + 160.f);
    const FVector End = Root + FVector(Pier.Dir, 0) * Pier.Length;
    const FVector Shoreward = Root - FVector(Pier.Dir, 0) * 3400;
    TestEqual(TEXT("Pier ramp"), PierInfluence(Root), 1.f);
    TestEqual(TEXT("Pier tip"), PierInfluence(End), 1.f);
    TestEqual(TEXT("Village beyond approach"), PierInfluence(Shoreward), 0.f);
    TestEqual(TEXT("No pier influence at camp"), PierInfluence(Eye), 0.f);
    TestEqual(TEXT("No camp fill on pier"), CampInfluence(Root), 0.f);
    const FVector Alders(LakeMap::Spots()[2].Location, LakeMap::SurfaceZ + 163.f);
    TestEqual(TEXT("Alder approach"), AlderInfluence(Alders + FVector(1250,0,0)), 1.f);
    TestEqual(TEXT("Alder shade stays local"), AlderInfluence(Alders + FVector(3200,0,0)), 0.f);
    TestEqual(TEXT("No alder shade on pier"), AlderInfluence(Root), 0.f);
    TestEqual(TEXT("No alder shade at camp"), AlderInfluence(Eye), 0.f);
    const FVector Outflow(LakeMap::Spots()[3].Location, LakeMap::SurfaceZ + 166.f);
    TestEqual(TEXT("Outflow approach"), OutflowInfluence(Outflow + FVector(1480,0,0)), 1.f);
    TestEqual(TEXT("Outflow shade stays local"), OutflowInfluence(Outflow + FVector(3100,0,0)), 0.f);
    TestEqual(TEXT("No outflow shade at the alders"), OutflowInfluence(Alders), 0.f);
    Clear.Rain = DrizzleThreshold;
    TestEqual(TEXT("Drizzle"), Weight(0.f), 0.f);
    return true;
}
#endif

FLakeWeatherState FLakeWeatherState::Blend(const FLakeWeatherState& A, const FLakeWeatherState& B, float T)
{
    FLakeWeatherState R;
    R.Cloud = FMath::Lerp(A.Cloud, B.Cloud, T);
    R.Fog = FMath::Lerp(A.Fog, B.Fog, T);
    R.Rain = FMath::Lerp(A.Rain, B.Rain, T);
    R.Wind = FMath::Lerp(A.Wind, B.Wind, T);
    R.WindYaw = A.WindYaw + FMath::FindDeltaAngleDegrees(A.WindYaw, B.WindYaw) * T;
    return R;
}

ALakeWeather::ALakeWeather()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the camera has moved
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(2);
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALakeWeather::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ALakeWeather, ClockOriginServer);
    DOREPLIFETIME(ALakeWeather, ClockOriginHours);
    DOREPLIFETIME(ALakeWeather, From);
    DOREPLIFETIME(ALakeWeather, To);
    DOREPLIFETIME(ALakeWeather, BlendStart);
    DOREPLIFETIME(ALakeWeather, BlendSeconds);
    DOREPLIFETIME(ALakeWeather, WaterTemp);
    DOREPLIFETIME(ALakeWeather, Pressure);
    DOREPLIFETIME(ALakeWeather, Trend);
    DOREPLIFETIME(ALakeWeather, ChangeAt);
    DOREPLIFETIME(ALakeWeather, SkyAtChange);
}

ALakeWeather* ALakeWeather::Get(const UWorld* World)
{
    if (!World) return nullptr;
    for (TActorIterator<ALakeWeather> It(const_cast<UWorld*>(World)); It; ++It) return *It;
    return nullptr;
}

float ALakeWeather::ServerNow() const
{
    const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f);
}

float ALakeWeather::Hours() const
{
    const float H = ClockOriginHours + (ServerNow() - ClockOriginServer) / (DayMinutes * 60.0f) * 24.0f;
    return FMath::Fmod(FMath::Fmod(H, 24.0f) + 24.0f, 24.0f);
}

FLakeWeatherState ALakeWeather::Current() const
{
    const float T = FMath::Clamp((ServerNow() - BlendStart) / FMath::Max(0.01f, BlendSeconds), 0.0f, 1.0f);
    return FLakeWeatherState::Blend(From, To, FMath::SmoothStep(0.0f, 1.0f, T));
}

FVector ALakeWeather::SunDirection(float* OutElevation) const
{
    // Late summer at about 56 degrees north; solar noon at 13:00 local time.
    const float Lat = FMath::DegreesToRadians(56.0f), Dec = FMath::DegreesToRadians(17.0f);
    const float HourAngle = FMath::DegreesToRadians((Hours() - 13.0f) * 15.0f);
    const float SinE = FMath::Sin(Lat) * FMath::Sin(Dec) + FMath::Cos(Lat) * FMath::Cos(Dec) * FMath::Cos(HourAngle);
    const float E = FMath::Asin(FMath::Clamp(SinE, -1.0f, 1.0f));
    // Azimuth from north, clockwise.
    const float A = FMath::Atan2(FMath::Sin(HourAngle), FMath::Cos(HourAngle) * FMath::Sin(Lat) - FMath::Tan(Dec) * FMath::Cos(Lat)) + PI;
    if (OutElevation) *OutElevation = FMath::RadiansToDegrees(E);
    // World: +X east, +Y south (Unreal's yaw turns clockwise seen from above).
    return FVector(FMath::Cos(E) * FMath::Sin(A), -FMath::Cos(E) * FMath::Cos(A), FMath::Sin(E));
}

float ALakeWeather::Daylight() const
{
    float E;
    SunDirection(&E);
    return S(-6.0f, 4.0f, E);
}

float ALakeWeather::EffectiveFog() const
{
    const FLakeWeatherState W = Current();
    const float H = Hours();
    // Mist lies on the water on calm mornings and, less, after sunset.
    const float Morning = S(3.0f, 4.5f, H) * (1 - S(7.5f, 9.5f, H));
    const float Evening = S(20.5f, 22.5f, H) * 0.5f + (H < 3.0f ? 0.5f : 0.0f);
    return FMath::Clamp(W.Fog + (0.45f * Morning + 0.25f * Evening) * (1 - S(0.2f, 0.5f, W.Wind)) * (1 - W.Rain), 0.0f, 1.0f);
}

float ALakeWeather::TemperatureC() const
{
    const FLakeWeatherState W = Current();
    const float Day = Daylight();
    // Coolest before dawn, warmest mid-afternoon; rain and wind chill, clouds keep the night warm.
    float T = 17.0f + 6.0f * FMath::Cos(2 * PI * (Hours() - 15.0f) / 24.0f);
    T += -4.0f * W.Rain - 1.5f * W.Wind - 2.5f * W.Cloud * Day + 1.5f * W.Cloud * (1 - Day);
    return T;
}

FString ALakeWeather::Describe() const
{
    const FLakeWeatherState W = Current();
    const float FogNow = EffectiveFog();
    FString Sky;
    if (W.Rain > 0.75f) Sky = TEXT("Ливень");
    else if (W.Rain > 0.35f) Sky = TEXT("Дождь");
    else if (W.Rain > DrizzleThreshold) Sky = TEXT("Морось");
    else if (FogNow > 0.85f) Sky = TEXT("Густой туман");
    else if (FogNow > FogThreshold) Sky = TEXT("Туман");
    else if (FogNow > HazeThreshold) Sky = TEXT("Дымка");
    else if (W.Cloud > 0.8f) Sky = TEXT("Пасмурно");
    else if (W.Cloud > 0.45f) Sky = TEXT("Облачно");
    else Sky = Daylight() > 0.3f ? TEXT("Ясно") : TEXT("Ясная ночь");
    const int32 Ms = FMath::RoundToInt(WindSpeed());
    const FString WindText = Ms < 1 ? TEXT("штиль") : FString::Printf(TEXT("ветер %d м/с"), Ms);
    return Sky + TEXT("  ·  ") + WindText;
}

void ALakeWeather::SetHours(float NewHours)
{
    ClockOriginServer = ServerNow();
    ClockOriginHours = NewHours;
    ForceNetUpdate();
}

float ALakeWeather::Shock() const
{
    // How big the last change was: rain and wind count most.
    const float Size = FMath::Clamp(FMath::Abs(To.Cloud - From.Cloud) * 0.6f + FMath::Abs(To.Rain - From.Rain) * 1.2f
        + FMath::Abs(To.Wind - From.Wind) * 0.8f + FMath::Abs(To.Fog - From.Fog) * 0.3f, 0.0f, 1.0f);
    const float Now = ServerNow();
    if (Now < BlendStart) return 0;
    const float During = FMath::Clamp((Now - BlendStart) / FMath::Max(0.01f, BlendSeconds), 0.0f, 1.0f);
    const float AfterHours = (Now - BlendStart - BlendSeconds) * GameHoursPerSecond();
    return Size * (AfterHours < 0 ? During : 1 - S(0.0f, 3.0f, AfterHours));
}

float ALakeWeather::StableHours() const
{
    return FMath::Max(0.0f, (ServerNow() - BlendStart - BlendSeconds) * GameHoursPerSecond());
}

FFishConditions ALakeWeather::FishConditions() const
{
    const FLakeWeatherState W = Current();
    FFishConditions C;
    SunDirection(&C.SunElevation);
    C.bMorning = Hours() < 13.0f;
    C.Hour = Hours();
    C.WaterTempC = WaterTemp;
    C.Cloud = W.Cloud;
    C.Rain = W.Rain;
    C.Wind = W.Wind;
    C.Fog = EffectiveFog();
    C.PressureTrend = Trend;
    C.Shock = Shock();
    C.StableHours = StableHours();
    const FVector Dir = FRotator(0, W.WindYaw, 0).Vector();
    C.WindDir = FVector2D(Dir.X, Dir.Y);
    return C;
}

FVector ALakeWeather::WindVelocity() const
{
    const float T = ServerNow();
    const float Gust = 1 + 0.3f * FMath::Sin(T * 0.37f) * FMath::Sin(T * 1.13f + 1.0f);
    return FRotator(0, Current().WindYaw, 0).Vector() * WindSpeed() * 100 * Gust;
}

namespace
{
    /** How fast the clouds sail (km/s, x y) and reshape (z) in a weather. Up there the wind is
     *  stronger than by the water: 3 m/s in a calm, ~18 m/s in a gale. The noise is sampled against
     *  the drift, so the clouds go downwind. */
    FVector SkyVelocity(const FLakeWeatherState& W)
    {
        const FVector Dir = FRotator(0, W.WindYaw, 0).Vector();
        const float Speed = (3.0f + 15.0f * W.Wind) / 1000.0f;
        return FVector(-Dir.X * Speed, -Dir.Y * Speed, 0.4f + 0.8f * W.Wind);
    }
}

FVector ALakeWeather::SkyAt(float Now) const
{
    // The velocity follows the weather blend (smoothstep), so its integral is exact: the same drift
    // on every machine at the same server time, from replicated numbers only.
    const FVector V0 = SkyVelocity(From), V1 = SkyVelocity(To);
    const float Ends = BlendStart + BlendSeconds;
    FVector Sky = SkyAtChange + V0 * (FMath::Min(Now, BlendStart) - ChangeAt);
    if (Now > BlendStart)
    {
        const float U = FMath::Min((Now - BlendStart) / FMath::Max(0.01f, BlendSeconds), 1.0f);
        Sky += V0 * BlendSeconds * U + (V1 - V0) * BlendSeconds * (U * U * U - 0.5f * U * U * U * U);
    }
    if (Now > Ends) Sky += V1 * (Now - Ends);
    return Sky;
}

ALakeWeather::FCloudSky ALakeWeather::CloudSkyAt(float Now) const
{
    FCloudSky Sky;
    const FVector D = SkyAt(Now);
    Sky.Drift = FVector2D(D.X, D.Y);
    Sky.Phase = D.Z;
    // The front comes with the new wind: from FrontStartKm upwind when the change is set, over the
    // lake halfway through the blend. Its width matches the blend, so the clouds overhead turn into
    // the new ones just as the rain and the light do down by the water.
    const FVector Dir = FRotator(0, To.WindYaw, 0).Vector();
    Sky.FrontDir = FVector2D(Dir.X, Dir.Y);
    const float Middle = BlendStart + 0.5f * BlendSeconds;
    const float Speed = FrontStartKm / FMath::Max(1.0f, Middle - ChangeAt);
    Sky.FrontKm = Speed * (Now - Middle);
    Sky.FrontWidthKm = FMath::Clamp(Speed * 0.5f * BlendSeconds, 0.5f, 15.0f);
    return Sky;
}

float ALakeWeather::StormAmount() const
{
    const FLakeWeatherState W = Current();
    return S(0.6f, 0.95f, W.Rain) * S(0.6f, 0.9f, W.Cloud);
}

bool ALakeWeather::StrikeAt(float Now, FStrike& Out) const
{
    if (PreviewStrikeAt > 0 && Now >= PreviewStrikeAt && Now < PreviewStrikeAt + 1.0f)
    {
        Out.Time = PreviewStrikeAt; Out.DistanceKm = 2.0f; Out.Yaw = 30; Out.Seed = 7;
        return true;
    }
    if (PreviewStrikeAt > 0) return false;
    const float Storm = StormAmount();
    if (Storm <= 0) return false;
    // Half-second slots, each with its own seeded roll: a strike or none, and when in the slot.
    const int32 Slot = FMath::FloorToInt(Now / 0.5f);
    for (int32 J = Slot; J >= Slot - 2; --J)
    {
        FRandomStream R((int32)((uint32)J * 2654435761u ^ 0x5eed1234u));
        if (R.FRand() >= StrikeRate * 0.5f * Storm) continue;
        const float Time = J * 0.5f + R.FRand() * 0.5f;
        if (Time > Now || Now - Time >= 1.0f) continue;
        Out.Time = Time;
        Out.DistanceKm = FMath::Lerp(1.5f, 14.0f, R.FRand() * R.FRand() < 0.5f ? 0.6f + 0.4f * R.FRand() : R.FRand());
        Out.Yaw = R.FRandRange(0, 360);
        Out.Seed = R.RandHelper(1 << 20);
        return true;
    }
    return false;
}

float ALakeWeather::FlashAt(float Now) const
{
    FStrike Strike;
    if (!StrikeAt(Now, Strike)) return 0;
    // A stroke flickers: the first return, then one to three more along the same channel.
    FRandomStream R(Strike.Seed);
    const float T = Now - Strike.Time;
    float Light = 0, Delay = 0;
    const int32 Strokes = 2 + R.RandHelper(3);
    for (int32 I = 0; I < Strokes; ++I)
    {
        const float Amp = I == 0 ? 1.0f : R.FRandRange(0.35f, 0.9f);
        if (T >= Delay) Light += Amp * FMath::Exp(-(T - Delay) / 0.09f);
        Delay += R.FRandRange(0.05f, 0.16f);
    }
    return FMath::Min(1.5f, Light) * FMath::Clamp(3.0f / (Strike.DistanceKm + 1.0f), 0.15f, 1.0f);
}

void ALakeWeather::MarkChange()
{
    const float Now = ServerNow();
    SkyAtChange = SkyAt(Now);
    ChangeAt = Now;
}

void ALakeWeather::SetWeatherNow(const FLakeWeatherState& State)
{
    MarkChange();
    From = To = State;
    BlendStart = ServerNow() - 1;
    BlendSeconds = 0.01f;
    NextChange = ServerNow() + Random.FRandRange(240, 480);
    ForceNetUpdate();
}

void ALakeWeather::SetWeather(const FLakeWeatherState& State, float Seconds, float Delay)
{
    MarkChange();
    From = Current();
    To = State;
    BlendStart = ServerNow() + FMath::Max(0.0f, Delay);
    BlendSeconds = FMath::Max(0.01f, Seconds);
    NextChange = BlendStart + BlendSeconds + Random.FRandRange(240, 480);
    ForceNetUpdate();
}

void ALakeWeather::PickNextWeather()
{
    // Weighted roll: fog is likelier around dawn and at night, rain after a grey sky, and the
    // weather rarely jumps from clear straight into a downpour.
    const float H = Hours();
    const bool bFogHours = H < 8.5f || H > 21.0f;
    const float CloudNow = Current().Cloud;
    float Total = 0;
    float Weights[UE_ARRAY_COUNT(GPresets)];
    for (int32 I = 0; I < UE_ARRAY_COUNT(GPresets); ++I)
    {
        const FPreset& P = GPresets[I];
        float W = P.Weight;
        if (P.bFoggy) W *= bFogHours ? 2.5f : 0.4f;
        if (P.bRainy) W *= CloudNow > 0.7f ? 2.0f : CloudNow < 0.4f ? 0.25f : 1.0f;
        Weights[I] = W;
        Total += W;
    }
    float Roll = Random.FRandRange(0, Total);
    int32 Pick = 0;
    for (; Pick < UE_ARRAY_COUNT(GPresets) - 1 && Roll > Weights[Pick]; ++Pick) Roll -= Weights[Pick];
    const FPreset& P = GPresets[Pick];
    FLakeWeatherState Next;
    Next.Cloud = Random.FRandRange(P.Cloud.X, P.Cloud.Y);
    Next.Fog = Random.FRandRange(P.Fog.X, P.Fog.Y);
    Next.Rain = Random.FRandRange(P.Rain.X, P.Rain.Y);
    Next.Wind = Random.FRandRange(P.Wind.X, P.Wind.Y);
    Next.WindYaw = To.WindYaw + Random.FRandRange(-60, 60);
    // Rain and big changes come as a front: the pressure starts falling one to two game hours ahead.
    const FLakeWeatherState Now = Current();
    const bool bFront = P.bRainy || FMath::Abs(Next.Cloud - Now.Cloud) > 0.5f || FMath::Abs(Next.Wind - Now.Wind) > 0.4f;
    const float Delay = bFront ? Random.FRandRange(150, 300) : Random.FRandRange(10, 40);
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WEATHER next %s cloud=%.2f fog=%.2f rain=%.2f wind=%.2f in %.0f s"), P.Name, Next.Cloud, Next.Fog, Next.Rain, Next.Wind, Delay);
    SetWeather(Next, Random.FRandRange(60, 150), Delay);
}

void ALakeWeather::BeginPlay()
{
    Super::BeginPlay();
    Random.Initialize(FDateTime::Now().GetTicks() & 0x7fffffff);
    if (HasAuthority())
    {
        // The game opens on the misty dawn the lake was designed around.
        ClockOriginServer = ServerNow();
        ClockOriginHours = 5.5f;
        From = To = FLakeWeatherState();
        BlendStart = ChangeAt = ClockOriginServer;
        NextChange = ClockOriginServer + Random.FRandRange(300, 480);
    }
#if !UE_BUILD_SHIPPING
    // -WeatherPreview: a fixed set of times and weathers seen from the start spot, HUD on.
    // -NightPreview: only the night, at once — no waiting for the day to run through.
    const bool bNightOnly = FParse::Param(FCommandLine::Get(), TEXT("NightPreview"));
    const bool bCloudsOnly = FParse::Param(FCommandLine::Get(), TEXT("CloudPreview"));
    // -FrontPreview: a fair noon, then a downpour comes in over the lake from the far shore; frames
    // looking upwind as the front nears, passes overhead, and after.
    if (HasAuthority() && FParse::Param(FCommandLine::Get(), TEXT("FrontPreview")))
    {
        auto Look = [this](float Pitch, float Turn)
        {
            if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
                if (APawn* Pawn = PC->GetPawn())
                {
                    FVector2D Facing;
                    const FVector2D Spot = LakeMap::StartSpot(&Facing) - Facing * 250;
                    Pawn->SetActorLocation(FVector(Spot, LakeMap::Ground(Spot.X, Spot.Y) + 100));
                    PC->SetControlRotation(FRotator(Pitch, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)) + Turn, 0));
                }
        };
        FTimerHandle Start, Front;
        GetWorldTimerManager().SetTimer(Start, [this, Look]
        {
            FVector2D Facing;
            LakeMap::StartSpot(&Facing);
            FLakeWeatherState Fair;
            Fair.Cloud = 0.35f; Fair.Fog = 0.0f; Fair.Rain = 0.0f; Fair.Wind = 0.3f;
            // The wind blows from across the lake towards the angler.
            Fair.WindYaw = FMath::RadiansToDegrees(FMath::Atan2(-Facing.Y, -Facing.X));
            SetHours(12.0f);
            SetWeatherNow(Fair);
            NextChange = ServerNow() + 1e6f;
            Wetness = 0;
            Look(12, 0);
        }, 12.0f, false);
        GetWorldTimerManager().SetTimer(Front, [this]
        {
            FLakeWeatherState Storm = To;
            Storm.Cloud = 1.0f; Storm.Fog = 0.3f; Storm.Rain = 0.9f; Storm.Wind = 0.75f;
            SetWeather(Storm, 60.0f, 50.0f);
            NextChange = ServerNow() + 1e6f;
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_FRONT set: blend from %.0f s for 60 s"), ServerNow() + 50.0f);
        }, 20.0f, false);
        // Seconds after the front was set: at the horizon, nearing, over the lake, past.
        const float Shots[] = { 4, 25, 45, 60, 72, 82, 95, 120 };
        for (int32 I = 0; I < UE_ARRAY_COUNT(Shots); ++I)
        {
            FTimerHandle Measure, Snap;
            const float At = 20.0f + Shots[I];
            GetWorldTimerManager().SetTimer(Measure, [this] { PreviewFrameSeconds = 0; PreviewFrames = 0; bMeasureFrames = true; }, At - 3.0f, false);
            GetWorldTimerManager().SetTimer(Snap, [this, I, Look]
            {
                const FString File = FString::Printf(TEXT("Front_%d.png"), I + 1);
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / File, true, false);
                const FCloudSky Sky = CloudSkyAt(ServerNow());
                const FLakeWeatherState W = Current();
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_FRONT %s front %.1f km (width %.1f) | %s cloud %.2f rain %.2f | frame %.1f ms"), *File,
                    Sky.FrontKm, Sky.FrontWidthKm, *Describe(), W.Cloud, W.Rain, PreviewFrames > 0 ? PreviewFrameSeconds / PreviewFrames * 1000.0f : 0.0f);
                // The last frames look up at the storm overhead.
                if (I == UE_ARRAY_COUNT(Shots) - 3) Look(35, 0);
            }, At, false);
        }
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, 20.0f + Shots[UE_ARRAY_COUNT(Shots) - 1] + 2.0f, false);
    }
    if (HasAuthority() && (bNightOnly || bCloudsOnly || FParse::Param(FCommandLine::Get(), TEXT("WeatherPreview"))))
    {
        struct FShot { float Hours, Cloud, Fog, Rain, Wind; const TCHAR* File; float Turn = -25, Pitch = -4, Back = 250; bool bMoon = false; bool bStrike = false; bool bAir = false; };
        TArray<FShot> Shots = {
            { 5.8f,  0.3f, 0.7f, 0.0f, 0.05f, TEXT("Weather_Dawn.png") },
            { 12.5f, 0.15f, 0.0f, 0.0f, 0.3f, TEXT("Weather_Noon.png") },
            { 15.0f, 0.95f, 0.15f, 0.0f, 0.75f, TEXT("Weather_OvercastWind.png") },
            { 14.0f, 0.9f, 0.25f, 0.25f, 0.15f, TEXT("Weather_Drizzle.png") },
            { 16.0f, 1.0f, 0.3f, 1.0f, 0.85f, TEXT("Weather_Downpour.png") },
            { 20.6f, 0.25f, 0.05f, 0.0f, 0.1f, TEXT("Weather_Sunset.png") },
            { 23.5f, 0.1f, 0.1f, 0.0f, 0.05f, TEXT("Weather_Night.png") },
            { 1.5f,  0.5f, 0.9f, 0.0f, 0.0f, TEXT("Weather_NightFog.png") },
        };
        if (bNightOnly)
            Shots = {
                { 23.5f, 0.08f, 0.05f, 0.0f, 0.05f, TEXT("Night_Clear.png") },
                // Straight at the moon: the camera turns to the lunar light, stars and the disk around it.
                { 23.5f, 0.02f, 0.00f, 0.0f, 0.02f, TEXT("Night_Moon.png"), 0, 22, 250, true },
                { 1.5f,  0.5f,  0.9f,  0.0f, 0.0f,  TEXT("Night_Fog.png") },
            };
        // -CloudPreview: the sky, the camera tilted up over the lake: every kind of cloud the weather
        // brings, and the low sun lighting them.
        if (bCloudsOnly)
            Shots = {
                { 11.0f, 0.25f, 0.0f, 0.0f, 0.2f,  TEXT("Clouds_FairCumulus.png"), -25, 30 },
                { 13.0f, 0.5f,  0.0f, 0.0f, 0.35f, TEXT("Clouds_Cumulus.png"), 60, 30 },
                { 14.0f, 0.8f,  0.1f, 0.0f, 0.4f,  TEXT("Clouds_Broken.png"), -25, 30 },
                { 15.0f, 0.95f, 0.15f, 0.0f, 0.6f, TEXT("Clouds_Overcast.png"), -25, 30 },
                { 14.0f, 0.9f,  0.25f, 0.25f, 0.2f, TEXT("Clouds_Drizzle.png"), -25, 30 },
                { 16.0f, 1.0f,  0.3f, 1.0f, 0.85f, TEXT("Clouds_Storm.png"), -25, 30 },
                { 20.4f, 0.4f,  0.05f, 0.0f, 0.15f, TEXT("Clouds_Sunset.png"), 0, 15 },
                { 6.2f,  0.35f, 0.3f, 0.0f, 0.1f,  TEXT("Clouds_Dawn.png"), 0, 15 },
                // From 400 m up: the shadows of fair-weather cumulus on the water and the woods.
                { 12.5f, 0.35f, 0.0f, 0.0f, 0.3f,  TEXT("Clouds_Shadows.png"), 150, -38, 300, false, false, true },
                { 16.0f, 1.0f,  0.3f, 1.0f, 0.85f, TEXT("Clouds_Lightning.png"), -25, 20, 250, false, true },
                { 23.0f, 1.0f,  0.2f, 0.9f, 0.7f,  TEXT("Clouds_NightLightning.png"), -25, 15, 250, false, true },
                { 23.5f, 0.45f, 0.05f, 0.0f, 0.1f, TEXT("Clouds_Night.png"), 0, 25 },
            };
        // -CloudPreview -CloudQuick: only the four skies that show the shapes best, to iterate fast.
        if (bCloudsOnly && FParse::Param(FCommandLine::Get(), TEXT("CloudQuick")))
            Shots = {
                { 11.0f, 0.25f, 0.0f, 0.0f, 0.2f,  TEXT("Clouds_FairCumulus.png"), -25, 30 },
                { 13.0f, 0.5f,  0.0f, 0.0f, 0.35f, TEXT("Clouds_Cumulus.png"), 60, 30 },
                { 14.0f, 0.8f,  0.1f, 0.0f, 0.4f,  TEXT("Clouds_Broken.png"), -25, 30 },
                { 15.0f, 0.95f, 0.15f, 0.0f, 0.6f, TEXT("Clouds_Overcast.png"), -25, 30 },
                { 16.0f, 1.0f,  0.3f, 1.0f, 0.85f, TEXT("Clouds_Storm.png"), -25, 30 },
            };
        if (FParse::Param(FCommandLine::Get(), TEXT("GrassLightPreview")))
            Shots = {
                { 12.5f, 0.15f, 0, 0, 0.1f, TEXT("Grass_NoonAcross.png"), -60, -25, 1000 },
                { 12.5f, 0.15f, 0, 0, 0.1f, TEXT("Grass_NoonAway.png"), 120, -25, 1000 },
                { 18.0f, 0.15f, 0, 0, 0.1f, TEXT("Grass_LowSun.png"), 0, -25, 1000 },
                { 15.0f, 0.95f, 0.15f, 0, 0.1f, TEXT("Grass_Overcast.png"), -60, -25, 1000 },
            };
        const bool bGroundLight = FParse::Param(FCommandLine::Get(), TEXT("GroundLightPreview"));
        const bool bWaterLight = FParse::Param(FCommandLine::Get(), TEXT("WaterLightPreview"));
        const bool bRainGrass = FParse::Param(FCommandLine::Get(), TEXT("RainGrassTurnPreview"));
        const bool bRainReview = FParse::Param(FCommandLine::Get(), TEXT("RainReview"));
        const bool bRainFrames = bRainReview && FParse::Param(FCommandLine::Get(), TEXT("RainFrames"));
        const bool bRainTurn = bRainGrass || FParse::Param(FCommandLine::Get(), TEXT("RainTurnPreview"));
        const bool bRayTracingPreview = FParse::Param(FCommandLine::Get(), TEXT("RayTracingPreview"));
        if (bGroundLight)
            Shots = {
                { 19.0f, 0.02f, 0, 0, 0, TEXT("GroundLight_Sun.png") },
                { 23.5f, 0.02f, 0, 0, 0, TEXT("GroundLight_Moon.png"), 0, 0, 0, true }
            };
        if (bWaterLight)
        {
            Shots = {
                { 19.0f, 0.02f, 0, 0, 0.08f, TEXT("WaterLight_Sun_Clear.png") },
                { 19.0f, 0.65f, 0, 0, 0.08f, TEXT("WaterLight_Sun_Broken.png") },
                { 19.0f, 0.98f, 0, 0, 0.08f, TEXT("WaterLight_Sun_Overcast.png") },
                { 19.0f, 0.55f, 0.95f, 0, 0.08f, TEXT("WaterLight_Sun_Fog.png") },
                { 1.25f, 0.02f, 0, 0, 0.08f, TEXT("WaterLight_Moon_Clear.png"), 0, 0, 0, true },
                { 1.25f, 0.65f, 0, 0, 0.08f, TEXT("WaterLight_Moon_Broken.png"), 0, 0, 0, true },
                { 1.25f, 0.98f, 0, 0, 0.08f, TEXT("WaterLight_Moon_Overcast.png"), 0, 0, 0, true },
                { 1.25f, 0.55f, 0.95f, 0, 0.08f, TEXT("WaterLight_Moon_Fog.png"), 0, 0, 0, true }
            };
        }
        if (bRainTurn)
            Shots = {
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainTurn_East.png"), 0, -16 },
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainTurn_West.png"), 180, -16 },
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainTurn_North.png"), -90, -16 },
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainTurn_South.png"), 90, -16 },
                { 13, 0.94f, 0.1f, 0.18f, 0.18f, TEXT("RainTurn_Drizzle.png"), 90, -36 },
                { 13, 0.94f, 0.1f, 0.0f, 0.18f, TEXT("RainTurn_Dry.png"), 90, -36 },
            };
        if (bRayTracingPreview)
            Shots = {
                { 12.5f, 0.1f, 0, 0, 0.05f, TEXT("RayTracing_Houses.png"), 90, -10 },
                { 23.5f, 0.1f, 0, 0, 0.05f, TEXT("RayTracing_Campfire.png") },
            };
        if (bRainGrass)
            Shots = {
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainGrass_Before.png"), 0, -6 },
                { 13, 0.94f, 0.1f, 0.8f, 0.18f, TEXT("RainGrass_Settled.png"), 180, -37 },
            };
        // -WeatherPreview -RainReview, optionally -RainFrames -UseFixedTimeStep -FPS=24.
        if (bRainReview)
            Shots = {
                { 14, .90f, .07f, .16f, .10f, TEXT("Rain_Mist.png"), -68, -32 },
                { 14, .96f, .12f, .53f, .26f, TEXT("Rain_Shore.png"), 16, -7 },
                { 14, .98f, .14f, .58f, .17f, TEXT("Rain_Rings.png"), -68, -32 },
                { 14, 1.f, .23f, .92f, .54f, TEXT("Rain_Squall.png"), -55, -13 },
            };
        // The night run does not wait for the day: the first pose is set as soon as the world exists.
        // Ten seconds per night frame, and the camera is already in place ten seconds before the
        // shot: the auto exposure needs that long to settle, so each frame shows what the player
        // actually sees rather than a moment mid-adaptation.
        const float First = bNightOnly ? 12.0f : 18.0f;
        const float Gap = bNightOnly || bRainFrames ? 12.0f : 9.0f;
        const float PoseLead = bNightOnly ? 10.0f : 7.0f;
        for (int32 I = 0; I < Shots.Num(); ++I)
        {
            const FShot Shot = Shots[I];
            const float At = First + I * Gap;
            const bool bCampfireShot = bRayTracingPreview && I == 1;
            const bool bOverWater = bRainReview && I != 1;
            FTimerHandle Pose, Snap;
            GetWorldTimerManager().SetTimer(Pose, [this, Shot, PoseLead, bGroundLight, bWaterLight, bRainTurn, bRainGrass, bRayTracingPreview, bCampfireShot, bOverWater, bRainReview]
            {
                FLakeWeatherState W;
                W.Cloud = Shot.Cloud; W.Fog = Shot.Fog; W.Rain = Shot.Rain; W.Wind = Shot.Wind; W.WindYaw = 60;
                MarkChange();
                From = To = W;
                BlendStart = ServerNow();
                NextChange = BlendStart + 1e6f;
                SetHours(Shot.Hours);
                Wetness = Shot.Rain > 0 ? 0.8f : 0.0f;
                // A close strike right as the frame is taken; no other strikes meanwhile.
                PreviewStrikeAt = Shot.bStrike ? ServerNow() + PoseLead - 0.12f : -1.0f;
                if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
                    if (APawn* Pawn = PC->GetPawn())
                    {
                        if (bRainReview && PC->MyHUD) PC->MyHUD->bShowHUD = false;
                        if (bCampfireShot)
                        {
                            PC->SetViewTarget(Pawn);
                            for (TActorIterator<ALakeCampfire> Fire(GetWorld()); Fire; ++Fire)
                            {
                                PC->SetControlRotation((Fire->GetActorLocation() - Pawn->GetPawnViewLocation()).Rotation());
                                Fire->ToggleFrom(*Pawn);
                                break;
                            }
                            return;
                        }
                        if (bOverWater || bRainTurn || bRayTracingPreview)
                        {
                            ACameraActor* Cam = Cast<ACameraActor>(PC->GetViewTarget());
                            if (!Cam) Cam = GetWorld()->SpawnActor<ACameraActor>();
                            if (Cam)
                            {
                                const FVector2D Meadow(8400, 18250);
                                const FVector Eye = bRainGrass
                                    ? FVector(Meadow, LakeMap::Ground(Meadow.X, Meadow.Y) + 165)
                                    : FVector(LakeMap::Centre, LakeMap::SurfaceZ + 160);
                                Cam->SetActorLocationAndRotation(bOverWater ? FVector(-4760, -21, LakeMap::SurfaceZ + 155) : Eye,
                                    FRotator(Shot.Pitch, Shot.Turn, 0));
                                PC->SetViewTarget(Cam);
                                if (Shot.Turn == 180)
                                {
                                    FTimerHandle FirstFrame;
                                    GetWorldTimerManager().SetTimer(FirstFrame, [bRainGrass] {
                                        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / (bRainGrass ? TEXT("RainGrass_JustTurned.png") : TEXT("RainTurn_JustTurned.png")), true, false);
                                    }, 0.1f, false);
                                }
                            }
                            return;
                        }
                        if (bGroundLight || bWaterLight)
                        {
                            const FVector2D Meadow(8400, 18250);
                            const FVector Eye = bWaterLight ? FVector(LakeMap::Centre, LakeMap::SurfaceZ + 165)
                                : FVector(Meadow, LakeMap::Ground(Meadow.X, Meadow.Y) + 165);
                            const FVector SunDir = SunDirection();
                            const FVector LightDir = Shot.bMoon
                                ? FVector(-SunDir.X, -SunDir.Y, FMath::Max(0.3f, -SunDir.Z * 0.8f + 0.2f)) : SunDir;
                            FRotator View = LightDir.Rotation();
                            View.Pitch = bWaterLight ? 0 : View.Pitch - 16;
                            if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, View))
                            {
                                if (bWaterLight) Cam->GetCameraComponent()->SetFieldOfView(100);
                                PC->SetViewTarget(Cam);
                            }
                            return;
                        }
                        if (Shot.bAir)
                        {
                            // A camera high over the shore behind the angler, looking out over the lake.
                            FVector2D Facing;
                            const FVector2D Spot = LakeMap::StartSpot(&Facing) - Facing * Shot.Back;
                            FActorSpawnParameters Params;
                            Params.ObjectFlags |= RF_Transient;
                            ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(Spot, 40000),
                                FRotator(Shot.Pitch, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)) + Shot.Turn, 0), Params);
                            PC->SetViewTarget(Camera);
                            return;
                        }
                        if (PC->GetViewTarget() != Pawn) PC->SetViewTarget(Pawn);
                        FVector2D Facing;
                        const FVector2D Spot = LakeMap::StartSpot(&Facing) - Facing * Shot.Back;
                        Pawn->SetActorLocation(FVector(Spot, LakeMap::Ground(Spot.X, Spot.Y) + 100));
                        FRotator View(Shot.Pitch, FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X)) + Shot.Turn, 0);
                        if (Shot.bMoon && Moon)
                        {
                            // The light shines from the moon, so the moon itself is the opposite way.
                            const FVector ToMoon = -Moon->GetForwardVector();
                            View = FRotator(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToMoon.Z, -1.0f, 1.0f))),
                                           FMath::RadiansToDegrees(FMath::Atan2(ToMoon.Y, ToMoon.X)), 0);
                        }
                        PC->SetControlRotation(View);
                    }
            }, At - PoseLead, false);
            // Frame time over the last 4 s before the shot (logged with it).
            FTimerHandle Measure;
            GetWorldTimerManager().SetTimer(Measure, [this] { PreviewFrameSeconds = 0; PreviewFrames = 0; bMeasureFrames = true; }, At - 4.0f, false);
            if (bRainFrames)
                for (int32 Frame = 0; Frame < 72; ++Frame)
                {
                    const FString File = FString::Printf(TEXT("RainFrames/%s_%03d.png"), *FPaths::GetBaseFilename(Shot.File), Frame);
                    FTimerHandle Capture;
                    GetWorldTimerManager().SetTimer(Capture, [File] {
                        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / File, false, false);
                    }, At + (Frame + 1.5f) / 24.f, false);
                }
            GetWorldTimerManager().SetTimer(Snap, [this, Shot, bRainReview]
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Shot.File, !bRainReview, false);
                const FFishConditions C = FishConditions();
                FString Bite;
                for (int32 Sp = 0; Sp < LakeFish::NumSpecies(); ++Sp) Bite += FString::Printf(TEXT(" %s %.2f"), *LakeFish::Info((EFishSpecies)Sp).Id, LakeFish::Activity((EFishSpecies)Sp, C));
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WEATHER_SHOT %s %s %.0f C | frame %.1f ms | bite:%s"), Shot.File, *Describe(), TemperatureC(),
                    PreviewFrames > 0 ? PreviewFrameSeconds / PreviewFrames * 1000.0f : 0.0f, *Bite);
            }, At, false);
        }
        FTimerHandle Exit;
        GetWorldTimerManager().SetTimer(Exit, [] { FPlatformMisc::RequestExit(false); }, First + Shots.Num() * Gap + 1.5f, false);
    }
#endif
}

void ALakeWeather::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bMeasureFrames) { PreviewFrameSeconds += DeltaSeconds; ++PreviewFrames; }
    if (HasAuthority() && ServerNow() >= NextChange) PickNextWeather();
    // Every half minute of server time each machine logs the sky at that exact moment: the lines
    // of the server and the clients must agree (Tools/TestNetwork.ps1 logs).
    const int32 Half = FMath::FloorToInt(ServerNow() / 30.0f);
    if (Half != LastSyncLog && Half > 0)
    {
        LastSyncLog = Half;
        const FCloudSky Sky = CloudSkyAt(Half * 30.0f);
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_CLOUD_SYNC t=%d drift=%.4f,%.4f phase=%.3f front=%.3f km width=%.2f"),
            Half * 30, Sky.Drift.X, Sky.Drift.Y, Sky.Phase, Sky.FrontKm, Sky.FrontWidthKm);
    }
    if (HasAuthority())
    {
        // Pressure heads for the level of the weather that is coming (so it falls before the rain),
        // at most 2.5 mm per game hour; the water warms and cools a few hours behind the air.
        const float Hours = DeltaSeconds * GameHoursPerSecond();
        const float Target = 762.0f - 9.0f * To.Cloud - 13.0f * To.Rain - 5.0f * To.Wind + 3.0f * To.Fog * (1 - To.Rain);
        const float Rate = FMath::Clamp((Target - Pressure) / 2.5f, -2.5f, 2.5f);
        Pressure += Rate * Hours;
        Trend = FMath::FInterpTo(Trend, Rate, DeltaSeconds, 0.5f);
        WaterTemp += (0.35f * TemperatureC() + 0.65f * 23.0f - WaterTemp) * Hours / 5.0f;   // a warm, shallow summer pond: about +20..+22
    }
    // Diagnostic for the network test: every machine reports the same clock and weather.
    if (!bLoggedClock && GetWorld()->GetTimeSeconds() > 7)
    {
        bLoggedClock = true;
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_CLOCK %.2f h, %s, %.0f C, water %.1f C, %.0f mm (netmode %d)"), Hours(), *Describe(), TemperatureC(), WaterTemp, Pressure, (int32)GetNetMode());
    }
    if (GetNetMode() != NM_DedicatedServer) ApplyToWorld(DeltaSeconds);
}

void ALakeWeather::EndPlay(const EEndPlayReason::Type Reason)
{
    UpdateReflections(false, 0.f);
    Super::EndPlay(Reason);
}

void ALakeWeather::UpdateReflections(bool bHardware, float Rain)
{
    // Rain haze starts at the drizzle threshold. Switch while it is still
    // faint, before the fog on off-screen rays washes out the far bank.
    const bool bSkipFog = bHardware && Rain > DrizzleThreshold;
    if (bHardware == bTracingReflections && bSkipFog == bSkipRainFog) return;

    auto Override = [](const TCHAR* Name, int32 Value, bool bActive)
    {
        static const FName Tag(TEXT("QuietLakeReflections"));
        if (IConsoleVariable* Option = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            if (bActive) Option->Set(Value, ECVF_SetByGameOverride, Tag);
            else Option->Unset(ECVF_SetByGameOverride, Tag);
        }
    };
    if (bHardware != bTracingReflections)
    {
        // Use the same canopy and lighting on either side of the screen edge.
        Override(TEXT("r.Lumen.Reflections.ScreenTraces"), 0, bHardware);
        Override(TEXT("r.Lumen.HardwareRayTracing.HitLighting.Skylight"), 1, bHardware);
        Override(TEXT("r.Water.SingleLayer.Reflection.Denoising"), 1, bHardware);
        if (IsValid(ExposureVolume))
        {
            auto& PP = ExposureVolume->Settings;
            PP.bOverride_LumenRayLightingMode = bHardware;
            PP.LumenRayLightingMode = ELumenRayLightingModeOverride::HitLightingForReflections;
            PP.bOverride_LumenMaxTraceDistance = bHardware;
            PP.LumenMaxTraceDistance = 33000.f;
        }
        bTracingReflections = bHardware;
    }
    if (bSkipFog != bSkipRainFog)
    {
        Override(TEXT("r.Lumen.HeightFog"), 0, bSkipFog);
        bSkipRainFog = bSkipFog;
    }
}

void ALakeWeather::ApplyToWorld(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!bBound)
    {
        // The environment spawns the sky on every machine; take it over once it exists.
        for (TActorIterator<ADirectionalLight> It(World); It && !Sun; ++It) Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
        if (!Sun) return;
        for (TActorIterator<ASkyAtmosphere> It(World); It; ++It) Atmosphere = It->GetComponent();
        for (TActorIterator<ASkyLight> It(World); It; ++It) SkyLight = It->GetLightComponent();
        for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) Fog = It->GetComponent();
        if (Fog && !FParse::Param(FCommandLine::Get(), TEXT("NoLakeMist")))
        {
            // XY and radius in cm. Separate patches leave breaks between the open water and bays.
            const FVector Patches[] = {
                {-17800, 6900, 2350}, {-13700, 4900, 3100}, {-11500, 9600, 2700},
                {-22500, 1500, 3300}, {7200, -15400, 950}, {19900, -2000, 3300},
                {27500, 5600, 850}
            };
            for (const FVector& Patch : Patches)
            {
                auto* Mist = NewObject<ULocalFogVolumeComponent>(this);
                Mist->SetWorldLocation(FVector(Patch.X, Patch.Y, LakeMap::SurfaceZ + 95));
                Mist->SetWorldScale3D(FVector(Patch.Z / ULocalFogVolumeComponent::GetBaseVolumeSize()));
                Mist->SetHeightFogFalloff(Patch.Z / 1.4f); // approximately 1.4 m exponential falloff
                Mist->SetRadialFogExtinction(0);
                Mist->SetHeightFogExtinction(0);
                Mist->SetFogAlbedo(FLinearColor(0.82f, 0.88f, 0.91f));
                Mist->RegisterComponent();
                LakeMist.Add(Mist);
            }
        }
        for (TActorIterator<AVolumetricCloud> It(World); It; ++It) Clouds = It->FindComponentByClass<UVolumetricCloudComponent>();
        // The sun casts the clouds' shadows on the ground and the water: the default 512 map over
        // 25 km, ~50 m a texel, fine enough for the shadow of a single cumulus.
        Sun->bCastCloudShadows = true;
        Sun->CloudShadowExtent = 25.0f;
        Sun->MarkRenderStateDirty();
        // Lightning: the clouds glow from within (the material's Flash), and this light gives the
        // ground its blink: shown only while it flashes; no shadows. Not an atmosphere light: as
        // one it lit the whole atmosphere and the sky flashed clear blue.
        Lightning = NewObject<UDirectionalLightComponent>(this);
        Lightning->SetupAttachment(RootComponent);
        Lightning->SetMobility(EComponentMobility::Movable);
        Lightning->SetAtmosphereSunLight(false);
        Lightning->SetForwardShadingPriority(-1);
        Lightning->SetCastShadows(false);
        Lightning->SetLightColor(FLinearColor(0.78f, 0.84f, 1.0f));
        Lightning->SetLightSourceAngle(10.0f);
        Lightning->SetIntensity(0);
        Lightning->SetVisibility(false);
        Lightning->RegisterComponent();

        // Broad diffuse bounce through the alder and the reeds. No specular dots
        // on the lake, shadow maps, fog cones or contributions to the GI cache.
        const auto& Site = LakeMap::Spots()[0];
        auto AtCamp = [&Site](FVector P)
        {
            const FVector2D Side(-Site.Outward.Y, Site.Outward.X);
            const FVector2D XY = Site.Location + Site.Outward * P.X + Side * P.Y;
            return FVector(XY, LakeMap::SurfaceZ + P.Z);
        };
        auto Fill = [this, &AtCamp](FVector LocalSource, FVector LocalTarget, float Angle, FLinearColor Tint)
        {
            auto* Light = NewObject<USpotLightComponent>(this);
            Light->SetupAttachment(RootComponent);
            const FVector FromPoint = AtCamp(LocalSource);
            const FVector Aim = AtCamp(LocalTarget) - FromPoint;
            Light->SetWorldLocationAndRotation(FromPoint, Aim.Rotation());
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            // Soften the falloff just past the lit surface so the far wall stays dark.
            Light->SetAttenuationRadius(Aim.Size() * 1.31f);
            Light->SetOuterConeAngle(Angle);
            Light->SetInnerConeAngle(5.f);
            Light->SetLightColor(Tint);
            Light->SetSpecularScale(0.f);
            Light->SetIndirectLightingIntensity(0.f);
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->SetAffectTranslucentLighting(false);
            Light->SetCastShadows(false);
            Light->SetIntensity(0.f);
            Light->SetVisibility(false);
            Light->RegisterComponent();
            return Light;
        };
        CanvasFill = Fill({487, -410, 287}, {609, -264, 116}, 32.f, FLinearColor(1.f, .34f, .065f));
        ReedFill = Fill({-364, -395, 469}, {33, -394, 42}, 48.f, FLinearColor(1.f, .69f, .22f));
        TrailFill = Fill({345, -257, 545}, {423, 58, 47}, 28.f, FLinearColor(1.f, .91f, .66f));

        for (const TCHAR* Name : { TEXT("A_ThunderNear"), TEXT("A_ThunderMid"), TEXT("A_ThunderFar") })
            ThunderSounds.Add(LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)));
        for (TActorIterator<APostProcessVolume> It(World); It; ++It) Post = *It;
        for (TActorIterator<ALakeEnvironment> It(World); It; ++It)
        {
            TInlineComponentArray<UAudioComponent*> Audio(*It);
            for (UAudioComponent* A : Audio)
            {
                const FString Name = A->Sound ? A->Sound->GetName() : FString();
                if (Name == TEXT("A_Wind")) WindSound = A;
                    }
        }
        // The water renderer only receives cloud shadows from an indexed atmosphere light.
        // The night sky material draws the lunar disk itself.
        auto* MoonActor = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 3000), FRotator(-30, 0, 0));
        MoonActor->SetMobility(EComponentMobility::Movable);
        Moon = Cast<UDirectionalLightComponent>(MoonActor->GetLightComponent());
        Moon->SetAtmosphereSunLightIndex(1);
        Moon->SetAtmosphereSunDiskColorScale(FLinearColor::Black);
        Moon->SetAtmosphereSunLight(true);
        Moon->bCastCloudShadows = true;
        Moon->CloudShadowExtent = Sun->CloudShadowExtent;
        Moon->CloudScatteredLuminanceScale = FLinearColor(0.16f, 0.16f, 0.16f);
        // Below the sun's priority, so the two directional lights never compete for forward shading.
        Moon->SetForwardShadingPriority(0);
        Moon->SetLightColor(FLinearColor(0.62f, 0.72f, 1.0f));
        Moon->SetLightSourceAngle(0.5f);
        Moon->SetCastShadows(true);
        if (UMaterialInterface* SkyBase = FParse::Param(FCommandLine::Get(), TEXT("NoNightSky")) ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weather/M_NightSky.M_NightSky")))
        {
            NightSky = NewObject<UStaticMeshComponent>(this);
            NightSky->SetupAttachment(RootComponent);
            NightSky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
            // Put the sky behind the cloud layer, including oblique paths near the horizon.
            NightSky->SetWorldScale3D(FVector(450000));
            NightSky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            NightSky->SetCastShadow(false);
            NightSky->SetAffectDynamicIndirectLighting(false);
            NightSky->SetAffectDistanceFieldLighting(false);
            NightSky->bVisibleInRayTracing = false;
            NightSkyMaterial = UMaterialInstanceDynamic::Create(SkyBase, this);
            NightSky->SetMaterial(0, NightSkyMaterial);
            NightSky->RegisterComponent();
        }
        if (Clouds)
        {
            // Our own cloud material (Tools/CreateCloudMaterial.py): cumulus, stratus and storm
            // clouds mixed by the weather, drifting with the wind. The layer starts at 0.8 km and is
            // 9 km thick, room for storm towers; light reaching every sample is reddened by the
            // atmosphere, so the clouds glow at sunset.
            // The engine's authored cloud material is the default look: its noise layers and
            // height profiles already give the rounded cumulus of the reference skies, and the
            // weather only has to move its coverage, density and storminess. Our own material is
            // kept under -OwnClouds for experiments (it has fronts, in-cloud lightning and a
            // moonlit glow, but its shaped heaps never read as well as the authored ones).
            const bool bWantOwnClouds = FParse::Param(FCommandLine::Get(), TEXT("OwnClouds"));
            UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, bWantOwnClouds
                ? TEXT("/Game/Weather/M_LakeClouds.M_LakeClouds")
                : TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
            if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
            if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weather/M_LakeClouds.M_LakeClouds"));
            if (Base)
            {
                CloudMaterial = UMaterialInstanceDynamic::Create(Base, this);
                Clouds->SetMaterial(CloudMaterial);
                // The authored material's noise tiling (its own default is 256): a smaller value makes
                // the heaps bigger, which is what the reference cumulus need.
                CloudMaterial->SetScalarParameterValue(TEXT("Layout_CloudGlobalScale"), 150.0f);
                bOwnClouds = Base->GetName() == TEXT("M_LakeClouds");
            }
            if (bOwnClouds)
            {
                Clouds->SetLayerBottomAltitude(1.0f);
                Clouds->SetLayerHeight(9.0f);
                Clouds->SetbUsePerSampleAtmosphericLightTransmittance(true);
                // More steps through the cloud than the default: smooth billows instead of grain.
                Clouds->SetViewSampleCountScale(3.5f);
                Clouds->SetShadowViewSampleCountScale(3.0f);
            }
            else
            {
                // The engine material: a cumulus layer from about 1.4 km up, five kilometres thick.
                Clouds->SetLayerBottomAltitude(1.8f);
                Clouds->SetLayerHeight(4.0f);
                Clouds->SetbUsePerSampleAtmosphericLightTransmittance(true);
                Clouds->SetViewSampleCountScale(2.5f);
                Clouds->SetShadowViewSampleCountScale(2.0f);
            }
        }
        WeatherParameters = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Weather/MPC_Weather.MPC_Weather"));
        RainTiles = NewObject<UInstancedStaticMeshComponent>(this);
        RainTiles->SetupAttachment(RootComponent);
        RainTiles->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Weather/SM_RainTile.SM_RainTile")));
        RainTiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RainTiles->SetCastShadow(false);
        RainTiles->SetCanEverAffectNavigation(false);
        RainTiles->SetUsingAbsoluteLocation(true);
        // Independently seeded populations share the same mesh. The material
        // collapses inactive drops before rasterization in lighter weather.
        RainTiles->SetNumCustomDataFloats(1);
        RainTiles->SetBoundsScale(1.6f);
        constexpr float RainTileSize = 1200;
        for (int32 Y = -2; Y <= 2; ++Y)
            for (int32 X = -2; X <= 2; ++X)
                for (int32 Layer = 0; Layer < 5; ++Layer)
                {
                    const int32 Index = RainTiles->AddInstance(FTransform(FVector(X * RainTileSize, Y * RainTileSize, 0)));
                    RainTiles->SetCustomDataValue(Index, 0, float(Layer));
                }
        RainTiles->RegisterComponent();
        RainMaterial = RainTiles->CreateDynamicMaterialInstance(0);
        auto Sound = [this](const TCHAR* Name)
        {
            auto* A = NewObject<UAudioComponent>(this);
            A->SetupAttachment(RootComponent);
            A->SetSound(LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)));
            A->SetVolumeMultiplier(0.001f);
            A->bAutoActivate = false;
            A->RegisterComponent();
            A->Play();
            return A;
        };
        RainLightSound = Sound(TEXT("A_RainLight"));
        RainHeavySound = Sound(TEXT("A_RainHeavy"));
        CricketSound = Sound(TEXT("A_Crickets"));
        // The exposure needs its own unbound volume: the world already has the look volume and the
        // underwater murk volume (weight 0 on land), and writing the exposure into those either did
        // nothing or was overridden — the night lighting changes had no visible effect at all.
        FActorSpawnParameters PostParams;
        PostParams.ObjectFlags |= RF_Transient;
        ExposureVolume = World->SpawnActor<APostProcessVolume>(PostParams);
        if (ExposureVolume)
        {
            ExposureVolume->bUnbound = true;
            ExposureVolume->BlendWeight = 1.0f;
            ExposureVolume->Priority = 5.0f;   // above the look volume (0), below the murk (10)
            ExposureVolume->Settings.bOverride_AutoExposureBias = true;
            ExposureVolume->Settings.bOverride_AutoExposureMethod = true;
            ExposureVolume->Settings.bOverride_AutoExposureSpeedUp = true;
            ExposureVolume->Settings.bOverride_AutoExposureSpeedDown = true;
            ExposureVolume->Settings.bOverride_ColorGammaShadows = true;
        }
        bBound = true;
    }

    const FLakeWeatherState W = Current();
    UpdateReflections(IsRayTracingEnabled(), W.Rain);
    const float FogNow = EffectiveFog();
    const float MistVisibility = S(HazeThreshold, FogThreshold, FogNow);
    const float FogVisibility = FMath::Max(MistVisibility, S(DrizzleThreshold, 0.35f, W.Rain));
    float Elevation;
    const FVector ToSun = SunDirection(&Elevation);
    const float Day = S(-6.0f, 4.0f, Elevation);
    const float Night = 1 - S(-12.0f, -2.0f, Elevation);
    // On the eastern ascent the moon fades before the sun clears the horizon.
    // Bridge that gap with diffuse blue skylight through the second atmosphere
    // light. Its disk, direct lighting and reflection still follow the real night.
    const bool bMorning = ToSun.X > 0.f;
    const float Dawn = bMorning ? S(-9.f, -1.5f, Elevation) * (1.f - S(0.f, 6.f, Elevation)) : 0.f;
    const float SkyFill = Night + Dawn;
    const float Overcast = FMath::Max(W.Cloud, W.Rain);
    const float DirectVisibility = (1 - S(0.35f, 0.95f, Overcast)) * (1 - S(0.2f, 0.85f, FogNow));
    FVector Camera = FVector::ZeroVector;
    if (APlayerController* PC = World->GetFirstPlayerController())
        if (PC->PlayerCameraManager) Camera = PC->PlayerCameraManager->GetCameraLocation();
    const float Morning = bMorning ? MorningLight(Camera, Elevation, W, FogNow) : 0.f;
    const float Camp = Morning * CampInfluence(Camera);
    const float Alders = Morning * AlderInfluence(Camera);
    const float Outflow = Morning * OutflowInfluence(Camera);
    const float Shores = Morning > 0.f ? Morning * ShoreInfluence(Camera) : 0.f;
    const float SoftLight = FMath::Max3(Camp, .62f * Morning * PierInfluence(Camera), FMath::Max3(Alders, Outflow, Shores));
    if (NightSkyMaterial && NightSky)
    {
        const FVector ToMoon = FVector(-ToSun.X, -ToSun.Y, FMath::Max(0.3f, -ToSun.Z * 0.8f + 0.2f)).GetSafeNormal();
        NightSkyMaterial->SetVectorParameterValue(TEXT("MoonDirection"), FLinearColor(ToMoon.X, ToMoon.Y, ToMoon.Z));
        NightSkyMaterial->SetScalarParameterValue(TEXT("Visibility"), Night * DirectVisibility);
        NightSkyMaterial->SetScalarParameterValue(TEXT("NightAmbient"), Night * FMath::Lerp(1.0f, 0.58f, Overcast));
        NightSky->SetVisibility(Night > 0.001f);
        NightSky->SetWorldLocation(Camera);
    }

    // Changes are applied in small steps only: every update of a light, the sky or the fog throws
    // away cached shadow pages and sky captures, which is expensive. The sun moves 0.125 degrees a
    // second, so a step of 0.15 degrees is invisible.
    auto Changed = [](float& Last, float Now, float Step)
    {
        if (Last == Now || (Now != 0 && FMath::Abs(Now - Last) < Step)) return false;
        Last = Now;
        return true;
    };
    // Two directional lights (the sun and the moon): the engine wants exactly one of them as the
    // forward shading light for translucency, the water and the volumetric fog, or it warns that
    // they compete. Whoever lights the scene wins — the sun by day, the moon at night.
    const int32 SunMain = Day > 0.35f ? 1 : 0;
    if (SunMain != ForwardMain)
    {
        ForwardMain = SunMain;
        if (Sun) Sun->SetForwardShadingPriority(SunMain);
        if (Moon) Moon->SetForwardShadingPriority(1 - SunMain);
    }
    // Do not leave a partial grade in the thresholded light caches after leaving the bank.
    if (Camp == 0.f && LastCampFill > 0.f)
        LastDirectVisibility = LastSunAngle = LastSunTemp = LastSky = -1.f;
    if (Changed(LastCampFill, Camp, .01f))
    {
        CanvasFill->SetVisibility(Camp > 0.f);
        CanvasFill->SetIntensity(19.f * Camp);
        ReedFill->SetVisibility(Camp > 0.f);
        ReedFill->SetIntensity(105.f * Camp);
        TrailFill->SetVisibility(Camp > 0.f);
        TrailFill->SetIntensity(82.f * Camp);
    }
    // Sun: rises in the north-east, low and warm at the ends of the day, softened by cloud.
    if (FVector::DotProduct(ToSun, LastSunDir) < FMath::Cos(FMath::DegreesToRadians(0.15f)))
    {
        LastSunDir = ToSun;
        Sun->SetWorldRotation((-ToSun).Rotation());
        // Moon: roughly opposite the sun, always a little above the horizon at night.
        const FVector ToMoon(-ToSun.X, -ToSun.Y, FMath::Max(0.3f, -ToSun.Z * 0.8f + 0.2f));
        Moon->SetWorldRotation((-ToMoon.GetSafeNormal()).Rotation());
    }
    // 6.5 lux: the sky is lit up to match in LakeEnvironment (SkyLuminanceFactor), so only the direct light is softer.
    const float Solar = 6.5f * S(-3.0f, 6.0f, Elevation) * FMath::Lerp(1.0f, 0.12f, Overcast * Overcast);
    if (Changed(LastSun, Solar * (1.f - .45f * Dawn), .05f - .04f * Dawn)) Sun->SetIntensity(LastSun);
    // High clouds catch first light before a low sun can glint on the lake.
    // Reduce the direct key separately from the light scattered by the sky.
    const float SunDirect = DirectVisibility * (bMorning ? S(0.f, 2.5f, Elevation) : 1.f) * (1.f - .33f * SoftLight);
    if (Changed(LastDirectVisibility, SunDirect, 0.003f))
    {
        Sun->SetDiffuseScale(SunDirect);
        Sun->SetSpecularScale(SunDirect);
        Sun->SetAtmosphereSunDiskColorScale(FLinearColor::White * SunDirect);
        Sun->SetBloomScale(0.04f * SunDirect);
    }
    // The atmosphere already reddens a low sun (the light crosses more air); the colour
    // temperature only adds a little warmth on top, or a misty dawn turns blood red.
    const float Kelvin = FMath::Lerp(4800.0f, 5800.0f, S(0.0f, 20.0f, Elevation));
    if (Changed(LastSunTemp, FMath::Lerp(Kelvin, 6300.f, Dawn) - 500.f * SoftLight, 25.0f)) Sun->SetTemperature(LastSunTemp);
    if (Changed(LastSunAngle, FMath::Lerp(0.8f + 1.9f * SoftLight, 6.0f, Overcast), 0.1f)) Sun->SetLightSourceAngle(LastSunAngle);
    const float MoonDirect = SkyFill > 0.f ? DirectVisibility * Night / SkyFill : 0.f;
    if (Changed(LastMoonDirect, MoonDirect, .003f))
    {
        Moon->SetDiffuseScale(MoonDirect);
        Moon->SetSpecularScale(MoonDirect);
    }
    if (Changed(LastMoon, 0.4f * SkyFill * FMath::Lerp(1.0f, 0.15f, Overcast), 0.001f))
    {
        Moon->SetIntensity(LastMoon);
        Moon->SetVisibility(LastMoon > 0);
        if (CloudMaterial && bOwnClouds) CloudMaterial->SetScalarParameterValue(TEXT("NightGlow"), LastMoon * 0.12f);
    }
    // Let the captured night sky fill shadows. Heavy clouds and rain reduce that fill.
    if (SkyLight && Changed(LastSky, FMath::Lerp(0.22f, 1.0f + .23f * SoftLight, Day) * FMath::Lerp(1.0f, 0.8f, W.Cloud * W.Cloud) * FMath::Lerp(1.0f, 0.6f, W.Rain), 0.01f))
        SkyLight->SetIntensity(LastSky);
    if (Atmosphere)
    {
        // Keep clear air nearly free of aerosol haze while clouds and rain retain their softer light.
        const float Aerosols = FMath::Max(FogVisibility, S(0.45f, 0.8f, W.Cloud));
        const float Mie = FMath::Lerp(0.0006f, 0.004f + 0.003f * FogNow + 0.02f * W.Rain + 0.006f * W.Cloud, Aerosols);
        if (Changed(LastMie, Mie, 0.0002f)) Atmosphere->SetMieScatteringScale(LastMie);
        const float Rayleigh = FMath::Lerp(0.0331f, 0.012f, Overcast * 0.85f);
        if (Changed(LastRayleigh, Rayleigh * (1.f - .22f * Dawn), 0.0003f)) Atmosphere->SetRayleighScatteringScale(LastRayleigh);
    }
    if (Post)
    {
        if (ExposureVolume)
        {
            FPostProcessSettings& PP = ExposureVolume->Settings;
            // Keep the night subdued while retaining shoreline detail, including when looking away from the moon.
            PP.AutoExposureMethod = AEM_Histogram;
            PP.AutoExposureBias = FMath::Lerp(-2.2f, 0.0f, Day) - .81f * SoftLight - FMath::Max3(.58f * Alders, .49f * Outflow, .51f * Shores);
            PP.AutoExposureSpeedUp = FMath::Lerp(8.0f, 2.0f, Day);
            PP.AutoExposureSpeedDown = FMath::Lerp(8.0f, 1.5f, Day);
            // Retain timber and foliage detail in shaded areas as the sunlit meadow darkens.
            PP.ColorGammaShadows = FMath::Lerp(FVector4(1.05, 1.09, 1.15, 1), FVector4(1, 1, 1, 1 + .172f * SoftLight), Day);
            PP.bOverride_ColorOffsetShadows = SoftLight > 0.f;
            PP.ColorOffsetShadows = FVector4(.0048, .004, .003, 0) * SoftLight;
            PP.bOverride_ColorSaturationMidtones = SoftLight > 0.f;
            PP.ColorSaturationMidtones = FVector4(1, 1, 1, 1 - .10f * SoftLight);
        }
#if !UE_BUILD_SHIPPING
        // -ExposureProbe: free adaptation and the HDR debug view, to read what the eye would choose.
        if (FParse::Param(FCommandLine::Get(), TEXT("ExposureProbe")))
        {
            if (ExposureVolume) ExposureVolume->Settings.AutoExposureMinBrightness = -6;
            if (ExposureVolume) ExposureVolume->Settings.AutoExposureMaxBrightness = 16;
            static bool bShown = false;
            if (!bShown && GetWorld()->GetFirstPlayerController()) { bShown = true; GetWorld()->GetFirstPlayerController()->ConsoleCommand(TEXT("ShowFlag.VisualizeHDR 1")); }
        }
#endif
    }

    // Fog: a thin haze over the valley and a dense layer on the water; mist on calm mornings.
    const float MistStrength = MistVisibility * FMath::Clamp(2.0f * (FogNow - W.Fog) + 0.25f * W.Fog, 0.0f, 1.0f)
        * (1.0f - S(0.12f, 0.45f, W.Wind)) * (1.0f - W.Rain);
    if (LakeMist.Num() && Changed(LastLakeMist, MistStrength, 0.005f))
    {
        for (ULocalFogVolumeComponent* Mist : LakeMist)
        {
            // Unreal combines height and radial extinction when injecting into volumetric fog.
            Mist->SetRadialFogExtinction(0.055f * MistStrength);
            Mist->SetHeightFogExtinction(2.6f * MistStrength);
        }
    }
    // Approximate diffuse skylight in the mist when the valley is still in shadow.
    const float MistLight = 0.12f * S(-7.0f, 8.0f, Elevation);
    if (LakeMist.Num() && Changed(LastLakeMistLight, MistLight, 0.002f))
    {
        for (ULocalFogVolumeComponent* Mist : LakeMist)
            Mist->SetFogEmissive(FLinearColor(0.8f, 0.9f, 1.0f) * MistLight);
    }
    if (Fog)
    {
        const float Density = FogVisibility * (0.01f + 0.032f * FogNow + 0.02f * W.Rain);
        if (Changed(LastFog, Density, 0.00015f)) Fog->SetFogDensity(LastFog);
        const float Extinction = 0.5f + 0.8f * FogNow + 0.4f * W.Rain;
        if (Changed(LastFogExtinction, Extinction, 0.005f)) Fog->SetVolumetricFogExtinctionScale(LastFogExtinction);

        const float LowFog = LakeMist.Num() ? FMath::Lerp(W.Fog, FogNow, 0.35f) : FogNow;
        const float WaterDensity = FogVisibility * (0.02f + 0.26f * LowFog);
        if (Changed(LastWaterFog, WaterDensity, 0.0008f))
        {
            FExponentialHeightFogData Water = Fog->SecondFogData;
            Water.FogDensity = LastWaterFog;
            Water.FogHeightFalloff = 2.0f;
            Water.FogHeightOffset = -100.0f;
            Fog->SetSecondFogData(Water);
        }
        // Only existing fog scatters the blue night light.
        if (Changed(LastFogGlow, FogVisibility * (1.0f - Day), 0.005f))
            Fog->SetVolumetricFogEmissive(FLinearColor(0.005f, 0.008f, 0.013f) * LastFogGlow);
    }
    // A misty dawn is milky white, not orange: a low sun lights the fog only weakly (its light is
    // reddened by the long way through the air), the cool light of the sky lights most of it.
    // Only around dawn and dusk: at night the sky's light stays as it was, or the fog glows.
    const float Twilight = S(-6.0f, 2.0f, Elevation) * (1 - S(2.0f, 20.0f, Elevation));
    if (Changed(LastSunInFog, FMath::Lerp(0.3f, 1.0f, S(2.0f, 20.0f, Elevation)) + 2 * Twilight, 0.02f))
    {
        Sun->SetVolumetricScatteringIntensity(FMath::Lerp(0.3f, 1.0f, S(2.0f, 20.0f, Elevation)));
        if (SkyLight) SkyLight->SetVolumetricScatteringIntensity(1.0f + 0.6f * Twilight);
    }
    // The haze colour and the lift of the sky (LakeEnvironment dims the sun and raises the sky to
    // match) are daytime light: the haze's own glow fades out at night, the night sky is not raised.
    if (Changed(LastDayTint, Day, 0.01f))
    {
        if (Fog) Fog->SetFogInscatteringColor(FLinearColor(0.42f, 0.47f, 0.55f) * FMath::Lerp(0.015f, 1.0f, Day * Day));
        if (Atmosphere)
        {
            const float Lift = FMath::Lerp(0.015f, 10.0f / 6.5f, Day);
            Atmosphere->SetSkyLuminanceFactor(FLinearColor(Lift, Lift, Lift));
        }
    }
    if (CloudMaterial && bOwnClouds)
    {
        // Which clouds a weather brings: fair-weather cumulus in a clear to cloudy sky, growing by
        // day and settling at night; a grey stratus deck when it is overcast or raining; dark storm
        // towers in heavy rain. Ahead of the front the sky keeps the old weather's clouds, behind
        // it the new one's.
        auto Kinds = [Day](const FLakeWeatherState& K)
        {
            return FVector4f(
                S(0.05f, 0.45f, K.Cloud) * (1 - S(0.75f, 0.95f, K.Cloud)) * FMath::Lerp(0.6f, 1.0f, Day) * (1 - 0.6f * S(0.3f, 0.8f, K.Rain)),
                FMath::Min(1.0f, S(0.55f, 0.9f, K.Cloud) + 0.6f * S(0.1f, 0.6f, K.Rain)),
                S(0.45f, 0.9f, K.Rain) * S(0.5f, 0.9f, K.Cloud),
                0.02f * (1 + 0.5f * K.Rain));
        };
        const FVector4f Old = Kinds(From), New = Kinds(To);
        if (Changed(LastCloud, Old.X + 3 * Old.Y + 9 * Old.Z + 27 * New.X + 81 * New.Y + 243 * New.Z, 0.003f))
        {
            CloudMaterial->SetScalarParameterValue(TEXT("Cumulus"), Old.X);
            CloudMaterial->SetScalarParameterValue(TEXT("Stratus"), Old.Y);
            CloudMaterial->SetScalarParameterValue(TEXT("Storm"), Old.Z);
            CloudMaterial->SetScalarParameterValue(TEXT("Density"), Old.W);
            CloudMaterial->SetScalarParameterValue(TEXT("Cumulus2"), New.X);
            CloudMaterial->SetScalarParameterValue(TEXT("Stratus2"), New.Y);
            CloudMaterial->SetScalarParameterValue(TEXT("Storm2"), New.Z);
            CloudMaterial->SetScalarParameterValue(TEXT("Density2"), New.W);
        }
        const FCloudSky Sky = CloudSkyAt(ServerNow());
        CloudMaterial->SetVectorParameterValue(TEXT("WindOffset"), FLinearColor(Sky.Drift.X, Sky.Drift.Y, Sky.Phase, 0));
        CloudMaterial->SetVectorParameterValue(TEXT("Front"), FLinearColor(Sky.FrontDir.X, Sky.FrontDir.Y, Sky.FrontKm, Sky.FrontWidthKm));
    }
    else if (CloudMaterial && Changed(LastCloud, W.Cloud + 2.0f * W.Rain, 0.004f))
    {
        // The engine material's own scale: coverage -0.25 gives a clear sky, more than 1 an overcast
        // one; the density is the thickness of the heaps.
        // A gentle curve: clear skies stay clear, "partly cloudy" gives separate heaps with blue
        // between them, and only an almost fully cloudy day closes the deck.
        float CloudAmount = FMath::Pow(FMath::Clamp(W.Cloud, 0.0f, 1.0f), 1.6f);
        CloudMaterial->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), FMath::Lerp(-0.42f, 0.32f, W.Cloud) + 0.30f * S(0.5f, 1.0f, W.Rain));
        CloudMaterial->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), FMath::Lerp(0.014f, 0.045f, S(0.05f, 0.95f, W.Cloud)));
        CloudMaterial->SetScalarParameterValue(TEXT("StormClouds"), S(0.3f, 1.0f, W.Rain));
    }

    // Lightning: the flash lights the storm from high above the strike, the thunder follows after
    // the time the sound takes to come (343 m/s), louder and sharper the closer the strike.
    if (Lightning)
    {
        const float Now = ServerNow();
        FStrike Strike;
        const bool bStrike = StrikeAt(Now, Strike);
        if (bStrike && Strike.Time != LastStrikeTime)
        {
            LastStrikeTime = Strike.Time;
            const int32 Kind = Strike.DistanceKm < 3.5f ? 0 : Strike.DistanceKm < 8.0f ? 1 : 2;
            PendingThunder.Add({ Strike.Time + Strike.DistanceKm / 0.343f, FMath::Clamp(2.5f / (Strike.DistanceKm + 0.5f), 0.2f, 1.0f),
                FMath::FRandRange(0.9f, 1.1f), Kind });
            Lightning->SetWorldRotation(FRotator(-55.0f, Strike.Yaw + 180.0f, 0));
            UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_LIGHTNING at %.2f s, %.1f km"), Strike.Time, Strike.DistanceKm);
        }
        const float Flash = FlashAt(Now);
        const bool bFlash = Flash > 0.003f;
        if (bFlash || Lightning->IsVisible())
        {
            Lightning->SetVisibility(bFlash);
            Lightning->SetIntensity(Flash * 0.8f);
            if (SkyLight) SkyLight->SetIntensity(LastSky * (1 + Flash));
            if (CloudMaterial && bOwnClouds)
            {
                const FVector2D At = FVector2D(FRotator(0, Strike.Yaw, 0).Vector()) * Strike.DistanceKm;
                // The eye is used to the dark at night: the same flash is far brighter to it then.
                CloudMaterial->SetVectorParameterValue(TEXT("Flash"), FLinearColor(At.X, At.Y, Flash * FMath::Lerp(0.8f, 0.5f, Day), 0));
            }
        }
        for (int32 I = PendingThunder.Num() - 1; I >= 0; --I)
            if (Now >= PendingThunder[I].At)
            {
                const FThunder T = PendingThunder[I];
                PendingThunder.RemoveAtSwap(I);
                if (ThunderSounds.IsValidIndex(T.Kind) && ThunderSounds[T.Kind])
                    UGameplayStatics::PlaySound2D(this, ThunderSounds[T.Kind], T.Volume, T.Pitch);
                UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_THUNDER kind %d volume %.2f"), T.Kind, T.Volume);
            }
    }

    // Wind for the Dynamic Wind plants, the materials and the rain.
    const FVector WindDir = FRotator(0, W.WindYaw, 0).Vector();
    // The plugin exports neither the subsystem class nor a usable header, so its Blueprint
    // function UpdateWindParameters is called through reflection.
    static UClass* DynamicWindClass = FindObject<UClass>(nullptr, TEXT("/Script/DynamicWind.DynamicWindSubsystem"));
    if (UObject* DynamicWind = DynamicWindClass ? World->GetSubsystemBase(DynamicWindClass) : nullptr)
        if (UFunction* Update = DynamicWind->FindFunction(TEXT("UpdateWindParameters")))
        {
            FDynamicWindParameters P;
            P.WindDirection = WindDir;
            // Physical wind in m/s, the same scale the water and Dynamic Wind presets use. The curve lifts
            // light and moderate weather (the lake mostly runs below 0.5) without turning storms into
            // something the trees cannot survive: 0.3 -> 4.9 m/s, 0.6 -> 8.6, 1.0 -> 12.
            P.WindSpeed = (18.0f - 6.0f * W.Wind) * W.Wind;
            P.WindAmplitude = 1.0f;
            DynamicWind->ProcessEvent(Update, &P);
        }
    // The ground gets wet in the rain and dries slowly afterwards.
    Wetness = FMath::Clamp(Wetness + DeltaSeconds * (W.Rain > 0.05f ? 0.02f * W.Rain : -0.004f * (1 - 0.6f * W.Cloud)), 0.0f, 1.0f);
    if (WeatherParameters)
        if (UMaterialParameterCollectionInstance* MPC = World->GetParameterCollectionInstance(WeatherParameters))
        {
            MPC->SetScalarParameterValue(TEXT("Rain"), W.Rain);
            MPC->SetScalarParameterValue(TEXT("Wind"), W.Wind);
            MPC->SetScalarParameterValue(TEXT("WindDirX"), WindDir.X);
            MPC->SetScalarParameterValue(TEXT("WindDirY"), WindDir.Y);
            MPC->SetScalarParameterValue(TEXT("Wetness"), Wetness);
            MPC->SetScalarParameterValue(TEXT("Daylight"), FMath::Max(Day, 0.05f));
            // Direct sunshine: light patterns (caustics) on the bed only show in sun, not under cloud or in fog.
            MPC->SetScalarParameterValue(TEXT("Sunshine"), Day * (1 - S(0.35f, 0.9f, W.Cloud)) * (1 - S(0.3f, 0.8f, EffectiveFog())) * (1 - W.Rain));
        }

    // The grid snaps by whole tiles. M_Rain seeds drops in world space so
    // crossing a tile boundary doesn't restart the rain around the player.
    RainTiles->SetVisibility(W.Rain > 0.01f);
    if (W.Rain > 0.01f)
    {
        if (RainMaterial)
        {
            const FVector Gust = WindVelocity();
            RainMaterial->SetVectorParameterValue(TEXT("RainWind"), FLinearColor(Gust.X, Gust.Y, 0, 0));
        }
        constexpr float Tile = 1200.0f;
        RainTiles->SetWorldLocation(FVector(FMath::GridSnap(Camera.X, Tile), FMath::GridSnap(Camera.Y, Tile), Camera.Z - 550));
    }

    // Ambience: rain, wind and crickets on warm dry nights (no birds: they are not wanted here).
    // Rain: single drops in a drizzle, giving way to the dense hiss of a downpour.
    if (RainLightSound) RainLightSound->SetVolumeMultiplier(FMath::Max(0.001f, 0.7f * S(0.0f, 0.25f, W.Rain) * (1 - 0.6f * S(0.4f, 1.0f, W.Rain))));
    if (RainHeavySound) RainHeavySound->SetVolumeMultiplier(FMath::Max(0.001f, 0.85f * S(0.2f, 1.0f, W.Rain)));
    if (WindSound) WindSound->SetVolumeMultiplier(0.12f + 0.75f * W.Wind);
    if (CricketSound) CricketSound->SetVolumeMultiplier(FMath::Max(0.001f, 0.45f * Night * (1 - W.Rain) * S(10.0f, 15.0f, TemperatureC())));
}
