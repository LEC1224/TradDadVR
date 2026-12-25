#include "ProtectionRack.h"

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

// One mesh and material per piece, including the draw. Only the held
// piece needs vertex updates. The flash never rebuilds geometry.
struct FHardware
{
	TArray<FVector> P, N;
	TArray<FColor> Colors;
	TArray<int32> Indices;

	FHardware()
	{
		P.Reserve(3000);
		N.Reserve(3000);
		Colors.Reserve(3000);
		Indices.Reserve(9000);
	}

	void Vertex(const FVector& Point, const FVector& Normal, FLinearColor Color)
	{
		P.Add(Point);
		N.Add(Normal);
		Colors.Add(Color.QuantizeRound());
	}

	void Face(FVector A, FVector B, FVector C, FVector D, const FVector& Outside, FLinearColor Color)
	{
		const int32 Start = P.Num();
		FVector Normal = ((C - A) ^ (B - A)).GetSafeNormal();
		if ((Normal | Outside) < 0.)
		{
			Swap(B, D);
			Normal *= -1.;
		}
		for (const FVector& V : {A, B, C, D}) Vertex(V, Normal, Color);
		Indices.Append({Start, Start + 1, Start + 2, Start, Start + 2, Start + 3});
	}

	// Carry the cross section through the bends of a cable or a forged
	// spine. A flattened section makes the sewn loops of the dogbone.
	void Sweep(std::initializer_list<FVector> Path, double Radius, FLinearColor Color,
		int32 Sides = 8, FVector Wide = FVector::ZeroVector, double Width = 0.)
	{
		const FVector* Points = Path.begin();
		const int32 Last = int32(Path.size()) - 1;
		FVector U = Wide, V;
		for (int32 J = 0; J <= Last; ++J)
		{
			const FVector Tangent = (Points[FMath::Min(J + 1, Last)] - Points[FMath::Max(J - 1, 0)]).GetSafeNormal();
			if (J == 0 && U.IsNearlyZero()) Tangent.FindBestAxisVectors(U, V);
			V = (Tangent ^ U).GetSafeNormal();
			U = V ^ Tangent;
			const int32 Start = P.Num();
			for (int32 K = 0; K < Sides; ++K)
			{
				double S, C;
				FMath::SinCos(&S, &C, 2. * UE_DOUBLE_PI * K / Sides);
				const double R = Width > 0. ? Width : Radius;
				Vertex(Points[J] + U * (C * R) + V * (S * Radius), (U * (C * Radius) + V * (S * R)).GetSafeNormal(), Color);
				const int32 A = Start + K, B = Start + (K + 1) % Sides;
				if (J > 0) Indices.Append({A - Sides, A, B, A - Sides, B, B - Sides});
				if (K > 0 && K < Sides - 1)
				{
					if (!J) Indices.Append({Start, A, B});
					if (J == Last) Indices.Append({Start, B, A});
				}
			}
		}
	}

	void Rod(FVector A, FVector B, double Radius, FLinearColor Color, int32 Sides = 8)
	{
		Sweep({A, B}, Radius, Color, Sides);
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
		for (double Side : {-1., 1.})
		{
			Sweep({{Side * Bore, 0., -Z}, {Side * .12, 0., -8.}, {Side * .12, 0., -10.},
				{Side * .86, 0., -13.6}, {Side * .65, 0., -14.65}, {0., 0., -15.}}, .115, Wire);
		}
		Rod({0., 0., -7.5}, {0., 0., -10.3}, .32, Paint);
		Rod({0., 0., -8.}, {0., 0., -8.3}, .33, Alloy);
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
			const FVector End((I - 1.5) * 1.18, 0., Bar);
			Rod(Eye, End, .055, Alloy, 5);
			Rod(End, FMath::Lerp(End, Eye, .23), .105, Rubber, 6);
		}
		for (double Side : {-1., 1.})
		{
			const double Y = Side * Size.Pivot();
			Rod({-Axle, Y, 0.}, {Axle, Y, 0.}, Pin, Alloy);
			for (double End : {-1., 1.})
				Rod({Axle * End, Y, 0.}, {(Axle + .11) * End, Y, 0.}, Pin * 1.29, Wire);
			Rod({0., Y, 0.}, {0., 0., -1.9}, Pin, Wire);
		}
		Rod({0., 0., -1.1}, {0., 0., -11.8}, .33, Rubber, 10);
		Rod({0., 0., -2.35}, {0., 0., -4.5}, .37, Wire);
		Sweep({{-2.45, 0., Bar + .35}, {-2.15, 0., Bar}, {0., 0., Bar - .09},
			{2.15, 0., Bar}, {2.45, 0., Bar + .35}}, .32, Rubber);
		Rod({0., 0., Bar + .43}, {0., 0., Bar - .46}, .51, Paint);
		Sweep({{0., 0., -11.3}, {-1.35, 0., -12.7}, {-1.34, 0., -14.2}, {-.86, 0., -14.85},
			{0., 0., -15.}, {.86, 0., -14.85}, {1.34, 0., -14.2}, {1.35, 0., -12.7}, {0., 0., -11.3}}, .22, Paint);
		Rod({0., 0., -10.1}, {0., 0., -11.94}, .47, Wire);
	}

	void Draw(const FQuat& Orientation, FLinearColor Paint)
	{
		// The first basket passes through the wire eye. Gravity keeps the
		// draw hanging as the player turns the stem, including side-on nuts.
		const FVector Eye(0., 0., -14.15);
		const FVector Down = Orientation.UnrotateVector(FVector::DownVector);
		const FVector Side = Orientation.UnrotateVector(FVector(.26, .966, 0.).GetSafeNormal());
		const FVector Front = Side ^ Down;
		auto Point = [&](double Y, double Z, double X = 0.) { return Eye + Y * Side + Z * Down + X * Front; };
		auto Carabiner = [&](bool bBottom)
		{
			auto B = [&](double Y, double Z) { return bBottom ? Point(-Y, 26. - Z) : Point(Y, Z); };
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
		Carabiner(true);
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

	void Upload(UProceduralMeshComponent& Mesh)
	{
		if (Mesh.GetNumSections()) Mesh.UpdateMeshSection(0, P, N, {}, Colors, {});
		else Mesh.CreateMeshSection(0, P, Indices, N, {}, Colors, {}, false);
	}
};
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

void FModel::BuildBelt()
{
	FHardware Belt;
	const FVector Up = FVector::UpVector;
	for (bool bRight : {false, true})
	{
		const int32 First = bRight ? NutCount : 0;
		const int32 End = bRight ? Rack().Num() : NutCount;
		const FVector Out(0., bRight ? 1. : -1., 0.);
		auto Loop = [&](int32 J)
		{
			const double Height = FRack::RackScale(Rack()[J]) * 12.6;
			return FRack::Slot(J, FVector::ZeroVector).GetLocation() - Height * Up;
		};
		// A single curved cord through the cable eyes on each hip. The
		// two stitched webbing mounts return toward the body at the ends.
		for (int32 J = First; J < End - 1; ++J)
		{
			const FVector A = Loop(J), B = Loop(J + 1);
			const FVector Overlap = (B - A).GetSafeNormal() * .12;
			Belt.Rod(A - Overlap, B + Overlap, .39, Webbing, 10);
			Belt.Rod(A + Up * .32, B + Up * .32, .11, Alloy, 6);
		}
		for (int32 J : {First, End - 1})
		{
			const FVector Tip = Loop(J);
			const FVector Along = J == First ? FVector::ForwardVector : -FVector::ForwardVector;
			const FVector Tab = Tip + Along * 1.65 - Out * 3.6 + Up * 2.;
			Belt.Sweep({Tip, Tip + Along * 1.4 - Out * .65, Tab}, .4, Webbing, 10);
			Belt.Sweep({Tab - Up, Tab + Up * 3.}, .55, Rubber, 10, Along, 1.1);
			for (double Z : {0., .4, 1.8, 2.2})
			{
				const FVector Stitch = Tab + Out * .56 + Up * Z;
				Belt.Rod(Stitch - Along * .68, Stitch + Along * .68, .065, Thread, 5);
			}
		}
	}
	Belt.Upload(*Mesh.Get());
}

void FModel::Preview(int32 Index, const FTransform& Pose, float Opacity)
{
	if (Index != PreviewIndex)
	{
		const FSize& Size = Rack()[Index];
		// Only the distinctive head and stem are shown in the picker.
		// Size changes within a family keep the same vertex topology.
		if (PreviewIndex != INDEX_NONE && Rack()[PreviewIndex].bCam != Size.bCam)
			Mesh->ClearAllMeshSections();
		FHardware Model;
		FLinearColor Paint(Size.Color);
		const double Stops[4] = {.22, .22, .22, .22};
		if (Size.bCam) Model.Cam(Size, Stops, Paint);
		else Model.Nut(Size, Paint);
		Model.Upload(*Mesh.Get());
		PreviewIndex = Index;
	}
	Mesh->SetWorldTransform(Pose);
	Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	Mesh->SetVisibility(true);
}

void FModel::Draw(const FSize& Size, const FPiece& Piece, bool bHighlight, bool bVisible)
{
	if (!Mesh.IsValid()) return;
	Mesh->SetVisibility(bVisible);
	if (!bVisible) return;
	const bool bRacked = Piece.Location == ELocation::Rack;
	FTransform Pose = Piece.Head;
	if (bRacked) Pose.SetScale3D(FVector(FRack::RackScale(Size)));
	Mesh->SetWorldTransform(Pose);
	const FLinearColor Color = Piece.FlashTime > 0.f ? Flash(Piece.Fit.Grade(), Piece.FlashTime)
		: bHighlight ? FLinearColor(.29f, .19f, .065f, .12f) : FLinearColor::Transparent;
	if (Glow != Color)
	{
		Material->SetVectorParameterValue(TEXT("Flash"), Color);
		Glow = Color;
	}
	bool bChanged = !Mesh->GetNumSections() || !LastRotation.Equals(Piece.Head.GetRotation(), .003);
	for (int32 I = 0; Size.bCam && I < 4; ++I)
	{
		const double Next = bRacked ? 1. : FMath::Max(Piece.Fit.Pull[I], double(Piece.Trigger));
		if (FMath::Abs(Pull[I] - Next) <= .002) continue;
		bChanged = true;
		Pull[I] = Next;
	}
	if (!bChanged) return;
	FHardware Model;
	FLinearColor Paint(Size.Color);
	Paint.A = .32f;
	if (Size.bCam) Model.Cam(Size, Pull, Paint);
	else Model.Nut(Size, Paint);
	Model.Draw(Piece.Head.GetRotation(), Paint);
	Model.Upload(*Mesh.Get());
	LastRotation = Piece.Head.GetRotation();
}
}
