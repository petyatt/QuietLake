#pragma once

#include "LakeSwimmer.h"

// Only the test tank has rigid walls. Keep these constraints out of the lake solver.
struct FSwimPool
{
    static constexpr float HalfX=400, HalfY=200, Surface=40, Bottom=-110, Rim=56;
    float Turn=0, Remainder=0;
    FVector Inward=FVector::ZeroVector;
    int32 Avoidances=0;

    void Advance(FLakeSwimmer& Fish,float Dt,float Effort,float Steering,float Climb)
    {
        constexpr float Step=1.f/120;
        Remainder+=FMath::Clamp(Dt,0.f,.1f);
        while(Remainder>=Step)
        {
            Remainder-=Step;
            Substep(Fish,Step,Effort,Steering,Climb);
        }
    }

private:
    void Substep(FLakeSwimmer& Fish,float Dt,float Effort,float Steering,float Climb)
    {
        const FVector Head=Fish.P[0];
        const FVector Heading=Fish.Heading().GetSafeNormal2D();
        const FVector Travel=Fish.Velocity();
        const float Speed=Travel.Size2D();
        // Look along the direction of travel as well as the nose. During a
        // hard turn the nose can already point away while the body drifts in.
        const FVector Ahead=Head+Heading*38.+Travel*.49;
        if((Effort<=0 && Speed<5) || Fish.WaterShare()<.5f || Fish.LineLength>0)
            Turn=0;
        else if(Turn!=0)
        {
            if((Heading|Inward)>.51 && (Travel|Inward)>0) Turn=0;
        }
        else
        {
            Inward=FVector::ZeroVector;
            if(FMath::Abs(Ahead.X)>HalfX-14 && Ahead.X*Heading.X>0)
                Inward.X=-FMath::Sign(Ahead.X);
            if(FMath::Abs(Ahead.Y)>HalfY-14 && Ahead.Y*Heading.Y>0)
                Inward.Y=-FMath::Sign(Ahead.Y);
            if(Inward.Normalize())
            {
                double Cross=Heading.Y*Inward.X-Heading.X*Inward.Y;
                if(FMath::Abs(Cross)<.2)
                    Cross=FMath::Abs(Steering)>.1f ? Steering : Heading.X*Head.Y-Heading.Y*Head.X;
                Turn=Cross>=0 ? .8f : -.8f;
                ++Avoidances;
            }
        }
        Fish.Advance(Dt,Effort,Turn!=0 ? Turn : Steering,Climb);

        // Move the chain as a unit on contact, cancelling only outward drift.
        // Clamping individual joints would shorten the fish at the wall.
        const FVector Velocity=Fish.Velocity();
        for(int Axis=0;Axis<2;++Axis)
        {
            const double Limit=(Axis==0 ? HalfX : HalfY)-Fish.Length*.23;
            double Shift=0;
            for(const FVector& Point:Fish.P)
                if(FMath::Abs(Point[Axis])>Limit)
                    Shift=FMath::Clamp(Point[Axis],-Limit,Limit)-Point[Axis];
            if(Shift==0) continue;
            for(int I=0;I<FLakeSwimmer::Count;++I)
            {
                Fish.P[I][Axis]+=Shift;
                if(Velocity[Axis]*Shift<0) Fish.V[I][Axis]-=Velocity[Axis];
            }
        }
    }
};
