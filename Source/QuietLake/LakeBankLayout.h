#pragma once

#include "LakeJoinery.h"
#include "LakeMap.h"

namespace LakeBanks
{
    using LakeJoinery::FJoinery;
    using FPlantings = TMap<FString,TArray<FTransform>>;
    constexpr double Water = LakeMap::SurfaceZ;

    // Per-reference composition measured from the centre of the landing. X runs inland,
    // Y to the right as seen from the lake. All offsets and radii are in centimetres.
    struct FLayout
    {
        const TCHAR* Name;
        double Trail500, Trail1000, TrailEnd, Width;
        double Clearing, Height, Ferns, RushLeft, RushRight;
        bool Planks;
    };

    struct FBank
    {
        AActor* Owner;
        const LakeMap::FSpot& Spot;
        const FLayout& Plan;
        FPlantings& Groups;
        int32 Id;
        FRandomStream R;
        FVector2D Side;
        double Yaw;
        TArray<double> Edge;
        FJoinery Bark, Birch, Timber, Stone, Cloth;
        FBank(AActor* WorldActor, const LakeMap::FSpot& Site, const FLayout& Layout, FPlantings& All, int32 Index);
        FVector2D Map(double X,double Y) const { return Spot.Location + Spot.Outward*X + Side*Y; }
        FVector Ground(double X,double Y,double Lift=0) const
        {
            const FVector2D P=Map(X,Y);
            return FVector(X,Y,LakeMap::Ground(P.X,P.Y)+Lift);
        }
        double Shore(double Y) const;
        double Trail(double X) const;
        FLinearColor Wear(double X,double Y) const;
        void Install(const FJoinery& Mesh,const TCHAR* Asset,bool bFloor=false) const;
        void Add(const TCHAR* Asset,FVector P,FVector Size,double Angle,double Roll=0,double Pitch=0);
        void Herb(const TCHAR* Kind,FVector P,double Spread,double Height=1);
        void Soil();
        void Plants();
        void Trees();
        void Props();
        void Camp();
        void Wreck();
        void Roots(FVector Centre,int Count,double Reach,FLinearColor Tint);
        void Rock(double X,double Y,FVector Size,FLinearColor Tint);
    };

    // Root collar and the corresponding pawn obstacle use the same shoreline sample.
    constexpr double AlderInset=42., AlderSide=783.;
    void ReplaceOldAlder(const FBank& Bank);
    void DressAlders(FBank& Bank);
    void DressOutflow(FBank& Bank);
    void Cobble(FBank& B,FRandomStream& R,double X,double Y,double Radius,double Moss);
    void Fern(FJoinery& Leaves,FRandomStream& R,const FVector& Base,double Size);
    void DressShoreDetail(FBank& Bank);
}
