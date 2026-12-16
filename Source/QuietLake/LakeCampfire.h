#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LakeCampfire.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

UCLASS()
class ALakeCampfire : public AActor
{
    GENERATED_BODY()

public:
    ALakeCampfire();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    bool IsLit() const { return bLit; }
    bool IsWithinReach(const APawn& Angler) const;
    void ToggleFrom(const APawn& Angler);

private:
    UPROPERTY(ReplicatedUsing=OnRep_Lit)
    bool bLit = false;

    UFUNCTION()
    void OnRep_Lit();

    UPROPERTY() TObjectPtr<UBoxComponent> Interaction;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Hearth;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flames;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
};
