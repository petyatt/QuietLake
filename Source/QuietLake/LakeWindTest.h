// Scratch test actor for the Dynamic Wind spike: a few instanced skinned birches.
// Only spawned by -ScenePreview=... -WindTest; not part of the world.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LakeWindTest.generated.h"

class UInstancedSkinnedMeshComponent;
class UTransformProviderData;

UCLASS()
class QUIETLAKE_API ALakeWindTest : public AActor
{
    GENERATED_BODY()

public:
    ALakeWindTest();

    void Setup(const TArray<FTransform>& Spots);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Wind")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, Category = "Wind")
    TObjectPtr<UInstancedSkinnedMeshComponent> Skinned;

    UPROPERTY()
    TObjectPtr<UTransformProviderData> WindData;
};
