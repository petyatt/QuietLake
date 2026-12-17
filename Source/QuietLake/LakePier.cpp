#include "LakePier.h"
#include "LakeMap.h"
#include "LakeJoinery.h"
#include "Misc/App.h"
#include "LakeWaves.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
    // Local frame: X down the pier, Y towards the skiff, Z above still water, all in cm.
    const FVector BowEye(244, 0, 54);
    const FVector Berth(882, 305, 0);
    const FVector HullScale(1.21, 1.24, 1.08);
    constexpr double BerthYaw = -13.;
    constexpr double HeaveLimit=5., PitchLimit=2., RollLimit=4.;
    const FVector Post(960, 66, 85);
    const FVector Hitch = Post + FVector(0, 16, 11);
    const double PainterLength=FVector::Distance(Hitch, Berth+FRotator(0,BerthYaw,0).RotateVector(BowEye*HullScale));
    const FLinearColor Oak(.52f,.51f,.48f,0), Tar(.09f,.09f,.085f,0), Hemp(.86f,.73f,.46f,0);
    const FLinearColor Iron(.089f,.095f,.105f,0);
    const FLinearColor Ash(.87f,.57f,.29f,0);

    FTransform PierFrame()
    {
        const auto& Pr = LakeMap::Pier();
        return FTransform(FVector(Pr.Dir,0).Rotation(), FVector(Pr.Root, LakeMap::SurfaceZ));
    }

    using LakeJoinery::FJoinery;

    UProceduralMeshComponent* PartFor(AActor* Owner,FName Name)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(Owner, Name);
        Part->SetupAttachment(Owner->GetRootComponent());
        Owner->AddInstanceComponent(Part);
        return Part;
    }

    // A slightly domed, closed nail head. Sink the rim into the scanned timber.
    void Fastener(FJoinery& Mesh, FVector P, double Radius, bool bEndGrain=false)
    {
        const FVector X=bEndGrain ? FVector::RightVector : FVector::ForwardVector;
        const FVector Y=bEndGrain ? FVector::UpVector : FVector::RightVector;
        const FVector N=X^Y;
        Mesh.Tube({P-N*1.6,P},Radius,Iron,8);
        const FLinearColor Rust(.14f,.085f,.055f,0);
        for(int32 I=0;I<4;++I)
        {
            auto Rim=[&](int32 K)
            {
                const double A=(I*2+K)*PI/4.;
                return P+(X*FMath::Cos(A)+Y*FMath::Sin(A))*Radius;
            };
            Mesh.Face(Rim(0),Rim(1),Rim(2),P+N*.18,Rust);
        }
    }

    void Hull(FJoinery& Mesh,bool bStored=false)
    {
        // Flat transom, flared clinker planking, a shallow rocker and higher stem.
        auto Shell=[](double T, double Layer, double Sign, double Inset=0.)
        {
            const double End=2*T-1;
            const double Beam=2.8+76.*FMath::Pow(FMath::Max(0.,FMath::Sin(PI*(.128+.872*T))),.59);
            const double Keel=-16.+13.*FMath::Pow(End,4.);
            const double Sheer=37.+End*End*(11.+End*7.);
            return FVector(486*T-243,Sign*(Beam*(.68+.32*FMath::Sqrt(Layer))-Inset),
                           FMath::Lerp(Keel,Sheer,Layer));
        };
        constexpr int32 Stations=40;
        const FLinearColor Plank[]={Tar,{.25f,.23f,.21f,0},{.41f,.39f,.38f,1},{.56f,.55f,.52f,1}};
        for(int32 I=0; I<Stations; ++I)
        {
            const double T=double(I)/Stations,U=double(I+1)/Stations;
            for(double Sign:{-1.,1.})
            {
                for(int32 J=0;J<4;++J)
                {
                    const double Low=J*.25, High=Low+.25;
                    auto BoardFace=[&](double L,double R,double Inset,FLinearColor Tint)
                    {
                        const double Lap=Inset>0?0:1.25;
                        Mesh.Face(Shell(L,Low,Sign,Inset-Lap),Shell(R,Low,Sign,Inset-Lap),
                            Shell(R,High,Sign,Inset),Shell(L,High,Sign,Inset),Tint,L*2.09,J*.202);
                    };
                    const double A=Sign>0?U:T, B=Sign>0?T:U;
                    BoardFace(A,B,0.,Plank[J]);
                    BoardFace(B,A,2.3,{.39f,.41f,.4f,0});
                    if(J>0) Mesh.Face(Shell(A,Low,Sign),Shell(B,Low,Sign),
                        Shell(B,Low,Sign,-1.25),Shell(A,Low,Sign,-1.25),Tar);
                }
                Mesh.Board(Shell(T,1,Sign,1),Shell(U,1,Sign,1),6.3,4.2,Oak,.34);
            }
            // Raised floor keeps the lake below the visible inside of the boat.
            Mesh.Face(Shell(T,.51,-1),Shell(U,.51,-1),Shell(U,.51,1),Shell(T,.51,1),Tar);
            Mesh.Face(Shell(T,0,1),Shell(U,0,1),Shell(U,0,-1),Shell(T,0,-1),Tar);
        }
        for(double T:{0.,1.})
        {
            const double S=T==0.?1.:-1.;
            // Match each overlapping strake at the transom. A flat trapezoid leaves
            // triangular openings between its straight edge and the flared hull.
            for(int32 J=0;J<4;++J)
            {
                const double A=J*.25, B=A+.25;
                const FVector L=Shell(T,A,S,-1.25),R=Shell(T,A,-S,-1.25);
                const FVector U=Shell(T,B,S),V=Shell(T,B,-S);
                Mesh.Face(L,R,V,U,Plank[J],.22,J*.136);
                Mesh.Face(R,L,U,V,Oak,.22,J*.136);
                Mesh.Board(U,V,2.3,1.1,Tar);
            }
            Mesh.Board(Shell(T,1,-1),Shell(T,1,1),6,5,Oak);
        }
        if(bStored)
        {
            // Keel and runners on the underside. Stored boats have no loose oars.
            for(double Y:{-28.,0.,28.})
                for(int32 I=3;I<=30;++I)
                {
                    const FVector A=Shell(I/40.,0.,1.),B=Shell((I+1)/40.,0.,1.);
                    Mesh.Board(FVector(A.X,Y,A.Z-2),FVector(B.X,Y,B.Z-2),6,5,Oak);
                }
            return;
        }
        for(int32 I=-3;I<=3;++I)
        {
            const double L=I*13.;
            Mesh.Board({-218,L,17.5},{187-2.*I*I,L,17.5},12.3,3.,Oak,.07*I);
        }
        for(double T:{.13,.32,.48,.64,.8,.9})
            for(double S:{-1.,1.})
                Mesh.Tube({Shell(T,.52,S,4),Shell(T,.72,S,4),Shell(T,.97,S,4)},2.7,Oak,6);
        for(double T:{.18,.46,.74})
        {
            const FVector A=Shell(T,.87,-1,2),B=Shell(T,.87,1,2);
            Mesh.Board(A,B,28,4,Oak,T);
            for(double Side:{-1.,1.})
            {
                FVector Pin(A.X,B.Y*Side*.87,A.Z+2.);
                Fastener(Mesh,Pin+FVector(0,0,.32),.87);
            }
        }
        for(double Side:{-1.,1.})
        {
            // Rest the grip and blade on the aft and forward thwarts respectively.
            const double X=Side*8.;
            const FVector A(-171+X,Side*23+3.,37.42),B(71+X,Side*16,36.32);
            Mesh.Tube({A,B},2.45,Ash,10);
            Mesh.Tube({A,A+FVector(25,0,0)},2.8,Oak);
            Mesh.Tube({FMath::Lerp(A,B,.38),FMath::Lerp(A,B,.48)},3.1,Tar);
            // Tapered paddle with a rounded shoulder and tip.
            const double Offsets[]={0,7,16,30,53,59,62};
            const double Breadths[]={2.3,3.5,5.8,7.2,7.5,6.3,3.7};
            auto Edge=[&](int32 I,int32 S,int32 Z)
            {
                return B+FVector(Offsets[I],Breadths[I]*S-Offsets[I]*Side*.027,1.33*Z);
            };
            for(int32 I=0;I<6;++I)
            {
                const int32 J=I+1;
                for(int32 S:{-1,1})
                {
                    Mesh.Face(Edge(I,-S,S),Edge(J,-S,S),Edge(J,S,S),Edge(I,S,S),Ash,Offsets[I]/233.,.4);
                    Mesh.Face(Edge(I,S,S),Edge(J,S,S),Edge(J,S,-S),Edge(I,S,-S),Ash);
                }
            }
            Mesh.Face(Edge(6,-1,-1),Edge(6,1,-1),Edge(6,1,1),Edge(6,-1,1),Oak);
            Mesh.Tube({B+FVector(-10,0,0),B+FVector(-7,0,0)},2.58,Iron);
        }
        Mesh.Tube({BowEye-FVector(4,0,0),BowEye+FVector(5,0,0)},3.,Hemp);
    }

    void Landing(FJoinery& Mesh, const FVector& Start, const FVector& End)
    {
        const FVector D=End-Start;
        const FVector Up=FVector::UpVector;
        const double Width=LakeMap::Pier().Width;
        FRandomStream R(13240);
        for(double Side:{-1.,1.})
        {
            const FVector Shift(0,Side*(Width*.5-17),-13);
            Mesh.Board(Start+Shift,End+Shift,13,12,Oak);
        }
        for(int32 K=0; K<13; ++K)
        {
            const FVector P=Start+D*((K+.5)/13.)-Up*R.FRandRange(3.15f,3.6f);
            const FVector Edge(0,Width*.5-R.FRandRange(1,4),0);
            const float Grey=R.FRandRange(.43f,.61f);
            Mesh.Board(P-Edge,P+Edge,D.Size()/13.-1.12,6.5,{Grey,Grey,Grey,0},R.FRand());
            for(double Side:{-1.,1.})
            {
                const FVector Pin=P+FVector(0,Side*(Width*.5-17),3.24);
                Fastener(Mesh,Pin+Up*.3,.96);
            }
        }
        // A buried sill closes the daylight gap where the bank slopes away.
        const FVector Sill=Start+FVector(8,0,-10);
        Mesh.Board(Sill-FVector(0,Width*.5-6,0),Sill+FVector(0,Width*.5-6,0),14,13,Tar);

        // SM_Pier has individually sawn boards. Surveyed centres keep nails out of the gaps.
        constexpr int32 Centres[]={28,79,135,193,252,305,359,415,468,521,574,627,683,738,
            791,844,898,952,1006,1059,1111,1165,1218,1273,1328,1384,1445,1505,1562,1616,1671};
        for(int32 X:Centres)
            for(double Y:{-38.,38.})
                Fastener(Mesh,FVector(X,Y,85.38),1.21);

        // Three retaining boards across the exposed ends of the stringers.
        const double Tip=LakeMap::Pier().Length+1.;
        for(int32 K=0;K<3;++K)
        {
            const double Z=74.-K*19.4;
            const double HalfWidth=Width*.5-22.+R.FRandRange(-1,1);
            const float Shade=.44f-K*.091f;
            Mesh.Board({Tip,-HalfWidth,Z},{Tip,HalfWidth,Z},7.,18.4,
                       {Shade,Shade*.98f,Shade*.92f,0},.32*K);
            for(double Y:{-46.,46.})
                Fastener(Mesh,FVector(Tip+4.2,Y,Z+R.FRandRange(-1,1)),2.14,true);
        }

        TArray<FVector> Coil;
        for(int32 K=0;K<=72;++K)
        {
            const double A=PI*.5+2*PI*K/24.;
            Coil.Add(Post+FVector(19.8*FMath::Cos(A),16.*FMath::Sin(A),11.+K*.184));
        }
        // Tuck the loose end back under the outer turn, away from the walking side.
        for(const FVector& Offset:{FVector(-9,15,24),FVector(-14,14,20),FVector(-12,18,15),
                FVector(-7,20,15),FVector(-6,20,21),FVector(-11,20,23),FVector(-16,17,17),
                FVector(-18,16,5),FVector(-19,16,-13),FVector(-17,17,-20)})
            Coil.Add(Post+Offset);
        Mesh.Tube(Coil,2.17,Hemp);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakePierBerthTest, "QuietLake.World.PierBerth",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakePierBerthTest::RunTest(const FString& Parameters)
{
    const FTransform Frame=PierFrame();
    const auto& Pier=LakeMap::Pier();
    FJoinery Skiff;
    Hull(Skiff);

    // Check the actual planked hull at rest and at the limits of FloatOnLake().
    double SideGap=MAX_dbl, TipGap=MAX_dbl, BottomGap=MAX_dbl, RockingGap=MAX_dbl;
    auto Probe=[&](double Pitch,double Roll,double Heave,double& GroundGap)
    {
        const FTransform Boat(FRotator(Pitch,BerthYaw,Roll),Berth+FVector(0,0,Heave),HullScale);
        for(const FVector& V:Skiff.Points)
        {
            const FVector Local=Boat.TransformPosition(V);
            SideGap=FMath::Min(SideGap,Local.Y-Pier.Width*.5);
            TipGap=FMath::Min(TipGap,Pier.Length-Local.X);
            if(Local.Z>0.) continue;
            const FVector P=Frame.TransformPosition(Local);
            GroundGap=FMath::Min(GroundGap,P.Z-LakeMap::Ground(P.X,P.Y));
        }
    };
    Probe(0,0,0,BottomGap);
    for(double Pitch:{-PitchLimit,PitchLimit})
        for(double Roll:{-RollLimit,RollLimit})
            Probe(Pitch,Roll,-HeaveLimit,RockingGap);
    AddInfo(FString::Printf(TEXT("Berth clearance (cm): side %.1f, tip %.1f, bottom %.1f, rocking %.1f"),
                            SideGap,TipGap,BottomGap,RockingGap));
    TestTrue(TEXT("Hull clears the posts"),SideGap>35.);
    TestTrue(TEXT("Boat stays behind the final casting area"),TipGap>500.);
    TestTrue(TEXT("Keel clears the bank at rest"),BottomGap>15. && BottomGap<MAX_dbl);
    TestTrue(TEXT("Keel clears the bank when heeled over"),RockingGap>0. && RockingGap<MAX_dbl);
    return true;
}
#endif

ULakeSkiffComponent::ULakeSkiffComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
}

void ULakeSkiffComponent::Launch(UMaterialInterface* Finish)
{
    const FTransform Frame=PierFrame();
    Mooring=Frame.TransformPosition(Berth);
    Rest=Frame.Rotator()+FRotator(0,BerthYaw,0);
    Tie=Frame.TransformPosition(Hitch);
    FJoinery Skiff;
    Hull(Skiff);
    Skiff.Install(this,Finish);
    SetWorldScale3D(HullScale);

    // A short hanging line with the origin at its hitch. Its chord is along +X.
    Painter=PartFor(GetOwner(),TEXT("PierPainter"));
    FJoinery Rope;
    TArray<FVector> Curve;
    for(int32 K=0;K<=24;++K)
    {
        const double A=K/24.;
        Curve.Emplace(PainterLength*A,0,-50.*4.*A*(1.-A));
    }
    Rope.Tube(Curve,2.17,Hemp);
    Rope.Install(Painter,Finish);
    FloatOnLake();
    Painter->RegisterComponent();
}

void ULakeSkiffComponent::FloatOnLake()
{
    const FVector2D P(Mooring);
    const FVector2D Forward(Rest.Vector()), Side(-Forward.Y,Forward.X);
    auto Level=[this](FVector2D Point){return ULakeWaves::SurfaceAt(GetWorld(),Point)-LakeMap::SurfaceZ;};
    const double A=Level(P+Forward*160),B=Level(P-Forward*160);
    const double L=Level(P-Side*57),R=Level(P+Side*57);
    const double Heave=FMath::Clamp((A+B+L+R)*.25,-HeaveLimit,HeaveLimit);
    const double Pitch=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(A-B,320.)),-PitchLimit,PitchLimit);
    const double Roll=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(L-R,114.)),-RollLimit,RollLimit);
    SetWorldLocationAndRotation(Mooring+FVector(0,0,Heave),Rest+FRotator(Pitch,0,Roll));
    const FVector Chord=GetComponentTransform().TransformPosition(BowEye)-Tie;
    Painter->SetWorldTransform(FTransform(Chord.Rotation(),Tie,FVector(Chord.Size()/PainterLength,1.,1.)));
}

void ULakeSkiffComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Func)
{
    Super::TickComponent(Dt,Type,Func);
    if(Painter && WasRecentlyRendered(.35f)) FloatOnLake();
}

namespace
{
    // Track coordinates are centimetres in the same frame as the ramps and plants.
    // Treading fans out around the landing, then continues along two short routes to the water.
    double Trampled(double X, double Y)
    {
        auto Patch=[&](double A,double B,double Rx,double Ry)
        {
            const double D=FMath::Square((X-A)/Rx)+FMath::Square((Y-B)/Ry);
            return 1.-FMath::SmoothStep(.23,1.38,D);
        };
        const double Landing=FMath::Max(Patch(-253,49,287,275),Patch(-34,-21,231,336));
        const double Side=FMath::Max(Patch(149,238,250,115),Patch(163,-216,264,128));
        const double Join=Patch(-487,74,271,173);
        const double Rough=.35*FMath::PerlinNoise2D(FVector2D(X,Y)/81.)+
                           .33*FMath::PerlinNoise2D(FVector2D(X,Y)/34.);
        return FMath::Clamp(FMath::Max3(Landing,Side,Join)+Rough,0.,1.);
    }

    // Project the sampled path into the pier frame once. Keeping the transverse
    // axis fixed avoids overlaps when the two narrow ruts broaden into a clearing.
    void MakeTrail(AActor* Owner,UMaterialInterface* Material,const LakeMap::FVillagePath& Path)
    {
        const FTransform Frame=PierFrame();
        TArray<FVector> Line;
        for(const auto& P:Path.Line) Line.Add(Frame.InverseTransformPosition(FVector(P,0)));
        Line.Add(FVector(105.,0.,0.));
        Line.Add(FVector(478.,0.,0.));
        TArray<FVector> Verts,Normals;
        TArray<FVector2D> UVs;
        TArray<FProcMeshTangent> Tangents;
        TArray<FLinearColor> Paint;
        TArray<int32> Indices;
        const FVector Right=Frame.GetUnitAxis(EAxis::Y);
        constexpr int32 Columns=45;
        int32 Row=0;
        for(int32 I=1;I<Line.Num();++I)
        {
            const FVector From=Line[I-1], To=Line[I];
            const int32 Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist(From,To)/(To.X< -820?55.:18.)));
            for(int32 K=I==1?0:1;K<=Steps;++K,++Row)
            {
                const FVector C=FMath::Lerp(From,To,double(K)/Steps);
                const double Spread=FMath::SmoothStep(-960.,-420.,C.X);
                for(int32 J=0;J<Columns;++J)
                {
                    const double Offset=(2.*J/(Columns-1)-1.)*FMath::Lerp(170.,590.,Spread);
                    const double Y=C.Y+Offset;
                    const FVector2D P(Frame.TransformPosition(FVector(C.X,Y,0)));
                    const double H=LakeMap::Ground(P.X,P.Y);
                    const double Distance=H-LakeMap::SurfaceZ;
                    const double Wear=Trampled(C.X,Y)*FMath::SmoothStep(0.,8.,Distance);
                    Verts.Emplace(P,H+FMath::Lerp(double(Path.Height),1.8,Spread));
                    UVs.Emplace(Offset*.01,C.X*.01);
                    Normals.Add(FVector::UpVector);
                    Tangents.Emplace(Right,false);
                    Paint.Emplace(Wear,1.-FMath::SmoothStep(6.,55.,Distance),
                                  FMath::Clamp(.55+.71*FMath::PerlinNoise2D(P/64.)+.38*FMath::PerlinNoise2D(P/25.),0.,1.),1.);
                    if(Row && J)
                    {
                        const int32 A=Verts.Num()-Columns-2;
                        Indices.Append({A,A+1,A+Columns,A+1,A+1+Columns,A+Columns});
                    }
                }
            }
        }
        auto* Soil=PartFor(Owner,TEXT("PierTrack"));
        Soil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Soil->SetCastShadow(false);
        Soil->CreateMeshSection_LinearColor(0,Verts,Indices,Normals,UVs,{}, {}, {},Paint,Tangents,false,false);
        Soil->SetMaterial(0,Material);
        Soil->RegisterComponent();
    }

    // Deterministic clumps keyed to the surveyed bank, independent of the global meadow seed.
    void Fringe(AActor* Owner,const FTransform& Frame)
    {
        const auto& Pr=LakeMap::Pier();
        const auto& Paths=LakeMap::Village().Paths;
        const auto* Path=Paths.FindByPredicate([](const LakeMap::FVillagePath& P){return LakePier::IsApproach(P);});
        if(!Path) return;
        TMap<FString,TArray<FTransform>> Groups;
        FRandomStream R(370193);
        int32 Total=0;
        auto Put=[&](const TCHAR* Name,const FVector2D& P,double Z,double Scale,double Height=1.)
        {
            Groups.FindOrAdd(Name).Emplace(FRotator(0,R.FRandRange(0,360),0),FVector(P,Z),
                FVector(Scale,Scale,Scale*Height));
            ++Total;
        };
        auto Point=[&](double Along,double Across)
        {
            return FVector2D(Frame.TransformPosition(FVector(Along,Across,0)));
        };

        // The water view sees the meadow almost edge-on. Layer a lower sward under
        // taller drifts, and shorten the stems only along the paths people actually use.
        auto Cover=[&](double X,double Y,const FVector2D& P)
        {
            if(X>-285 && FMath::Abs(Y)<Pr.Width*.5+8) return 0.;
            const double Wear=Trampled(X,Y);
            if(Wear>.54) return 0.;
            const double Edge=Path->DistanceTo(P,270);
            const double Break=FMath::PerlinNoise2D(P/107.)*67.;
            return FMath::SmoothStep(83.,253.,Edge+Break)*(1.-FMath::SmoothStep(.05,.54,Wear));
        };
        for(int32 I=0;I<8450;++I)
        {
            const double X=R.FRandRange(-2860,358), Y=R.FRandRange(-3190,2140);
            const FVector2D P=Point(X,Y);
            const double Free=Cover(X,Y,P);
            if(Free<=.02 || LakeMap::VillageYard(P,15) || (X< -1600 && LakeMap::VillagePaved(P,8))) continue;
            const double H=LakeMap::Ground(P.X,P.Y);
            if(H<LakeMap::SurfaceZ+2) continue;
            const double Fold=FMath::PerlinNoise2D(P/261.)+.46*FMath::PerlinNoise2D(P/89.);
            const double Close=FMath::SmoothStep(-2110.,-210.,X);
            const double Lane=FMath::SmoothStep(135.,453.,Path->DistanceTo(P,460.)+92*Fold);
            const double Rise=FMath::Clamp(.26+Close*.49+Fold*.93,.03,1.12)*(.35+.65*Lane);
            if(R.FRand()>.65+Rise*.41) continue;
            const double Size=R.FRandRange(.88,1.47);
            const double Pick=R.FRand();
            const TCHAR* Kind;
            if(Free<.32) Kind=Pick<.66?TEXT("Grass_Low"):TEXT("WhiteClover");
            else if(Pick<.46) Kind=TEXT("PierTuft");
            else if(Pick<.67) Kind=Rise>.55?TEXT("VillageTimothy"):TEXT("VillageFescue");
            else if(Pick<.82) Kind=Rise>.66?TEXT("Grass_B"):TEXT("Grass_A");
            else if(Pick<.91) Kind=Fold<.13?TEXT("VillageButtercup"):TEXT("VillageDaisy");
            else Kind=Fold<-.07?TEXT("Flowers_B"):TEXT("WhiteClover");
            const double Spread=Size*FMath::Lerp(.42,1.17,Free);
            Put(Kind,P,H-2.7,Spread,.42+Rise*.58);
        }

        // Left of the landing from the lake: flowering thicket in front of a slim
        // birch. On the other side, a low mantle of leaves around the existing tree.
        auto Place=[&](const TCHAR* Name,double X,double Y,double Scale,double Height=1.,double Sink=3.)
        {
            const FVector2D P=Point(X,Y);
            Put(Name,P,LakeMap::Ground(P.X,P.Y)-Sink,Scale,Height);
        };
        Place(TEXT("PV_Birch_B"),-2040,1852,.288,1.72,12.);
        Place(TEXT("PV_Alder_A"),-1410,-2030,.33,1.24,9.);
        Place(TEXT("PV_Shrub_A"),-690,-2850,.64,1.08,8.);
        Place(TEXT("PV_Shrub_B"),-476,-2596,.45,1.37,8.);
        Place(TEXT("PV_Shrub_A"),-853,1044,.86,1.44,9.);
        Place(TEXT("PV_Shrub_B"),-932,1215,.49,1.15,6.);
        Place(TEXT("PV_Shrub_B"),-326,1811,.45,1.06,7.);
        Place(TEXT("PV_Shrub_B"),-906,-926,.39,.86,6.);
        Place(TEXT("PV_Shrub_A"),-347,-1572,.51,1.1,7.);
        Place(TEXT("PV_Shrub_B"),-438,-1940,.60,1.04,7.);
        Place(TEXT("PV_Shrub_A"),-1332,1683,.37,1.21,7.);
        Place(TEXT("PV_Shrub_A"),-2263,-950,.41,1.15,7.);
        for(int32 K=0;K<11;++K)
        {
            const double A=K*2.4;
            Place(TEXT("PierMeadowsweet"),-776+FMath::Cos(A)*109,1048+FMath::Sin(A)*110,
                  R.FRandRange(.76,1.07),R.FRandRange(1.72,2.01));
        }

        // In groups rather than a uniform confetti of flowers. Leave a gap between
        // each group and the track, including where it flares towards the boat.
        for(const FVector2D Centre:{FVector2D(-289,-579),FVector2D(-120,553),FVector2D(-740,687),
            FVector2D(-643,-851),FVector2D(-1405,576),FVector2D(-355,1474),FVector2D(18,-1644),
            FVector2D(-1026,1831),FVector2D(-1942,-953),FVector2D(-2323,444)})
        {
            for(int32 I=0;I<28;++I)
            {
                const double X=Centre.X+R.FRandRange(-125,125), Y=Centre.Y+R.FRandRange(-179,179);
                const FVector2D P=Point(X,Y);
                if(Cover(X,Y,P)<.71 || LakeMap::VillageYard(P,0)) continue;
                const double Z=LakeMap::Ground(P.X,P.Y);
                if(Z<LakeMap::SurfaceZ+9) continue;
                const TCHAR* Kind=I<6?TEXT("Dock"):(I<13?TEXT("Nettle"):(I<21?TEXT("Yarrow"):(I==21?TEXT("PierMeadowsweet"):TEXT("VillageDaisy"))));
                const double Size=R.FRandRange(1.12,1.74);
                Put(Kind,P,Z-2.,I==21?.55*Size:Size,I<6?1.24:1.07);
            }
        }
        for(int32 K=0;K<12;++K)
            Place(TEXT("Dock"),-22+R.FRandRange(-48,55),-573+R.FRandRange(-65,70),
                  R.FRandRange(1.66,2.28),2.02);

        // Stagger the beds along the waterline. Small openings at the mud and
        // pebbles frame the bow without filling the casting lane or the ramp.
        for(int32 I=0;I<2020;++I)
        {
            const double X=R.FRandRange(23,618), Y=R.FRandRange(-2920,1910);
            const FVector2D P=Point(X,Y);
            const double Z=LakeMap::Ground(P.X,P.Y), H=Z-LakeMap::SurfaceZ;
            if(H>42 || H< -32 || FMath::Abs(Y)<107) continue;
            const double Patch=FMath::PerlinNoise2D(P/129.);
            if(H>-3 && H<11 && R.FRand()<.38)
            {
                const double Scale=R.FRandRange(.32,1.12);
                Put(TEXT("Pebble_FlatOval"),P,Z-Scale*4,Scale,R.FRandRange(.8,1.65));
                continue;
            }
            if(Cover(X,Y,P)<.48 || (Y>0 && Y<449 && X>270)) continue;
            const bool Reed=FMath::Abs(Y-815)<137 || FMath::Abs(Y+795)<124 ||
                            FMath::Abs(Y-1514)<204 || FMath::Abs(Y+2460)<218;
            if(Reed && H<20 && Patch>-.51 && R.FRand()<.53)
                Put(TEXT("PierIris"),P,Z-4,R.FRandRange(.62,1.07),.91+Patch*.44);
            else if(H>0 && R.FRand()<.67+Patch)
                Put(H<9?TEXT("Sedge_A"):TEXT("Sedge_B"),P,Z-2,R.FRandRange(.81,1.39));
            else if(Reed && H>-9 && R.FRand()<.26)
                Put(TEXT("Bulrush"),P,Z-4,R.FRandRange(.48,.83));
        }

        for(const FVector2D C:{FVector2D(238,1369),FVector2D(-73,1670),FVector2D(121,954),
            FVector2D(130,-728),FVector2D(-672,-805),FVector2D(-1228,1249),FVector2D(18,-1729)})
        {
            for(int32 I=0;I<6;++I)
            {
                const double X=C.X+R.FRandRange(-87,96),Y=C.Y+R.FRandRange(-119,119);
                const FVector2D P=Point(X,Y);
                if(Cover(X,Y,P)<.73) continue;
                const double H=LakeMap::Ground(P.X,P.Y);
                if(H>LakeMap::SurfaceZ+2)
                    Put(TEXT("PierLoosestrife"),P,H-2,R.FRandRange(.92,1.26),R.FRandRange(1.11,1.34));
            }
        }
        for (int32 K=0; K<8; ++K)
            Place(TEXT("PierLoosestrife"),288+R.FRandRange(-34,36),1342+R.FRandRange(-86,109),
                  R.FRandRange(1.04,1.31),1.23);
        // Isolated small tufts and grit on the shoulders, with clear dirt through the centre.
        for(int32 I=0;I<1320;++I)
        {
            const double X=R.FRandRange(-664,370), Y=R.FRandRange(-528,530);
            if(X> -262 && FMath::Abs(Y)<92) continue;
            const FVector2D P=Point(X,Y);
            const double Z=LakeMap::Ground(P.X,P.Y);
            if(Z<LakeMap::SurfaceZ+3) continue;
            const double Wear=Trampled(X,Y);
            if(Wear>.28 && R.FRand()<.28)
            {
                const double Size=R.FRandRange(.059,.294);
                Put(TEXT("Pebble_FlatOval"),P,Z+1.8-Size*4.,Size,.78);
            }
            else if(Wear<.88 && (X> -240 || Path->DistanceTo(P,163)>103.))
                Put(I%5?TEXT("Grass_Low"):TEXT("WhiteClover"),P,Z-1.,R.FRandRange(.55,1.24),1.49-Wear);
        }

        for(int32 I=0;I<820;++I)
        {
            const double X=R.FRandRange(-1920,302), Y=R.FRandRange(-697,768);
            const FVector2D P=Point(X,Y);
            const double Z=LakeMap::Ground(P.X,P.Y);
            if(Z<LakeMap::SurfaceZ+3 || Trampled(X,Y)>.64 || (X> -270 && FMath::Abs(Y)<112)) continue;
            const double Edge=Path->DistanceTo(P,310.);
            if(Edge<97.) continue;
            Put(I%6?TEXT("Grass_Low"):TEXT("VillageButtercup"),P,Z-2,R.FRandRange(.59,1.39),
                FMath::Lerp(.28,1.07,FMath::SmoothStep(94.,242.,Edge)));
        }

        // Sparse blades in the median and small exposed gravel in the wheel marks.
        for(int32 I=1;I<Path->Line.Num()-1;++I)
        {
            const FVector2D A=Path->Line[I-1], D=Path->Line[I]-A;
            const FVector2D Axis=D.GetSafeNormal(), Right(-Axis.Y,Axis.X);
            if(FVector2D::Distance(A,Pr.Root)>3160.) continue;
            for (int32 K=0;K<9;++K)
            {
                const double Width=R.FRandRange(28,91)*(K%2?-1:1);
                const FVector2D Q=A+D*R.FRand()+Right*Width;
                const double Size=R.FRandRange(.044,.138);
                Put(TEXT("Pebble_FlatOval"),Q,LakeMap::Ground(Q.X,Q.Y)+Path->Height-Size*4.,Size,.74);
            }
            if(FVector2D::Distance(A,Pr.Root)<=733.) continue;
            for(int32 J=0; J<3; ++J)
            {
                const FVector2D Q=A+D*R.FRand()+Right*R.FRandRange(-17,17);
                Put(TEXT("Grass_Low"),Q,LakeMap::Ground(Q.X,Q.Y)-1.,R.FRandRange(.69,1.02),.84);
            }
        }

        // A broken outer line of slim green reeds in front of the shorter irises.
        // Sample depth at each root so they stop at the waterline, clear of the boat.
        for(double Y0:{735.,884.,1437.,1670.,-785.,-858.,-2324.,-2570.})
        {
            for(int32 I=0;I<42;++I)
            {
                const double Y=Y0+R.FRandRange(-92,92);
                const FVector2D P=Point(R.FRandRange(130,610),Y);
                const double Z=LakeMap::Ground(P.X,P.Y);
                const double H=Z-LakeMap::SurfaceZ;
                if(H>7. || H< -24.) continue;
                const double Size=R.FRandRange(.34,.59);
                Put(I%3 ? TEXT("Reed_A") : TEXT("Reed_B"),P,Z-3,Size,R.FRandRange(.75,1.05));
            }
        }

        // Clover, yellow flowers and taller patches break up the wheel-track shoulders.
        for(int32 I=1;I<Path->Line.Num();++I)
        {
            const FVector2D A=Path->Line[I-1], D=Path->Line[I]-A;
            const double Distance=FVector2D::Distance(A,Pr.Root);
            if(Distance<660. || Distance>3140.) continue;
            const FVector2D Axis=D.GetSafeNormal(), Across(-Axis.Y,Axis.X);
            for(double Side:{-1.,1.})
            {
                const FVector2D Centre=A+D*R.FRand()+Across*Side*R.FRandRange(119,222);
                if(FMath::PerlinNoise2D(Centre/160.)<-.23) continue;
                for(int32 J=0;J<10;++J)
                {
                    const FVector2D Q=Centre+Axis*R.FRandRange(-81,81)+Across*R.FRandRange(-52,52);
                    if(Path->DistanceTo(Q,140.)<99. || LakeMap::VillageYard(Q,8)) continue;
                    const TCHAR* Species=J<3?TEXT("Dandelion"):(J<7?TEXT("VillageClover"):TEXT("PierTuft"));
                    Put(Species,Q,LakeMap::Ground(Q.X,Q.Y)-2.,R.FRandRange(.68,1.43),.9);
                }
            }
        }

        // Broken strips of low growth along the ramp and small pockets of gravel
        // on the shore. Do not cover the tread or the way down to the skiff.
        for(double Side:{-1.,1.})
        {
            for(int32 I=0;I<80;++I)
            {
                const double X=R.FRandRange(-259,96);
                const double Y=Side*R.FRandRange(101,162);
                const FVector2D Q=Point(X,Y);
                const double Fold=FMath::PerlinNoise2D(Q/69.);
                if(Fold<-.13 || (X>-108 && X<0)) continue;
                const double Size=R.FRandRange(.54,1.1);
                Put(I%4 ? TEXT("Grass_Low") : TEXT("WhiteClover"),Q,LakeMap::Ground(Q.X,Q.Y)-1.,Size,1.13+Fold);
            }
            for(int32 I=0;I<360;++I)
            {
                const double X=R.FRandRange(70,489),Y=Side*R.FRandRange(148,1290);
                const FVector2D Q=Point(X,Y);
                const double Z=LakeMap::Ground(Q.X,Q.Y);
                const double BankHeight=Z-LakeMap::SurfaceZ;
                if(BankHeight< -4 || BankHeight>10 || FMath::PerlinNoise2D(Q/87.)<-.03) continue;
                const double Size=R.FRandRange(.23,1.14);
                Put(TEXT("Pebble_FlatOval"),Q,Z-3.6*Size,Size,R.FRandRange(.71,1.64));
            }
        }

        // The shore is seen against the mown village lots. Break up the grass line
        // with seed heads and two patches of broad leaves at the foot of the tree.
        for(const FVector2D C:{FVector2D(-325,-634),FVector2D(-54,-1290),FVector2D(-144,1605)})
            for(int32 I=0;I<12;++I)
                Place(I%3 ? TEXT("Dock") : TEXT("BankFern"),C.X+R.FRandRange(-78,78),
                      C.Y+R.FRandRange(-85,85),R.FRandRange(1.12,1.77),1.65);
        for(int32 I=0;I<480;++I)
        {
            const double X=R.FRandRange(-2480,-190), Y=R.FRandRange(-1480,1820);
            const FVector2D Q=Point(X,Y);
            if(Cover(X,Y,Q)<.54 || LakeMap::VillageYard(Q,40) || LakeMap::VillagePaved(Q,8)) continue;
            const double Patch=FMath::PerlinNoise2D(Q/246.);
            if(Patch<.04) continue;
            Put(I%4 ? TEXT("VillageTimothy") : TEXT("VillageButtercup"),Q,
                LakeMap::Ground(Q.X,Q.Y)-2.,R.FRandRange(1.15,1.6),.88+Patch);
        }

        // A few blossoms among the existing pads. Leave the same lily-free casting lanes as LakeMap.
        for(const auto& Bed:LakeMap::LilyBeds())
        {
            const FVector Local=Frame.InverseTransformPosition(FVector(Bed.Centre,LakeMap::SurfaceZ));
            if(FMath::Abs(Local.Y)>1800 || Local.X<100 || Local.X>1150) continue;
            for(int32 I=0;I<3;++I)
            {
                const FVector2D P=Bed.Centre+FVector2D(R.FRandRange(-90,90),R.FRandRange(-90,90));
                if(LakeMap::LilyAllowed(P) && LakeMap::Depth(P.X,P.Y)>22)
                    Put(TEXT("LilyWhite"),P,LakeMap::SurfaceZ+.72,R.FRandRange(.68,.91));
            }
        }

        for(auto& Pair:Groups)
        {
            const bool Stone=Pair.Key==TEXT("Pebble_FlatOval");
            const FString PathName=FString::Printf(TEXT("/Game/%s/SM_%s.SM_%s"),
                Stone?TEXT("Bottom"):(Pair.Key.StartsWith(TEXT("PV_"))?TEXT("Plants/PV"):TEXT("Plants/Shore")),*Pair.Key,*Pair.Key);
            UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*PathName);
            if(!ensure(Mesh)) continue;
            auto* Group=NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
            Group->SetupAttachment(Owner->GetRootComponent());
            Group->SetStaticMesh(Mesh);
            Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->SetVisibleInRayTracing(false);
            Group->bAffectDistanceFieldLighting=false;
            Group->bAffectDynamicIndirectLighting=false;
            const bool Tall=Pair.Key.StartsWith(TEXT("PV_")) || Pair.Key==TEXT("PierIris") ||
                Pair.Key.StartsWith(TEXT("Reed_")) || Pair.Key==TEXT("BankFern") ||
                Pair.Key==TEXT("PierMeadowsweet") || Pair.Key==TEXT("Bulrush") || Pair.Key==TEXT("Dock");
            Group->SetCastShadow(Tall);
            Group->SetCullDistances(Tall?8100:5100,Tall?11500:7100);
            Owner->AddInstanceComponent(Group);
            Group->RegisterComponent();
            Group->AddInstances(Pair.Value,false,true);
        }
        UE_LOG(LogTemp,Display,TEXT("QUIET_LAKE_PIER_ART root %s, %d clumps and stones, %d groups"),
            *Pr.Root.ToString(),Total,Groups.Num());
    }
}

void LakePier::LayTrail(AActor* Owner, UMaterialInterface* Material, const LakeMap::FVillagePath& Path)
{
    if(Owner->GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender()) MakeTrail(Owner,Material,Path);
}

bool LakePier::IsApproach(const LakeMap::FVillagePath& Path)
{
    const auto& Pr=LakeMap::Pier();
    return !Path.bRoad && !Path.Line.IsEmpty() && FVector2D::Distance(Path.Line.Last(),Pr.Root)<300.;
}

void LakePier::Dress(AActor* Owner, const FVector& RampStart, const FVector& RampEnd)
{
    if(Owner->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    const FTransform Frame=PierFrame();
    UMaterialInterface* Timber=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/Pier/M_SkiffTimber.M_SkiffTimber"));
    if(!ensure(Timber)) return;
    FJoinery Ramp;
    Landing(Ramp,Frame.InverseTransformPosition(RampStart),Frame.InverseTransformPosition(RampEnd));
    auto* LandingPart=PartFor(Owner,TEXT("PierLanding"));
    LandingPart->SetWorldTransform(Frame);
    Ramp.Install(LandingPart,Timber);
    LandingPart->RegisterComponent();

    auto* Skiff=NewObject<ULakeSkiffComponent>(Owner,TEXT("MooredSkiff"));
    Skiff->SetupAttachment(Owner->GetRootComponent());
    Owner->AddInstanceComponent(Skiff);
    Skiff->Launch(Timber);
    Skiff->RegisterComponent();
    Fringe(Owner,Frame);
}


void LakePier::StoreBoat(AActor* Owner,const FTransform& Transform)
{
    auto* Finish=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/Pier/M_SkiffTimber.M_SkiffTimber"));
    if (!ensure(Finish)) return;
    FJoinery Mesh;
    Hull(Mesh,true);
    auto* Part=PartFor(Owner,TEXT("StoredSkiff"));
    Part->SetWorldTransform(Transform);
    Mesh.Install(Part,Finish);
    Part->RegisterComponent();
}
