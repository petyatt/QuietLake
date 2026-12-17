#include "LakeBankLayout.h"

namespace LakeBanks
{
    // Rounded cobbles share one section. Tilt and flatten each independently,
    // sampling the bank before burial. Moss gathers on the damp upper surfaces.
    void Cobble(FBank& B,FRandomStream& R,double X,double Y,double Radius,double Moss)
    {
        FJoinery& M=B.Stone;
        const bool Large=Radius>15;
        const int32 Sides=Large?14:7, Rows=Large?7:4;
        const double Rise=Radius*R.FRandRange(.46,.78);
        const FVector Scale(Radius,Radius*R.FRandRange(.61,.96),Rise);
        const FVector Centre=B.Ground(X,Y,(Large?0.:1.3)-Rise*R.FRandRange(.04,.21));
        const FQuat Rotation=FRotator(R.FRandRange(-7,12),R.FRandRange(0,360),R.FRandRange(-12,12)).Quaternion();
        const double Phase=R.FRandRange(0.,6.28);
        const float Light=R.FRandRange(.39,.83);
        FLinearColor Hue=FMath::Lerp(FLinearColor(.63f,.77f,.86f),FLinearColor(.95f,.77f,.59f),R.FRand())*Light;
        const double Tiling=FMath::Clamp(Radius/37.,.18,1.4);
        for(int32 I=0;I<=Rows;++I)
        {
            const double Latitude=FMath::Lerp(-1.23,PI*.5,double(I)/Rows);
            const double Width=FMath::Cos(Latitude), H=FMath::Sin(Latitude);
            const int32 Start=M.Points.Num();
            for(int32 J=0;J<=Sides;++J)
            {
                const double A=J*2.*PI/Sides,C=FMath::Cos(A),S=FMath::Sin(A);
                const double Bulge=1.+.145*FMath::Sin(3*A+Phase+Latitude)+.052*FMath::Cos(5*A-Phase);
                const FVector Local(Width*C*Bulge+.1*H,Width*S*Bulge,H+.09*Width*FMath::Sin(A*2+Phase));
                const FVector N=Rotation.RotateVector((FVector(Width*C,Width*S,H)/Scale).GetSafeNormal());
                const FVector P=Centre+Rotation.RotateVector(Scale*Local);
                M.Points.Add(P);
                M.Normals.Add(N);
                M.Tangents.Emplace(FVector::VectorPlaneProject(Rotation.RotateVector(FVector(-S,C,0)),N).GetSafeNormal(),false);
                M.UV.Emplace(Phase+Tiling*J/Sides,.34*Phase+Tiling*.51*I/Rows);
                Hue.A=Moss*FMath::SmoothStep(-.09,.71,N.Z)*FMath::SmoothStep(Water-1.,Water+9.,P.Z)
                      *FMath::Clamp(.72+.93*FMath::PerlinNoise2D(FVector2D(P)/22.),0.,1.);
                M.Stain.Add(Hue);
                if(I && J)
                {
                    const int32 K=Start+J-Sides-2;
                    M.Indices.Append({K,Start+J-1,K+1});
                    if(I<Rows) M.Indices.Append({K+1,Start+J-1,Start+J});
                }
            }
        }
    }

    // Fan the outer fronds over the boulders. Thin paired leaflets are offset
    // along the stalk, leaving the water visible between their tips.
    void Fern(FJoinery& Leaves,FRandomStream& R,const FVector& Base,double Size)
    {
        const FVector Up=FVector::UpVector;
        for(int I=0;I<10;++I)
        {
            const double A=I*2.4+R.FRandRange(-.24,.24);
            const FVector D(FMath::Cos(A),FMath::Sin(A),0.),Side=Up^D;
            const double Length=Size*R.FRandRange(.71,1.17);
            const double Reach=R.FRandRange(.46,1.02);
            const double Height=1.1-Reach*.86;
            const FLinearColor Green=FLinearColor(.153f,.238f,.023f)*R.FRandRange(.64,1.12);
            auto Stem=[&](double T)
            {
                return Base+(D*(T*Reach)+Up*(Height*T+1.33*T*(1.-T)))*Length;
            };
            for(int J=0;J<16;++J)
            {
                const double T=J/16.;
                const FVector P=Stem(T),Q=Stem(T+.0625), Rib=Side*(.29-.21*T);
                Leaves.Face(P-Rib,Q-Rib,Q+Rib,P+Rib,Green*.63f);
                if(J<3) continue;
                for(double S:{-1.,1.})
                {
                    const FVector Root=Stem(T+(S+1)*.012);
                    const FVector Leaf=(Side*S*R.FRandRange(.86,1.05)+D*(.17+.67*T)+Up*(.36-.59*T))*
                        (Length*.146*FMath::Sin(T*PI)*R.FRandRange(.91,1.07));
                    const FVector Span=(Q-P)*.36;
                    const FVector Inner=Root+Leaf*.31+Up*.59,Outer=Root+Leaf*.71+Up*.56;
                    const FLinearColor Tint=Green*(.51+T*.59);
                    Leaves.Face(Root-Span*.29,Inner-Span,Inner+Span,Root+Span*.29,Tint);
                    Leaves.Face(Inner-Span,Outer-Span*.74,Outer+Span*.74,Inner+Span,Tint*1.07f);
                    Leaves.Face(Outer-Span*.74,Root+Leaf-Span*.07,Root+Leaf+Span*.07,Outer+Span*.74,Tint*1.2f);
                }
            }
        }
    }

    void DressShoreDetail(FBank& B)
    {
        FRandomStream R(82167+B.Id*625);
        FJoinery Leaves;
        const bool Village=B.Id==11 || B.Id==14 || B.Id>=16;
        auto Dry=[&](double X,double Y)
        {
            if(X<B.Shore(Y)+5 || B.Ground(X,Y).Z<Water+1) return false;
            if(X<410 && FMath::Abs(Y)<181) return false;
            if(FMath::Abs(Y-B.Trail(X))<B.Plan.Width+34 || B.Wear(X,Y).R>.48) return false;
            if(!Village || X<325) return true;
            const FVector2D P=B.Map(X,Y);
            return !LakeMap::VillagePaved(P,34) && !LakeMap::VillageYard(P,28);
        };
        // Elliptical colonies fade into neighbouring grasses. A planted tuft
        // is always placed against the sampled terrain, including on slopes.
        auto Drift=[&](const TCHAR* Species,double X,double Y,double Rx,double Ry,int Count,double Scale,double H)
        {
            for(int I=0;I<Count;++I)
            {
                const double A=R.FRandRange(-PI,PI), T=FMath::Sqrt(R.FRand());
                const double U=X+Rx*T*FMath::Cos(A),V=Y+Ry*T*FMath::Sin(A);
                if(!Dry(U,V)) continue;
                const double S=Scale*R.FRandRange(.78,1.21);
                B.Herb(Species,B.Ground(U,V,-2.1),S,H*(1.22-.31*T));
            }
        };
        auto Broad=[&](double X,double Y,int Count,bool Burdock=false)
        {
            for(int I=0;I<Count;++I)
            {
                const double U=X+R.FRandRange(-91,91), V=Y+R.FRandRange(-118,118);
                if(!Dry(U,V)) continue;
                const double S=R.FRandRange(.57,1.07);
                B.Add(Burdock ? TEXT("Plants/Banks/Alders/SM_Alders_Burdock") : TEXT("Plants/Banks/Alders/SM_Alders_Sedge"),
                    B.Ground(U,V,-3.),FVector(S,S,S*R.FRandRange(.72,1.08)),R.FRandRange(0,360));
            }
        };
        auto Fronds=[&](double X,double Y,double Size)
        {
            if(Dry(X,Y)) Fern(Leaves,R,B.Ground(X,Y,-1.),Size);
        };
        auto Pebbles=[&](double Y,double D,int Count,double Size,double Moss)
        {
            for(int I=0;I<Count;++I)
            {
                const double V=Y+R.FRandRange(-105,105),U=B.Shore(V)+D+R.FRandRange(-38,48);
                if(FMath::Abs(V)<211 && Size>9) continue;
                Cobble(B,R,U,V,Size*R.FRandRange(.22,.98),Moss);
            }
        };
        // Protect the line of the float even where the bank turns inward.
        auto Pads=[&](double Y,double D,int Count)
        {
            for(int I=0;I<Count;++I)
            {
                const double V=Y+R.FRandRange(-149,149),U=B.Shore(V)-D+R.FRandRange(-98,98);
                const FVector2D P=B.Map(U,V);
                const double Depth=LakeMap::Depth(P.X,P.Y);
                if(FMath::Abs(V)<412 || Depth<18 || Depth>158 || !LakeMap::LilyAllowed(P)) continue;
                B.Herb(I%6 ? TEXT("LilyPads") : TEXT("LilyWhite"),FVector(U,V,Water+.44+.027*I),R.FRandRange(.63,1.08));
            }
        };

        // Feather the worn path into the verge. Only ankle-high plants on
        // the shoulders of the path. Leave the centre and the boards bare.
        for(int I=0;I<670;++I)
        {
            const double X=R.FRandRange(31,1330);
            const double W=FMath::Lerp(B.Plan.Clearing,B.Plan.Width,FMath::SmoothStep(125.,479.,X));
            const double Y=B.Trail(X)+(I%2?1.:-1.)*W*R.FRandRange(.72,1.82);
            if(!Dry(X,Y)) continue;
            const double H=FMath::Lerp(.44,.91,FMath::SmoothStep(0.,.42,.5-B.Wear(X,Y).R));
            B.Herb(I%5?I%3?TEXT("Lawn_A"):TEXT("Lawn_B"):TEXT("WhiteClover"),
                B.Ground(X,Y,-1.6),R.FRandRange(.66,1.17),H);
        }
        switch(B.Id)
        {
        case 5: // A sheltered spruce pool. Leave the wet hollow under the snag visible.
            Broad(339,-439,6); Broad(214,477,7);
            Fronds(179,-486,81); Fronds(287,-563,110); Fronds(361,653,116);
            Fronds(133,452,89); Fronds(732,510,96);
            Drift(TEXT("BankFern"),526,-251,332,193,94,1.49,.96);
            Drift(TEXT("BankFern"),697,857,371,262,116,1.63,1.11);
            Cobble(B,R,191,728,116,.96); Cobble(B,R,113,613,64,.76);
            Pebbles(473,43,18,23,.81); Pebbles(-438,24,16,17,.86);
            break;
        case 6:
            Drift(TEXT("VillageDaisy"),289,-457,184,196,72,.78,1.27);
            Drift(TEXT("VillageCornflower"),727,-317,177,321,34,.63,1.21);
            Drift(TEXT("PierLoosestrife"),B.Shore(-752)+46,-752,38,69,16,.72,1.31);
            Drift(TEXT("VillageFescue"),683,821,467,281,133,1.27,.85);
            Broad(133,701,6); Pebbles(-518,33,21,29,.31); Pebbles(489,19,13,19,.43);
            break;
        case 7:
            for(double X:{355.,591.,788.,1077.})
            {
                const double Y=B.Trail(X);
                Drift(TEXT("BankFern"),X,Y-345,160,187,43,1.52,1.31);
                Drift(TEXT("BankFern"),X,Y+284,199,162,39,1.3,1.25);
                Fronds(X,Y-229,91); Fronds(X+86,Y+217,103);
                for(int I=0;I<10;++I)
                {
                    const double U=X+R.FRandRange(-121,123);
                    Cobble(B,R,U,B.Trail(U)+R.FRandRange(-87,92),R.FRandRange(3,9),.09);
                }
            }
            Broad(462,-216,5,true); Pebbles(211,30,31,8,.27); Pads(-1096,226,12);
            break;
        case 8:
            Drift(TEXT("VillageTimothy"),317,-726,138,424,142,1.17,.7);
            Drift(TEXT("Yarrow"),337,-1053,218,203,42,.86,1.1);
            Drift(TEXT("VillageFescue"),260,480,224,219,109,1.1,.92);
            Broad(141,603,8);
            break;
        case 9:
            for(int Sign:{-1,1})
            {
                Drift(TEXT("VillageTimothy"),573,Sign*686,537,511,262,1.26,1.13);
                Drift(TEXT("VillageButtercup"),322,Sign*470,245,266,111,.99,1.52);
                Drift(TEXT("VillageButtercup"),819,Sign*801,364,311,87,.89,1.35);
                Drift(TEXT("VillageClover"),240,Sign*327,209,179,66,1.12,.9);
            }
            break;
        case 10:
            Broad(611,-765,9); Broad(129,637,7);
            Fronds(385,-521,96); Fronds(551,-731,84); Fronds(431,379,92);
            Drift(TEXT("PierMeadowsweet"),351,666,206,261,52,.56,1.22);
            Drift(TEXT("BankFern"),695,-946,253,251,79,1.33,.95);
            for(int I=0;I<8;++I) Cobble(B,R,645+R.FRandRange(-67,212),383+R.FRandRange(-113,293),R.FRandRange(32,86),1.);
            Pads(1090,241,14);
            break;
        case 11:
            Drift(TEXT("Grass_Low"),306,-409,92,288,85,.85,.59);
            Drift(TEXT("WhiteClover"),374,289,211,331,99,.97,.79);
            Broad(138,764,4); Broad(92,-803,5);
            Pebbles(-249,52,18,8,.07); Pebbles(332,63,22,7,.04);
            Pads(699,561,12); Pads(-885,461,9);
            break;
        case 12:
            Drift(TEXT("VillageButtercup"),477,-789,461,373,117,1.03,1.51);
            Drift(TEXT("VillageDaisy"),332,-506,201,290,63,.81,1.46);
            Drift(TEXT("Lawn_B"),531,787,298,259,128,.79,.57);
            Pebbles(-492,31,13,23,.42); Broad(98,961,5); Pads(-1085,251,14);
            break;
        case 13:
            Drift(TEXT("VillageFescue"),328,-566,196,301,133,1.06,.71);
            Drift(TEXT("WhiteClover"),841,-498,277,191,65,1.13,.79);
            Pebbles(734,33,19,28,.42); Cobble(B,R,B.Shore(941)+69,941,121,.33);
            Cobble(B,R,B.Shore(781)+42,781,51,.52);
            break;
        case 14:
            Broad(198,-468,7,true); Broad(254,-758,6,true); Broad(142,652,7);
            Drift(TEXT("Nettle"),312,-676,203,214,81,1.35,1.21);
            Drift(TEXT("Sedge_A"),123,833,119,264,43,1.46,1.14);
            Cobble(B,R,B.Shore(767)+86,766,118,.71);
            Pebbles(664,41,14,23,.8); Pads(-1109,236,11);
            break;
        case 15:
            for(int Sign:{-1,1})
            {
                const double Y=Sign*537;
                Broad(B.Shore(Y)+86,Y,9); Broad(312,Y+Sign*221,7);
                Drift(TEXT("PierIris"),B.Shore(Y)+38,Y,66,118,17,.86,1.22);
                Drift(TEXT("PierLoosestrife"),123,Y+Sign*168,144,153,34,.88,1.34);
                Drift(TEXT("PierMeadowsweet"),467,Y,174,200,28,.61,1.06);
            }
            Pads(-638,230,12);
            break;
        case 16:
            Broad(211,-465,5); Broad(171,533,7);
            Drift(TEXT("PierLoosestrife"),159,592,128,147,23,.75,1.35);
            Drift(TEXT("PierLoosestrife"),231,-438,139,121,15,.8,1.28);
            Drift(TEXT("VillageTimothy"),555,765,448,369,214,1.14,1.04);
            Pads(-669,544,18); Pads(-892,672,12); Pads(826,512,15); Pads(671,275,9);
            break;
        case 17:
            for(int Sign:{-1,1})
            {
                for(int I=0;I<4;++I)
                {
                    const double X=336+211*I,Y=Sign*(549+148*FMath::Sin(I*2.12));
                    Drift(Sign<0?TEXT("VillageDaisy"):TEXT("VillageCornflower"),X,Y,209,284,62,.96,1.72);
                    Drift(TEXT("VillageTimothy"),X,Y+Sign*220,236,361,86,1.05,1.07);
                }
                Drift(TEXT("VillageClover"),250,Sign*322,176,164,53,1.13,1.06);
                Drift(TEXT("Yarrow"),452,Sign*901,301,248,56,1.03,1.22);
            }
            Pads(803,408,9);
            break;
        case 18:
            Drift(TEXT("VillageButtercup"),263,-591,184,145,37,.76,1.02);
            Drift(TEXT("VillageFescue"),581,-901,256,195,68,1.05,1.06);
            Broad(154,671,9);
            Pebbles(-575,26,31,26,.58); Pebbles(-821,-39,19,37,.54);
            Pebbles(304,51,26,9,.16); Pads(-1101,216,12);
            break;
        case 19:
            Broad(184,-374,4,true); Broad(221,-772,5,true); Broad(93,566,6);
            Drift(TEXT("Nettle"),340,-778,208,171,61,1.41,1.13);
            Drift(TEXT("Dandelion"),597,971,331,259,49,1.23,1.24);
            Drift(TEXT("PierLoosestrife"),129,641,102,152,33,.79,1.54);
            Drift(TEXT("VillageClover"),427,-196,183,189,69,1.08,.94);
            Pads(1100,244,10);
            break;
        }
        if(B.Owner) B.Install(Leaves,TEXT("/Game/Plants/Banks/M_AlderLeaves.M_AlderLeaves"));
    }
}
