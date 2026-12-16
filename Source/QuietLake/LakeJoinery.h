#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace LakeJoinery
{
    // Contiguous timber sections. The U axis follows the grain; bevels catch grazing light.
    struct FJoinery
    {
        TArray<FVector> Points, Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Stain;
        TArray<FProcMeshTangent> Tangents;

        void Install(UProceduralMeshComponent* Part, UMaterialInterface* Finish) const
        {
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->CreateMeshSection_LinearColor(0,Points,Indices,Normals,UV,Stain,Tangents,false,false);
            Part->SetMaterial(0,Finish);
        }

        // Corners in mathematical (right-handed) order, reverse for Unreal's winding.
        void Face(FVector A, FVector B, FVector C, FVector D, FLinearColor Dye, double U=0, double V=0)
        {
            const FVector N = ((C-A) ^ (D-B)).GetSafeNormal();
            const FVector T = FVector::VectorPlaneProject(B-A,N).GetSafeNormal();
            const int32 K = Points.Num();
            Points.Append({A,B,C,D});
            const double S=FVector::Distance(A,B)/233., H=FVector::Distance(A,D)/233.;
            UV.Append({{U,V},{U+S,V},{U+S,V+H},{U,V+H}});
            for (int32 J=0; J<4; ++J)
            {
                Normals.Add(N);
                Tangents.Emplace(T,false);
                Stain.Add(Dye);
            }
            Indices.Append({K,K+2,K+1, K,K+3,K+2});
        }

        void Board(FVector A,FVector B,double W,double H,FLinearColor Dye,double V=.17)
        {
            const FVector X=(B-A).GetSafeNormal();
            const FVector Y=(FVector::UpVector ^ X).GetSafeNormal()*(W*.5);
            const FVector Z=(X ^ Y).GetSafeNormal()*(H*.5);
            const double U=A.X*.013+A.Y*.007;
            const double E=FMath::Min(.65,H*.17);
            const FVector Bevel=Y*(2.*E/W), Rise=Z*(2.*E/H);
            const FVector Ring[]={-Y-Z,Y-Z,Y+Z-Rise,Y+Z-Bevel,-Y+Z+Bevel,-Y+Z-Rise};
            for(int32 J=0;J<6;++J)
            {
                const FVector L=Ring[J],R=Ring[(J+1)%6];
                Face(A+R,B+R,B+L,A+L,Dye,U,V+J*.162);
            }
            Face(A+Y-Z,A-Y-Z,A-Y+Z-Rise,A+Y+Z-Rise,Dye);
            Face(B-Y-Z,B+Y-Z,B+Y+Z-Rise,B-Y+Z-Rise,Dye);
        }

        // Sweep a round length, transporting the ring basis around bends in the rope.
        void Tube(const TArray<FVector>& Line,double Radius,FLinearColor Dye,int32 Sides=8)
        {
            TArray<FVector,TInlineAllocator<12>> Last, Ring;
            const FVector First=(Line[1]-Line[0]).GetSafeNormal();
            FVector Ref=FMath::Abs(First.Z)<.9? FVector::UpVector:FVector::RightVector;
            double S=0;
            for(int32 K=0;K<Line.Num();++K)
            {
                const FVector T=(Line[FMath::Min(Line.Num()-1,K+1)]-Line[FMath::Max(0,K-1)]).GetSafeNormal();
                Ref=FVector::VectorPlaneProject(Ref,T).GetSafeNormal();
                const FVector Side=T ^ Ref;
                Ring.Reset();
                for(int32 J=0;J<Sides;++J)
                {
                    const double Angle=J*2.*PI/Sides;
                    Ring.Add(Line[K]+Radius*(Ref*FMath::Cos(Angle)+Side*FMath::Sin(Angle)));
                }
                if(K)
                {
                    for(int32 J=0;J<Sides;++J)
                    {
                        const int32 L=(J+1)%Sides;
                        Face(Last[L],Ring[L],Ring[J],Last[J],Dye,S,J*.032);
                    }
                    S+=FVector::Distance(Line[K],Line[K-1])/233.;
                }
                Last=Ring;
            }
        }
    };
}
