#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LakeVillage.generated.h"

/**
 * The lakeside village from LakeMap::Village(): separate homesteads, a shop, yards and footpaths.
 * Meshes come from Content/Village/Lakeside, prepared by Tools/PrepareVillageAssets.py.
 */
UCLASS()
class ALakeVillage : public AActor
{
    GENERATED_BODY()

public:
    ALakeVillage();
    virtual void BeginPlay() override;

    /** XY centres and clearance radii (cm) shared with the vegetation graph. */
    static TArray<FVector> YardExclusions();

#if !UE_BUILD_SHIPPING
    /** -VillagePreview: a handful of frames of the village for a review, then the game closes. */
    void RunPreview();
#endif

private:
    void Build();
    void PlantWillow();
    FVector WillowBase = FVector::ZeroVector;
};
