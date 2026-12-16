#include "LakeCampfire.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

    Hearth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hearth"));
    Hearth->SetRelativeLocation(FVector(0, 0, -30));
    Flames = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Flames"));
    UPrimitiveComponent* Visuals[] = {Hearth, Flames};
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

    // Attach the ring to the replicated interaction target. No second, decorative fire.
    Hearth->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Camp/SM_Camp_FireRing.SM_Camp_FireRing")));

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
