#pragma once
#include "CoreMinimal.h"

class AActor;
namespace LakeBanks
{
    // Local centimetres from the camp waterline, inland and to the right
    // as seen from the water. Leave room for a capsule and for a casting step.
    inline constexpr double CampLanding=22.;
    inline const FVector2D CampFire(352,197);
    inline const FVector2D CampStarts[] = {
        {387, 45}, {270, 2}, {152,-86}, {150,87},
        {385,-125}, {496,-35}, {540,88}, {706,76}
    };

    // Visuals and player-only footprints, including the short walkable landing.
    void Dress(AActor* Owner);
}
