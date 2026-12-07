#include "LakeCampfire.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "LakeMap.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

ALakeCampfire::ALakeCampfire()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickInterval = 1.0f / 30.0f;

    Interaction = CreateDefaultSubobject<UBoxComponent>(TEXT("Interaction"));
    SetRootComponent(Interaction);
    Interaction->InitBoxExtent(FVector(42, 42, 33));
    Interaction->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Interaction->SetCollisionObjectType(ECC_WorldDynamic);
    Interaction->SetCollisionResponseToAllChannels(ECR_Ignore);
    Interaction->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Interaction->SetCanEverAffectNavigation(false);

    Stones = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Stones"));
    Logs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Logs"));
    Flames = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Flames"));
    UPrimitiveComponent* Visuals[] = {Stones, Logs, Flames};
    for (UPrimitiveComponent* Component : Visuals)
    {
        Component->SetupAttachment(Interaction);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCanEverAffectNavigation(false);
    }
    Flames->SetCastShadow(false);
    Flames->SetAffectDynamicIndirectLighting(false);
    Flames->SetAffectDistanceFieldLighting(false);
    Flames->bVisibleInRayTracing = false;

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
    Light->SetupAttachment(Interaction);
    Light->SetRelativeLocation(FVector(0, 0, 33));
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetIntensity(53);
    Light->SetLightColor(FLinearColor(1.0f, 0.46f, 0.17f));
    Light->SetAttenuationRadius(510);
    Light->SetSourceRadius(20);
    Light->SetCastShadows(true);
    Light->SetVisibility(false);
    Flames->SetVisibility(false);
}

void ALakeCampfire::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer) return;

    Stones->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Bottom/SM_Pebble_FlatOval.SM_Pebble_FlatOval")));
    Logs->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    Logs->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_OldBark.M_OldBark")));
    FRandomStream Layout(417);
    for (int32 Stone = 0; Stone < 11; ++Stone)
    {
        const float Angle = Stone * UE_TWO_PI / 11.0f;
        const FVector Side(FMath::Cos(Angle), FMath::Sin(Angle), 0);
        FVector Location = GetActorLocation() + Side * Layout.FRandRange(36.0f, 41.0f);
        Location.Z = LakeMap::Ground(Location.X, Location.Y) - 2;
        const FVector Scale(Layout.FRandRange(0.47f, 0.65f), Layout.FRandRange(0.48f, 0.58f), Layout.FRandRange(0.65f, 0.96f));
        Stones->AddInstance(FTransform(FRotator(0, FMath::RadiansToDegrees(Angle) + 90, 0), Location, Scale), true);
    }
    for (int32 Log = 0; Log < 5; ++Log)
    {
        const float Yaw = 23.0f + Log * 73.0f;
        const FVector Base = FRotator(0, Yaw, 0).Vector() * 11;
        Logs->AddInstance(FTransform(FRotator(55 + Log * 3, Yaw, 0), Base + FVector(0, 0, -21 + (Log % 2) * 4),
            FVector(0.10f, 0.10f, Layout.FRandRange(0.39f, 0.52f))));
    }

    if (UMaterialInterface* Flame = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campfire/M_CampfireFlame.M_CampfireFlame")))
    {
        const TArray<FVector> Vertices = {{4, -44, -23}, {4, 44, -23}, {4, 44, 98}, {4, -44, 98}};
        const TArray<FVector2D> UV = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
        const TArray<FVector> Normals = {FVector::ForwardVector, FVector::ForwardVector, FVector::ForwardVector, FVector::ForwardVector};
        const TArray<FProcMeshTangent> Tangents = {FProcMeshTangent(0, 1, 0), FProcMeshTangent(0, 1, 0),
            FProcMeshTangent(0, 1, 0), FProcMeshTangent(0, 1, 0)};
        Flames->CreateMeshSection_LinearColor(0, Vertices, {0, 2, 1, 0, 3, 2}, Normals, UV, {}, Tangents, false);
        Flames->SetMaterial(0, Flame);
    }
    OnRep_Lit();
}

void ALakeCampfire::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ALakeCampfire, bLit);
}

bool ALakeCampfire::IsWithinReach(const APawn& Angler) const
{
    constexpr float Reach = 260;
    return FVector::DistSquared(Angler.GetActorLocation(), GetActorLocation()) <= FMath::Square(Reach);
}

void ALakeCampfire::ToggleFrom(const APawn& Angler)
{
    if (!HasAuthority() || Angler.GetWorld() != GetWorld() || !IsWithinReach(Angler)) return;
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampfireReach), false, &Angler);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Angler.GetPawnViewLocation(), GetActorLocation(), ECC_Visibility, Query)
        || Hit.GetActor() != this) return;

    bLit = !bLit;
    OnRep_Lit();
    ForceNetUpdate();
}

void ALakeCampfire::OnRep_Lit()
{
    const bool bShow = bLit && GetNetMode() != NM_DedicatedServer;
    Light->SetVisibility(bShow);
    Flames->SetVisibility(bShow);
    SetActorTickEnabled(bShow);
    if (bShow) Tick(0);
}

void ALakeCampfire::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
    {
        const FVector ToEye = PC->PlayerCameraManager->GetCameraLocation() - GetActorLocation();
        Flames->SetWorldRotation(FRotator(0, ToEye.Rotation().Yaw, 0));
    }
    const float Seconds = GetWorld()->GetTimeSeconds();
    Light->SetIntensity(53 + 16 * FMath::PerlinNoise1D(Seconds * 7) + 6 * FMath::PerlinNoise1D(Seconds * 19));
}
