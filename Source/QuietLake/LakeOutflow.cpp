#include "LakeBankLayout.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

namespace LakeBanks
{
namespace
{
    // The original foliage bake has several identical pale boulder clusters.
    // Replace just the stones on this beach. Other sites share the same HISM.
    void ClearOldStones(const FBank& B)
    {
        const FVector Centre(B.Spot.Location,Water);
        for(TActorIterator<AActor> It(B.Owner->GetWorld()); It; ++It)
        {
            if(!It->ActorHasTag(TEXT("QuietLake_BankFlora"))) continue;
            TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
            for(auto* Group:Groups)
            {
                if(!Group->GetStaticMesh() || Group->GetStaticMesh()->GetFName()!=TEXT("SM_Boulders")) continue;
                TArray<int32> Remove;
                for(int32 Index:Group->GetInstancesOverlappingSphere(Centre,1560.f,true))
                {
                    FTransform Pose;
                    if(!Group->GetInstanceTransform(Index,Pose,true)) continue;
                    const FVector2D Delta(Pose.GetLocation()-Centre);
                    const double Y=Delta|B.Side;
                    if(FMath::Abs(Y)<1250 && FMath::Abs((Delta|B.Spot.Outward)-B.Shore(Y))<312)
                        Remove.Add(Index);
                }
                if(!Remove.IsEmpty()) Group->RemoveInstances(Remove);
            }
        }
    }

    void Shingle(FBank& B)
    {
        FRandomStream R(44724);
        // A broken row of larger washed stones below the pale birch on the left.
        // On the opposite side they gradually disappear into the reed bed.
        for(const FVector& Rock:{FVector(-42,-879,43),FVector(12,-782,39),FVector(-57,-713,31),
            FVector(9,-654,47),FVector(75,-633,42),FVector(-6,-551,46),FVector(25,-491,36),
            FVector(-12,-415,23),FVector(65,-346,24),FVector(6,383,41),FVector(41,480,22),
            FVector(-25,581,31),FVector(17,672,23),FVector(-28,726,29),FVector(28,771,41)})
        {
            const double X=B.Shore(Rock.Y)+Rock.X;
            Cobble(B,R,X,Rock.Y,Rock.Z,1.);
            for(int32 I=0; I<7; ++I)
            {
                const double A=I*2.4+Rock.Y, D=Rock.Z*R.FRandRange(.85,1.74);
                Cobble(B,R,X+FMath::Cos(A)*D,Rock.Y+FMath::Sin(A)*D,R.FRandRange(6,19),.89);
            }
        }
        for(int32 I=0;I<790;++I)
        {
            const double Y=R.FRandRange(-917,861);
            const double D=R.FRandRange(-41,51)+FMath::Sin(Y*.032)*14;
            const double Size=FMath::Lerp(2.,FMath::Abs(Y)<255?11.:16.,FMath::Square(R.FRand()));
            Cobble(B,R,B.Shore(Y)+D,Y,Size,D>8?.45:.0);
        }
        for(int32 I=0;I<480;++I)
        {
            const double Y=R.FRandRange(-593,648);
            const double D=R.FRandRange(-21,I%7?65:223);
            const double S=R.FRandRange(.067,.29);
            B.Add(I%3?TEXT("Bottom/SM_Pebble_FlatOval"):TEXT("Bottom/SM_Pebble_Asymmetric"),
                B.Ground(B.Shore(Y)+D,Y,1.57-S*2.4),FVector(S*1.3,S,S*.83),R.FRandRange(-180,180));
        }
    }

    void Meadow(FBank& B)
    {
        FRandomStream& R=B.R;
        for(int32 I=0; I<3980; ++I)
        {
            const double X=R.FRandRange(-180,1730),Y=R.FRandRange(-1340,1390);
            const double D=X-B.Shore(Y);
            if(D<22) continue;
            const double Wear=B.Wear(X,Y).R;
            const FVector P=B.Ground(X,Y,-2.);
            const double Drift=FMath::PerlinNoise2D(B.Map(X,Y)/191.);
            const double Height=FMath::Clamp(.91+Drift*.89,.49,1.34);
            const double Edge=FMath::Abs(Y-B.Trail(X));
            const double S=R.FRandRange(.72,1.39);
            if(Wear>.26 || Edge<143 || (X<318 && FMath::Abs(Y)<359))
            {
                if(R.FRand()<Wear*.46 || D<50) continue;
                B.Herb(I%5?TEXT("Grass_Low"):TEXT("WhiteClover"),P,S*1.16,.69-.49*Wear);
            }
            else if(Drift>.17 && I%5==0)
                B.Herb(TEXT("BankFern"),P,S*1.15,Height*.88);
            else
                B.Herb(I%4==0?TEXT("VillageFescue"):I%3?TEXT("PierTuft"):TEXT("Grass_B"),P,S,Height*.77);
        }
        // White umbels on both margins, with small blue flowers down by the shingle.
        for(const FVector2D C:{FVector2D(164,-506),FVector2D(292,-693),FVector2D(224,398),
            FVector2D(468,318),FVector2D(771,105),FVector2D(751,-771),FVector2D(1047,704)})
        {
            for(int32 I=0;I<14;++I)
            {
                const double X=C.X+R.FRandRange(-94,109),Y=C.Y+R.FRandRange(-115,113);
                if(X<B.Shore(Y)+37 || B.Wear(X,Y).R>.38) continue;
                B.Herb(I%7?TEXT("Yarrow"):TEXT("PierMeadowsweet"),B.Ground(X,Y,-3),R.FRandRange(.57,.83),I%7?1.17:.72);
            }
        }
        for(const FVector2D C:{FVector2D(19,-585),FVector2D(80,-684),FVector2D(94,-454),
                                FVector2D(128,-529),FVector2D(87,390)})
        {
            for(int I=0; I<6; ++I)
            {
                const double Y=C.Y+R.FRandRange(-33,31);
                B.Herb(TEXT("BankFern"),B.Ground(B.Shore(Y)+C.X+R.FRandRange(-24,24),Y,-1),
                    R.FRandRange(1.01,1.43),1.08);
            }
        }
        for(double Y0:{-500.,-390.,344.,495.})
        for(int32 I=0;I<18;++I)
        {
            const double Y=Y0+R.FRandRange(-59,52);
            B.Herb(TEXT("VillageCornflower"),B.Ground(B.Shore(Y)+R.FRandRange(42,116),Y,-3),R.FRandRange(.51,.87),1.05);
        }
        for(double Y0:{-932.,-726.,-619.,-484.,432.,667.})
        for(int32 I=0;I<18;++I)
        {
            const double Y=Y0+R.FRandRange(-90,76),D=R.FRandRange(32,192);
            B.Herb(I%3?TEXT("BankFern"):TEXT("Nettle"),B.Ground(B.Shore(Y)+D,Y,-3),R.FRandRange(.97,1.52),.9);
        }
    }

    void Verge(FBank& B)
    {
        // Broad tufts of very short grass blend the widening path into the
        // meadow. Separate seed so changing the path never moves the lilies.
        FRandomStream R(40823);
        for(int I=0;I<1232;++I)
        {
            const double X=R.FRandRange(41,1186);
            const double Offset=R.FRandRange(-425,425);
            const double Y=B.Trail(X)+Offset;
            if(X<B.Shore(Y)+45 || (X>443 && FMath::Abs(Offset)>213.)) continue;
            const double Wear=B.Wear(X,Y).R;
            const double Drift=FMath::PerlinNoise2D(B.Map(X,Y)/64.);
            const double Cover=FMath::Clamp(1.-Wear+.69*Drift,.09,1.);
            if(R.FRand()>Cover+.11) continue;
            const double S=R.FRandRange(.71,1.18);
            B.Add(I%2?TEXT("Plants/Shore/SM_Lawn_A"):TEXT("Plants/Shore/SM_Lawn_B"),B.Ground(X,Y,.47),
                  FVector(S,S,.24+.65*Cover),R.FRandRange(-180,180));
        }
        for(int I=0; I<67; ++I)
        {
            const double Y=I<43?R.FRandRange(-845,-416):R.FRandRange(357,637);
            const double X=B.Shore(Y)+R.FRandRange(26,115);
            const double S=R.FRandRange(.31,.67);
            B.Add(TEXT("Plants/Banks/Alders/SM_Alders_Sedge"),B.Ground(X,Y,-3.),
                  FVector(S,S,S*.97),R.FRandRange(-179,179));
        }
        if(!B.Owner) return;
        FJoinery Leaves;
        for(const FVector& C:{FVector(49,-701,74),FVector(27,-622,102),FVector(58,-551,84),
            FVector(62,-449,59),FVector(169,-597,85),FVector(164,-412,72),
            FVector(94,522,61),FVector(63,618,74),FVector(108,411,52),FVector(16,-575,81)})
            Fern(Leaves,R,B.Ground(B.Shore(C.Y)+C.X,C.Y,-3.),C.Z);
        B.Install(Leaves,TEXT("/Game/Plants/Banks/M_AlderLeaves.M_AlderLeaves"));
    }

    void Reeds(FBank& B)
    {
        FRandomStream& R=B.R;
        for(int32 I=0;I<212;++I)
        {
            const double Y=R.FRandRange(419,1430);
            const double H=FMath::SmoothStep(430.,815.,Y);
            const double D=R.FRandRange(-42.-77.*H,118.)+31.*FMath::Sin(Y*.016);
            const FVector P=B.Ground(B.Shore(Y)+D,Y,-4);
            if(P.Z<Water-65) continue;
            const double S=R.FRandRange(.77,1.21);
            if(Y<742 || D>71 || I%4==0)
                B.Herb(I%2?TEXT("Sedge_A"):TEXT("Sedge_B"),P,S,.79+.43*H);
            else if(I%7)
                B.Herb(TEXT("Bulrush"),P,S,.67+.44*H);
            else B.Herb(I%2?TEXT("Reed_A"):TEXT("Reed_B"),P,S,.74);
        }
        for(double Y0:{1056.,1299.})
        for(int32 I=0;I<14;++I)
        {
            const double Y=Y0+R.FRandRange(-72,77),X=B.Shore(Y)-R.FRandRange(187,398);
            const FVector2D Q=B.Map(X,Y);
            if(LakeMap::Depth(Q.X,Q.Y)>18 && LakeMap::LilyAllowed(Q))
                B.Herb(I==4?TEXT("LilyWhite"):TEXT("LilyPads"),FVector(X,Y,Water+.38+I*.03),R.FRandRange(.85,1.36));
        }
    }
}

void DressOutflow(FBank& B)
{
    if(B.Owner) ClearOldStones(B);
    Meadow(B);
    Reeds(B);
    Shingle(B);
    Verge(B);
}
}
