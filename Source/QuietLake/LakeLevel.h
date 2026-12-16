#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Materials/MaterialExpression.h"
#include "LakeLevel.generated.h"

/**
 * Editor tools that build the lake level (/Game/Maps/Lake) from LakeMap: the Landscape with its
 * heights and layers, the engine Water lake whose spline follows the waterline and carves the bowl,
 * and a Water river along each stream. Called from Tools/BuildLakeLevel.py in the full editor (the
 * water brushes render on the GPU). Outside the editor every function does nothing.
 */
UCLASS()
class QUIETLAKE_API ULakeLevelLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** The landscape layer info asset LI_<LayerName> in Folder, created if missing (no weight blending:
     *  each layer keeps its own 0..1 mask, as the terrain material expects). */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static UObject* CreateLayerInfo(const FString& Folder, FName LayerName);

    /** Replaces any landscape in the editor world with one built from LakeMap: 1 m quads over the
     *  terrain bounds, heights from LakeMap::Ground, layers Meadow / Forest / Clay from the terrain
     *  masks (LayerInfos in that order). */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static AActor* BuildLandscape(UMaterialInterface* Material, const TArray<UObject*>& LayerInfos);

    /** Diagnostic: how the visible waterline (where the landscape crosses the water level) sits
     *  relative to the lake's water spline and the fishing spots; the mean and worst offset, cm. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static void WaterAlignmentLog();

    /** The lake's waterline as one closed loop, ordered, a point every SpacingCm, at the water level;
     *  OutwardCm moves the loop that far into the land. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static TArray<FVector> LakeOutline(float SpacingCm = 600, float OutwardCm = 0);

    /** The lake bed's profile across the ramp for the Water lake's carving: the curve asset Name in
     *  Folder (created or reset): steep by the bank, where the float fisher reaches, flattening towards
     *  the middle. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static UObject* CreateBedProfile(const FString& Folder, const FString& Name);

    /** A Water lake along the waterline that carves its bowl into the landscape: ChannelDepthCm deep,
     *  sloping down over RampWidthCm from the edge along Profile (a curve; null: the engine's default).
     *  Replaces an existing one. Its spline runs OutwardCm inside the land: the engine draws the water
     *  only inside the spline, at the resolution of the water info texture, and pushes it under the
     *  ground just outside, so on the waterline itself the edge came out in steps and fell short of
     *  the bank; a little inside the land the flat water meets the bank exactly and the step is hidden.
     *  (Below the waterline the bank is under the water anyway, so the land shows where it should.) */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static AActor* SpawnLake(float ChannelDepthCm = 600, float RampWidthCm = 4000, float SpacingCm = 600, UObject* Profile = nullptr, float OutwardCm = 150);

    /** The water zone's info texture at Resolution x Resolution over the whole zone (the engine's 512
     *  gave 2.7 m cells over our 1.4 km zone: the shore of the water came out in 2-3 m steps). */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 ConfigureWaterZone(int32 Resolution = 2048);

    /** Rebuilds the landscape from the carved bed but with the designed ground on land, and frees it
     *  from the water brushes: whatever the brushes dug above the waterline (a shelf ending in a wall
     *  where the brush's influence ends) goes back to the designed banks. Returns the vertices changed. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 RebuildLandWithoutBrush();

    /** In-place editor patch of dry ground at Camp. Returns changed cells, zero if already
     *  applied, or -1 on any discrepancy. Tools/ApplyCampBank.py owns the save and rebake. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 ApplyCampBank();

    /** Writes the landscape's final heights (with the carving) to Content/<LakeMap::BakedGroundFile>,
     *  which LakeMap::Ground then reads on every machine and in the tests. Returns the cells written. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 BakeGround();

    /** Warm weedy flats on the carved bowl: a Water island (a brush that only raises the ground to its
     *  spline, sloping off outside at FalloffAngle) DepthCm under the water over each flat of the
     *  designed bed shallower than MaxDesignDepthCm, at least MinBankDistanceCm out and of at least
     *  MinAreaM2. Returns how many. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 SpawnShallows(float MaxDesignDepthCm = 140, float MinBankDistanceCm = 500, float MinAreaM2 = 400, float DepthCm = 100, float FalloffAngle = 12);

    /** Merges the landscape's edit layers with the water brushes now and returns how deep (cm) the
     *  landscape lies under the water in the middle of the lake (0 if the bowl is not carved). */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static float UpdateLandscape();

    /** A Water river along every stream of LakeMap (its width, DepthCm deep). Returns how many. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 SpawnStreams(float DepthCm = 60);

    /** Connects the generated streams on the saved map without replacing their actors. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static int32 ConnectStreamMouths();

    /** Gives a SetMaterialAttributes node (made by Python) an input for each of Properties. Its own
     *  pin sync runs only in an open material editor, so a commandlet would leave the node without
     *  the inputs. Properties are EMaterialProperty values (unreal.MaterialProperty.MP_NORMAL.value).
     *  Returns false for any other node. */
    UFUNCTION(BlueprintCallable, Category = "Lake|Level")
    static bool AddSetAttributeInputs(UMaterialExpression* Node, const TArray<int32>& Properties);

private:
    /** Spawns a fresh landscape over LakeMap::TerrainBounds from heights on its 1 m grid, with the
     *  three terrain layer masks; the layer info assets come from LayerInfos. */
    static class ALandscape* CreateLandscape(UWorld* World, class UMaterialInterface* Material, const TArray<UObject*>& LayerInfos, const TArray<uint16>& Heights);
};
