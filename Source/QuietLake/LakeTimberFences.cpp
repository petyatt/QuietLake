#include "LakeVillageFences.h"
#include "LakeMap.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
    using namespace LakeVillageFences;

    FVector OnGrade(const FVector2D& P)
    {
        return FVector(P, LakeMap::Ground(P.X, P.Y));
    }

    // One render batch per run. The scan material reads grain UVs in UV0,
    // tint in UV1.rg / UV2.r and the iron nail tag in UV2.g.
    struct FTimberMesh
    {
        TArray<FVector> Positions, Normals;
        TArray<FVector2D> UV, RG, BT;
        TArray<FProcMeshTangent> Tangents;
        TArray<int32> Indices;

        void Vertex(FVector P, FVector N, FVector T, FVector2D Tex, FVector Tint, float Tile = 0)
        {
            Positions.Add(P);
            Normals.Add(N);
            Tangents.Emplace(T, false);
            UV.Add(Tex);
            RG.Emplace(Tint.X, Tint.Y);
            BT.Emplace(Tint.Z, Tile);
        }

        // Worn arrises, a dark foot and two independently cut corners at the head.
        // X and Y span the section. Texture U runs down the length of the timber.
        void Timber(const FVector& Base, const FVector& Tip, FVector X, double Width, double Depth,
            FVector Tint, FRandomStream& R, double Cut = 0, double Skew = 0, bool bRail = false)
        {
            const FVector Z = (Tip - Base).GetSafeNormal();
            const FVector Y = (Z ^ X).GetSafeNormal();
            X = Y ^ Z;
            const double W = Width / 2, D = Depth / 2, B = FMath::Min(0.55, Depth * .13);
            // Matching outline on both faces lets a split cut through the end grain.
            const bool bSplit = !bRail && Cut < 4 && Width > 9 && R.FRand() < .15f;
            const double Split = bSplit ? R.FRandRange(.22f,.78f) : .5;
            const double Notch = bSplit ? R.FRandRange(2.5f,8.f) : 0;
            const double Fractions[] = {0, Split-.052, Split, Split+.038, 1};
            const int32 Half = bSplit ? 7 : 4;
            const int32 Sides = Half*2;
            const double Length = (Tip - Base).Size();
            const double Left = Cut * R.FRandRange(.45f, 1.15f);
            const double Right = Cut * R.FRandRange(.45f, 1.15f);
            const FVector2D Offset(R.FRand(), R.FRand());
            const double Shoulder = Length - Cut * 1.3 - FMath::Abs(Skew) - Notch - 1;
            const double Levels[] = {0, Length * .23, Shoulder, Length};
            auto Point = [&](int32 I, int32 Level)
            {
                const bool bBack = I >= Half;
                const int32 K = bBack ? Sides-1-I : I;
                const bool bEdge = K == 0 || K == Half-1;
                const double U = bSplit && !bEdge ? Fractions[K-1] : (K <= 1 ? 0. : 1.);
                const double Inset = bEdge ? 0 : B;
                double Across = FMath::Lerp(-W+Inset, W-Inset, U);
                const double Out = (bBack ? 1 : -1) * (bEdge ? D-B : D);
                double H = Levels[Level];
                if (Level == 3)
                {
                    H += Skew * Across / W;
                    const double InsetTop = Cut >= 7 ? W*.93 : FMath::Min(Cut, W*.76);
                    Across += Cut >= 4 ? -Across*InsetTop/W :
                        FMath::Clamp(FMath::Lerp(Left, -Right, U), -W*.78, W*.78);
                    if (bSplit && K == 3) H -= Notch;
                }
                return Base + X * Across + Y * Out + Z * H;
            };
            double Around = 0;
            for (int32 I = 0; I < Sides; ++I)
            {
                const int32 J = (I+1) % Sides;
                const FVector Edge = Point(J, 0) - Point(I, 0);
                const FVector AlongEdge = Edge.GetSafeNormal();
                const FVector N = (Edge ^ Z).GetSafeNormal();
                const int32 First = Positions.Num();
                for (int32 Level = 0; Level < 4; ++Level)
                {
                    if (bRail && (Level == 1 || Level == 2)) continue;
                    const double Shade = bRail ? 1. : Level == 0 ? .38 : Level == 1 ? .91 : 1.;
                    for (int32 K : {I, J})
                    {
                        const FVector P = Point(K, Level);
                        // Project the cut onto the untrimmed face so grain stays straight.
                        const double V = Around + ((P - Point(I, 0)) | AlongEdge);
                        // A full tile covers a rail. Sample a narrower swath across each board.
                        Vertex(P, N, Z, Offset + FVector2D(((P-Base) | Z) / 290., -V / 138.), Tint * Shade);
                    }
                    const int32 A = Positions.Num() - 4;
                    if (A >= First) Indices.Append({A, A+2, A+1, A+1, A+2, A+3});
                }
                Around += Edge.Size();
            }
            for (int32 Level : {0, 3})
            {
                for (int32 I = 0; I < Half-1; ++I)
                {
                    const int32 A = Positions.Num();
                    const FVector Edge = Point(I+1, Level) - Point(I, Level);
                    const FVector T = (Edge - Y * (Edge | Y)).GetSafeNormal();
                    const FVector N = Level ? T ^ Y : -Z;
                    for (int32 K : {I, I+1, Sides-1-I, Sides-2-I})
                    {
                        const FVector P = Point(K, Level);
                        Vertex(P, N, T, Offset + FVector2D((P-Base) | X, (P-Base) | Y)/64., Tint*.72);
                    }
                    if (Level) Indices.Append({A, A+2, A+1, A+1, A+2, A+3});
                    else Indices.Append({A, A+1, A+2, A+1, A+3, A+2});
                }
            }
        }

        // A small domed iron head with an oxidised rim, set into the face.
        void Nail(FVector P, FVector X, FVector Y, double Radius)
        {
            const int32 First = Positions.Num();
            Vertex(P + Y * .24, Y, X, {}, FVector(.095,.075,.056), .625f);
            for (int32 I = 0; I < 7; ++I)
            {
                const double A = I * 2 * UE_DOUBLE_PI / 7;
                const FVector Radial = X * FMath::Cos(A) + FVector::UpVector * FMath::Sin(A);
                Vertex(P + Radius * Radial - Y * .06, (Y + Radial * .72).GetSafeNormal(), X,
                    {}, FVector(.032,.016,.009), .625f);
                Indices.Append({First, First+1+I, First+1+(I+1)%7});
            }
        }

        void Register(AActor& Owner, UMaterialInterface* Wood) const
        {
            auto* Mesh = NewObject<UProceduralMeshComponent>(&Owner);
            Mesh->SetupAttachment(Owner.GetRootComponent());
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->CreateMeshSection_LinearColor(0, Positions, Indices, Normals, UV, RG, BT, {}, {}, Tangents, false);
            Mesh->SetMaterial(0, Wood);
            Owner.AddInstanceComponent(Mesh);
            Mesh->RegisterComponent();
        }
    };
}

int32 LakeVillageFences::Style(const FSpan& Span, FVector2D& House)
{
    const FVector2D Middle = (Span.Start+Span.End)*.5;
    const LakeMap::FVillagePlot* Lot = nullptr;
    double Best = TNumericLimits<double>::Max();
    for (const auto& Candidate : LakeMap::Village().Plots)
    {
        if (Span.Homestead == EHomestead::Hip && !Candidate.IsHipHouse()) continue;
        if (Span.Homestead == EHomestead::Log && !Candidate.IsLogHouse()) continue;
        if (Span.Homestead == EHomestead::Veranda && !Candidate.IsVerandaHouse()) continue;
        const double Distance = FVector2D::DistSquared(Candidate.House, Middle);
        if (Distance < Best) { Best = Distance; Lot = &Candidate; }
    }
    if (!Lot || Lot->IsShop()) return 0;
    House = Lot->House;
    if (Span.Homestead != EHomestead::None) return 7;
    constexpr int32 Fronts[] = {0,1,2,3,2,3,1,5,4,3,2,1,4,5,1};
    return Span.bStreetSide ? Fronts[Lot->HouseVariant] : 6;
}

void LakeVillageFences::BuildTimberFences(AActor& Owner)
{
    // Keep simple continuous blocking even between the rails, without cooking
    // collision for individual boards or making the pawn snag on every picket.
    auto* Blocks = NewObject<UInstancedStaticMeshComponent>(&Owner);
    Blocks->SetupAttachment(Owner.GetRootComponent());
    Blocks->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Blocks->SetCollisionProfileName(TEXT("BlockAll"));
    Blocks->SetVisibility(false);
    Blocks->SetCastShadow(false);
    Blocks->ComponentTags.Add(TEXT("TimberFence"));
    Owner.AddInstanceComponent(Blocks);
    const bool bRender = Owner.GetNetMode() != NM_DedicatedServer;
    auto* Silver = bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/ScannedWood/M_LogScan02_Logs.M_LogScan02_Logs")) : nullptr;
    auto* Brown = bRender ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Village/Lakeside/ScannedWood/M_LogScan03_Logs.M_LogScan03_Logs")) : nullptr;
    TSet<FVector2D> Posts;
    for (const FSpan& Span : Layout())
    {
        FVector2D House;
        const int32 Design = Style(Span, House);
        if (!Design) continue;
        const bool bHip = Span.Homestead == EHomestead::Hip;
        const bool bVeranda = Span.Homestead == EHomestead::Veranda;
        // Keep the choice stable across corners without consuming any construction RNG.
        const bool bDark = Design == 3 || Design == 4 || bHip;
        auto* Wood = bDark ? Brown : Silver;
        if (!Wood) Wood = bDark ? Silver : Brown;
        // The plan stores undirected edges. Keep pickets on the street face at every bend.
        FVector2D A = Span.Start, B = Span.End;
        if (((B-A) ^ (House-A)) > 0) Swap(A,B);
        const FVector X((B-A).GetSafeNormal(), 0), Up = FVector::UpVector, Y = Up ^ X;
        const int32 Count = FMath::Max(1, FMath::RoundToInt((B-A).Size() / (bHip ? 258. : 233.)));
        FRandomStream R(HashCombineFast(GetTypeHash(A), GetTypeHash(B)));
        FTimberMesh Mesh;
        constexpr double Heights[] = {0,125,111,120,121,106,99};
        const double Height = Design < 7 ? Heights[Design] :
            Span.bStreetSide ? (bHip ? 127. : bVeranda ? 113. : 120.) : 106.;
        auto Tone = [&]()
        {
            const double Grey = R.FRandRange(.25f, 1.f);
            return FMath::Lerp(FVector(.95,.85,.74), FVector(.72,1.02,1.32), Grey)
                * R.FRandRange(.54f,1.09f);
        };
        for (int32 I = 0; I <= Count; ++I)
        {
            const FVector2D P = I == Count ? B : FMath::Lerp(A,B,double(I)/Count);
            const FVector Start = OnGrade(P);
            if (Wood && !Posts.Contains(P))
            {
                Posts.Add(P);
                const bool bEnd = I == 0 || I == Count;
                const double Size = bEnd ? 15 : R.FRandRange(11.5f,13.5f);
                const FVector Foot = Start - Y * (Size/2 - 1.5);
                const FVector Head = Foot + Up * (Height + R.FRandRange(6,15)) + X * R.FRandRange(-3,3);
                Mesh.Timber(Foot-Up*18, Head, X, Size, Size, Tone()*.81, R, 1.2, R.FRandRange(-1.8f,1.8f));
            }
            if (I == Count) break;
            const FVector2D Q = I+1 == Count ? B : FMath::Lerp(A,B,double(I+1)/Count);
            const FVector End = OnGrade(Q);
            const FVector Delta = End - Start;
            Blocks->AddInstance(FTransform(Delta.Rotation(), (Start+End)*.5 + Up*(Height*.5 - 4),
                FVector(Delta.Size()/100., .20, (Height+8)/100.)));
            if (!Wood) continue;

            if (Design == 4 || Design == 6)
            {
                const int32 Rails = Design == 4 ? 4 : 3;
                const double Width = Design == 4 ? 20. : 11.;
                for (int32 J = 0; J < Rails; ++J)
                {
                    const FVector Offset = Up*(Height*(.16 + .72*J/(Rails-1)) + R.FRandRange(-2,2)) + Y*3.8;
                    Mesh.Timber(Start+Offset, End+Offset, Up, Width, 4.5, Tone()*(Design == 4 ? .67 : .93), R, 0, 0, true);
                    for (const auto& Joint : {Start+X*3, End-X*3})
                        Mesh.Nail(Joint+Offset+Y*2.3, X, Y, .97);
                }
                if (Delta.Size() > 85 && (Design == 4 || I%2 == 0))
                {
                    const double H = R.FRand() < .5f ? .16 : .88;
                    Mesh.Timber(Start+X*7+Up*(H*Height)-Y, End-X*7+Up*((1.04-H)*Height)-Y,
                        Up, 11, 4.8, Tone()*.74, R, 0, 0, true);
                }
                continue;
            }
            const double Low = Height*.27 + R.FRandRange(-2,2);
            const double High = Height*.79 + R.FRandRange(-2,2);
            for (double Rail : {Low, High})
            {
                const FVector Offset = Up*Rail + Y*3.5;
                Mesh.Timber(Start+Offset-X, End+Offset+X, Up, 10, 4.6, Tone()*.82, R, 0, 0, true);
                for (const auto& Joint : {Start+X*3, End-X*3})
                    Mesh.Nail(Joint + Up*Rail + Y*5.8, X, Y, .95);
            }
            if (!Span.bStreetSide) continue;
            const double Length = (Q-P).Size();
            const double Spacing = Design == 1 ? 17. : Design == 2 ? 19. : Design == 3 ? 16. :
                Design == 5 ? 12. : bHip ? 17.5 : bVeranda ? 13. : 15.;
            const int32 N = FMath::Max(1, FMath::RoundToInt(Length / Spacing));
            const double Pitch = Length/N;
            const double Sag = Design == 3 ? 16. : Design == 5 ? -17. : R.FRandRange(-1,5);
            for (int32 J = 0; J < N; ++J)
            {
                const double T = (J+.5)/N;
                const double Gap = Design == 2 || Design == 3 ? R.FRandRange(5.f,7.f) : R.FRandRange(2.3f,4.9f);
                const double Width = FMath::Clamp(Pitch-Gap, 3., 16.);
                const double Depth = R.FRandRange(2.f,3.3f);
                const double Lean = R.FRandRange(-1.8f,1.8f);
                const double Wear = R.FRand() < .045 ? R.FRandRange(7,14) : 0;
                const double Top = FMath::Max(High + 8., Height + R.FRandRange(-4,5) - Wear - Sag*4*T*(1-T));
                const FVector Origin = FMath::Lerp(Start,End,T) + Y*(5.65+Depth*.5);
                const FVector Base = OnGrade(FVector2D(Origin)) + Up*R.FRandRange(2,6) - X*Lean*.5;
                const FVector Tip = Origin + Up*Top + X*Lean*.5;
                const double Cut = Design == 5 ? 7. : Design == 2 ? 4. : bVeranda ? 2.5 : R.FRandRange(.2f,1.3f);
                const double Skew = R.FRandRange(-1,1) * (Wear ? 3.2 : 1.1);
                FVector Colour = Tone();
                if (Design == 1) Colour *= FVector(1.05,1.35,1.55);
                if (Design == 2) Colour *= FVector(.54,1.43,1.68);
                if (Design == 3) Colour *= FVector(1.36,1.03,.67);
                if (Design == 5) Colour *= FVector(3.20,3.65,3.48);
                Mesh.Timber(Base, Tip, X, Width, Depth, Colour, R, Cut, Skew);
                for (double Rail : {Low, High})
                    Mesh.Nail(Origin + Up*(Rail+R.FRandRange(-1,1)) + Y*(Depth*.5)
                        + X*R.FRandRange(-1.6f,1.6f), X, Y, .66);
            }
        }
        if (Wood) Mesh.Register(Owner, Wood);
    }
    Blocks->RegisterComponent();
}
