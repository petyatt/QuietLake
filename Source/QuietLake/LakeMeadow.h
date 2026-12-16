#pragma once

#include "CoreMinimal.h"
#include "PCGSettings.h"
#include "LakeMeadow.generated.h"

/** World-space planting sites from the same plots, fences and paths as the village. */
UCLASS(BlueprintType, ClassGroup=(Procedural))
class QUIETLAKE_API ULakeMeadowSettings : public UPCGSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Meadow", meta=(ClampMin="0", ClampMax="2"))
    float VergeDensity = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Meadow", meta=(ClampMin="0", ClampMax="2"))
    float FieldDensity = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Meadow", meta=(ClampMin="0", ClampMax="2"))
    float FlowerDensity = 1.f;

#if WITH_EDITOR
    virtual FName GetDefaultNodeName() const override { return TEXT("LakeMeadow"); }
    virtual FText GetDefaultNodeTitle() const override { return NSLOCTEXT("LakeMeadow","Title","Village grass and wildflowers"); }
    virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Spatial; }
#endif
protected:
    virtual TArray<FPCGPinProperties> InputPinProperties() const override { return {}; }
    virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
    virtual FPCGElementPtr CreateElement() const override;
};
