#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/** One group of lake-bed instances that share a static mesh; ALakeEnvironment makes a HISM of each. */
struct FLakeBottomGroup
{
    const TCHAR* MeshPath = nullptr;
    TArray<FTransform> Instances;
};

/**
 * The deterministic layout of the underwater beds: submerged plants in the shallows and over the
 * weed beds of LakeMap, and the litter on the floor (pebbles, sunken wood, shells, crayfish).
 * Terrain-free: positions come from LakeMap, so the layout is the same on the server and clients.
 */
namespace LakeBottom
{
    /** The layout the game uses, built once from a fixed seed: the same beds on every peer. */
    QUIETLAKE_API const TArray<FLakeBottomGroup>& DefaultLayout();

    /** Fills OutGroups for the whole lake. The same Random state always gives the same layout. */
    QUIETLAKE_API void BuildLayout(FRandomStream& Random, TArray<FLakeBottomGroup>& OutGroups);
}
