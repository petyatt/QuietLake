#pragma once

#include "CoreMinimal.h"

namespace LakeVillageFences
{
    struct FSpan
    {
        FVector2D Start;
        FVector2D End;
        bool bStreetSide;
    };

    TConstArrayView<FSpan> Layout();
    bool IsNear(const FVector2D& Position, float Distance);
}
