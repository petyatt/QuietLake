#pragma once

#include "CoreMinimal.h"

namespace LakeVillageFences
{
    enum class EHomestead : uint8 { None, Log, Veranda, Hip };

    struct FSpan
    {
        FVector2D Start;
        FVector2D End;
        bool bStreetSide;
        EHomestead Homestead = EHomestead::None;
    };

    TConstArrayView<FSpan> Layout();
    void BuildTimberFences(AActor& Owner);
    bool IsNear(const FVector2D& Position, float Distance);
}
