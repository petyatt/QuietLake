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

    float ClearLight(const FLakeWeatherState& W, float Fog)
    {
        return (1.f - S(.35f, .75f, W.Cloud)) * (1.f - S(.01f, DrizzleThreshold, W.Rain)) * (1.f - S(.2f, FogThreshold, Fog));
    }

    // Keep the actual sky independent of the viewer, including during dives.
    float DaylightBlend(float Elevation) { return S(7.f, 22.f, Elevation); }

    // Sun elevation drives the same continuous hand-off on both horizons.
    // The sky can light up long before it is high enough to cast a shadow.
    struct FTwilightLight
    {
        float BlueHour;
        float Horizon;
        float LowSun;
        float Direct;
        float ClearTwilight;
        float Grazing;
        float MoonBeam;

        float DawnWeight(bool bMorning) const
        {
            return bMorning ? FMath::Min(1.f, ClearTwilight + Grazing) : 0.f;
        }

        float MorningHaze(bool bMorning, float Wind) const
        {
            // Use both shoulders so the haze persists through sunrise.
            return DawnWeight(bMorning) * (1.f - S(.36f, .75f, Wind));
        }
    };

    FTwilightLight TwilightLight(float Elevation, const FLakeWeatherState& W, float Fog)
    {
        const float Horizon = S(-12.5f, -5.8f, Elevation) * (1.f - S(-1.f, 7.5f, Elevation));
        const float OpenSky = 1.f - .65f * S(.35f, 1.f, FMath::Max(W.Cloud, W.Rain));
        // Keep the cool contribution out of sunlit fog once direct rays take over.
        const float BlueHour = Horizon * (1.f - S(-.5f, 4.f, Elevation)) * OpenSky * (1.f - .55f * S(.2f, .8f, Fog));
        const float Clear = ClearLight(W, Fog);
        const float LowSun = S(-1.f, 2.f, Elevation) * (1.f - S(12.f, 22.f, Elevation)) * Clear;
        // The open sky still lights the shade after the first rays reach the treetops.
        const float Grazing = LowSun * S(-1.f, 5.f, Elevation) * (1.f - S(7.f, 14.f, Elevation));
        const float MoonBeam = 1.f - S(-12.f, -7.5f, Elevation);
        return { BlueHour, Horizon, LowSun, S(0.f, 3.f, Elevation), BlueHour * Clear, Grazing, MoonBeam };
    }

    // Separate diffuse light on the shore from the sky radiance seen in reflections.
    // This is world lighting, independent of the player's position and view direction.
    struct FTwilightSky
    {
        float FillLux = 0.f;
        float SkyScale = 1.f;
        float Blush = 0.f;
    };

    FTwilightSky TwilightSky(const FTwilightLight& Light, float Elevation, bool bMorning)
    {
        const float Weight = FMath::Min(1.f, Light.ClearTwilight + Light.Grazing);
        const float FirstSun = S(0.f, 6.f, Elevation);
        const float Predawn = 1.f - S(-8.f, -3.f, Elevation);
        FTwilightSky Result;
        const float SkyLux = bMorning ? .086f + .014f * Predawn + .96f * FirstSun : .044f + .46f * FirstSun;
        Result.FillLux = Weight * SkyLux;
        Result.SkyScale = 1.f - Weight * (.31f + .32f * S(-8.f, 2.f, Elevation));
        Result.Blush = FMath::Max(Light.ClearTwilight * S(-9.f, -2.f, Elevation), bMorning ? 0.f : .36f * Light.LowSun);
        return Result;
    }

    float AboveWater(const FVector& Eye)
    {
        return S(0.f, 50.f, Eye.Z - LakeMap::SurfaceZ);
    }

    // One daylight curve for the whole lake. Interpolate the exposure in stops
    // to avoid a bright band where the low sun hands off to full daylight.
    struct FLakeDaylight
    {
        float Sky;
        float Softness;
        float ExposureCut;
    };

    FLakeDaylight LakeDaylight(float Elevation, const FLakeWeatherState& W, float Fog)
    {
        const float Clear = ClearLight(W, Fog);
        const float Strength = S(-1.f, 2.f, Elevation) * Clear;
        const float Day = DaylightBlend(Elevation);
        const float High = S(27.f, 51.f, Elevation);
        const float Softness = FMath::Lerp(.78f, 1.f, Day) - .33f * High;
        const float Cut = FMath::Lerp(1.16f, .86f, Day) - .17f * High;
        return { Day * Clear, Strength * Softness, Strength * Cut };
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeTwilightTest, "QuietLake.World.Twilight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeTwilightTest::RunTest(const FString& Parameters)
{
    FLakeWeatherState Clear;
    Clear.Fog = 0.f;
    auto Light = [&](float E) { return TwilightLight(E, Clear, Clear.Fog); };
    TestEqual(TEXT("Moon alone at midnight"), Light(-17.f).Horizon, 0.f);
    TestTrue(TEXT("Blue hour reaches the predawn bank"), Light(-7.8f).BlueHour > .5f);
    TestTrue(TEXT("Sky still lit after sunset"), Light(-4.8f).BlueHour > .9f);
    TestEqual(TEXT("No glint before sunrise"), Light(-1.4f).Direct, 0.f);
    TestEqual(TEXT("No direct light on the horizon"), Light(0.f).Direct, 0.f);
    TestEqual(TEXT("Golden hour softens the sun"), Light(5.f).LowSun, 1.f);
    TestEqual(TEXT("No overlap with the approved 8am light"), Light(22.4f).LowSun, 0.f);
    TestEqual(TEXT("No noon fill"), Light(51.f).BlueHour, 0.f);
    TestEqual(TEXT("Full moon beam at night"), Light(-17.f).MoonBeam, 1.f);
    TestEqual(TEXT("No moon shadows in blue hour"), Light(-7.5f).MoonBeam, 0.f);
    TestEqual(TEXT("Clear sky fills the bank at dawn"), Light(-1.5f).ClearTwilight, 1.f);
    TestEqual(TEXT("Cool shade under first sunlight"), Light(6.f).Grazing, 1.f);
    TestEqual(TEXT("No correction at 19:00"), Light(14.f).Grazing, 0.f);
    TestTrue(TEXT("Haze through sunrise"), Light(2.f).MorningHaze(true, .51f) > .4f);
    TestEqual(TEXT("Evening is free of morning haze"), Light(2.f).MorningHaze(false, .1f), 0.f);
    TestEqual(TEXT("Wind clears the bank"), Light(6.f).MorningHaze(true, .8f), 0.f);
    const FTwilightSky Early = TwilightSky(Light(-1.5f), -1.5f, true);
    TestTrue(TEXT("Diffuse light lifts the bank while the reflection softens"),
        Early.FillLux > 0.f && Early.SkyScale < 1.f && Early.Blush > .9f);
    auto Unchanged = [](const FTwilightSky& D)
    {
        return D.FillLux == 0.f && D.SkyScale == 1.f && D.Blush == 0.f;
    };
    const FTwilightSky Dusk = TwilightSky(Light(-4.8f), -4.8f, false);
    TestTrue(TEXT("Dusk reflects a softer sky"), Dusk.FillLux > 0.f && Dusk.FillLux < Early.FillLux && Dusk.Blush > 0.f);
    TestTrue(TEXT("Full daylight has no twilight tint"), Unchanged(TwilightSky(Light(30.f), 30.f, false)));
    TestTrue(TEXT("Dawn lighting off by 08:00"), Unchanged(TwilightSky(Light(22.f), 22.f, true)));
    TestTrue(TEXT("No artificial fill in dense fog"), Unchanged(TwilightSky(TwilightLight(6.f, Clear, .8f), 6.f, true)));
    for (int32 I = -170; I < 225; ++I)
    {
        const FTwilightLight A = Light(I * .1f), B = Light((I + 1) * .1f);
        const FTwilightSky DA = TwilightSky(A, I * .1f, true), DB = TwilightSky(B, (I + 1) * .1f, true);
        const FTwilightSky EA = TwilightSky(A, I * .1f, false), EB = TwilightSky(B, (I + 1) * .1f, false);
        if (FMath::Abs(EA.FillLux - EB.FillLux) > .035f || FMath::Abs(EA.Blush - EB.Blush) > .04f
            || FMath::Abs(DA.SkyScale - DB.SkyScale) > .035f || FMath::Abs(DA.FillLux - DB.FillLux) > .035f
            || FMath::Abs(DA.Blush - DB.Blush) > .04f
            || FMath::Abs(A.BlueHour - B.BlueHour) > .04f || FMath::Abs(A.LowSun - B.LowSun) > .051f
            || FMath::Abs(A.Direct - B.Direct) > .051f || FMath::Abs(A.Horizon - B.Horizon) > .04f
            || FMath::Abs(A.Grazing - B.Grazing) > .051f || FMath::Abs(A.MoonBeam - B.MoonBeam) > .04f
            || FMath::Abs(A.MorningHaze(true, .2f) - B.MorningHaze(true, .2f)) > .051f)
        {
            AddError(FString::Printf(TEXT("Abrupt lighting change near %.1f degrees"), I * .1f));
            break;
        }
    }
    TestEqual(TEXT("No gold in thick mist"), TwilightLight(5.f, Clear, .8f).LowSun, 0.f);
    Clear.Cloud = Clear.Rain = 1.f;
    TestTrue(TEXT("Muted twilight in rain"), Light(-4.8f).BlueHour < .4f);
    TestEqual(TEXT("No gold in rain"), Light(5.f).LowSun, 0.f);
    TestTrue(TEXT("No dawn lighting in rain"), Unchanged(TwilightSky(Light(5.f), 5.f, true)));
    TestEqual(TEXT("No extra fill in rain"), Light(-1.f).ClearTwilight, 0.f);
    TestEqual(TEXT("No extra haze in rain"), Light(4.f).MorningHaze(true, .1f), 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeDaylightTest, "QuietLake.World.Daylight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeDaylightTest::RunTest(const FString& Parameters)
{
    FLakeWeatherState Fair;
    Fair.Fog = 0.f;
    const FVector Eye(LakeMap::Spots()[0].Location, LakeMap::SurfaceZ + 165.f);
    auto Weight = [&](float Elevation) { return LakeDaylight(Elevation, Fair, Fair.Fog).Sky; };
    TestEqual(TEXT("Night"), Weight(-17.f), 0.f);
    TestEqual(TEXT("First rays"), Weight(6.f), 0.f);
    TestEqual(TEXT("Low sun transition"), Weight(14.5f), .5f);
    TestEqual(TEXT("Morning"), Weight(22.4f), 1.f);
    TestEqual(TEXT("Solar noon"), Weight(51.f), 1.f);
    TestEqual(TEXT("Afternoon away from the shore"), AboveWater(Eye + FVector(9000,0,0)) * Weight(38.f), 1.f);
    TestEqual(TEXT("Below water"), AboveWater(Eye - FVector(0,0,200)) * Weight(51.f), 0.f);
    TestEqual(TEXT("Dense fog"), LakeDaylight(51.f, Fair, FogThreshold).Sky, 0.f);
    Fair.Cloud = .55f;
    TestEqual(TEXT("Scattered clouds blend smoothly"), Weight(51.f), .5f, 1.e-6f);
    Fair.Cloud = 1.f;
    TestEqual(TEXT("Overcast"), Weight(51.f), 0.f);
    Fair.Cloud = .1f;
    Fair.Rain = DrizzleThreshold;
    TestEqual(TEXT("Rain"), Weight(51.f), 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeSharedLightTest, "QuietLake.World.SharedLighting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeSharedLightTest::RunTest(const FString& Parameters)
{
    FLakeWeatherState Clear;
    Clear.Cloud = .18f;
    Clear.Fog = Clear.Rain = 0.f;
    auto At = [&](float Elevation) { return LakeDaylight(Elevation, Clear, Clear.Fog); };
    const FLakeDaylight Morning = At(22.f);
    TestEqual(TEXT("Full morning skylight"), Morning.Sky, 1.f);
    TestTrue(TEXT("Noon admits more direct light"), At(51.f).Softness < Morning.Softness);
    TestTrue(TEXT("Soft morning transition"), At(6.f).ExposureCut > Morning.ExposureCut
        && At(51.f).ExposureCut < Morning.ExposureCut);
    TestEqual(TEXT("Night leaves exposure alone"), At(-8.f).ExposureCut, 0.f);
    for (int32 I = -170; I < 510; ++I)
    {
        const FLakeDaylight A = At(I * .1f), B = At((I + 1) * .1f);
        if (FMath::Abs(B.ExposureCut - A.ExposureCut) > .06f || FMath::Abs(B.Softness - A.Softness) > .04f
            || (I >= 20 && B.ExposureCut > A.ExposureCut + KINDA_SMALL_NUMBER))
        {
            AddError(FString::Printf(TEXT("Abrupt or reversed daylight transition near %.1f"), I * .1f));
            break;
        }
    }
    for (const auto& Site : LakeMap::Spots())
    {
        const FVector Eye(Site.Location, LakeMap::SurfaceZ + 165.f);
        TestEqual(TEXT("Same exposure from bank and open water"), AboveWater(Eye) * Morning.ExposureCut,
            AboveWater(Eye - FVector(Site.Outward, 0) * 4500) * Morning.ExposureCut);
    }
    TestEqual(TEXT("No above-water grade during a dive"), AboveWater(FVector(0,0,LakeMap::SurfaceZ - 1)), 0.f);
    Clear.Fog = FogThreshold;
    TestEqual(TEXT("Dense fog"), At(22.f).Softness, 0.f);
    Clear.Fog = 0.f;
    Clear.Rain = DrizzleThreshold;
    TestEqual(TEXT("Drizzle"), At(22.f).ExposureCut, 0.f);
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

        // Broad diffuse light from the open sky. Keep it out of the atmosphere,
        // fog and water highlights so the reflected sky can stay subdued.
        DiffuseSky = NewObject<UDirectionalLightComponent>(this);
        DiffuseSky->SetupAttachment(RootComponent);
        DiffuseSky->SetMobility(EComponentMobility::Movable);
        DiffuseSky->SetWorldRotation(FRotator(-66, 149, 0));
        DiffuseSky->SetAtmosphereSunLight(false);
        DiffuseSky->SetForwardShadingPriority(-1);
        DiffuseSky->SetLightColor(FLinearColor(.56f, .69f, 1.f));
        DiffuseSky->SetSpecularScale(0.f);
        DiffuseSky->SetIndirectLightingIntensity(0.f);
        DiffuseSky->SetVolumetricScatteringIntensity(0.f);
        DiffuseSky->SetAffectTranslucentLighting(false);
        DiffuseSky->SetCastShadows(false);
        DiffuseSky->SetIntensity(0.f);
        DiffuseSky->SetVisibility(false);
        DiffuseSky->RegisterComponent();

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
    const bool bMorning = ToSun.X > 0.f;
    const FTwilightLight Light = TwilightLight(Elevation, W, FogNow);
    // Borrow the second atmosphere light for diffuse twilight. Never amplify the
    // moon's disk or its direct beam as the blue sky becomes visible.
    const float SkyFill = Night + Light.Horizon;
    const FTwilightSky HorizonSky = TwilightSky(Light, Elevation, bMorning);
    const float Overcast = FMath::Max(W.Cloud, W.Rain);
    const float DirectVisibility = (1 - S(0.35f, 0.95f, Overcast)) * (1 - S(0.2f, 0.85f, FogNow));
    FVector Camera = FVector::ZeroVector;
    if (APlayerController* PC = World->GetFirstPlayerController())
        if (PC->PlayerCameraManager) Camera = PC->PlayerCameraManager->GetCameraLocation();
    const FLakeDaylight Sunlight = LakeDaylight(Elevation, W, FogNow);
    const float FairSky = Sunlight.Sky;
    const float SoftLight = Sunlight.Softness;
    if (NightSkyMaterial && NightSky)
    {
        const FVector ToMoon = FVector(-ToSun.X, -ToSun.Y, FMath::Max(0.3f, -ToSun.Z * 0.8f + 0.2f)).GetSafeNormal();
        NightSkyMaterial->SetVectorParameterValue(TEXT("MoonDirection"), FLinearColor(ToMoon.X, ToMoon.Y, ToMoon.Z));
        NightSkyMaterial->SetScalarParameterValue(TEXT("Visibility"), Night * DirectVisibility);
        NightSkyMaterial->SetScalarParameterValue(TEXT("NightAmbient"), Night * FMath::Lerp(.52f, .36f, Overcast));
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
    // Of the sun and moon, the engine wants exactly one as the
    // forward shading light for translucency, the water and the volumetric fog, or it warns that
    // they compete. Whoever lights the scene wins — the sun by day, the moon at night.
    const int32 SunMain = Day > 0.35f ? 1 : 0;
    if (SunMain != ForwardMain)
    {
        ForwardMain = SunMain;
        if (Sun) Sun->SetForwardShadingPriority(SunMain);
        if (Moon) Moon->SetForwardShadingPriority(1 - SunMain);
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
    if (Changed(LastSun, Solar * (1.f - .48f * Light.Horizon), .05f - .04f * Light.Horizon)) Sun->SetIntensity(LastSun);
    // High clouds catch first light before a low sun can glint on the lake.
    // Reduce the direct key separately from the light scattered by the sky.
    const float SunDirect = DirectVisibility * Light.Direct * (1.f - .33f * SoftLight) * (1.f - .32f * Light.LowSun);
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
    const float Warmth = bMorning ? 260.f : 260.f + 510.f * Light.LowSun;
    const float SunTemperature = FMath::Lerp(Kelvin, 6650.f, Light.Horizon) - Warmth * SoftLight;
    if (Changed(LastSunTemp, FMath::Lerp(SunTemperature, 6400.f, Light.Grazing), 25.f)) Sun->SetTemperature(LastSunTemp);
    if (Changed(LastSunAngle, FMath::Lerp(0.8f + 1.9f * SoftLight, 6.0f, Overcast), 0.1f)) Sun->SetLightSourceAngle(LastSunAngle);
    // Fade lunar shadows as the sky brightens, preserving diffuse moonlight.
    const float MoonDirect = SkyFill > 0.f ? DirectVisibility * Night * Light.MoonBeam / SkyFill : 0.f;
    if (Changed(LastMoonDirect, MoonDirect, .003f))
    {
        // Keep the silver path on the lake without washing out the bank facing the moon.
        Moon->SetDiffuseScale(.84f * MoonDirect);
        Moon->SetSpecularScale(MoonDirect);
    }
    if (Changed(LastMoon, 0.4f * SkyFill * FMath::Lerp(1.0f, 0.15f, Overcast), 0.001f))
    {
        Moon->SetIntensity(LastMoon);
        Moon->SetVisibility(LastMoon > 0);
        if (CloudMaterial && bOwnClouds) CloudMaterial->SetScalarParameterValue(TEXT("NightGlow"), LastMoon * 0.12f);
    }
    // Diffuse moonlight keeps shaded banks visible without boosting the lunar path.
    const float ClearSky = ClearLight(W, FogNow);
    const float MoonScatter = .007f * Light.MoonBeam * ClearSky;
    if (Changed(LastDiffuseSky, HorizonSky.FillLux + MoonScatter, .0003f))
    {
        DiffuseSky->SetIntensity(LastDiffuseSky);
        DiffuseSky->SetVisibility(LastDiffuseSky > 0.f);
    }
    // Let the captured night sky fill shadows. Heavy clouds and rain reduce that fill.
    const float SkyIntensity = FMath::Lerp(.87f, 1.f + .12f * FairSky, Day) + 1.65f * Light.BlueHour + .26f * Light.LowSun
        + (bMorning ? .95f : .35f) * Light.ClearTwilight + .78f * Light.Grazing;
    const float CloudDimming = FMath::Lerp(1.f, .8f, W.Cloud * W.Cloud) * FMath::Lerp(1.f, .6f, W.Rain);
    if (SkyLight)
    {
        if (Changed(LastSky, SkyIntensity * CloudDimming * HorizonSky.SkyScale, .01f)) SkyLight->SetIntensity(LastSky);
        // The capture includes the warm horizon. Restore cool overhead light on the bank.
        const FLinearColor Zenith = FMath::Lerp(FLinearColor::White, FLinearColor(.88f, .95f, 1.f), FairSky);
        const FLinearColor SkyTint = FMath::Lerp(Zenith, FLinearColor(.62f, .78f, 1.f), Light.Grazing);
        SkyLight->SetLightColor(FMath::Lerp(SkyTint, FLinearColor(1.f, .76f, .80f), HorizonSky.Blush));
    }
    if (Atmosphere)
    {
        // Keep clear air nearly free of aerosol haze while clouds and rain retain their softer light.
        const float Aerosols = FMath::Max(FogVisibility, S(0.45f, 0.8f, W.Cloud));
        const float Mie = FMath::Lerp(0.0006f, 0.004f + 0.003f * FogNow + 0.02f * W.Rain + 0.006f * W.Cloud, Aerosols);
        if (Changed(LastMie, Mie, 0.0002f)) Atmosphere->SetMieScatteringScale(LastMie);
        const float Rayleigh = FMath::Lerp(0.0331f, 0.012f, Overcast * 0.85f);
        if (Changed(LastRayleigh, Rayleigh * (1.f - .22f * Light.Horizon), 0.0003f)) Atmosphere->SetRayleighScatteringScale(LastRayleigh);
    }
    if (Post)
    {
        if (ExposureVolume)
        {
            FPostProcessSettings& PP = ExposureVolume->Settings;
            // Only the camera grade yields to the underwater volume. The light
            // falling on the world is the same from both sides of the surface.
            const float Surface = AboveWater(Camera);
            const float Shade = FairSky * Surface;
            const float Golden = Light.LowSun * Surface;
            const float Blue = Light.BlueHour * Surface;
            const float MoonShade = Night * Surface * (1.f - .7f * W.Rain);
            // Keep the night subdued while retaining shoreline detail, including when looking away from the moon.
            PP.AutoExposureMethod = AEM_Histogram;
            PP.AutoExposureBias = FMath::Lerp(-2.2f, 0.f, Day) - Sunlight.ExposureCut * Surface + Blue * (2.07f - 1.63f * Day);
            PP.AutoExposureSpeedUp = FMath::Lerp(8.0f, 2.0f, Day);
            PP.AutoExposureSpeedDown = FMath::Lerp(8.0f, 1.5f, Day);
            // Adapt to the luminance range within each view. The same response
            // works looking into the canopy and looking back towards open water.
            const float Adapt = ClearSky * Surface;
            PP.bOverride_LocalExposureShadowContrastScale = Adapt > 0.f;
            PP.bOverride_LocalExposureHighlightContrastScale = Adapt > 0.f;
            PP.LocalExposureShadowContrastScale = 1.f - Adapt * FMath::Lerp(.19f, .11f, Day);
            PP.LocalExposureHighlightContrastScale = 1.f - Adapt * (.08f + .06f * Day);
            // The dark bank needs more separation than the highlights in the sky
            // or a lit window. Taper the shadow grade away at the waterline.
            const float Land = FMath::Max(Shade, .87f * Golden);
            const float OpenShade = Light.ClearTwilight * Surface;
            const float FirstRays = Light.Grazing * Surface;
            const float Cool = FMath::Max(.68f * MoonShade, Blue);
            const float DawnShade = Light.DawnWeight(bMorning) * Surface;
            // Lift shaded surfaces with gamma and keep deep occlusion dark.
            PP.ColorGammaShadows = FMath::Lerp(FVector4(1.05, 1.09, 1.15, 1), FVector4(1, 1, 1, 1 + .26f * Land), Day)
                + FVector4(.18, .14, .15, .12) * Cool
                + FVector4(.105, .055, .012, 0) * OpenShade
                + FVector4(.065, .105, .13, 0) * FirstRays
                + FVector4(.015, .019, .047, 0) * DawnShade;
            PP.bOverride_ColorOffsetShadows = Land + Cool > 0.f;
            PP.ColorOffsetShadows = FVector4(.005, .006, .0045, 0) * Land + FVector4(.016, .019, .021, 0) * (Cool - (bMorning ? .82f : .68f) * OpenShade)
                + FVector4(.002, .003, .006, 0) * FirstRays;
            PP.bOverride_ColorSaturationShadows = OpenShade + FirstRays > 0.f;
            PP.ColorSaturationShadows = FVector4(1, 1, 1, 1 - .21f * FirstRays - .18f * OpenShade - .16f * DawnShade);
            PP.bOverride_ColorSaturationMidtones = Shade + Cool + DawnShade > 0.f;
            PP.ColorSaturationMidtones = FVector4(1, 1, 1, 1 - .025f * Shade - .32f * Cool - .14f * DawnShade);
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
        // Keep the clear-morning layer thin so the treeline still reflects in the water.
        const float MorningAir = Light.MorningHaze(bMorning, W.Wind);
        const float Density = FogVisibility * (0.01f + 0.032f * FogNow + 0.02f * W.Rain) + .013f * MorningAir;
        if (Changed(LastFog, Density, 0.00015f)) Fog->SetFogDensity(LastFog);
        const float Extinction = 0.5f + 0.8f * FogNow + 0.4f * W.Rain;
        if (Changed(LastFogExtinction, Extinction, 0.005f)) Fog->SetVolumetricFogExtinctionScale(LastFogExtinction);

        const float LowFog = LakeMist.Num() ? FMath::Lerp(W.Fog, FogNow, 0.35f) : FogNow;
        const float WaterDensity = FogVisibility * (0.02f + 0.26f * LowFog) + .004f * MorningAir;
        if (Changed(LastWaterFog, WaterDensity, 0.0008f))
        {
            FExponentialHeightFogData Water = Fog->SecondFogData;
            Water.FogDensity = LastWaterFog;
            Water.FogHeightFalloff = 2.0f;
            Water.FogHeightOffset = -100.0f;
            Fog->SetSecondFogData(Water);
        }
        // As the exposure falls, let more cool light scatter through the morning layer.
        if (Changed(LastFogGlow, FogVisibility * (1.0f - Day) + (.85f + 6.f * S(1.f, 6.f, Elevation)) * MorningAir, 0.005f))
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
    if (Fog && Changed(LastDayTint, Day, .01f))
        Fog->SetFogInscatteringColor(FLinearColor(.42f, .47f, .55f) * FMath::Lerp(.015f, 1.f, Day * Day));
    // Ease off the sky boost in clear sunlight. The lake reflects this sky directly,
    // whereas diffuse sky fill above can keep the grass and timber legible in shade.
    const float SkyBalance = FMath::Max(FairSky, 1.15f * Light.LowSun);
    if (Changed(LastFairSky, SkyBalance, .02f))
    {
        // A passing fair-weather cloud can almost blank out the clearing while
        // its reflection is still white. Balance the two sides of that contrast.
        const float Scatter = 1.f - .52f * SkyBalance;
        Sun->CloudScatteredLuminanceScale = FLinearColor(Scatter, Scatter, Scatter);
        Sun->CloudShadowOnSurfaceStrength = 1.f - .36f * SkyBalance;
        Sun->MarkRenderStateDirty();
    }
    const float BaseLift = FMath::Lerp(.043f, 10.f / 6.5f, Day);
    const float Lift = BaseLift * (1.f - .33f * SkyBalance) + 1.08f * Light.BlueHour;
    if (Atmosphere && Changed(LastSkyLift, Lift, .01f))
        Atmosphere->SetSkyLuminanceFactor(FLinearColor(Lift, Lift, Lift));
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
            MPC->SetScalarParameterValue(TEXT("Sunshine"), Day * Light.Direct * (1 - S(0.35f, 0.9f, W.Cloud)) * (1 - S(0.3f, 0.8f, EffectiveFog())) * (1 - W.Rain));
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
