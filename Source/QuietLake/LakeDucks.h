#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LakeDucks.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class UMaterialInterface;

/**
 * Where the duck families paddle: a few slow circles in water that suits them — the bay by the camp,
 * the west bay, the lily beds and the middle of the lake. Cosmetic: a client and a server work the same
 * lanes out from the map alone, so no position is sent over the network.
 */
namespace LakeDucks
{
    struct FLane
    {
        FVector2D Centre = FVector2D::ZeroVector;
        float Radius = 500;      // cm
        float Phase = 0;         // where on the circle the family starts, radians
        float Speed = 0.05f;     // how fast the circle is walked, radians per second
        int32 Ducklings = 3;     // chicks paddling behind the mother
    };
    QUIETLAKE_API void Lanes(const UWorld* World, TArray<FLane>& Out);
}

/**
 * Mallard families: a mother and her ducklings paddling in a line. They bob on the waves, leave rings,
 * and bolt off across the water when a person comes near or a low bird passes; the ducklings are smaller,
 * wander about the line and hurry to catch up.
 */
UCLASS()
class QUIETLAKE_API ALakeDucks : public AActor
{
    GENERATED_BODY()
public:
    ALakeDucks();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    /** Startles every family within Radius of At: they paddle away from it fast for a few seconds. */
    void FrightenAt(const FVector& At, float Radius = 1500.0f);
    /** Startles every family from the bank beside it, for the ducks preview. */
    void FrightenFromShore();

private:
    struct FDuck
    {
        int32 Family = 0;
        int32 Slot = 0;          // 0 is the mother, the rest are the chicks in her wake
        float Phase = 0;
        float Scale = 1;         // relative to the metre-long model
        double NextWake = 0;
        bool bFleeing = false;
        FVector2D Pos = FVector2D::ZeroVector;
        FVector2D Heading = FVector2D(1, 0);
        float Speed = 0;
        TObjectPtr<USkeletalMeshComponent> Body = nullptr;
    };
    struct FFamily
    {
        int32 Lane = 0;
        FVector2D Pos = FVector2D::ZeroVector;
        FVector2D Heading = FVector2D(1, 0);
        float Speed = 0;
        double FrightUntil = -1;
        FVector2D FleeFrom = FVector2D::ZeroVector;
    };
    void BuildFamily(const LakeDucks::FLane& Lane, int32 FamilyIndex);
    void BuildDuckBody(FDuck& Duck);
    void SteerFamily(FFamily& Family, float DeltaSeconds);
    void SteerDuck(FDuck& Duck, const FFamily& Family, float DeltaSeconds);
    void UpdateFright(float DeltaSeconds);
    void PlaceDuck(FDuck& Duck, float DeltaSeconds);

    TArray<LakeDucks::FLane> Lanes;
    TArray<FFamily> Families;
    TArray<FDuck> Ducks;
    TObjectPtr<USkeletalMesh> DuckMesh = nullptr;
    TObjectPtr<UAnimSequence> Swim = nullptr;
    TObjectPtr<UAnimSequence> Flee = nullptr;
    TObjectPtr<UMaterialInterface> AdultMaterial = nullptr;
    TObjectPtr<UMaterialInterface> ChickMaterial = nullptr;
    bool bReady = false;
};
