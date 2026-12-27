#include "VanMesh.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Protection.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"

namespace Protection { FClimbMesh MakePreview(const FSize& Size); }

// Render an offline set of isolated product pictures from the same geometry
// as the van and picker. No scene capture or extra 3D views on the headset.
namespace GearPrints
{
constexpr int32 Side = 2048, Tile = Side / 5, Res = Tile * 2;

void Photograph(FClimbMesh& M, FVector Camera, double Tilt, int32 Cell, TArray<FColor>& Atlas)
{
	Camera.Normalize();
	const FVector H = (FVector::UpVector ^ Camera).GetSafeNormal().RotateAngleAxis(Tilt, Camera);
	const FVector V = Camera ^ H;
	const FVector Light = (Camera - H + V*1.25).GetSafeNormal();
	const FVector Half = (Light + Camera).GetSafeNormal();
	FBox Bounds(ForceInit);
	for (FVector& P : M.P)
	{
		P = FVector(P|H, -(P|V), P|Camera);
		Bounds += P;
	}
	const FVector Span = Bounds.GetSize();
	const double Scale = Res*.88 / FMath::Max(Span.X, Span.Y);
	for (FVector& P : M.P) P = (P - Bounds.GetCenter()) * Scale + FVector(Res*.5,Res*.5,0.);
	TArray<double> Depth;
	TArray<FLinearColor> Paint;
	Depth.Init(-DBL_MAX, Res*Res);
	Paint.Init(FLinearColor::Transparent, Res*Res);
	for (int32 I=0; I<M.Indices.Num(); I+=3)
	{
		const int32 A=M.Indices[I], B=M.Indices[I+1], C=M.Indices[I+2];
		const FVector P=M.P[A], U=M.P[B]-P, W=M.P[C]-P;
		const double Det = U.X*W.Y - U.Y*W.X;
		if (FMath::Abs(Det)<1.e-7) continue;
		const FVector Lo=P.ComponentMin(M.P[B]).ComponentMin(M.P[C]);
		const FVector Hi=P.ComponentMax(M.P[B]).ComponentMax(M.P[C]);
		FLinearColor Base = M.Colors[A].ReinterpretAsLinear();
		if (!Cell) Base *= FLinearColor(1.f,.147f,.019f);
		for (int32 Y=int32(Lo.Y); Y<=int32(Hi.Y); ++Y)
		for (int32 X=int32(Lo.X); X<=int32(Hi.X); ++X)
		{
			const double DX=X+.5-P.X, DY=Y+.5-P.Y;
			const double S=(DX*W.Y - DY*W.X)/Det, T=(DY*U.X-DX*U.Y)/Det;
			if (S<0. || T<0. || S+T>1.) continue;
			const int32 K=Y*Res+X;
			const double Z=P.Z+S*U.Z+T*W.Z;
			if (Z<=Depth[K]) continue;
			Depth[K]=Z;
			FVector N=(M.N[A]*(1.-S-T) + M.N[B]*S + M.N[C]*T).GetSafeNormal();
			if ((N|Camera)<0.) N=-N;
			const float Diffuse=.23f + .94f*FMath::Max(0.,N|Light) + .11f*(N|Camera);
			const float Spec=(Cell<2 ? .14f : .68f)*FMath::Pow(FMath::Max(0.,N|Half),38.);
			Paint[K] = Base*Diffuse + FLinearColor::White*Spec;
			Paint[K].A=1.f;
		}
	}
	for (int32 Y=0; Y<Tile; ++Y)
	for (int32 X=0; X<Tile; ++X)
	{
		const int32 I=Y*2*Res+X*2;
		FLinearColor Sum = Paint[I]+Paint[I+1]+Paint[I+Res]+Paint[I+Res+1];
		if (Sum.A>0.f)
		{
			const float Alpha=Sum.A*.25f;
			Sum /= Sum.A;
			Sum.A=Alpha;
		}
		Atlas[(Cell/5*Tile+Y)*Side + Cell%5*Tile+X]=Sum.ToFColorSRGB();
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearPrints, "TradDadVR.Art.Catalog",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FGearPrints::RunTest(const FString& Parameters)
{
	using namespace GearPrints;
	TArray<FColor> Atlas;
	Atlas.Init(FColor::Transparent, Side*Side);
	FClimbMesh Rope;
	FVanMesh Van, Harness;
	Van.HangRope(Rope);
	Harness.RestingHarness();
	Photograph(Rope, {.18,-1.,.09}, -27., 0, Atlas);
	Photograph(Harness, {1.,.46,.48}, 0., 1, Atlas);
	int32 Cell = 2;
	for (const auto& Size : Protection::Catalogue())
	{
		if (Cell>=25) return false;
		FClimbMesh Gear = Protection::MakePreview(Size);
		Photograph(Gear, Size.bCam ? FVector(1.,-.64,.42) : FVector(.52,-1.,.32), 32., Cell++, Atlas);
	}
	const FString File = FPaths::ProjectSavedDir() / TEXT("T_GearCatalog.png");
	return FImageUtils::SaveImageByExtension(*File, FImageView(Atlas.GetData(),Side,Side));
}
#endif
