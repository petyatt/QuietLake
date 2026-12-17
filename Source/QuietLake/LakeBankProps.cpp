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
            const FVector D=FVector(.73*FMath::Cos(A),.68*FMath::Cos(A),FMath::Sin(A))*R.FRandRange(62,137);
            const FVector Elbow=C+D*.54+FVector(25,-33,19);
            const FVector Crook=Elbow+FVector(R.FRandRange(-18,22),-23,13);
            const FVector RootTip=C+D+FVector(-33,21,-18);
            Limb(Bark,{C,Elbow,Crook,C+D*.81+FVector(6,-22,3),RootTip},R.FRandRange(12,22),1.2,Dark);
            Limb(Bark,{Crook,Crook+D*.18-FVector(7,13,13),RootTip+FVector(8,-22,12)},4,.6,Moss,7);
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
            // Individual rough skids, cut to the local slope of the fishing shelf.
            const double Base=FMath::Max(Shore(0)+72.,118.);
            for(int I=0;I<3;++I)
            {
                const double X=Base+I*24;
                FVector A=Ground(X,-78+R.FRandRange(-4,4)), B=Ground(X+R.FRandRange(-3,3),77);
                const double Lift=FMath::Max(3.7,3.6+Ground(X,0).Z-(A.Z+B.Z)*.5);
                A.Z+=Lift;
                B.Z+=Lift;
                Timber.Board(A,B,22.8,5.4,Plank*R.FRandRange(.64,1.03),I*.21);
                for(double T:{.11,.89})
                {
                    const FVector P=FMath::Lerp(A,B,T)+Up*2.77;
                    Limb(Bark,{P-Up*.43,P},.76,.74,Dark,7);
                }
            }
            for(double Y : {-72.,72.})
            {
                const FVector A=Ground(Shore(Y)-32,Y,-18);
                const FVector B(A.X+R.FRandRange(-4,4),Y,Water+R.FRandRange(43,56));
                Limb(Timber,{A,B},2.3,1.6,Cut);
                Limb(Timber,{B-Up*10,B+FVector(1,6,3)},1.4,.82,Cut);
            }
            const double Y=Id==14?89.:-91.;
            const FVector A=Ground(377,Y-99,14), B=Ground(411,Y+92,13);
            Limb(Bark,{A,Ground(394,Y,16),B},21,17,Dark,16);
            Limb(Timber,{A,A+(B-A)*.007},17.6,17.,Cut,16);
            Limb(Timber,{B,B+(B-A)*.007},14.9,14.8,Cut,16);
            for(double T:{.14,.79})
            {
                const FVector P=FMath::Lerp(A,B,T);
                Limb(Bark,{P,P+FVector(-17,4,12),P+FVector(-23,5,12)},5,3,Dark);
            }
        }
        switch(Id)
        {
        case 1: Camp(); break;
        case 4:
        {
            // A slender fallen birch rests on the wet stones at the edge of the run.
            const FVector A=Ground(Shore(-610)+102,-610,19);
            const FVector Joint(Shore(-800)-12,-800,Water+39);
            const FVector Tip(Shore(-1154)-104,-1154,Water+4);
            Limb(Birch,{A,FMath::Lerp(A,Joint,.52)+Up*3,Joint,
                FMath::Lerp(Joint,Tip,.58)+Up*7,Tip},6.1,4.3,Silver,13);
            Limb(Birch,{Joint,Joint+FVector(2,-28,14),Joint+FVector(-2,-54,21)},2.6,1.1,Silver,8);
        }
            break;
        case 5:
        {
            // A hollow lightning-split stump: torn sapwood rim, mossy buttresses, bracket fungi.
            const FVector C=Ground(Shore(-678)+88,-678);
            Roots(C,14,189,Moss);
            constexpr int N=43;
            FVector Rim[N], Base[N], Core[N], Waist[N];
            for(int J=0;J<N;++J)
            {
                const double A=J*2.*PI/N;
                const FVector D(FMath::Cos(A),FMath::Sin(A),0);
                Base[J]=C+D*R.FRandRange(77,102)-Up*22;
                Waist[J]=C+D*R.FRandRange(48,59)+Up*83;
                const double H=154.+R.FRandRange(-29,29)+48.*FMath::Sin(A*3.)+24.*FMath::Cos(A*2.);
                Rim[J]=C+D*R.FRandRange(39,58)+FVector(12,6,H);
                Core[J]=Rim[J]-D*16;
            }
            for(int J=0;J<N;++J)
            {
                const int K=(J+1)%N;
                Bark.Face(Base[J],Base[K],Waist[K],Waist[J],J%4?Moss:Dark,J*.08);
                Bark.Face(Waist[J],Waist[K],Rim[K],Rim[J],Dark,J*.06);
                Timber.Face(Rim[J],Rim[K],Core[K],Core[J],Cut,J*.09);
                Bark.Face(Core[K],Core[J],C+Up*47,C+Up*47,Dark*.42f);
                const FVector D=(Base[J]-C).GetSafeNormal2D();
                if(J%2==0) continue;
                const FVector SideRoot=Up^D;
                const FVector Toe=C+D*R.FRandRange(115,208)+SideRoot*R.FRandRange(-53,56);
                const FVector Foot=Ground(Toe.X,Toe.Y,-6);
                const FVector Knee=FMath::Lerp(Foot,Waist[J],.48)+SideRoot*R.FRandRange(-18,21)-Up*14;
                Limb(Bark,{Foot,Knee,Base[J]+Up*62,Waist[J]+SideRoot*8,FMath::Lerp(Waist[J],Rim[J],.63)},
                    R.FRandRange(7,15),2.3,J%3?Moss:Dark,9);
                const FVector Spur=Knee+D*39+SideRoot*52;
                Limb(Bark,{Knee,Knee+D*18+SideRoot*35-Up*14,Ground(Spur.X,Spur.Y,-4)},7,.82,Moss,7);
                if(J%4==1)
                    Limb(Bark,{Waist[J],Rim[J],Rim[J]+D*4+Up*R.FRandRange(16,52)},8,1.2,Dark,8);
            }
            Limb(Bark,{C+Up*55,C+FVector(13,-35,138),C+FVector(27,-58,218),C+FVector(32,-48,254)},27,2,Dark);
            for(int I=0;I<74;++I)
            {
                const double X=C.X+R.FRandRange(-134,92),Y=C.Y+R.FRandRange(-171,159);
                if(Ground(X,Y).Z>Water-6)
                    Herb(I%4?TEXT("WhiteClover"):TEXT("BankFern"),Ground(X,Y,-1.8),R.FRandRange(.67,1.15),.84);
            }
            // Broken ridges and small patches of moss break up the straight grain.
            for(int I=0;I<184;++I)
            {
                const int J=R.RandRange(0,N-1), K=(J+1)%N;
                const double T=R.FRand(), V=R.FRandRange(.17,.94);
                const FVector Low=FMath::Lerp(Base[J],Base[K],T), Mid=FMath::Lerp(Waist[J],Waist[K],T);
                const FVector Tip=FMath::Lerp(Rim[J],Rim[K],T);
                const FVector P=I%3?FMath::Lerp(Low,Mid,V):FMath::Lerp(Mid,Tip,V);
                const FVector D=(P-C).GetSafeNormal2D();
                const FVector Axis=(I%3 ? Mid-Low : Tip-Mid).GetSafeNormal();
                const double L=R.FRandRange(8,26);
                Limb(Bark,{P-Axis*L-D*2,P+D*3,P+Axis*L},R.FRandRange(2.,5.3),.93,I%3?Moss:Dark*.65f,6);
            }
            for(int J=0;J<5;++J)
            {
                const FVector P=C+FVector(-57+J*2,R.FRandRange(-19,27),75+J*10+R.FRandRange(-3,3));
                const double W=R.FRandRange(8.,13.);
                Limb(Cloth,{P-Up*2,P,P+Up*2,P+Up*4},W,W*.39,FLinearColor(.15f,.061f,.018f),15);
            }
            for(int I=0;I<12;++I)
            {
                const double T=R.FRandRange(0.,1.);
                const FVector Q=Ground(532+205*T,574+591*T,19);
                Limb(Bark,{Q,Q+FVector(-27,8,15),Q+FVector(-43,2,17)},3.9,.85,Moss,7);
            }
            Limb(Bark,{Ground(532,574,18),Ground(601,843,24),Ground(737,1167,23)},23,11,Moss);
            break;
        }
        case 6:
            Limb(Birch,{Ground(386,780,17),Ground(303,958,14),Ground(237,1215,9)},17,9,Silver);
            Cobble(*this,R,Shore(-543)+46,-543,52,.36);
            break;
        case 7:
            Roots(Ground(724,12),10,203,Dark);
            Limb(Bark,{Ground(745,-581,29),Ground(1082,-259,97),Ground(1293,228,21)},27,14,Moss);
            Limb(Bark,{Ground(1082,-259,94),Ground(1167,-285,151),Ground(1216,-273,164)},12,4,Moss);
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
            TArray<FVector2D> Clods;
            constexpr int Cuts=172;
            for(int K=0;K<=Cuts;++K)
            {
                const double Y=-1280+K*(1159./Cuts);
                const double Flute=FMath::PerlinNoise1D(Y/34.)*13.+FMath::PerlinNoise1D(Y/12.)*3.;
                const double X=629+47*FMath::Sin(K*.062)+22*FMath::Cos(K*.114)+Flute;
                const double H=FMath::Sin(PI*K/Cuts)*(129+Flute*.55+14*FMath::Cos(K*.071));
                FVector Line[]={ Ground(X-139,Y,-12),Ground(X-53,Y,H*.19),Ground(X+Flute*.64,Y,H*.66),
                    Ground(X-6,Y,H*.91),Ground(X+14,Y,H),Ground(X+228,Y,-11) };
                if(K)
                {
                    for(int J=0;J<5;++J)
                    {
                        const FLinearColor Tint=J>2?FLinearColor(.23f,.26f,.08f):
                            FLinearColor(.88f,.48f,.22f)*R.FRandRange(.74,.96);
                        Stone.Face(Prev[J],Prev[J+1],Line[J+1],Line[J],Tint,J*.24,K*.029);
                        if(K>1)
                        {
                            // Average adjacent flutes across the cut, keeping the lip sharp.
                            const int First=Stone.Normals.Num()-4;
                            const int Last=First-5*4;
                            for(int Endpoint=0;Endpoint<2;++Endpoint)
                            {
                                FVector& A=Stone.Normals[First+Endpoint];
                                FVector& B=Stone.Normals[Last+3-Endpoint];
                                A=B=(A+B).GetSafeNormal();
                            }
                        }
                    }
                }
                for(int J=0;J<6;++J) Prev[J]=Line[J];
                for(int J=0; J<2; ++J)
                {
                    const double T=R.FRandRange(.02,.9);
                    const FVector P=FMath::Lerp(Line[4],Line[5],T)-Up*4;
                    Herb(J%2?TEXT("VillageFescue"):TEXT("PierTuft"),P,R.FRandRange(.55,.95),.59);
                }
                Herb(TEXT("Grass_A"),Line[3]-Up*3,.85,.64);
                if(K%5==1 && H>29) Clods.Emplace(X-R.FRandRange(89,168),Y);
                if(K%7==1)
                {
                    const FVector Knee=Line[2]-FVector(13,4,0);
                    Limb(Bark,{Line[3],Knee,Line[1]},2.1,.42,Dark,7);
                    Limb(Bark,{Knee,Knee+FVector(-16,17,-21),Knee+FVector(-23,24,-38)},1.3,.36,Dark,6);
                }

            }
            for(const auto& P:Clods)
                Rock(P.X,P.Y,FVector(17,24,14)*R.FRandRange(.42,1.19),Rust);
            break;
        }
        case 10:
            Roots(Ground(533,-1180),13,228,Dark);
            Cobble(*this,R,498,318,79,.98);
            Cobble(*this,R,484,-737,81,.88);
            {
                const FVector Stump=Ground(639,-609,-9);
                Roots(Stump,7,114,Moss);
                Limb(Bark,{Stump,Stump+Up*31,Stump+Up*58},46,32,Moss,16);
                Limb(Timber,{Stump+Up*58,Stump+Up*58.7},28,27,Cut,16);
                for(int J=0;J<10;++J)
                {
                    const FVector P=Ground(573+R.FRandRange(-28,23),-560+R.FRandRange(-57,42),-2);
                    const double H=R.FRandRange(8,19);
                    Limb(Timber,{P,P+Up*H},2.6,1.7,Cut,7);
                    Limb(Cloth,{P+Up*H,P+Up*(H+2),P+Up*(H+H*.39)},H*.54,1.3,FLinearColor(.51f,.18f,.046f),10);
                }
            }
            break;
        case 12:
        {
            const FVector C=Ground(651,853,-14);
            Roots(C,13,224,Dark);
            Limb(Bark,{C,C+Up*63,C+FVector(47,113,231),C+FVector(72,147,514)},56,26,Dark,18);
            Limb(Bark,{C,C+FVector(-18,-44,98),C+FVector(-49,-165,296),C+FVector(-88,-193,504)},50,21,Dark,18);
            Limb(Bark,{C+FVector(-39,-123,244),C+FVector(-132,-263,321),C+FVector(-218,-472,391)},22,9,Dark);
            // Two old log rounds carry a single level seat under the fork.
            const double Top=FMath::Max(Ground(395,711).Z,Ground(413,888).Z)+39;
            for(double Y:{711.,888.})
            {
                const FVector P=Ground(404+(Y-798)*.10,Y,-4);
                Limb(Bark,{P,FVector(P.X,P.Y,Top)},22,18,Dark,15);
            }
            Timber.Board(FVector(392,677,Top+3),FVector(416,919,Top+3),46.,7.,Plank*1.14f);
            break;
        }
        case 13:
        {
            const FVector C=Ground(383,568);
            Roots(C,13,287,FLinearColor(.52f,.39f,.24f)); Roots(Ground(702,1138),12,244,Dark);
            Limb(Bark,{C-Up*11,C+Up*31,C+Up*78,C+Up*128},43,13,Dark,17);
            for(int J=0;J<9;++J)
            {
                const double Y=412+J*39;
                const FVector P=Ground(229+61*FMath::Sin(J*.57),Y,7);
                Limb(Bark,{C+Up*45,P+Up*7,Ground(P.X-55,Y+19,-4)},12,1.5,Rust,9);
            }
            break;
        }
        case 14: Wreck(); break;
        case 16: Roots(Ground(Shore(-624)+52,-624),11,153,Dark); break;
        case 17:
            // A low woven fringe of roots and turf softens the steep mesh lip.
            // No collision, no change to the walking shelf or the depth grid.
            for(int J=0;J<371;++J)
            {
                const double Y=R.FRandRange(-307,303);
                const double X=Shore(Y)+R.FRandRange(28,103);
                if(X>107 || Ground(X,Y).Z<Water+4) continue;
                const FVector P=Ground(X,Y,-1.3);
                Herb(J%4?TEXT("Grass_Low"):TEXT("WhiteClover"),P,R.FRandRange(.67,1.14),R.FRandRange(.42,.79));
            }
            for(int J=0;J<48;++J)
            {
                const double Y=R.FRandRange(-464,477);
                if(FMath::Abs(Y)<157) continue;
                const double X=Shore(Y);
                Limb(Bark,{Ground(X+51,Y,1),Ground(X+17,Y+13,2),Ground(X-14,Y+17,-4)},1.4,.27,Dark,6);
            }
            break;
        case 18:
            Rock(Shore(-643)+66,-643,{80,91,101},FLinearColor(.94f,.51f,.43f,.23f));
            Rock(Shore(-556)+48,-556,{59,54,73},FLinearColor(.86f,.48f,.44f,.28f));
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
        Install(Bark,Id>=5 ? TEXT("/Game/Plants/Banks/M_ShoreBark.M_ShoreBark")
                           : TEXT("/Game/Plants/Banks/M_BankBark.M_BankBark"));
        Install(Birch,Id>=4 ? TEXT("/Game/Plants/Banks/M_OutflowBirch.M_OutflowBirch")
                            : TEXT("/Game/Plants/Banks/M_BankBirch.M_BankBirch"));
        Install(Stone,Id==8 ? TEXT("/Game/Plants/Banks/M_ShoreScarp.M_ShoreScarp") :
                      Id>=4 ? TEXT("/Game/Plants/Banks/M_OutflowStone.M_OutflowStone")
                            : TEXT("/Game/Plants/Banks/M_BankStone.M_BankStone"));
        Install(Cloth,TEXT("/Game/Plants/Banks/M_BankCanvas.M_BankCanvas"));
    }
}
