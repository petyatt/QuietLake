#include "LakeBankLayout.h"
#include "LakeBanks.h"
#include "LakePier.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace LakeBanks
{
    static const FLinearColor Dark(.39f,.36f,.27f), Rust(.86f,.49f,.29f), Moss(.25f,.36f,.126f);
    static const FLinearColor Cut(.65f,.53f,.36f,0), Plank(.56f,.52f,.44f,0), Silver(.83f,.83f,.78f);
    static const FVector Up(0,0,1);

    // Fluted, tapering limbs. Reuse a section frame through bends and close broken ends.
    static void Limb(FJoinery& M,const TArray<FVector>& Axis,double Start,double End,FLinearColor Dye,int Sides=11)
    {
        FVector Ref=(Axis[1]-Axis[0]).GetSafeNormal();
        Ref=FMath::Abs(Ref.Z)>.82?FVector::ForwardVector:Up;
        TArray<FVector,TInlineAllocator<16>> Ring,Prev;
        double U=0;
        for(int K=0;K<Axis.Num();++K)
        {
            const FVector T=(Axis[FMath::Min(K+1,Axis.Num()-1)]-Axis[FMath::Max(0,K-1)]).GetSafeNormal();
            Ref=FVector::VectorPlaneProject(Ref,T).GetSafeNormal();
            const FVector Right=T^Ref;
            const double Radius=FMath::Lerp(Start,End,K/double(Axis.Num()-1));
            Ring.Reset();
            for(int J=0;J<Sides;++J)
            {
                const double A=J*2.*PI/Sides;
                Ring.Add(Axis[K]+(Ref*FMath::Cos(A)+Right*FMath::Sin(A))*Radius*(1+.077*FMath::Sin(5*A+K*.53)));
            }
            for(int J=0;J<Sides;++J)
            {
                const int L=(J+1)%Sides;
                if(K) M.Face(Prev[L],Ring[L],Ring[J],Prev[J],Dye,U,.029*J);
                if(!K) M.Face(Axis[K],Ring[L],Ring[J],Axis[K],Dye);
                if(K==Axis.Num()-1) M.Face(Axis[K],Ring[J],Ring[L],Axis[K],Dye);
            }
            Prev=Ring;
            if(K) U+=FVector::Dist(Axis[K],Axis[K-1])/233.;
        }
    }

    void FBank::Roots(FVector C,int Count,double Reach,FLinearColor Tint)
    {
        for(int I=0;I<Count;++I)
        {
            const double A=I*2.*PI/Count+R.FRandRange(-.13,.13);
            const FVector D(FMath::Cos(A),FMath::Sin(A),0), Y=Up^D;
            const double Run=Reach*R.FRandRange(.49,1.19)*(Id==13 && D.X>0?.61:1.);
            const double Width=Run*(Id==13?.053:.073);
            auto Bend=[&](double T,double S,double H)
            {
                const FVector P=C+D*(T*Run)+Y*(Run*S);
                return Ground(P.X,P.Y,Width*H);
            };
            const double Sign=I%2?1.:-1.;
            const FVector Knee=Bend(.49,.066*Sign,.94);
            Limb(Bark,{C+Up*(Width*3.8),Bend(.16,0,1.4),Bend(.29,-.041*Sign,1.21),Knee,
                Bend(.7,.034*Sign,.52),Bend(.85,.09*Sign,.21),Bend(1,.145*Sign,-.36)},Width*1.34,1.3,Tint*R.FRandRange(.52,1.12));
            Limb(Bark,{Knee,Bend(.61,-.024*Sign,.56),Bend(.7,-.156*Sign,.22),Bend(.81,-.21*Sign,-.36)},Width*.56,.9,Tint,7);
        }
    }

    void FBank::Rock(double X,double Y,FVector Size,FLinearColor Tint)
    {
        const FVector C=Ground(X,Y,-Size.Z*.17);
        const double Rotation=R.FRandRange(-.77,.77);
        constexpr int Steps=11;
        FVector Prev[Steps], Ring[Steps];
        for(int I=0;I<=4;++I)
        {
            const double Radius[]={.64,1.,.87,.54,.024};
            const double Height[]={-.43,.28,.72,.94,1.};
            for(int J=0;J<Steps;++J)
            {
                const double A=J*2.*PI/Steps;
                const double D=Radius[I]*R.FRandRange(.83,1.15);
                const FVector P=Size*FVector(D*FMath::Cos(A)+.09*I,D*FMath::Sin(A),Height[I]+D*.14*FMath::Sin(3*A+.26*I));
                Ring[J]=C+P.RotateAngleAxis(Rotation*57.29578,Up);
            }
            for(int J=0;J<Steps;++J)
            {
                const int K=(J+1)%Steps;
                if(I) Stone.Face(Prev[J],Prev[K],Ring[K],Ring[J],Tint*(.65f+.11f*I),J*.17,I*.09);
            }
            for(int J=0;J<Steps;++J) Prev[J]=Ring[J];
        }
    }

    void FBank::Wreck()
    {
        // Fallen silver birch. The upturned crown of roots is on dry land.
        const FVector C=Ground(Shore(767)+91,767,78);
        const FVector Tip(C.X-572,1371,Water-6);
        const FVector Mid=FMath::Lerp(C,Tip,.52)+FVector(0,29,9);
        Limb(Birch,{C,C+FVector(-90,72,14),Mid,Tip},23,8,Silver,15);
        Limb(Birch,{Mid,Mid+FVector(-128,-42,52),Mid+FVector(-256,-37,-95)},9,2.5,Silver);
        Limb(Bark,{Mid,Mid+FVector(44,47,78),Mid+FVector(25,85,133)},5,.7,Dark);
        for(int J=0;J<21;++J)
        {
            const double A=J*2.*PI/21;
            const FVector D=FVector(.73*FMath::Cos(A),.68*FMath::Cos(A),FMath::Sin(A))*R.FRandRange(84,177);
            const FVector Elbow=C+D*.54+FVector(25,-33,19);
            Limb(Bark,{C,Elbow,C+D*.81+FVector(6,-22,3),C+D},R.FRandRange(16,31),1.4,Dark);
            Limb(Bark,{Elbow,Elbow+D*.22+FVector(43,-24,26),Elbow+D*.31+FVector(52,-33,20)},8,.6,Rust,7);
        }
    }

    void FBank::Camp()
    {
        // The meshes have a bottom-centre pivot. Local +X goes uphill, +Y runs
        // towards the willow. Keep props separate, so small objects cull sooner.
        auto Place=[&](const TCHAR* Name,FVector P,double Angle,double Pitch=0.)
        {
            const FString Path=FString::Printf(TEXT("/Game/Camp/SM_Camp_%s.SM_Camp_%s"),Name,Name);
            UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!ensureMsgf(Mesh,TEXT("Missing camp mesh %s"),*Path)) return;
            UStaticMeshComponent* Piece=NewObject<UStaticMeshComponent>(Owner);
            Piece->SetupAttachment(Owner->GetRootComponent());
            Piece->SetStaticMesh(Mesh);
            Piece->SetWorldLocationAndRotation(FVector(Map(P.X,P.Y),P.Z),FRotator(Pitch,Yaw+Angle,0));
            // The same pawn-only footprints are present even on a headless server.
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetGenerateOverlapEvents(false);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetCullDistance(Mesh->GetBounds().SphereRadius<45.f?7000.f:17500.f);
            Owner->AddInstanceComponent(Piece);
            Piece->RegisterComponent();
        };
        const FVector Canvas=Ground(642,-218,-3.);
        Place(TEXT("Tent"),Canvas,-42);
        Place(TEXT("Bedroll"),Canvas+FVector(-12,0,4.1),144);
        // Two fine guy lines at the fly, with pegs outside the footpath.
        const FRotator Fly(0,-42,0);
        for(double Sign : {-1.,1.})
        {
            const FVector Tie=Canvas+Fly.RotateVector(FVector(-98,Sign*14,124));
            const FVector End=Canvas+Fly.RotateVector(FVector(-127,Sign*139,0));
            const FVector Peg=Ground(End.X,End.Y);
            Limb(Timber,{Peg-Up*2,Peg+Up*12},1.22,1.09,Cut,6);
            Timber.Tube({Tie,(Tie+Peg)*.5+Up*2,Peg+Up*8},.45,FLinearColor(.76f,.67f,.47f),6);
        }
        Place(TEXT("Bench"),Ground(267,-253,-1.3),8);
        Place(TEXT("Firewood"),Ground(269,266,.35),-32,3.8);
        const FVector Chop=Ground(298,323,-.9);
        Place(TEXT("Block"),Chop,15);
        // An embedded woodcutting prop on the chopping block, part of the static dressing.
        const FVector Top=Chop+Up*49.;
        const FVector A=Top+FVector(0,-6,13);
        const FVector Wood=FVector(-.09,.89,.45).GetSafeNormal();
        Limb(Timber,{A-Wood*5,A+Wood*15,A+Wood*31+Up*1.1,A+Wood*45},2.6,2.12,Plank*.74f,9);
        Limb(Timber,{A+Wood*42,A+Wood*48},2.18,2.9,Plank*.57f,9);
        const FVector Thickness=FVector::ForwardVector*2.7;
        const FVector Profile[]={Top+FVector(0,-7,-2),Top+FVector(0,10,-2),Top+FVector(0,-2,18),Top+FVector(0,-11,14)};
        const FLinearColor Iron(.15f,.17f,.19f);
        for(int I=0;I<4;++I)
        {
            const FVector P=Profile[I], Q=Profile[(I+1)%4];
            Stone.Face(P-Thickness,Q-Thickness,Q+Thickness,P+Thickness,Iron*.75f);
        }
        Stone.Face(Profile[0]+Thickness,Profile[1]+Thickness,Profile[2]+Thickness,Profile[3]+Thickness,Iron);
        Stone.Face(Profile[3]-Thickness,Profile[2]-Thickness,Profile[1]-Thickness,Profile[0]-Thickness,Iron);
        Place(TEXT("SeatLog"),Ground(576,226,-2.2),9);
        const FVector Table=Ground(341,440,-1.3);
        Place(TEXT("Table"),Table,-56);
        Place(TEXT("Kettle"),Table+FVector(1.8,0,77.65),-8);
        Place(TEXT("Landing"),FVector(CampLanding,0,Water+2.),0,4.5);
        for(double Y : {-68.,68.})
        {
            const FVector Foot(CampLanding-50.,Y,Water-33);
            const FVector Head(CampLanding-50.,Y+(Y<0?-1.7:1.2),Water+(Y<0?36.:33.));
            Limb(Timber,{Foot,Head},3.8,3.1,Cut,10);
        }
    }

    void FBank::Props()
    {
        R.Initialize(489720+Id*531);
        if(Plan.Planks && Id!=1)
        {
            const double Base=FMath::Max(Shore(0)+72.,118.);
            for(int I=0;I<3;++I)
            {
                const double X=Base+I*25;
                const FVector A=Ground(X,-80+R.FRandRange(-4,4),5.3), B=Ground(X+R.FRandRange(-3,3),78,5.3);
                const FVector Centre=Ground(X,0,5.);
                const double Sag=FMath::Max(0.,Centre.Z-(A.Z+B.Z)*.5);
                Timber.Board(A+Up*Sag,B+Up*Sag,23.,6.,Plank*R.FRandRange(.76,1.21),I*.21);
            }
            for(double Y : {-72.,72.})
            {
                const FVector A=Ground(Shore(Y)-32,Y,-18);
                const FVector B(A.X+R.FRandRange(-4,4),Y+R.FRandRange(-3,3),Water+R.FRandRange(45,59));
                Limb(Timber,{A,B},3.7,2.8,Cut);
                Limb(Timber,{B-Up*13,B+FVector(1,6,3)},1.9,1.3,Cut);
            }
            {
                const double Y=Id==14?89.:-91.;
                const FVector A=Ground(377,Y-99,18), B=Ground(411,Y+92,18);
                Limb(Bark,{A,(A+B)*.5+Up*2,B},21,17,Dark,16);
                Limb(Timber,{A,A+(B-A)*.007},17.6,17.,Cut,16);
                Limb(Timber,{B,B+(B-A)*.007},14.9,14.8,Cut,16);
            }
        }
        switch(Id)
        {
        case 1: Camp(); break;
        case 3:
        {
            const FVector C=Ground(Shore(488)+65,488);
            Roots(C,15,189,Dark);
            Limb(Bark,{C,C+FVector(5,31,115),C+FVector(-5,77,234),C+FVector(3,130,438)},31,13,Dark);
            Limb(Bark,{C-Up*8,C+Up*55,C+FVector(-2,-66,196),C+FVector(-6,-109,361)},41,10,Dark);
            Limb(Bark,{C,C+FVector(-8,57,133),C+FVector(-17,189,225),C+FVector(4,333,324)},29,8,Dark);
            for(int K=0;K<12;++K) Herb(TEXT("Dock"),Ground(Shore(-557)+R.FRandRange(89,322),R.FRandRange(-698,-425),-3),1.86,1.49);
            break;
        }
        case 4:
            for(int N=0;N<16;++N)
            {
                const double Y=R.FRandRange(-1033,-481);
                Rock(Shore(Y)+R.FRandRange(-21,91),Y,FVector(45,58,31)*R.FRandRange(.54,1.36),FLinearColor(.75f,.81f,.65f));
            }
            Limb(Bark,{Ground(Shore(-797)+159,-797,19),Ground(Shore(-961)+52,-961,31),
                FVector(Shore(-1256)-173,-1256,Water+7)},16,9,Dark);
            break;
        case 5:
        {
            // A hollow lightning-split stump: torn sapwood rim, mossy buttresses, bracket fungi.
            const FVector C=Ground(Shore(-678)+88,-678);
            Roots(C,15,230,Moss);
            constexpr int N=26;
            FVector Rim[N], Base[N], Core[N], Waist[N];
            for(int J=0;J<N;++J)
            {
                const double A=J*2.*PI/N;
                const FVector D(FMath::Cos(A),FMath::Sin(A),0);
                Base[J]=C+D*R.FRandRange(65,93)-Up*18;
                Waist[J]=C+D*R.FRandRange(48,59)+Up*83;
                const double H=156.+R.FRandRange(-32,30)+58.*FMath::Sin(A*3.)+35.*FMath::Cos(A*2.);
                Rim[J]=C+D*R.FRandRange(35,52)+FVector(19,8,H);
                Core[J]=Rim[J]-D*16;
            }
            for(int J=0;J<N;++J)
            {
                const int K=(J+1)%N;
                Bark.Face(Base[J],Base[K],Waist[K],Waist[J],J%4?Moss:Dark,J*.08);
                Bark.Face(Waist[J],Waist[K],Rim[K],Rim[J],Dark,J*.06);
                Timber.Face(Rim[J],Rim[K],Core[K],Core[J],Cut,J*.09);
                Bark.Face(Core[K],Core[J],C+Up*47,C+Up*47,Dark*.42f);
            }
            Limb(Bark,{C+Up*55,C+FVector(13,-35,138),C+FVector(29,-67,261),C+FVector(41,-58,288)},27,2,Dark);
            for(int J=0;J<6;++J)
            {
                const FVector P=C+FVector(-47+J*2,18*FMath::Sin(J*1.7),46+J*12);
                Limb(Cloth,{P,P+Up*4},13.,8.,FLinearColor(.37f,.2f,.086f));
            }
            Rock(213,793,{98,128,65},Moss);
            Rock(142,664,{65,88,47},Dark);
            Limb(Bark,{Ground(532,574,18),Ground(601,843,24),Ground(737,1167,23)},23,11,Moss);
            break;
        }
        case 6:
            Limb(Birch,{Ground(386,780,17),Ground(303,958,14),Ground(237,1215,9)},17,9,Silver);
            Rock(Shore(-543)+46,-543,{49,57,43},Dark);
            break;
        case 7:
            Roots(Ground(724,12),10,203,Dark);
            Limb(Bark,{Ground(745,-581,29),Ground(1082,-259,37),Ground(1293,228,21)},27,14,Moss);
            for(int J=0; J<4; ++J)
            {
                const double X=635+J*165, Y=Trail(X);
                Limb(Bark,{Ground(X,Y-202),Ground(X+23,Y-74,5),Ground(X+12,Y+9,2),Ground(X+19,Y+66,-8)},9,2,Dark);
            }
            break;
        case 8:
        {
            // Continuous eroded clay face. A low fringe wraps the irregular overhang.
            FVector Prev[6];
            for(int K=0;K<=63;++K)
            {
                const double Y=-1280+K*18.4;
                const double X=629+47*FMath::Sin(K*.17)+22*FMath::Cos(K*.31)+R.FRandRange(-9,9);
                const double H=FMath::Sin(PI*K/63.)*(94+R.FRandRange(-8,7)+13*FMath::Cos(K*.19));
                FVector Line[]={ Ground(X-139,Y,-12),Ground(X-53,Y,H*.19),Ground(X+4,Y,H*.63),
                    Ground(X-6,Y,H*.94),Ground(X+29,Y,H),Ground(X+228,Y,-11) };
                if(K)
                {
                    for(int J=0;J<5;++J)
                    {
                        const FLinearColor Tint=J>2?FLinearColor(.23f,.26f,.08f):
                            FLinearColor(.88f,.48f,.22f)*R.FRandRange(.74,.96);
                        Stone.Face(Prev[J],Prev[J+1],Line[J+1],Line[J],Tint,J*.24,K*.08);
                    }
                }
                for(int J=0;J<6;++J) Prev[J]=Line[J];
                for(int J=0; J<5; ++J)
                {
                    const double T=R.FRandRange(.02,.9);
                    const FVector P=FMath::Lerp(Line[4],Line[5],T)-Up*4;
                    Herb(J%2?TEXT("VillageFescue"):TEXT("PierTuft"),P,R.FRandRange(.55,.95),.59);
                }
                Herb(TEXT("Grass_A"),Line[3]-Up*3,.85,.64);
                if(K%5==1) Limb(Bark,{Line[3],Line[2]-FVector(11,4,0),Line[1]},2.8,.5,Dark);
            }
            break;
        }
        case 10:
            Roots(Ground(533,-1180),13,228,Dark);
            Rock(498,318,{64,97,44},Moss);
            Rock(484,-737,{73,77,40},Moss);
            break;
        case 12:
        {
            const FVector C=Ground(651,853,-14);
            Roots(C,13,224,Dark);
            Limb(Bark,{C,C+Up*63,C+FVector(47,113,231),C+FVector(72,147,514)},56,26,Dark,18);
            Limb(Bark,{C,C+FVector(-18,-44,98),C+FVector(-49,-165,296),C+FVector(-88,-193,504)},50,21,Dark,18);
            Limb(Bark,{C+FVector(-39,-123,244),C+FVector(-132,-263,321),C+FVector(-218,-472,391)},22,9,Dark);
            Limb(Bark,{Ground(404,685,20),Ground(434,908,18)},23,17,Dark);
            break;
        }
        case 13:
        {
            const FVector C=Ground(383,568);
            Roots(C,13,287,FLinearColor(.52f,.39f,.24f)); Roots(Ground(702,1138),12,244,Dark);
            Limb(Bark,{C-Up*11,C+Up*31,C+Up*78,C+Up*128},43,13,Dark,17);
            Rock(Shore(941)+67,941,{103,129,77},FLinearColor(.62f,.59f,.49f));
            break;
        }
        case 14: Wreck(); break;
        case 16: Roots(Ground(Shore(-699)+60,-699),11,153,Dark); break;
        case 18:
            Rock(Shore(-643)+66,-643,{84,106,114},FLinearColor(1.f,.53f,.41f));
            Rock(Shore(-782)+26,-782,{58,53,49},Dark);
            Rock(312,-748,{119,174,68},Silver);
            Rock(539,-853,{148,202,73},FLinearColor(.72f,.69f,.57f));
            Rock(471,-661,{66,97,52},Moss);
            break;
        case 19:
        {
            const FVector P=Ground(262,-542);
            const FVector2D Along=FVector2D(1,0).GetRotated(67);
            const FVector2D Across(-Along.Y,Along.X);
            auto Bed=[&](double U,double V)
            {
                const FVector2D Q=FVector2D(P)+Along*U+Across*V;
                return Ground(Q.X,Q.Y);
            };
            const double A=Bed(-128,0).Z+57, B=Bed(128,0).Z+63;
            const double Tilt=FMath::RadiansToDegrees(FMath::Atan2(B-A,256.));
            for(double U : {-128.,128.})
            {
                FVector L=Bed(U,-107),H=Bed(U,107);
                L.Z=H.Z=(U<0?A-50:B-56);
                Limb(Bark,{L,H},16,15,Dark);
            }
            LakePier::StoreBoat(Owner,FTransform(FRotator(Tilt,Yaw+67,180),FVector(Map(P.X,P.Y),(A+B)*.5),FVector(1.04)));
            break;
        }
        }
        Install(Timber,TEXT("/Game/Village/Lakeside/Pier/M_SkiffTimber.M_SkiffTimber"));
        Install(Bark,TEXT("/Game/Plants/Banks/M_BankBark.M_BankBark"));
        Install(Birch,TEXT("/Game/Plants/Banks/M_BankBirch.M_BankBirch"));
        Install(Stone,TEXT("/Game/Plants/Banks/M_BankStone.M_BankStone"));
        Install(Cloth,TEXT("/Game/Plants/Banks/M_BankCanvas.M_BankCanvas"));
    }
}
