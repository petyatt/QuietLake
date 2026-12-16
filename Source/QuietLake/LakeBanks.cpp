#include "LakeBanks.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "Algo/Find.h"
#include "Misc/Paths.h"
#include "LandscapeProxy.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "LakeBankLayout.h"
#include "GameFramework/Actor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/App.h"

namespace LakeBanks
{
    // Reference order. A name guard keeps layouts attached to their site when the spawn list changes.
    static const FLayout Plans[] =
    {
        //                      centres at 5/10/16 m   path   pad    grass   ferns   reed wings
        {TEXT("Лагерь"),            46,  -74,   28,  74,  326,   .84,   .02,  1., .36, true},
        {TEXT("Мостки"),             0,    0,    0,   0,    0,     0,     0,   0,   0, false}, // LakePier
        {TEXT("Ольхи"),            147,  315,  225,  96,  369,  1.01,   .26, .67, .42, false},
        {TEXT("Исток"),           -151, -238, -623, 106,  385,   .65,   .09, .14, .94, false},
        {TEXT("Омут"),             198,  498,  424,  83,  313,   .72,   .56, .13, .06, false},
        {TEXT("Берёзовая гряда"),  105,  275,  580,  83,  361,   .92,   .03, .91, .18, false},
        {TEXT("Овраг"),            269,  585,  783, 108,  359,   .85,   .42, .89, .11, false},
        {TEXT("Под яром"),          94,  170,  490, 102,  357,   .75,   .04, .14, .94, false},
        {TEXT("Северный плёс"),     68,  251,  545,  80,  269,   .86,   .01, .42, .86, false},
        {TEXT("Лесной берег"),    -249, -609, -688,  71,  365,   .82,   .29,  1., .87, true},
        {TEXT("Отмель"),           190,  558,  626,  64,  360,   .66,   .00, .87,  1., true},
        {TEXT("Плёс"),              16,  280,  451,  72,  320,   .88,   .02, .28, .42, false},
        {TEXT("Сосновый яр"),      125,  241,  634, 114,  398,   .64,   .18, .91, .09, false},
        {TEXT("Коряжник"),        -349, -575, -909,  67,  297,  1.02,   .08, .54, .51, true},
        {TEXT("Верховье"),         264,  525,  418,  67,  262,  1.03,   .12, 1.1,1.14, true},
        {TEXT("Залив"),           -305, -677, -968,  88,  331,   .91,   .02, .89,  1., false},
        {TEXT("Луговая бровка"),    -9,  145,    5,  62,  263,  1.16,   .00, .92, .84, true},
        {TEXT("У гряды"),         -153, -509, -661,  93,  426,   .81,   .03, .29, .39, false},
        {TEXT("За деревней"),      209,  468,  517,  87,  307,   .83,   .08, .33,  1., false}
    };

    FBank::FBank(AActor* WorldActor,const LakeMap::FSpot& Site,const FLayout& Layout,FPlantings& All,int32 Index)
        : Owner(WorldActor),Spot(Site),Plan(Layout),Groups(All),Id(Index),R(87931+Id*4357),
          Side(-Spot.Outward.Y,Spot.Outward.X),Yaw(FVector(Spot.Outward,0).Rotation().Yaw)
    {
        for(int J=-64;J<=64;++J)
        {
            double A=-950, B=950;
            for(int K=0;K<11;++K)
            {
                const double X=(A+B)*.5;
                if(Ground(X,J*25).Z>Water) B=X; else A=X;
            }
            Edge.Add(B);
        }
    }

    double FBank::Shore(double Y) const
    {
        const double I=FMath::Clamp(Y/25.+64.,0.,127.999);
        const int K=FMath::FloorToInt(I);
        return FMath::Lerp(Edge[K],Edge[K+1],I-K);
    }

    double FBank::Trail(double X) const
    {
        const double A=Plan.Trail500, B=Plan.Trail1000, C=Plan.TrailEnd;
        const double T=FMath::Clamp(X/500.,0.,3.);
        if(T<1.) return FMath::CubicInterp(0.,0.,A,B*.5,T);
        if(T<2.) return FMath::CubicInterp(A,B*.5,B,(C-A)*.5,T-1.);
        return FMath::CubicInterp(B,(C-A)*.5,C,C-B,T-2.);
    }

    // Plant cover and the masked ground use the same footprint. Longitudinal noise
    // gives an irregular edge, with isolated tufts surviving between footfalls.
    FLinearColor FBank::Wear(double X,double Y) const
    {
        const FVector2D P=Map(X,Y);
        const double Jitter=FMath::PerlinNoise2D(P/133.)*87+FMath::PerlinNoise2D(P/47.)*31;
        const double D=X-Shore(Y);
        auto Patch=[&](double U,double V,double W,double H)
        {
            return 1.-FMath::SmoothStep(.55,1.12,FMath::Sqrt(FMath::Square((X-U)/W)+FMath::Square((Y-V)/H))+Jitter*.003);
        };
        const double T=FMath::Abs(Y-Trail(X)+Jitter*.63);
        double WearPath=(1.-FMath::SmoothStep(.4*Plan.Width,1.51*Plan.Width,T))*(1.-FMath::SmoothStep(1100.,1600.,X));
        if(Id==9 || Id==17 || Id==4) WearPath*=.72;
        const double Shift=FMath::Sin(Id*11.74);
        const double Fan=Patch(127+Shift*28,Shift*68+X*Shift*.12,287+Shift*37,Plan.Clearing);
        double V=FMath::Max(WearPath,Fan);
        const double Rim=(1.-FMath::SmoothStep(11.,77.,D+Jitter*1.04))*(1.-FMath::SmoothStep(490.,1170.,FMath::Abs(Y)));
        V=FMath::Max(V,Rim);
        double Sand=Id==13?.49:0., Type=Plan.Ferns>.22?.43:.08;
        if(Id==1)
        {
            // A beaten path from the landing, widening between the bench and hearth.
            // The approaches are worn through, but the tent and furniture sit on grass.
            const double Width=FMath::Lerp(64.,31.,FMath::SmoothStep(280.,626.,X));
            const double Track=1.-FMath::SmoothStep(Width*.42,Width*1.48,FMath::Abs(Y-Trail(X)+Jitter*.36));
            const double EdgeWear=FMath::Max(Patch(179,10,168,105),Patch(317,29,176,162));
            const double Feet=FMath::Max(Patch(237,-156,77,94),Patch(312,191,124,95));
            const double Door=Patch(523,-97,91,98);
            const double Fine=FMath::PerlinNoise2D(P/32.)*.34+FMath::PerlinNoise2D(P/91.)*.29;
            V=FMath::Max(Track*(1.-FMath::SmoothStep(1170.,1590.,X)),EdgeWear*.93);
            V=FMath::Max(V,FMath::Max(.79*Feet,Door*.64));
            V=FMath::Max(V,Patch(46,0,107,99));
            const double Scuffs=FMath::PerlinNoise2D(P/19.)*.28+FMath::PerlinNoise2D(P/43.)*.26;
            V=FMath::Max(.81*Rim,FMath::Clamp(V+(Fine+Scuffs)*FMath::Min(1.,V*2.),0.,1.));
            Sand=.08+.065*FMath::PerlinNoise2D(P/141.);
            Type=.24+.15*FMath::PerlinNoise2D(P/79.);
        }
        if(Id==9 || Id==4 || Id==17) V*=.74+.24*FMath::PerlinNoise2D(P/81.);
        if(Id==19) V=FMath::Max(V,Patch(261,-543,154,236));
        if(Id==8 || Id==13)
        {
            const double Scarp=Id==8?Patch(646,-613,326,676):Patch(312,632,341,519);
            Type=FMath::Lerp(Type,Id==8?1.:.84,Scarp);
            V=FMath::Max(V,Scarp);
        }
        if(Id==11)
        {
            Sand=1.-FMath::SmoothStep(241.,444.,D+Jitter);
            V=FMath::Max(V,Patch(36,55,292,728));
        }
        if(Id==18) Sand=.27;
        const double Fade=FMath::SmoothStep(-40.,-1.,D)*(1.-FMath::SmoothStep(1100.,1330.,FMath::Abs(Y)));
        const double Wet=1.-FMath::SmoothStep(7.,(Id==3 || Id==5)?227.:109.,D+Jitter*.78);
        return FLinearColor(V*Fade,Wet,Sand,Type);
    }

    void FBank::Install(const FJoinery& Mesh,const TCHAR* Asset,bool bFloor) const
    {
        if(Mesh.Indices.IsEmpty()) return;
        UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,Asset);
        if(!ensureMsgf(Mat,TEXT("Missing shore material %s"),Asset)) return;
        auto* Part=NewObject<UProceduralMeshComponent>(Owner);
        Part->SetupAttachment(Owner->GetRootComponent());
        Part->SetWorldLocationAndRotation(FVector(Spot.Location,0),FRotator(0,Yaw,0));
        Part->SetCastShadow(!bFloor);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCullDistance(bFloor?8500:13200);
        Mesh.Install(Part,Mat);
        Owner->AddInstanceComponent(Part);
        Part->RegisterComponent();
    }

    void FBank::Soil()
    {
        FJoinery Mesh;
        const int Step=Id==1?10:20;
        const int Cols=2720/Step+1;
        for(int I=-840/Step;I<=1600/Step;++I)
        for(int J=0;J<Cols;++J)
        {
            const double X=I*Step, Y=(J-Cols/2)*Step;
            FVector A=Ground(X,Y,1.48);
            FLinearColor W=Wear(X,Y);
            // The height grid is bilinear but the landscape has split triangles.
            // At a steep lip, follow the actual dry surface to avoid exposed seams.
            if(W.R>.025 && X-Shore(Y)<224 && LakeMap::HasBakedGround())
            {
                const FVector World(Map(X,Y),A.Z);
                TArray<FHitResult> Hits;
                Owner->GetWorld()->LineTraceMultiByObjectType(Hits,World+FVector(0,0,90),World-FVector(0,0,90),
                    FCollisionObjectQueryParams(ECC_WorldStatic));
                for(const FHitResult& Hit : Hits)
                    if(Hit.GetActor() && Hit.GetActor()->IsA<ALandscapeProxy>())
                    {
                        A.Z=Hit.ImpactPoint.Z+1.48;
                        break;
                    }
            }
            if(A.Z<Water-8 || (W.R>.05 && X>680 && (Id==1 || Id==11 || Id==14 || Id>=16) && LakeMap::VillagePaved(Map(X,Y),0))) W.R=0;
            Mesh.Points.Add(A);
            Mesh.Stain.Add(W);
            Mesh.UV.Emplace(X/182.,Y/182.);
            const FVector DX=Ground(X+10,Y)-Ground(X-10,Y), DY=Ground(X,Y+10)-Ground(X,Y-10);
            Mesh.Normals.Add((DX^DY).GetSafeNormal());
            Mesh.Tangents.Emplace(DX.GetSafeNormal(),false);
            if(I==-840/Step || J==0) continue;
            const int K=Mesh.Points.Num()-Cols-2;
            if(W.R>.1 || Mesh.Stain[K].R>.1 || Mesh.Stain[K+1].R>.1 || Mesh.Stain[K+Cols].R>.1)
                Mesh.Indices.Append({K,K+1,K+Cols,K+1,K+Cols+1,K+Cols});
        }
        // Most of the rectangular grid lies outside the painted area. Keep only
        // vertices referenced by a visible triangle in the permanent mesh.
        TArray<int32> Remap;
        Remap.Init(INDEX_NONE,Mesh.Points.Num());
        FJoinery Compact;
        for(int32 K : Mesh.Indices)
        {
            if(Remap[K]==INDEX_NONE)
            {
                Remap[K]=Compact.Points.Add(Mesh.Points[K]);
                Compact.Normals.Add(Mesh.Normals[K]);
                Compact.UV.Add(Mesh.UV[K]);
                Compact.Stain.Add(Mesh.Stain[K]);
                Compact.Tangents.Add(Mesh.Tangents[K]);
            }
            Compact.Indices.Add(Remap[K]);
        }
        Install(Compact,Id==1 ? TEXT("/Game/Plants/Banks/M_CampSoil.M_CampSoil")
                              : TEXT("/Game/Plants/Banks/M_BankSoil.M_BankSoil"),true);
    }

    void FBank::Add(const TCHAR* Asset,FVector P,FVector Size,double Angle,double Roll,double Pitch)
    {
        Groups.FindOrAdd(Asset).Emplace(FRotator(Pitch,Yaw+Angle,Roll),FVector(Map(P.X,P.Y),P.Z),Size);
    }

    void FBank::Herb(const TCHAR* Kind,FVector P,double Spread,double Height)
    {
        Add(*FString::Printf(TEXT("Plants/Shore/SM_%s"),Kind),P,FVector(Spread,Spread,Spread*Height),R.FRandRange(-180,180));
    }

    void PlantCamp(FBank& Bank);

    void FBank::Plants()
    {
        if(Id==1)
        {
            PlantCamp(*this);
            return;
        }
        const bool Village=Id==11 || Id==14 || Id>=16;
        auto Open=[&](double X,double Y)
        {
            if(!Village || X<320) return true;
            const FVector2D P=Map(X,Y);
            return !LakeMap::VillagePaved(P,20) && !LakeMap::VillageYard(P,12);
        };
        // Low continuous understorey, taller drifts in the lee of the trees.
        for(int N=0;N<3560;++N)
        {
            const double X=R.FRandRange(-425,1840), Y=R.FRandRange(-1510,1510);
            if(X<Shore(Y)+3) continue;
            const double Cover=1.-FMath::SmoothStep(.024,.53,(double)Wear(X,Y).R);
            if(Cover<.08 || !Open(X,Y)) continue;
            const FVector P=Ground(X,Y,-2.3);
            if(P.Z<Water-2) continue;
            const FVector2D Q=Map(X,Y);
            const double Fold=FMath::PerlinNoise2D(Q/262.)+.47*FMath::PerlinNoise2D(Q/89.);
            const double OpenStrip=FMath::SmoothStep(145.,442.,FMath::Abs(Y-Trail(X))+Fold*65);
            const double Height=Plan.Height*(.41+.59*OpenStrip)*FMath::Clamp(.89+Fold*.78,.46,1.27);
            const double Scale=R.FRandRange(.91,1.49)*(.48+.56*Cover);
            const double Pick=R.FRand();
            if(Cover<.39 || OpenStrip<.06) Herb(Pick<.38?TEXT("WhiteClover"):TEXT("Grass_Low"),P,Scale,.61);
            else if(R.FRand()<Plan.Ferns && Fold>-.25) Herb(TEXT("BankFern"),P,Scale*1.24,1.16);
            else if(Pick<.49) Herb(TEXT("PierTuft"),P,Scale,Height);
            else if(Pick<.7) Herb(Fold<-.09?TEXT("VillageFescue"):TEXT("VillageTimothy"),P,Scale,Height*1.1);
            else if(Pick<.86) Herb(Fold>.01?TEXT("Grass_A"):TEXT("Grass_B"),P,Scale,Height);
            else Herb(Pick<.94?TEXT("WhiteClover"):TEXT("Yarrow"),P,Scale,.76+Height*.36);
        }
        // Patches of a single species read from across the water. Vary their height
        // independently of the surrounding grasses so flower heads clear the blades.
        for(int N=0;N<34;++N)
        {
            const double Y=R.FRandRange(273,1200)*(N%2?1.:-1.);
            const double X=Shore(Y)+R.FRandRange(55,950);
            const bool Leaf=(Id==3 || Id==14 || Id==19) && N%3==1;
            const TCHAR* Flower=Id==17 && Y>0?TEXT("VillageCornflower"):
                (Id==9 || Id==12)?TEXT("VillageButtercup"):N%3?TEXT("VillageDaisy"):TEXT("Yarrow");
            for(int K=0;K<(Id==17?14:7);++K)
            {
                const double U=X+R.FRandRange(-132,132), V=Y+R.FRandRange(-116,116);
                if(U<Shore(V)+12 || Wear(U,V).R>.18 || !Open(U,V)) continue;
                const FVector P=Ground(U,V,-2);
                if(Leaf) Herb(K%2?TEXT("Dock"):TEXT("Nettle"),P,R.FRandRange(1.38,2.14),1.46);
                else if(Plan.Ferns>.22 && K<11) Herb(TEXT("BankFern"),P,R.FRandRange(1.15,1.97),1.1);
                else Herb(Flower,P,R.FRandRange(.64,1.04),Id==17?1.69:1.07);
            }
        }
        // Interrupted low banks of clover, dock and sedge bind the trail into
        // the meadow without putting waist-high plants in the angler's sightline.
        for(int Sign : {-1,1})
        {
            const double Density=Sign<0?Plan.RushLeft:Plan.RushRight;
            const double Start=(Id==15?263.:Id==11?603.:Id==17?470.:Id==3||Id==16?590.:482.)+R.FRandRange(-40,40);
            for(int N=0;N<10;++N)
            {
                const double Y0=Sign*(Start+N*85), X0=R.FRandRange(-95,69);
                const double H=R.FRandRange(.63,.95)*Density*(Id==15?1.:.82);
                for(int J=0;J<30;++J)
                {
                    const double Y=Y0+R.FRandRange(-89,89), D=X0+R.FRandRange(-94,117);
                    const FVector P=Ground(Shore(Y)+D,Y,-4);
                    if(P.Z<Water-81 || FMath::Abs(Y)<242 || (D>0 && Wear(P.X,Y).R>.54)) continue;
                    const double S=R.FRandRange(.72,1.34);
                    const bool Tall=H>.38 && J<16 && D<56;
                    if(Tall) Herb(J<6?TEXT("Bulrush"):J%2?TEXT("Reed_A"):TEXT("Reed_B"),P,S,.91*H);
                    else if(J<25) Herb(J%2?TEXT("Sedge_A"):TEXT("Sedge_B"),P,S,.51+.67*H);
                    else if(H>.42 && D>0) Herb((Id==15 || Id==16 || Id==19 || Id==6)?TEXT("PierLoosestrife"):TEXT("PierIris"),P,S,H*1.21);
                }
            }
            for(int N=0;N<97;++N)
            {
                const double Y=Sign*R.FRandRange(16,780);
                const double X=Shore(Y)+R.FRandRange(-27,171);
                const double S=R.FRandRange(.19,.95)*(Id==4 || Id==18?1.52:.78);
                Add(N%3?TEXT("Bottom/SM_Pebble_Round"):TEXT("Bottom/SM_Pebble_Asymmetric"),
                    Ground(X,Y,1.45-S*3.8),FVector(S*1.35,S,.81*S),R.FRandRange(0,360),R.FRandRange(-19,19));
            }
            for(int J=0;J<131;++J)
            {
                const double Y=Sign*R.FRandRange(164,717);
                const double X=Shore(Y)+R.FRandRange(8,278);
                const double H=FMath::SmoothStep(172.,438.,FMath::Abs(Y));
                if(Wear(X,Y).R>.48+R.FRandRange(-.2,.26) || (Id==11 && FMath::Abs(Y)<490.)) continue;
                const FVector P=Ground(X,Y,-2.2);
                const double Scale=R.FRandRange(.58,1.08);
                if(J%5==0 && H>.36 && (Id==3 || Id==14 || Id==19))
                    Herb(TEXT("Dock"),P,Scale*1.93,1.66);
                else if(J%4==0 && Plan.Ferns>.15) Herb(TEXT("BankFern"),P,Scale*(1.+H),1.06);
                else if(J%4==1) Herb(TEXT("Sedge_B"),P,Scale,.29+.63*H);
                else Herb(J%3?TEXT("WhiteClover"):TEXT("Grass_Low"),P,Scale,.47+.8*H);
            }
            if(Id==17 || Id==6 || Id==12 || (Id==7 && Sign<0))
                for(int J=0;J<46;++J)
                {
                    const double Y=Sign*R.FRandRange(269,817);
                    const double X=Shore(Y)+R.FRandRange(246,617);
                    if(Wear(X,Y).R>.28 || !Open(X,Y)) continue;
                    Herb(Id==17 && Sign>0?TEXT("VillageCornflower"):J%4?TEXT("VillageDaisy"):TEXT("PierMeadowsweet"),
                        Ground(X,Y,-3),J%4?1.07:R.FRandRange(.48,.64),J%4?1.69:1.23);
                }
            if(Id==5 || Id==6 || Id==8 || Id==9 || Id==13) continue;
            const double Y0=Sign*R.FRandRange(805,1110);
            for(int N=0;N<17;++N)
            {
                const double Y=Y0+R.FRandRange(-225,225), X=Shore(Y)-R.FRandRange(156,545);
                const FVector2D P=Map(X,Y);
                const double Depth=LakeMap::Depth(P.X,P.Y);
                if(Depth>17 && Depth<158 && LakeMap::LilyAllowed(P))
                    Herb(N%5?TEXT("LilyPads"):TEXT("LilyWhite"),FVector(X,Y,Water+.63+N*.026),R.FRandRange(.77,1.31));
            }
        }
    }

    void FBank::Trees()
    {
        auto Tree=[&](const TCHAR* Species,double X,double Y,double Scale,double Angle,double Lean=0.,double Wide=1.)
        {
            const double U=FMath::Max(X,Shore(Y)+27);
            const FVector P=Ground(U,Y,-6);
            const FString Path=FString(Species).Contains(TEXT("/"))?FString(Species):FString(TEXT("Plants/PV/SM_PV_"))+Species;
            Add(*Path,P,FVector(Wide*Scale,Wide*Scale,Scale),Angle,Lean);
        };
        auto Shrub=[&](double X,double Y,double Size)
        {
            if(FMath::Abs(Trail(X)-Y)>Size*245+149 && !LakeMap::VillagePaved(Map(X,Y),57))
                Tree(R.FRand()>.51?TEXT("Shrub_A"):TEXT("Shrub_B"),X,Y,Size,R.FRandRange(-180,180),0.,1.27);
        };
        // Silhouettes are authored; the grove behind each of them can vary independently.
        switch(Id)
        {
        case 1:
            Tree(TEXT("Alder_A"),609,-482,.45,42,0.,.79);
            Shrub(825,1052,.40); break;
        case 3:
            Add(TEXT("Plants/PV/SM_PV_Alder_A"),Ground(Shore(488)+72,539,165),FVector(.94),0,19);
            Add(TEXT("Plants/PV/SM_PV_Alder_A"),Ground(Shore(488)+84,426,193),FVector(.87),178,16);
            Tree(TEXT("Alder_A"),378,-712,.81,91);
            Tree(TEXT("Alder_A"),587,-564,.93,153,-9); break;
        case 4:
            Tree(TEXT("Birch_B"),1054,168,.78,21);
            Tree(TEXT("Birch_A"),1133,282,.69,156);
            Tree(TEXT("Alder_A"),266,915,.68,72);
            Shrub(420,-870,.72); Shrub(798,705,.34); break;
        case 5:
            Tree(TEXT("Spruce_B"),1279,43,1.14,44);
            Tree(TEXT("Spruce_A"),759,-1158,1.15,31);
            Tree(TEXT("Spruce_B"),661,1117,.94,95);
            Tree(TEXT("Spruce_B"),178,979,1.07,143);
            Tree(TEXT("Spruce_A"),523,-832,.93,21);
            Tree(TEXT("Spruce_B"),719,-409,.74,85);
            Tree(TEXT("Spruce_B"),961,1089,.94,64); break;
        case 6:
            Tree(TEXT("Birch_B"),435,-877,.93,0,-16);
            Tree(TEXT("Birch_A"),412,-835,.89,14,-6);
            Tree(TEXT("Birch_B"),480,-808,.86,8,4);
            Tree(TEXT("Birch_A"),388,948,.92,23);
            Tree(TEXT("Birch_B"),452,1016,.79,-29,8); break;
        case 7:
            Tree(TEXT("Pine_B"),724,12,.68,56);
            Tree(TEXT("Birch_A"),399,-902,.83,154);
            Tree(TEXT("Birch_A"),1039,1298,.9,67); break;
        case 8:
            Tree(TEXT("Pine_A"),1000,-1016,.89,168);
            Tree(TEXT("Pine_B"),1058,-682,.83,212);
            Tree(TEXT("Birch_A"),657,833,.73,65); break;
        case 9:
            Tree(TEXT("Birch_A"),412,-523,.64,6,-27,.71);
            Shrub(1475,-881,.47); break;
        case 10:
            Tree(TEXT("Spruce_A"),519,-1014,1.03,83);
            Tree(TEXT("Spruce_B"),365,-799,.31,117);
            Tree(TEXT("Spruce_B"),470,-773,.17,48);
            Tree(TEXT("Spruce_B"),860,148,.81,5);
            Tree(TEXT("Birch_A"),882,918,.91,35); break;
        case 11:
            Shrub(639,-965,.33); Shrub(1016,1187,.27); break;
        case 12:
            // Broad crown supported by the fork modelled on the bank.
            Add(TEXT("Plants/PV/SM_PV_Alder_A"),Ground(706,966,256),FVector(1.37,1.37,.93),18,17);
            Add(TEXT("Plants/PV/SM_PV_Alder_A"),Ground(609,735,249),FVector(1.22,1.22,.79),183,22);
            Tree(TEXT("Birch_A"),1482,-1322,.78,85);
            Shrub(1033,1341,.38); break;
        case 13:
            Tree(TEXT("Pine_A"),383,568,1.1,78,0,1.24);
            Tree(TEXT("Pine_B"),702,1138,1.17,42,4,1.24);
            Tree(TEXT("Pine_B"),1132,-192,.9,112); break;
        case 14:
            Tree(TEXT("Alder_A"),642,-1370,.65,115);
            Shrub(298,-1026,.64); Shrub(941,1121,.62); Shrub(712,697,.31); break;
        case 15:
            Tree(TEXT("Alder_A"),819,-848,.68,246);
            Tree(TEXT("Alder_A"),843,1279,.81,155);
            Shrub(724,-321,.55); Shrub(591,869,.41); break;
        case 16:
            Tree(TEXT("Plants/PV/Willow/SM_BankWillow"),Shore(-699)+60,-699,.96,65,-12);
            Shrub(600,696,.38); Shrub(848,874,.26); break;
        case 17:
            Shrub(603,1039,.19); Shrub(834,-943,.18); break;
        case 18:
            Tree(TEXT("Birch_B"),305,-907,.62,183,-16);
            Shrub(414,-1210,.57); Shrub(451,872,.32); break;
        case 19:
            Shrub(293,-996,.55); Shrub(766,-1040,.76); Shrub(896,927,.26); break;
        }
        if(Id==3 || Id==5 || Id==6 || Id==7 || Id==8 || Id==10 || Id==13 || Id==15)
        {
            const int Count=Id==6?31:Id==5?22:Id==13?19:10;
            for(int J=0;J<Count;++J)
            {
                const double X=R.FRandRange(1140,2410), Y=R.FRandRange(-1750,1750);
                if(FMath::Abs(Y-Trail(X))<266) continue;
                const TCHAR* Kind=Id==6?(J%2?TEXT("Birch_A"):TEXT("Birch_B")):
                    (Id==5 || Id==10)?(J%2?TEXT("Spruce_B"):TEXT("Spruce_A")):
                    (Id==8 || Id==13)?(J%2?TEXT("Pine_A"):TEXT("Pine_B")):
                    J%3?TEXT("Alder_A"):TEXT("Birch_A");
                Tree(Kind,X,Y,R.FRandRange(.64,1.04),R.FRandRange(0,360),R.FRandRange(-7,7));
            }
            for(int J=0; J<(Id==6 || Id==8 || Id==13?5:22); ++J)
                Shrub(R.FRandRange(538,1665),R.FRandRange(-1490,1490),R.FRandRange(.21,.56));
        }
    }

    // Player-only footprints for the substantial landmarks. Use the same layout on
    // server and client, without changing any trace used to place a float or read depth.
    struct FFootprint
    {
        int32 Site;
        double X,Y;
        FVector Extent;
        double Angle=0;
        bool bFromShore=false;
    };
    static const FFootprint Landmarks[]=
    {
        {1,642,-218,{109,93,67},-42}, {1,341,440,{27,48,40},-56}, {1,267,-253,{19,74,24},8},
        {1,576,226,{16,60,18},9}, {1,298,323,{14,14,24}}, {1,609,-482,{12,12,139}},
        {3,65,488,{39,43,179},0,true}, {3,378,-712,{16,16,125}},
        {4,266,915,{17,17,147}}, {5,88,-678,{47,48,86},0,true}, {5,178,979,{21,21,153}},
        {6,435,-843,{34,52,166}}, {6,388,948,{19,19,149}},
        {7,724,12,{18,18,145}}, {7,399,-902,{16,16,145}},
        {8,628,-695,{62,387,38}}, {9,412,-523,{12,12,140}},
        {10,519,-1014,{29,29,154}}, {10,860,148,{22,22,148}},
        {12,651,853,{45,45,165}}, {13,383,568,{37,37,152}}, {13,702,1138,{30,30,143}},
        {13,67,941,{69,83,29},0,true}, {14,91,767,{51,68,72},0,true},
        {15,819,-848,{14,14,137}}, {16,60,-699,{39,48,110},0,true},
        {18,66,-643,{67,76,43},0,true}, {18,312,-748,{91,127,25}},
        {19,262,-542,{217,64,38},67}
    };

    void Dress(AActor* Owner)
    {
        const bool bRender=Owner->GetNetMode()!=NM_DedicatedServer && FApp::CanEverRender();
        FPlantings Groups;
        int Sites=0, Total=0;
        for(const LakeMap::FSpot& Spot : LakeMap::Spots())
        {
            const FLayout* Plan=Algo::FindByPredicate(Plans,[&](const FLayout& P){ return FCString::Strcmp(P.Name,Spot.Name)==0; });
            if(!Plan || Plan==Plans+1) continue;
            FBank Bank(Owner,Spot,*Plan,Groups,static_cast<int32>(Plan-Plans)+1);
            for(const FFootprint& Item : Landmarks)
            {
                if(Item.Site!=Bank.Id) continue;
                const double X=Item.X+(Item.bFromShore?Bank.Shore(Item.Y):0.);
                const FVector2D P=Bank.Map(X,Item.Y);
                auto* Box=NewObject<UBoxComponent>(Owner);
                Box->SetupAttachment(Owner->GetRootComponent());
                Box->InitBoxExtent(Item.Extent);
                Box->SetWorldLocationAndRotation(FVector(P,Bank.Ground(X,Item.Y).Z+Item.Extent.Z-2),
                    FRotator(0,Bank.Yaw+Item.Angle,0));
                Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Box->SetCollisionResponseToAllChannels(ECR_Ignore);
                Box->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
                Box->SetGenerateOverlapEvents(false);
                Box->SetCanEverAffectNavigation(false);
                Owner->AddInstanceComponent(Box);
                Box->RegisterComponent();
            }
            if(Bank.Id==1)
            {
                // A continuous walkable plane avoids catching the capsule on plank gaps.
                UBoxComponent* Deck=NewObject<UBoxComponent>(Owner);
                Deck->SetupAttachment(Owner->GetRootComponent());
                Deck->InitBoxExtent(FVector(44.5,64.,4.));
                Deck->SetWorldLocationAndRotation(FVector(Bank.Map(CampLanding,0),Water+10.),
                    FRotator(4.5,Bank.Yaw,0));
                Deck->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Deck->SetCollisionResponseToAllChannels(ECR_Ignore);
                Deck->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
                Deck->SetGenerateOverlapEvents(false);
                Deck->SetCanEverAffectNavigation(false);
                Owner->AddInstanceComponent(Deck);
                Deck->RegisterComponent();
            }
            if(!bRender) continue;
            Bank.Soil();
            Bank.Plants();
            Bank.Trees();
            Bank.Props();
            ++Sites;
        }
        if(!bRender) return;
        for(auto& Pair : Groups)
        {
            const FString Path=TEXT("/Game/")+Pair.Key+TEXT(".")+FPaths::GetCleanFilename(Pair.Key);
            UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!ensureMsgf(Mesh,TEXT("Missing shore asset %s"),*Path)) continue;
            // The solitary willow uses the same non-instanced wind material as the camp tree.
            if(Pair.Key.EndsWith(TEXT("SM_BankWillow")))
            {
                auto* Willow=NewObject<UStaticMeshComponent>(Owner);
                Willow->SetupAttachment(Owner->GetRootComponent());
                Willow->SetStaticMesh(Mesh);
                Willow->SetWorldTransform(Pair.Value[0]);
                Willow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Owner->AddInstanceComponent(Willow);
                Willow->RegisterComponent();
                ++Total;
                continue;
            }
            const bool Tall=Pair.Key.Contains(TEXT("/PV/")) || Pair.Key.Contains(TEXT("/Trees/")) ||
                Pair.Key.Contains(TEXT("/Banks/")) || Pair.Key.Contains(TEXT("/Lakeside/"));
            const bool Shade=Tall || Pair.Key.EndsWith(TEXT("Bulrush")) || Pair.Key.EndsWith(TEXT("PierIris"));
            auto* C=NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
            C->SetupAttachment(Owner->GetRootComponent());
            C->SetStaticMesh(Mesh);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(Shade);
            C->SetVisibleInRayTracing(Tall);
            C->bAffectDistanceFieldLighting=false;
            C->bAffectDynamicIndirectLighting=false;
            C->SetCullDistances(Tall?15000:4800,Tall?23200:7200);
            Owner->AddInstanceComponent(C);
            C->RegisterComponent();
            C->AddInstances(Pair.Value,false,true);
            Total+=Pair.Value.Num();
        }
        UE_LOG(LogTemp,Display,TEXT("QUIET_LAKE_BANKS %d sites, %d instances, %d groups"),Sites,Total,Groups.Num());
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeBankDressingTest,"QuietLake.World.BankDressing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeBankDressingTest::RunTest(const FString& Parameters)
{
    using namespace LakeBanks;
    FPlantings Groups;
    TSet<int32> Seen;
    for(const auto& Spot : LakeMap::Spots())
    {
        const FLayout* Layout=Algo::FindByPredicate(Plans,[&](const FLayout& P){return FCString::Strcmp(P.Name,Spot.Name)==0;});
        if(!TestNotNull(Spot.Name,Layout) || Layout==Plans+1) continue;
        const int32 Index=static_cast<int32>(Layout-Plans)+1;
        Seen.Add(Index);
        FBank Bank(nullptr,Spot,*Layout,Groups,Index);
        TestTrue(FString::Printf(TEXT("%s: open landing"),Spot.Name),Bank.Wear(140,0).R>.5f);
        for(const FFootprint& Item : Landmarks)
        {
            if(Item.Site!=Index) continue;
            const FVector2D C(Item.X+(Item.bFromShore?Bank.Shore(Item.Y):0.),Item.Y);
            for(double X=0;X<=270;X+=30)
            {
                const FVector2D Local=(FVector2D(X,0)-C).GetRotated(-Item.Angle);
                const double Distance=FVector2D(FMath::Max(0.,FMath::Abs(Local.X)-Item.Extent.X),
                    FMath::Max(0.,FMath::Abs(Local.Y)-Item.Extent.Y)).Size();
                TestTrue(FString::Printf(TEXT("%s: unobstructed stance"),Spot.Name),Distance>=151.);
            }
        }
    }
    TestEqual(TEXT("All sites except the pier have a distinct bank layout"),Seen.Num(),18);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLakeCampLayoutTest,"QuietLake.World.CampLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLakeCampLayoutTest::RunTest(const FString& Parameters)
{
    using namespace LakeBanks;
    FPlantings Groups;
    const FBank Bank(nullptr,LakeMap::Spots()[0],Plans[0],Groups,1);
    TestEqual(TEXT("Eight arrival positions"),int32(UE_ARRAY_COUNT(CampStarts)),8);
    for (int32 I=0; I<int32(UE_ARRAY_COUNT(CampStarts)); ++I)
    {
        const FVector2D P=CampStarts[I];
        TestTrue(TEXT("Player starts on dry ground"),Bank.Ground(P.X,P.Y).Z>Water+15.);
        TestTrue(TEXT("Clear of hearth"),FVector2D::Distance(P,CampFire)>100.);
        for (int32 J=0; J<I; ++J)
            TestTrue(TEXT("No spawn capsule overlap"),FVector2D::Distance(P,CampStarts[J])>90.);
        for (const FFootprint& Obstacle : Landmarks)
        {
            if (Obstacle.Site!=1) continue;
            const FVector2D V=(P-FVector2D(Obstacle.X,Obstacle.Y)).GetRotated(-Obstacle.Angle);
            const double Clearance=FVector2D(FMath::Max(0.,FMath::Abs(V.X)-Obstacle.Extent.X),
                FMath::Max(0.,FMath::Abs(V.Y)-Obstacle.Extent.Y)).Size();
            TestTrue(FString::Printf(TEXT("Camp arrival %d clear of furniture"),I),Clearance>50.);
        }
    }
    const double Stand=Bank.Ground(140,0).Z-Water;
    const FVector2D Feet=LakeMap::StartSpot();
    TestTrue(TEXT("Fishing stance stays on dry land"),LakeMap::Ground(Feet.X,Feet.Y)>Water+10.);
    TestTrue(TEXT("Low shelf for the landing"),Stand>18. && Stand<31.);
    TestTrue(TEXT("Deck meets the footpath"),FMath::Abs(Bank.Ground(CampLanding+45.,0).Z-Water-18.)<6.);
    TestTrue(TEXT("Path continues next to tent"),Bank.Wear(605,Bank.Trail(605)).R>.55f);
    TestTrue(TEXT("Grassy bench verge"),Bank.Wear(323,-291).R<.25f);
    return true;
}
#endif
