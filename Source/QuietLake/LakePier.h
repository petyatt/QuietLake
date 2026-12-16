#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "LakePier.generated.h"

/** Cosmetic rowboat. Only its rigid transform and that of its painter follow the lake. */
UCLASS()
class ULakeSkiffComponent final : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    ULakeSkiffComponent(const FObjectInitializer& ObjectInitializer);
    void Launch(UMaterialInterface* Finish);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Painter;
    FVector Tie, Mooring;
    FRotator Rest;
    void FloatOnLake();
};

namespace LakeMap { struct FVillagePath; }
namespace LakePier
{
    bool IsApproach(const LakeMap::FVillagePath& Path);
    void LayTrail(AActor* Owner, UMaterialInterface* Material, const LakeMap::FVillagePath& Path);
    void StoreBoat(AActor* Owner, const FTransform& Transform);
    void Dress(AActor* Owner, const FVector& RampStart, const FVector& RampEnd);
}
