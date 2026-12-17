#include "LakeWaves.h"
#include "LakeFish.h"
#include "LakeMap.h"
#include "LakeWeather.h"
#include "EngineUtils.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameStateBase.h"
#include "WaterBodyLakeActor.h"
#include "WaterBodyComponent.h"
#include "WaterSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    // The longest stretch of open water the wind blows over (m): it limits how big the waves grow.
    constexpr float FetchM = 500.0f;
    // Fixed bearings: only the downwind part contributes in any one weather.
    // Sample enough different periods in that sector to avoid a dominant beat.
    constexpr int32 WaveCount = 88;
    constexpr float ShortestCm = 50.0f, LongestCm = 820.0f;
    // Short wind waves feel the bottom where the water is shallower than about half their length:
    // the engine fades them as 1 - exp(-2 depth / this).
    constexpr float WaveMaskDepthCm = 60.0f;
}

float ULakeWaveGenerator::SignificantHeight(float WindSpeed)
{
    // Fetch-limited growth (JONSWAP): Hs = 0.0016 U sqrt(F / g), and half of that here: the banks
    // and the forest shelter a village pond, and waves of the full height looked too big for it.
    // Below a light breeze the lake stays smooth.
    const float U = FMath::Max(0.0f, WindSpeed);
    return 100.0f * 0.0008f * U * FMath::Sqrt(FetchM / 9.81f) * FMath::SmoothStep(1.0f, 3.0f, U);
}

float ULakeWaveGenerator::PeakWavelength(float WindSpeed)
{
    // Peak period Tp = 0.286 (g F / U^2)^(1/3) U / g, deep-water wavelength g Tp^2 / 2 pi.
    const float U = FMath::Max(2.0f, WindSpeed);
    const float Tp = 0.286f * FMath::Pow(9.81f * FetchM / (U * U), 1.0f / 3.0f) * U / 9.81f;
    // Shift the visual peak towards longer crests in fresh wind while
    // preserving the total height and the engine's gravity dispersion.
    const float Stretch = 1.f + .74f * FMath::SmoothStep(3.f, 9.f, U);
    return FMath::Clamp(100.0f * 9.81f * Tp * Tp / (2 * PI) * Stretch, 130.0f, 380.0f);
}

float ULakeWaveGenerator::Ripple(float WindSpeed)
{
    // Capillary ripples appear first, but reflections keep breaking up past 5 m/s.
    return 0.32f * FMath::SmoothStep(0.55f, 3.5f, WindSpeed)
         + 0.68f * FMath::SmoothStep(1.8f, 10.5f, WindSpeed);
}

void ULakeWaveGenerator::MakeWaves(float WindSpeed, float WindYaw, TArray<FGerstnerWave>& OutWaves)
{
    const float Hs = SignificantHeight(WindSpeed);
    const float LogPeak = FMath::Loge(PeakWavelength(WindSpeed));
    const float Wind = FMath::DegreesToRadians(WindYaw);
    const float Fresh = FMath::SmoothStep(3.f, 8.f, WindSpeed);
    float Weights[WaveCount];
    float Sum = 0;
    for (int32 I = 0; I < WaveCount; ++I)
    {
        // Stratify bearings, sample log wavelength independently. The old two golden
        // increments were complements: adjacent bearings always had similar lengths.
        const float Jitter = FMath::Frac(I * 0.41421356f + 0.23f);
        const float Angle = (I + 0.7f * Jitter) * (2 * PI / WaveCount);
        const float Band = FMath::Frac(I * 0.618034f + 0.31f);
        const float Length = ShortestCm * FMath::Pow(LongestCm / ShortestCm, Band);
        const float Ahead = FMath::Max(0.0f, FMath::Cos(Angle - Wind));
        const float Offset = FMath::Loge(Length) - LogPeak;
        // A broader long-period tail breaks up the regular beat; in a fresh
        // wind, favour waves travelling together over crossing short chop.
        const float Along = Ahead * Ahead;
        const float Spread = FMath::Lerp(Along, Along * Along, Band) * FMath::Lerp(1.f, Along, Fresh);
        const float Width = Offset < 0 ? FMath::Lerp(.55f, .64f, Fresh) : FMath::Lerp(.37f, .66f, Fresh);
        Weights[I] = FMath::Exp(-0.5f * FMath::Square(Offset / Width)) * Spread;
        Sum += Weights[I];
        FGerstnerWave& W = OutWaves.AddDefaulted_GetRef();
        W.WaveLength = Length;
        W.Direction = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0);
    }
    for (int32 I = 0; I < WaveCount; ++I)
    {
        FGerstnerWave& W = OutWaves[OutWaves.Num() - WaveCount + I];
        // The heights share the energy of the sea state: sum of a^2 = Hs^2 / 8. (Never exactly zero:
        // the engine divides by the amplitude.)
        W.Amplitude = FMath::Max(0.001f, Hs / FMath::Sqrt(8.0f) * FMath::Sqrt(Sum > 0 ? Weights[I] / Sum : 0.0f));
        // Sharper crests as a wave grows steep; a faint one stays a smooth swell.
        W.Steepness = FMath::Clamp(1.2f * W.Amplitude * 2 * PI / W.WaveLength, 0.0f, 0.5f);
    }
}

void ULakeWaveGenerator::GenerateGerstnerWaves_Implementation(TArray<FGerstnerWave>& OutWaves) const
{
    MakeWaves(WindSpeed, WindYaw, OutWaves);
}

ULakeWaves* ULakeWaves::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<ULakeWaves>() : nullptr;
}

float ULakeWaves::SurfaceAt(const UWorld* World, const FVector2D& P, FVector* OutNormal)
{
    const ULakeWaves* Self = Get(World);
    if (!Self)
    {
        if (OutNormal) *OutNormal = FVector::UpVector;
        return LakeFish::SurfaceZ;
    }
    return LakeFish::SurfaceZ + Self->WaveAt(P, OutNormal);
}

float ULakeWaves::WaveAt(const FVector2D& P, FVector* OutNormal) const
{
    if (OutNormal) *OutNormal = FVector::UpVector;
    const UWaterBodyComponent* Body = Lake.Get();
    if (!Body || !Waves || Built <= 0) return 0.0f;
    const float Depth = LakeFish::SurfaceZ - LakeMap::Ground(P.X, P.Y);
    if (Depth <= 0) return 0.0f;
    FWaveInfo Info;
    if (!Body->GetWaveInfoAtPosition(FVector(P, LakeFish::SurfaceZ), Depth, OutNormal == nullptr, Info)) return 0.0f;
    if (OutNormal) *OutNormal = Info.Normal;
    return Info.Height;
}

void ULakeWaves::Setup()
{
    AWaterBodyLake* LakeActor = nullptr;
    for (TActorIterator<AWaterBodyLake> It(GetWorld()); It; ++It) { LakeActor = *It; break; }
    if (!LakeActor) return;
    UWaterBodyComponent* Body = LakeActor->GetWaterBodyComponent();
    if (!Body) return;
    Body->TargetWaveMaskDepth = WaveMaskDepthCm;
    Waves = NewObject<UGerstnerWaterWaves>(this);
    Generator = NewObject<ULakeWaveGenerator>(Waves);
    Waves->GerstnerWaveGenerator = Generator;
    // Introduced at the strongest wind, so the water body's bounds and tiles cover the highest
    // waves; then built for the wind there is.
    Generator->WindSpeed = 12.0f;
    Waves->RecomputeWaves(false);
    LakeActor->SetWaterWaves(Waves);
    Lake = Body;
    if (!ShoreMask && GetWorld()->GetNetMode() != NM_DedicatedServer) BuildShoreMask();
    Built = -1.0f;
}

void ULakeWaves::BuildShoreMask()
{
    // One immutable footprint per lake. The shader can sample upwind as the
    // direction changes without tracing from the player or uploading a grid per frame.
    const FBox2D Bounds = LakeMap::LakeBounds().ExpandBy(600);
    constexpr int32 Width = 512, Height = 256;
    const FVector2D Size = Bounds.GetSize();
    TArray64<uint8> Data;
    Data.SetNumUninitialized(Width * Height);
    for (int32 Y = 0; Y < Height; ++Y)
        for (int32 X = 0; X < Width; ++X)
        {
            const FVector2D P = Bounds.Min + FVector2D((X + .5) / Width, (Y + .5) / Height) * Size;
            Data[Y * Width + X] = FMath::RoundToInt(255.f * FMath::SmoothStep(-120.f, 120.f, LakeMap::ShoreDistance(P.X, P.Y)));
        }
    ShoreMask = UTexture2D::CreateTransient(Width, Height, PF_G8, NAME_None, Data);
    if (!ShoreMask) return;
    ShoreMask->SRGB = false;
    ShoreMask->AddressX = ShoreMask->AddressY = TA_Clamp;
    ShoreMask->Filter = TF_Bilinear;
    ShoreMask->UpdateResource();
    ShoreUV = FLinearColor(Bounds.Min.X, Bounds.Min.Y, 1.0 / Size.X, 1.0 / Size.Y);
}

void ULakeWaves::Rebuild(float Speed, float Yaw)
{
    Generator->WindSpeed = Speed;
    Generator->WindYaw = Yaw;
    Waves->RecomputeWaves(false);
    Built = Speed;
    BuiltYaw = Yaw;
}

void ULakeWaves::SetLakeSun(UDirectionalLightComponent* Sun)
{
    LakeSun = Sun;
    if (!Sun || FParse::Param(FCommandLine::Get(), TEXT("NoLakeCaustics"))) return;
    if (UMaterialInterface* Pattern = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Bottom/M_LakeCaustics.M_LakeCaustics")))
    {
        Caustics = UMaterialInstanceDynamic::Create(Pattern, this);
        Sun->SetLightFunctionDisabledBrightness(1.f);
        Sun->SetLightFunctionMaterial(Caustics);
    }
}

void ULakeWaves::ApplyRipple(float Speed)
{
    UWaterBodyComponent* Body = Lake.Get();
    UMaterialInstanceDynamic* Material = Body ? Body->GetWaterMaterialInstance() : nullptr;
    if (!Material) return;
    const float Ripple = ULakeWaveGenerator::Ripple(Speed);
    const float Course = FMath::DegreesToRadians(SmoothYaw);
    Material->SetScalarParameterValue(TEXT("WindRipple"), Ripple);
    const FLinearColor Flow(FMath::Cos(Course), FMath::Sin(Course), GustDrift.X, GustDrift.Y);
    Material->SetVectorParameterValue(TEXT("GustFlow"), Flow);
    // Use the very same wave packets, gust drift and wind shelter as the surface.
    if (Caustics && LakeSun.IsValid() && ShoreMask)
    {
        const FVector Ray = LakeSun->GetForwardVector();
        Caustics->SetVectorParameterValue(TEXT("SunRay"), FLinearColor(Ray.X, Ray.Y, Ray.Z, LakeMap::SurfaceZ));
        Caustics->SetVectorParameterValue(TEXT("GustFlow"), Flow);
        Caustics->SetScalarParameterValue(TEXT("WindRipple"), Ripple);
        Caustics->SetTextureParameterValue(TEXT("WindShoreMask"), ShoreMask);
        Caustics->SetVectorParameterValue(TEXT("WindShoreUV"), ShoreUV);
    }
    if (ShoreMask)
    {
        Material->SetTextureParameterValue(TEXT("WindShoreMask"), ShoreMask);
        Material->SetVectorParameterValue(TEXT("WindShoreUV"), ShoreUV);
    }
    ShownRipple = Ripple;
}

void ULakeWaves::Tick(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World) return;
    const double Now = World->GetTimeSeconds();
    // One clock for the waves everywhere: the server's.
    if (UWaterSubsystem* Water = UWaterSubsystem::GetWaterSubsystem(World))
    {
        const AGameStateBase* GameState = World->GetGameState();
        Water->SetOverrideSmoothedWorldTimeSeconds(GameState ? GameState->GetServerWorldTimeSeconds() : Now);
        Water->SetShouldOverrideSmoothedWorldTimeSeconds(true);
    }
    if (!Lake.IsValid())
    {
        if (Now < NextSetup) return;
        NextSetup = Now + 2.0;
        Setup();
        if (!Lake.IsValid()) return;
    }
    const ALakeWeather* Weather = ALakeWeather::Get(World);
    const float Speed = Weather ? Weather->WindSpeed() : 0.0f;
    const float Yaw = Weather ? Weather->Current().WindYaw : 0.0f;
    // Waves take time to build up and die down: follow the wind over several seconds.
    if (SmoothWind < 0)
    {
        SmoothWind = RippleWind = Speed;
        SmoothYaw = Yaw;
    }
    // Short ripples feel the gust first. The longer waves carry on after it passes.
    const float GustSpeed = Weather ? Weather->WindVelocity().Size() * .01f : Speed;
    RippleWind += (GustSpeed - RippleWind) * (1 - FMath::Exp(-DeltaTime / 1.35f));
    const float Blend = 1 - FMath::Exp(-DeltaTime / (Speed > SmoothWind ? 4.5f : 9.0f));
    SmoothWind += (Speed - SmoothWind) * Blend;
    SmoothYaw += FMath::FindDeltaAngleDegrees(SmoothYaw, Yaw) * Blend;
    if (Built < 0 || (Now >= NextRebuild && (FMath::Abs(SmoothWind - Built) > 0.06f || FMath::Abs(FMath::FindDeltaAngleDegrees(BuiltYaw, SmoothYaw)) > 1.5f)))
    {
        Rebuild(SmoothWind, SmoothYaw);
        NextRebuild = Now + 0.25;
    }
    // Only the gust envelope travels with the air. Each short wave in the
    // material propagates at its own speed, even as the wind changes.
    const float Course = FMath::DegreesToRadians(SmoothYaw);
    GustDrift += FVector2D(FMath::Cos(Course), FMath::Sin(Course)) * (RippleWind * 33.f * DeltaTime);
    ApplyRipple(RippleWind);
    if (Now >= NextLog)
    {
        NextLog = Now + 30.0;
        UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WAVES wind %.1f m/s towards %.0f deg: significant height %.1f cm, peak wavelength %.0f cm, max wave %.1f cm, fine ripple %.2f"),
            Built, BuiltYaw, ULakeWaveGenerator::SignificantHeight(Built), ULakeWaveGenerator::PeakWavelength(Built), Waves ? Waves->GetMaxWaveHeight() : 0.0f, ShownRipple);
    }
}

TStatId ULakeWaves::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULakeWaves, STATGROUP_Tickables);
}
