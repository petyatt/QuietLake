#include "LakeMeadow.h"
#include "LakeMap.h"
#include "LakeBiomes.h"
#include "LakeVillage.h"
#include "LakeVillageFences.h"
#include "PCGContext.h"
#include "PCGElement.h"
#include "PCGPin.h"
#include "Data/PCGBasePointData.h"

namespace
{
    enum ELayer { Mown, Field, Verge, Tall, Daisy, Cornflower, Buttercup, Clover, LayerCount };
    constexpr const TCHAR* Layers[] = {TEXT("Mown"), TEXT("Field"), TEXT("Verge"), TEXT("Tall"),
        TEXT("Daisy"), TEXT("Cornflower"), TEXT("Buttercup"), TEXT("Clover")};
    static_assert(UE_ARRAY_COUNT(Layers)==LayerCount);

    struct FFenceEdge
    {
        FVector2D A, Delta;
        double InvLengthSq;
        FBox2D Bounds;
    };

    class FLakeMeadowElement final : public IPCGElement
    {
    public:
        virtual bool IsCacheable(const UPCGSettings*) const override { return false; }
        virtual bool CanExecuteOnlyOnMainThread(FPCGContext*) const override { return true; }
        virtual bool ExecuteInternal(FPCGContext* Context) const override;
    };
}

TArray<FPCGPinProperties> ULakeMeadowSettings::OutputPinProperties() const
{
    TArray<FPCGPinProperties> Pins;
    for (const TCHAR* Label : Layers)
        Pins.Emplace(FName(Label), FPCGDataTypeIdentifier{EPCGDataType::Point});
    return Pins;
}

FPCGElementPtr ULakeMeadowSettings::CreateElement() const
{
    return MakeShared<FLakeMeadowElement>();
}

bool FLakeMeadowElement::ExecuteInternal(FPCGContext* Context) const
{
    const auto* Settings = Context->GetInputSettings<ULakeMeadowSettings>();
    const auto& Village = LakeMap::Village();
    const auto Buildings = ALakeVillage::YardExclusions();
    TArray<FFenceEdge> Fences;
    for (const auto& Span : LakeVillageFences::Layout())
    {
        const auto D = Span.End - Span.Start;
        FBox2D Box(ForceInit);
        Box += Span.Start;
        Box += Span.End;
        Fences.Add({Span.Start,D,1./FMath::Max(1.,D.SizeSquared()),Box.ExpandBy(250)});
    }
    TArray<FTransform> Sites[LayerCount];
    const int32 Seed = Context->GetSeed();
    auto Smooth = [](float A,float B,float X) { return FMath::SmoothStep(A,B,X); };

    // Jittered cells have independent seeds. A gate or building edit cannot reshuffle the rest of town.
    for (int32 Y=1600; Y<25900; Y+=49)
    for (int32 X=-25500; X<19700; X+=49)
    {
        FRandomStream R(Seed ^ int32(uint32(X)*73856093u ^ uint32(Y)*19349663u));
        const double Px = X+R.FRandRange(-22,22);
        const FVector2D P(Px,Y+R.FRandRange(-22,22));
        const float Cover=ULakeBiomeLibrary::PlantingMask(P.X,P.Y).Y;
        if (Cover<=0.f) continue;
        float LotGap = 4000;
        bool bBlocked = false;
        for (const auto& Lot : Village.Plots)
        {
            const auto Q = Lot.Local(P);
            LotGap = FMath::Min(LotGap, float(FMath::Max3(Q.X-Lot.Front,-Q.X-Lot.Back,FMath::Abs(Q.Y)-Lot.HalfWidth)));
            if ((FMath::Abs(Q.X)<Lot.HouseHalfSize.X+70 && FMath::Abs(Q.Y)<Lot.HouseHalfSize.Y+70)
                || (!Lot.IsShop() && Lot.Garden().ExpandBy(64).IsInside(Q))
                || (!Lot.IsGardenHouse() && FVector2D::DistSquared(P,Lot.Shed())<270*270)
                || FVector2D::DistSquared(P,Lot.PorchFoot)<205*205)
            {
                bBlocked=true;
                break;
            }
        }
        if (bBlocked || Buildings.ContainsByPredicate([&](const FVector& B)
            { return FVector2D::DistSquared(P,FVector2D(B)) < FMath::Square(B.Z+64); })) continue;
        float RoadGap = 600;
        for (const auto& Path : Village.Paths)
        {
            const float Half = Path.Width*.5f;
            const float Gap = Path.DistanceTo(P,Half+RoadGap)-Half;
            RoadGap = FMath::Min(Gap,RoadGap);
            if (RoadGap<48) break;
        }
        if (RoadGap<48 || LakeMap::ShoreDistance(P.X,P.Y)>-160 || LakeMap::SpotAmount(P)>.42f
            || LakeMap::StreamDistance(P)<430
            || LakeMap::PathAmount(P)>.1f || LakeMap::BeachAmount(P)>.18f) continue;
        const auto& Pier=LakeMap::Pier();
        if (FVector2D::Distance(P,Pier.Root)<870 || FVector2D::Distance(P,LakeMap::Landing().Location)<750) continue;
        float FenceGap=250;
        for (const auto& Edge : Fences)
        {
            if (!Edge.Bounds.IsInside(P)) continue;
            const FVector2D Offset = P-Edge.A;
            const double T = FMath::Clamp(FVector2D::DotProduct(Offset,Edge.Delta)*Edge.InvLengthSq,0.,1.);
            FenceGap=FMath::Min(FenceGap,float((Offset-Edge.Delta*T).Size()));
        }
        const float Z=LakeMap::Ground(P.X,P.Y);
        if (Z<-6 || FMath::Abs(LakeMap::Ground(P.X+35,P.Y)-Z)>12
            || FMath::Abs(LakeMap::Ground(P.X,P.Y+35)-Z)>12) continue;
        const bool bYard=LotGap<0;
        auto Noise=[&](double Wave,double Phase)
        {
            return FMath::PerlinNoise2D(P/Wave+FVector2D(Phase,Phase*.37));
        };
        const float Patch=.51f+.76f*Noise(420,11)+.36f*Noise(173,42);
        const float Meadow=.16f+.74f*Smooth(.04f,.98f,Patch);
        const float VergeCover=(1-Smooth(50,197,FenceGap))*Smooth(.02f,.59f,.52f+.95f*Noise(306,5));
        const float Clearance=Smooth(52,135,RoadGap);
        const float Height=FMath::Max(VergeCover, bYard ? .09f : Meadow)*Clearance;
        auto Put=[&](ELayer Kind,float Size)
        {
            const float Heading=R.FRandRange(-180,180);
            const float Scale=Size*R.FRandRange(.81f,1.16f);
            const float Rise=Scale*R.FRandRange(.84f,1.19f);
            Sites[Kind].Emplace(FRotator(0,Heading,0),FVector(P,Z-1.2f),FVector(Scale,Scale,Rise));
        };
        // Continuous fine sward; height and flowering vary independently above it.
        if (R.FRand()<Cover*.98f) Put(Mown,1.04f);
        const float Bank=VergeCover*Settings->VergeDensity;
        const float Open=bYard ? 0.f : Meadow*Settings->FieldDensity;
        const float Density=Cover*FMath::Max(Bank,Open);
        if (R.FRand()<Density*(.32f+.65f*Clearance))
        {
            if (R.FRand()<Height*(Bank>Open ? .52f : .20f)) Put(Tall,.72f+.42f*Height);
            else Put(Bank>Open ? Verge : Field,.60f+.52f*Height);
        }


        // Patches of a dominant flower with sparse companions and clear intervals between groups.
        const float Bloom=Smooth(.10f,.53f,Noise(245,17)+.43f*Noise(100,9));
        if (RoadGap>76 && FenceGap>22 && R.FRand()<Settings->FlowerDensity*Cover*(.013f+.29f*Bloom)
            * FMath::Max(Density, bYard ? .055f : .15f)*Clearance)
        {
            const float Hue=Noise(520,61)+R.FRandRange(-.095f,.095f);
            const ELayer Kind=Hue<-.235f ? Clover : Hue<-.105f ? Buttercup : Hue<.18f ? Daisy : Cornflower;
            Put(Kind,Kind==Clover ? 1.f : .91f+.32f*Height);
        }
    }
    for (int32 L=0; L<LayerCount; ++L)
    {
        auto* Data=FPCGContext::NewPointData_AnyThread(Context);
        Data->SetNumPoints(Sites[L].Num());
        Data->AllocateProperties(EPCGPointNativeProperties::Transform | EPCGPointNativeProperties::Seed);
        auto Transforms=Data->GetTransformValueRange(false);
        auto Seeds=Data->GetSeedValueRange(false);
        for (int32 I=0; I<Sites[L].Num(); ++I)
        {
            Transforms[I]=Sites[L][I];
            Seeds[I]=int32(GetTypeHash(Sites[L][I].GetLocation())) ^ Seed;
        }
        auto& Out=Context->OutputData.TaggedData.Emplace_GetRef();
        Out.Pin=FName(Layers[L]);
        Out.Data=Data;
        UE_LOG(LogTemp,Display,TEXT("VILLAGE_MEADOW %s sites %d"),Layers[L], Sites[L].Num());
    }
    return true;
}
