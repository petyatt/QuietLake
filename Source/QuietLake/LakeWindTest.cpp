#include "LakeWindTest.h"

#include "Animation/TransformProviderData.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "DynamicWindSkeletalData.h"
#include "Engine/AssetUserData.h"
#include "Engine/SkeletalMesh.h"

ALakeWindTest::ALakeWindTest()
{
    PrimaryActorTick.bCanEverTick = false;
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    Skinned = CreateDefaultSubobject<UInstancedSkinnedMeshComponent>(TEXT("SkinnedBirches"));
    Skinned->SetupAttachment(Root);
    Skinned->SetMobility(EComponentMobility::Movable);
}

void ALakeWindTest::Setup(const TArray<FTransform>& Spots)
{
    if (!Skinned) return;

    // Load at runtime: loading PVE assets during CDO construction touches PCG before its module starts.
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/Plants/PV/Wind/SK_PV_Birch_A_Wind.SK_PV_Birch_A_Wind"));
    if (!Mesh)
    {
        UE_LOG(LogTemp, Warning, TEXT("QUIET_LAKE_WIND_TEST missing skeletal mesh"));
        return;
    }
    Skinned->SetSkinnedAssetAndUpdate(Mesh, false);

    // DynamicWindData.h pulls a private plugin header, so load the data asset as its base class.
    WindData = LoadObject<UTransformProviderData>(nullptr,
        TEXT("/Game/Plants/PV/Wind/DA_Wind_Birch.DA_Wind_Birch"));
    if (WindData) Skinned->SetTransformProvider(WindData);

    for (const FTransform& Spot : Spots)
        Skinned->AddInstance(Spot, 0);

    const UDynamicWindSkeletalData* WindSkel = Cast<UDynamicWindSkeletalData>(
        Mesh->GetAssetUserDataOfClass(UDynamicWindSkeletalData::StaticClass()));
    UE_LOG(LogTemp, Display, TEXT("QUIET_LAKE_WIND_TEST instances=%d mesh=%s provider=%s/%s winddata=%d compiling=%d skeleton=%d"),
        Spots.Num(), *Mesh->GetName(),
        WindData ? *WindData->GetName() : TEXT("none"),
        WindData ? *WindData->GetClass()->GetName() : TEXT("none"),
        WindSkel ? 1 : 0,
        (WindSkel && WindSkel->IsCompiling()) ? 1 : 0,
        Mesh->GetSkeleton() ? 1 : 0);
}
