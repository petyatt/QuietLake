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
    // Zero keeps the shop frontage. Styles 1–6 follow the fence reference sheet.
    int32 Style(const FSpan& Span, FVector2D& House);
    void BuildTimberFences(AActor& Owner);
    bool IsNear(const FVector2D& Position, float Distance);
}
