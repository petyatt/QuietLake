#include "LakeBankLayout.h"
#include "LakeBanks.h"

namespace LakeBanks
{
    void PlantCamp(FBank& Bank)
    {
        FRandomStream& R=Bank.R;
        auto Meadow=[&](double X,double Y)
        {
            if(X<320) return true;
            const FVector2D P=Bank.Map(X,Y);
            return !LakeMap::VillagePaved(P,20) && !LakeMap::VillageYard(P,12);
        };

        // The clearing is trampled rather than bare. Short, irregular clover at
        // the margins gives way to wheat-coloured seed heads on the hillside.
        for(int I=0;I<62;++I)
        for(int J=-49;J<50;++J)
        {
            const double X=I*31+R.FRandRange(-13,13), Y=J*30+R.FRandRange(-13,13);
            const double D=X-Bank.Shore(Y);
            if(D<17 || !Meadow(X,Y)) continue;
            if((X>1260 || FMath::Abs(Y)>800) && R.FRand()<.20) continue;
            const double W=Bank.Wear(X,Y).R;
            if(W>.67 || (W>.16 && R.FRand()<W)) continue;
            const FVector P=Bank.Ground(X,Y,-1.7);
            if(P.Z<Water-1) continue;

            // Keep the floor of the tent clear and the fire ring free of grass.
            const double Along=.743*(X-553)-.669*(Y+138);
            const double Across=.669*(X-553)+.743*(Y+138);
            if((Along>-22 && Along<254 && FMath::Abs(Across)<111) ||
               FMath::Square(X-352)+FMath::Square(Y-197)<FMath::Square(84.)) continue;

            const FVector2D Q=Bank.Map(X,Y);
            const double Tuft=FMath::PerlinNoise2D(Q/179.)+.45*FMath::PerlinNoise2D(Q/57.);
            const double Border=FMath::Max((X-609.)/316.,(FMath::Abs(Y-48)-387.)/260.);
            const double Height=FMath::SmoothStep(-.18,1.,Border+.45*Tuft)
                * FMath::SmoothStep(40.,144.,FMath::Abs(Y-Bank.Trail(X)));
            const double S=R.FRandRange(.85,1.34)*(1.-.42*W);
            const double Pick=R.FRand();
            if(W>.21 || Height<.09)
            {
                Bank.Herb(Pick<.34?TEXT("WhiteClover"):TEXT("Grass_Low"),P,S,.44+.49*Height);
            }
            else
            {
                const double H=(.31+Height*.60)*FMath::Clamp(.89+.62*Tuft,.55,1.28);
                if(Pick<.28) Bank.Herb(Tuft<0?TEXT("Grass_B"):TEXT("Grass_A"),P,S,H);
                else if(Pick<.51) Bank.Herb(TEXT("PierTuft"),P,S,H*.93);
                else if(Pick<.86) Bank.Herb(Tuft>.09?TEXT("VillageTimothy"):TEXT("VillageFescue"),P,S,H);
                else Bank.Herb(TEXT("WhiteClover"),P,S,.8);
            }
        }

        // The field rises behind the canvas. Break up the transition to the
        // village meadow with seed heads and intermittent lines of long grass.
        for(int I=0;I<35;++I)
        for(int J=-43;J<=43;++J)
        {
            const double X=1924+I*46+R.FRandRange(-22,22), Y=J*49+R.FRandRange(-23,23);
            const double Drift=FMath::PerlinNoise2D(Bank.Map(X,Y)/275.);
            const double Fade=FMath::Max(FMath::SmoothStep(2500.,3540.,X),FMath::SmoothStep(1500.,2140.,FMath::Abs(Y)));
            if(R.FRand()<Fade-.25*Drift || !Meadow(X,Y)) continue;
            const FVector P=Bank.Ground(X,Y,-2.2);
            if(P.Z<Water+6.) continue;
            Bank.Herb(Drift>.05?TEXT("VillageTimothy"):TEXT("VillageFescue"),P,R.FRandRange(1.26,1.72),.89+.39*Drift);
        }

        // In the distance only scattered seed heads at the foot of the slope
        // are visible. Use a separate stream so changes here never move the reeds.
        FRandomStream Field(2471);
        for(int I=0;I<1750;++I)
        {
            const double X=Field.FRandRange(3030,5560), Y=Field.FRandRange(-3030,2890);
            const double Group=FMath::PerlinNoise2D(Bank.Map(X,Y)/457.);
            if(Group<-.21 || !Meadow(X,Y)) continue;
            const double Size=Field.FRandRange(1.42,2.15);
            Bank.Add(Group>.14?TEXT("Plants/Shore/SM_VillageTimothy"):TEXT("Plants/Shore/SM_VillageFescue"),
                     Bank.Ground(X,Y,-2.2),FVector(Size,Size,Size*.74),Field.FRandRange(0,360));
        }

        // Discrete flowers beside the bench and behind the log, repeated more
        // sparsely in the field. Keep all of them out of the narrow footpath.
        struct FDrift { double X,Y,Radius,Height; int Count; const TCHAR* Flower; };
        const FDrift Drifts[] = {
            {132,-276,85,.81,22,TEXT("VillageDaisy")}, {178,-216,50,.54,6,TEXT("WhiteClover")},
            {391,-398,91,.88,16,TEXT("Yarrow")}, {462,-360,66,.76,7,TEXT("VillageDaisy")},
            {660,338,96,1.08,14,TEXT("VillageDaisy")}, {766,207,103,1.17,25,TEXT("VillageDaisy")},
            {899,489,123,.97,11,TEXT("Yarrow")}, {1001,-248,159,1.03,14,TEXT("VillageButtercup")},
            {1248,-590,212,1.1,18,TEXT("Yarrow")}, {1432,706,163,1.18,16,TEXT("VillageDaisy")}
        };
        for(const FDrift& Drift:Drifts)
        for(int K=0;K<Drift.Count;++K)
        {
            const double X=Drift.X+Drift.Radius*R.FRandRange(-1,1);
            const double Y=Drift.Y+Drift.Radius*R.FRandRange(-1,1);
            if(X<Bank.Shore(Y)+21 || Bank.Wear(X,Y).R>.23 || !Meadow(X,Y)) continue;
            Bank.Herb(Drift.Flower,Bank.Ground(X,Y,-1.8),R.FRandRange(.87,1.21),Drift.Height);
        }

        // The boardwalk sits between two different shorelines. Left, a tall
        // reed stand with sedges in front of it. Right, low tussocks below
        // the weeping willow. Follow the actual waterline through each clump.
        struct FMarsh { double Y,Width,Offset,Depth,Height; int Count; bool bReeds; };
        const FMarsh Marshes[] = {
            {-774,146,55,33,.68,19,true}, {-553,92,14,48,.75,19,true},
            {-451,78,-7,46,.66,20,true}, {-525,212,74,83,1.14,72,false},
            {-402,119,-28,62,1.10,84,false}, {-316,65,20,54,.88,46,false},
            {-209,73,35,31,.53,23,false}, {278,103,14,37,.47,24,false},
            {410,83,-3,63,.67,36,false}, {561,122,-8,67,.82,48,false},
            {774,142,20,84,.96,53,false}, {988,146,-18,64,.78,37,false}
        };
        for(const FMarsh& M:Marshes)
        for(int K=0;K<M.Count;++K)
        {
            const double A=R.FRandRange(-PI,PI), T=FMath::Sqrt(R.FRand());
            const double Y=M.Y+M.Width*T*FMath::Sin(A);
            const double X=Bank.Shore(Y)+M.Offset+M.Depth*T*FMath::Cos(A);
            const FVector P=Bank.Ground(X,Y,-3.4);
            if(P.Z<Water-(M.bReeds?75.:31.)) continue;
            const double H=M.Height*(1.16-.34*T);
            const TCHAR* Kind=M.bReeds ? (K%4==0?TEXT("Bulrush"):K%3?TEXT("Reed_A"):TEXT("Reed_B"))
                                       : (K%3?TEXT("Sedge_A"):TEXT("Sedge_B"));
            Bank.Herb(Kind,P,R.FRandRange(.81,1.27),H);
        }
        for(int K=0;K<141;++K)
        {
            const double Y=R.FRandRange(-382,382);
            if(FMath::Abs(Y)<81) continue;
            const double X=Bank.Shore(Y)+R.FRandRange(-12,59);
            const double S=R.FRandRange(.14,.56);
            Bank.Add(K%3?TEXT("Bottom/SM_Pebble_Round"):TEXT("Bottom/SM_Pebble_Asymmetric"),
                     Bank.Ground(X,Y,1.-S*3.8),FVector(S*1.28,S,.78*S),R.FRandRange(0,360),R.FRandRange(-19,19));
        }

        // A mix of broken turf and close-cropped grass survives between footsteps.
        // Keep the centre of the boards, fireplace and tent free even in the short layer.
        for (int K=0; K<1360; ++K)
        {
            const double X=R.FRandRange(0,610), Y=R.FRandRange(-376,411);
            if (X<Bank.Shore(Y)+7 || (X<115 && FMath::Abs(Y)<78) ||
                (X>451 && Y<-47) || FVector2D::DistSquared(FVector2D(X,Y),CampFire)<62*62) continue;
            const double W=Bank.Wear(X,Y).R;
            const double Clump=FMath::PerlinNoise2D(Bank.Map(X,Y)/38.);
            if (R.FRand()>.67-.58*W+.42*Clump) continue;
            const double Height=R.FRandRange(.28,.47)*(1.-.35*W);
            Bank.Herb(K%4?TEXT("Grass_Low"):TEXT("Grass_A"),Bank.Ground(X,Y,.15),R.FRandRange(.72,1.28),Height);
        }

        // Lily leaves just under the willow, spilling out towards the viewer.
        // The existing beds farther offshore and the casting lane stay clear.
        TArray<FVector2D> Pads;
        for(int K=0;K<74 && Pads.Num()<17;++K)
        {
            const double Y=R.FRandRange(421,712);
            const double X=Bank.Shore(Y)-R.FRandRange(88,381);
            const FVector2D P=Bank.Map(X,Y);
            const double Depth=LakeMap::Depth(P.X,P.Y);
            if(Depth<18 || Depth>180 || !LakeMap::LilyAllowed(P)) continue;
            if(Pads.ContainsByPredicate([&](const FVector2D& Other){ return FVector2D::DistSquared(P,Other)<56*56; })) continue;
            Pads.Add(P);
            Bank.Herb(Pads.Num()%9?TEXT("LilyPads"):TEXT("LilyWhite"),FVector(X,Y,Water+.63+Pads.Num()*.026),R.FRandRange(.72,1.02));
        }
    }
}
