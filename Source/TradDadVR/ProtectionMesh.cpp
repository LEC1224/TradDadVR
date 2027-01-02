#include "ProtectionRack.h"
#include "ClimbBelay.h"
#include "ClimbMesh.h"
#include "RappelDevice.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace Protection
{
namespace
{
const FLinearColor Alloy(.67f, .73f, .76f, .45f);
const FLinearColor Wire(.39f, .46f, .5f, .37f);
const FLinearColor Rubber(.025f, .036f, .045f, .01f);
const FLinearColor Webbing(.055f, .095f, .11f, 0.f);
const FLinearColor Thread(.83f, .8f, .6f, 0.f);

// The hip loops, rear keeper and tie-in are all sewn to this waist band.
// Use the same ellipse to locate the outer face and its mounting tabs.
struct FWaist
{
	FVector Centre;
	FVector Out;

	explicit FWaist(double Angle)
	{
		double S, C;
		FMath::SinCos(&S, &C, Angle);
		Centre = FVector(-4.75 + 11.75 * C, 18.5 * S, -52.);
		Out = FVector(18.5 * C, 11.75 * S, 0.).GetSafeNormal();
	}

	FVector Mount(FClimbMesh& Belt) const
	{
		const FVector Along = FVector::UpVector ^ Out;
		const FVector Tab = Centre + .68 * Out;
		Belt.Sweep({Tab + FVector(0., 0., -2.35), Tab + FVector(0., 0., 2.35)}, .32, Rubber, 10, Along, 1.18);
		for (double Z : {-1.85, -1.5, 1.5, 1.85})
		{
			const FVector Stitch = Tab + Out * .31 + FVector(0., 0., Z);
			Belt.Rod(Stitch - Along * .78, Stitch + Along * .78, .063, Thread, 5);
		}
		return Tab + Out * .25;
	}
};

void WaistBand(FClimbMesh& Belt)
{
	const FLinearColor Binding(.09f, .32f, .34f, 0.f);
	// Rounded piping above and below a broad webbing face. Join the last
	// section to the first with shared vertices so the band has no end caps.
	struct FEdge { double Depth, Z, Tilt; FLinearColor Color; };
	const FEdge BeltProfile[] = {
		{0., 2.65, 90., Binding}, {.55, 2.58, 60., Binding}, {.72, 2.37, 0., Binding},
		{.68, 2.04, 0., Webbing}, {.68, 1.65, 0., Webbing}, {.72, 1.47, 0., Rubber},
		{.72, -1.47, 0., Rubber}, {.68, -1.65, 0., Webbing}, {.68, -2.04, 0., Webbing},
		{.72, -2.37, 0., Binding}, {.55, -2.58, -60., Binding}, {0., -2.65, -90., Binding},
		{-.57, -2.45, -140., Rubber}, {-.72, -2., 180., Rubber}, {-.72, 2., 180., Rubber},
		{-.57, 2.45, 140., Rubber}
	};
	constexpr int32 Steps = 64, Count = UE_ARRAY_COUNT(BeltProfile);
	const int32 Start = Belt.P.Num();
	for (int32 J = 0; J < Steps; ++J)
	{
		const FWaist Waist(2. * UE_DOUBLE_PI * J / Steps);
		const int32 Here = Start + J * Count, Next = Start + (J + 1) % Steps * Count;
		for (int32 K = 0; K < Count; ++K)
		{
			const FEdge& Edge = BeltProfile[K];
			double S, C;
			FMath::SinCos(&S, &C, FMath::DegreesToRadians(Edge.Tilt));
			Belt.Vertex(Waist.Centre + Edge.Depth * Waist.Out + Edge.Z * FVector::UpVector,
				C * Waist.Out + S * FVector::UpVector, Edge.Color);
			const int32 L = (K + 1) % Count;
			Belt.Indices.Append({Here + K, Next + K, Next + L, Here + K, Next + L, Here + L});
		}
	}

	const FVector Rear = FRappelDevice::Rear + FVector(0., 0., 8.);
	const FVector Left = FWaist(-2.61).Mount(Belt), Right = FWaist(2.61).Mount(Belt);
	Belt.Sweep({Left, Left + FVector(-2., .45, -.44), Rear + FVector(1.5, -8., -.67),
		Rear + FVector(1.1, -6.9, -.8), Rear + FVector(1., -4., -.4), Rear,
		Rear + FVector(-1., 4., -.4), Rear + FVector(-.7, 6., -.8), Rear + FVector(.4, 7.5, -.8),
		Right + FVector(-2., -.45, -.44), Right}, .43, Binding, 10);
	// The upright tie-in wraps around the whole depth of the band.
	Belt.Sweep({{5.7, 0., -52.}, {5.9, 0., -49.45}, {6.65, 0., -48.95},
		{7.63, 0., -48.95}, {8.26, 0., -49.47}, {9.42, 0., -52.3}, {9.7, 0., -55.6},
		{9., 0., -58.6}, {7., 0., -59.}, {5.9, 0., -56.}, {5.7, 0., -52.}},
		.33, Binding, 10, FVector::RightVector, .8);
	for (double Z : {-52.4, -52.8, -53.2})
		Belt.Rod({9.8, -.62, Z}, {9.8, .62, Z}, .065, Thread);
}

// One mesh and material per piece, including the draw. Only the held
// piece needs vertex updates. The flash never rebuilds geometry.
struct FHardware : FClimbMesh
{
	// Turn only the flexible cable and its fittings. Axles, lobes and
	// the nut's wire exits remain in the measured placement.
	FQuat Stem = FQuat::Identity;
	void BendStem(int32 First)
	{
		if (Stem.IsIdentity()) return;
		for (int32 I = First; I < P.Num(); ++I)
		{
			P[I] = Stem.RotateVector(P[I]);
			N[I] = Stem.RotateVector(N[I]);
		}
	}

	void Nut(const FSize& Size, FLinearColor Paint)
	{
		const auto Rim = FSize::NutRim();
		for (int32 I = 0; I < Rim.Num(); ++I)
		{
			const FVector2D A = Rim[I], B = Rim[(I + 1) % Rim.Num()];
			auto Corner = [&](FVector2D R, double H) { return Size.NutPoint(R.X, R.Y, H); };
			const FVector Up = FVector::UpVector;
			Face(Corner(A, 0.), Corner(B, 0.), Corner(B, 1.), Corner(A, 1.),
				FVector(A.X + B.X, A.Y + B.Y, 0.), I % 2 ? Paint : Paint * .68f);
			for (double H : {0., 1.})
			{
				Face(Corner(A, H), Corner(B, H), Corner(B * .01, H), Corner(A * .01, H),
					Up * (2. * H - 1.), Paint * .78f);
			}
		}
		const double Bore = .32 * Size.Width, Z = Size.NutPoint(0., 0., 1.).Z;
		Sweep({{-Bore, 0., -Z}, {-Bore, 0., Z}, {-.72 * Bore, 0., Z + .15},
			{.72 * Bore, 0., Z + .15}, {Bore, 0., Z}, {Bore, 0., -Z}}, .115, Wire);
		const int32 Start = P.Num();
		for (double Side : {-1., 1.})
		{
			Sweep({Stem.UnrotateVector({Side * Bore, 0., -Z}), {Side * .12, 0., -8.}, {Side * .12, 0., -10.},
				{Side * .86, 0., -13.6}, {Side * .65, 0., -14.65}, {0., 0., -15.}}, .115, Wire);
		}
		Rod({0., 0., -7.5}, {0., 0., -10.3}, .32, Paint);
		Rod({0., 0., -8.}, {0., 0., -8.3}, .33, Alloy);
		BendStem(Start);
	}

	void Lobe(const FSize& Size, const FLobe& Blade, FLinearColor Paint)
	{
		const FVector Pivot = Blade.Pivot;
		const FVector Thickness = FVector::ForwardVector * Size.HalfPlate();
		FVector A = Blade.Point(0);
		for (int32 J = 1; J <= FSize::ArcSteps; ++J)
		{
			const FVector B = Blade.Point(J);
			// Leave windows between three radial webs and the curved rim.
			const bool bSpoke = J <= 2 || J == 6 || J == 7 || J > 10;
			const double Inner = bSpoke ? .18 : .74;
			const FVector C = FMath::Lerp(Pivot, B, Inner), D = FMath::Lerp(Pivot, A, Inner);
			for (double Sign : {-1., 1.})
			{
				const FVector E = Thickness * Sign;
				Face(A + E, B + E, C + E, D + E, E, Paint);
			}
			Face(A + Thickness, B + Thickness, B - Thickness, A - Thickness, A - Pivot, J % 2 ? Alloy : Wire);
			Face(D + Thickness, C + Thickness, C - Thickness, D - Thickness, Pivot - A, Paint * .55f);
			if (bSpoke)
			{
				if (J == 1 || J == 6 || J == 11)
					Face(A + Thickness, A - Thickness, D - Thickness, D + Thickness, A - B, Paint * .75f);
				if (J == 2 || J == 7 || J == 12)
					Face(B + Thickness, B - Thickness, C - Thickness, C + Thickness, B - A, Paint * .75f);
			}
			A = B;
		}
		Rod(Pivot - Thickness, Pivot + Thickness, Size.Width * .115, Paint, 12);
	}

	void Cam(const FSize& Size, const double (&Stops)[4], FLinearColor Paint)
	{
		const double Axle = Size.HalfAxle();
		const double Pin = .08 + Size.Width * .021;
		double Pull = 1.;
		for (double Stop : Stops) Pull = FMath::Min(Pull, Stop);
		const double Bar = -6.9 - 2.35 * Pull;
		for (int32 I = 0; I < 4; ++I)
		{
			const FLobe Blade(Size, I, Stops[I]);
			Lobe(Size, Blade, Paint);
			const FVector Eye = FMath::Lerp(Blade.Pivot, Blade.Point(FSize::ArcSteps - 1), .83);
			const FVector End = Stem.RotateVector({(I - 1.5) * 1.18, 0., Bar});
			Rod(Eye, End, .055, Alloy, 5);
			Rod(End, FMath::Lerp(End, Eye, .23), .105, Rubber, 6);
		}
		for (double Side : {-1., 1.})
		{
			const double Y = Side * Size.Pivot();
			Rod({-Axle, Y, 0.}, {Axle, Y, 0.}, Pin, Alloy);
			for (double End : {-1., 1.})
				Rod({Axle * End, Y, 0.}, {(Axle + .11) * End, Y, 0.}, Pin * 1.29, Wire);
			Rod({0., Y, 0.}, Stem.RotateVector({0., 0., -1.9}), Pin, Wire);
		}
		const int32 Start = P.Num();
		Rod({0., 0., -1.1}, {0., 0., -11.8}, .33, Rubber, 10);
		Rod({0., 0., -2.35}, {0., 0., -4.5}, .37, Wire);
		Sweep({{-2.45, 0., Bar + .35}, {-2.15, 0., Bar}, {0., 0., Bar - .09},
			{2.15, 0., Bar}, {2.45, 0., Bar + .35}}, .32, Rubber);
		Rod({0., 0., Bar + .43}, {0., 0., Bar - .46}, .51, Paint);
		Sweep({{0., 0., -11.3}, {-1.35, 0., -12.7}, {-1.34, 0., -14.2}, {-.86, 0., -14.85},
			{0., 0., -15.}, {.86, 0., -14.85}, {1.34, 0., -14.2}, {1.35, 0., -12.7}, {0., 0., -11.3}}, .22, Paint);
		Rod({0., 0., -10.1}, {0., 0., -11.94}, .47, Wire);
		BendStem(Start);
	}

	void Draw(const FQuickdraw& Pose, FLinearColor Paint, bool bTopOnly = false)
	{
		auto Carabiner = [&](bool bBottom)
		{
			const FQuat& Q = bBottom ? Pose.Rotation : Pose.Upper;
			const FVector Front = Q.RotateVector(FQuickdraw::Front);
			const FVector End = bBottom ? Pose.LowerEye() - FQuickdraw::Bar * Q.GetAxisZ() : Pose.Top;
			auto B = [&](double Y, double Z) {
				return End + (bBottom ? -1. : 1.) * Q.RotateVector(Y * FQuickdraw::Side + Z * FVector::DownVector);
			};
			Sweep({B(1.86, 1.52), B(1.96, .72), B(1.62, .08), B(.8, -.19), B(-.53, .02),
				B(-1.61, .57), B(-2.01, 1.53), B(-1.46, 6.25), B(-1., 7.09), B(0., 7.45),
				B(.96, 7.2), B(1.46, 6.52), B(1.54, 5.79)}, .46, bBottom ? Paint : Alloy, 10);
			Sweep({B(1.54, 5.88), B(bBottom ? 1.34 : 1.71, 3.26), B(1.86, 1.26)},
				.35, bBottom ? Alloy : Paint, 8);
			Rod(B(1.53, 6.16), B(1.55, 5.34), .49, Wire);
			Rod(B(1.54, 5.73) - Front * .52, B(1.54, 5.73) + Front * .52, .16, Alloy);
			Rod(B(1.83, 1.79), B(1.92, 1.05), .43, Wire);
		};
		Carabiner(false);
		if (bTopOnly) return;
		Carabiner(true);
		const FVector Side = Pose.Sling.RotateVector(FQuickdraw::Side);
		const FVector Front = Pose.Sling.RotateVector(FQuickdraw::Front);
		auto Point = [&](double Y, double Z, double X = 0.)
		{
			return Pose.UpperEye() + Y * Side - (Z - FQuickdraw::Bar) * Pose.Sling.GetAxisZ() + X * Front;
		};
		for (double S : {-1., 1.})
		{
			Sweep({Point(0., 6.77), Point(0., 6.99, S * .56), Point(0., 7.5, S * .75),
				Point(0., 9., S * .28), Point(0., 10., S * .17), Point(0., 16., S * .17),
				Point(0., 18.5, S * .74), Point(0., 19., S * .58), Point(0., 19.24)},
				.19, Webbing, 10, Side, .91);
			Rod(Point(S * .69, 9.5, .31), Point(S * .69, 16., .31), .065, Paint, 5);
			for (int32 I = 0; I < 5; ++I)
			{
				const double Z = 13. + S * (1.7 + .25 * I);
				Rod(Point(-.54, Z, .36), Point(.54, Z, .36), .045, Thread, 5);
			}
		}
		Rod(Point(0., 16.65), Point(0., 17.65), .72, Rubber, 8);
	}

};
}

void FBelayStation::Render(bool bVisible, bool bRigged)
{
	if (!Model.Mesh.IsValid()) return;
	Model.Mesh->SetVisibility(bVisible);
	if (!bVisible || (Model.Mesh->GetNumSections() && bShowingSling == bRigged)) return;
	// All stationary hardware shares one draw call. A change of pitch is
	// the only time the number of vertices or the index buffer changes.
	FHardware Hardware;
	BuildAnchor(Hardware, bRigged);
	for (int32 Side : {0, 1})
		Hardware.Draw(Draw(Side), FLinearColor(.025f, .52f, .66f, .32f), bRigged && Side == 1);
	// Only the permanent bolt hardware has weathering coordinates.
	Hardware.UV.SetNumZeroed(Hardware.P.Num());
	Hardware.Upload(*Model.Mesh.Get());
	bShowingSling = bRigged;
}

void FBelayStation::RenderFinishes(UProceduralMeshComponent& Mesh, TConstArrayView<FBelayStation> Stations,
	TConstArrayView<FTreeAnchor> Trees)
{
	FHardware Hardware;
	for (const auto& Station : Stations)
	{
		Station.BuildAnchor(Hardware, true);
		// Both bolts carry the equalised sling. Only the master locker
		// accepts a bight, so omit the outgoing pitch draw.
		for (int32 Side : {0, 1})
			Hardware.Draw(Station.Draw(Side), FLinearColor(.91f, .29f, .037f, .32f), true);
	}
	for (const auto& Tree : Trees) Tree.Build(Hardware);
	Hardware.UV.SetNumZeroed(Hardware.P.Num());
	Hardware.Upload(Mesh);
}

void FModel::BuildBolt(const FVector& Stud, const FQuickdraw& Pose)
{
	FHardware Hardware;
	BuildHanger(Hardware, Stud);
	// White lower basket and stitching distinguish a single protection
	// bolt from a blue pair that starts a new pitch.
	Hardware.Draw(Pose, FLinearColor(.94f, .94f, .92f, .32f));
	Hardware.UV.SetNumZeroed(Hardware.P.Num());
	Hardware.Upload(*Mesh.Get());
}

void FModel::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	auto* Component = NewObject<UProceduralMeshComponent>(Owner);
	Owner->AddInstanceComponent(Component);
	Component->SetupAttachment(Owner->GetRootComponent());
	Component->SetAbsolute(true, true, true);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(false);
	Material = UMaterialInstanceDynamic::Create(Surface, Component);
	Component->SetMaterial(0, Material.Get());
	Component->RegisterComponent();
	Mesh = Component;
}

void FModel::BuildBelt(int32 Left, int32 Right)
{
	FHardware Belt;
	WaistBand(Belt);
	const FVector Up = FVector::UpVector;
	for (int32 Side : {0, 1})
	{
		const int32 Count = Side ? Right : Left;
		const FVector Out(0., Side ? 1. : -1., 0.);
		// Fixed tessellation keeps the index buffer valid when a loop
		// changes length. Both cable eyes and pickup use this same curve.
		constexpr int32 Steps = 12;
		for (int32 J = 0; J < Steps; ++J)
		{
			const FVector A = FRack::LoopPoint(Side, Count, double(J) / Steps);
			const FVector B = FRack::LoopPoint(Side, Count, double(J + 1) / Steps);
			const FVector Overlap = (B - A).GetSafeNormal() * .12;
			Belt.Rod(A - Overlap, B + Overlap, .39, Webbing, 10);
			Belt.Rod(A + Up * .32, B + Up * .32, .11, Alloy, 6);
		}
		for (bool bFront : {true, false})
		{
			const FVector Tip = FRack::LoopPoint(Side, Count, bFront ? 0. : 1.);
			const FVector Along = bFront ? FVector::ForwardVector : -FVector::ForwardVector;
			const FWaist Waist((Side ? 1. : -1.) * (bFront ? .72 : 1.42 + .12 * (Count - 4)));
			const FVector Tab = Waist.Mount(Belt);
			Belt.Sweep({Tip, Tip + Along * .85 - Out * .35, Tip + Along * 1.32 - Out * .88,
				Tip + Along * 1.42 - Out * 1.63, Tip + Along * 1.04 - Out * 2.48,
				FMath::Lerp(Tip, Tab, .4) - Out * 2., Tab + Waist.Out * 1.7, Tab}, .4, Webbing, 10);
		}
	}
	Belt.Upload(*Mesh.Get());
}

static FClimbMesh PreviewAtPull(const FSize& Size, double Pull)
{
	FHardware Model;
	const FLinearColor Paint(Size.Color);
	const double Stops[4] = {Pull, Pull, Pull, Pull};
	if (Size.bCam) Model.Cam(Size, Stops, Paint);
	else Model.Nut(Size, Paint);
	return Model;
}

FClimbMesh MakePreview(const FSize& Size)
{
	return PreviewAtPull(Size, .22);
}

void FModel::Preview(int32 Index, const FTransform& Pose, float Opacity, double Trigger)
{
	const FSize& Size = Catalogue()[Index];
	if (Index != PreviewIndex || (Size.bCam && FMath::Abs(Pull[0] - Trigger) > .002))
	{
		PreviewAtPull(Size, Trigger).Upload(*Mesh.Get());
		Pull[0] = Trigger;
		PreviewIndex = Index;
	}
	Mesh->SetWorldTransform(Pose);
	if (Opacity < 1.f) Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	Mesh->SetVisibility(true);
}

void FModel::Highlight(FLinearColor Color)
{
	if (Glow != Color && Material.IsValid())
	{
		Material->SetVectorParameterValue(TEXT("Flash"), Color);
		Glow = Color;
	}
}

bool FModel::Draw(const FSize& Size, const FPiece& Piece, bool bHighlight, bool bVisible, FLinearColor LoopGlow)
{
	if (!Mesh.IsValid()) return false;
	Mesh->SetVisibility(bVisible);
	if (!bVisible) return false;
	const bool bRacked = Piece.Location == ELocation::Rack;
	FTransform Pose = Piece.Head;
	if (bRacked) Pose.SetScale3D(FVector(FRack::RackScale(Size)));
	Mesh->SetWorldTransform(Pose);
	const FLinearColor Color = Piece.FlashTime > 0.f ? Flash(Piece.Fit.Grade(), Piece.FlashTime)
		: bHighlight ? FLinearColor(.29f, .19f, .065f, .12f) : LoopGlow;
	Highlight(Color);
	// Racked pieces turn with the belt, which only rotates around vertical.
	// In hand and on the wall the draw must match the world-space clip gate.
	FQuickdraw Local(FQuickdraw::Eye);
	// A loose copy tumbles as one assembly and lies flat on landing.
	if (!bRacked && Piece.Location != ELocation::Lost)
	{
		const FQuickdraw World = Piece.Draw();
		const FQuat Inverse = Piece.Head.GetRotation().Inverse();
		Local.Top = Piece.Head.InverseTransformPosition(World.Top);
		Local.Upper = Inverse * World.Upper;
		Local.Sling = Inverse * World.Sling;
		Local.Rotation = Inverse * World.Rotation;
	}
	bool bChanged = !Mesh->GetNumSections() || bWasCam != Size.bCam ||
		LastWidth != Size.Width || !Local.Top.Equals(LastDraw.Top, .01)
		|| !Local.Upper.Equals(LastDraw.Upper, .003) || !Local.Sling.Equals(LastDraw.Sling, .003)
		|| !Local.Rotation.Equals(LastDraw.Rotation, .003);
	LastWidth = Size.Width;
	bWasCam = Size.bCam;
	for (int32 I = 0; Size.bCam && I < 4; ++I)
	{
		const double Next = bRacked ? 1. : FMath::Max(Piece.Fit.Pull[I], double(Piece.Trigger));
		if (FMath::Abs(Pull[I] - Next) <= .002) continue;
		bChanged = true;
		Pull[I] = Next;
	}
	if (!bChanged) return false;
	FHardware Model;
	Model.Stem = FQuat::FindBetweenNormals(FVector::DownVector, Local.Top.GetSafeNormal());
	FLinearColor Paint(Size.Color);
	Paint.A = .32f;
	if (Size.bCam) Model.Cam(Size, Pull, Paint);
	else Model.Nut(Size, Paint);
	Model.Draw(Local, Paint);
	Model.Upload(*Mesh.Get());
	LastDraw = Local;
	return true;
}
}
