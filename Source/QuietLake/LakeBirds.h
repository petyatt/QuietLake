#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LakeBirds.generated.h"

class UWorld;

/**
 * Where the flocks spend their low passes, and when. Both ends — the birds drawn on a client and the
 * fright the fish get on the server — work it out from the world time alone, so they always agree.
 */
namespace LakeBirds
{
    struct FSwoop
    {
        bool bActive = false;                    // a bird is skimming the water right now
        FVector Point = FVector::ZeroVector;     // where it is over the water
        FVector Forward = FVector::ForwardVector;
        float Height = 0;                        // how high it is above the surface, cm
    };
    QUIETLAKE_API void FlockCentres(const UWorld* World, TArray<FVector>& Out);
    /** The low pass under way now (Flock -1: any of them); a bird over fish frightens them off. */
    QUIETLAKE_API FSwoop Swoop(const UWorld* World, int32 Flock = -1);
}

/** Small, local ambient flocks. They only fly low over the water now and then, and the fish feel it. */
UCLASS()
class QUIETLAKE_API ALakeBirds : public AActor
{
    GENERATED_BODY()
public:
    ALakeBirds();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Mesh;
    TArray<FVector> Centres;
    bool bReady = false;
};
