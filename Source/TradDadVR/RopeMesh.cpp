#include "ClimbRope.h"

#include "ClimbMesh.h"

namespace
{
constexpr int32 Sides = 8;
constexpr double Radius = .53;
const FLinearColor Sheath(.98f, .20f, .025f, 0.f);
const FColor Tracer = FLinearColor(.085f, .038f, .048f, 0.f).QuantizeRound();
const FColor Gold = FLinearColor(1.f, .68f, .17f, 0.f).QuantizeRound();

void Weave(FClimbMesh& Mesh, int32 Ring, double Cm)
{
	// Two spiral tracers and a repeating gold dash follow material distance
	// from the knot, so a moving guide shows rope sliding through the hand.
	const int32 Phase = FMath::FloorToInt(Cm * 1.4);
	Mesh.Colors[Ring + (Phase % Sides)] = Tracer;
	Mesh.Colors[Ring + ((Phase + 4) % Sides)] = Phase % 12 < 8 ? Gold : Tracer;
}

void BuildKnot(FClimbMesh& Mesh)
{
	const FLinearColor Webbing(.044f, .084f, .102f, 0.f);
	const FLinearColor Binding(.16f, .32f, .35f, 0.f);
	const FVector Wide = FVector::RightVector;
	// Rear loop, stitched to two tabs on the back of the waist belt.
	const FVector Rear = FRappelDevice::Rear + FVector(0., 0., 8.);
	Mesh.Sweep({Rear + FVector(6., -10., 2.), Rear + FVector(2., -9., .4),
		Rear + FVector(2., -3., 0.), Rear + FVector(2., 0., 0.), Rear - FVector(2., 0., 0.),
		Rear + FVector(-2., 4., 0.), Rear + FVector(1., 9., .4), Rear + FVector(6., 10., 2.)}, .43, Binding, 10);
	for (double Side : {-1., 1.})
	{
		const FVector Tip = Rear + FVector(6., Side * 10., 2.);
		Mesh.Sweep({Tip - FVector::UpVector, Tip + 3. * FVector::UpVector}, .55, Webbing, 10, Wide, 1.3);
	}
	Mesh.Sweep({{4., -13., -52.}, {6., -8., -52.}, {7., 0., -52.},
		{6., 8., -52.}, {4., 13., -52.}}, .42, Webbing, 10, FVector::UpVector, 2.);
	Mesh.Sweep({{6., 0., -52.}, {8.4, 0., -51.6}, {9.4, 0., -52.5}, {9.7, 0., -55.6},
		{9., 0., -58.6}, {7., 0., -59.}, {6., 0., -56.}, {6., 0., -52.}}, .36, Binding, 10, Wide, 1.1);
	for (double Z : {-52.4, -52.8, -53.2})
		Mesh.Rod({9.72, -.83, Z}, {9.72, .83, Z}, .065, FLinearColor(.82f, .74f, .48f, 0.f));

	// A doubled figure-eight (4_1) with a short opening in the outer arc.
	// Offset the returning strand in the plane normal to the tangent.
	auto Curve = [](double T)
	{
		const double R = 2. + FMath::Cos(2. * T);
		return FVector(14. + 1.58 * R * FMath::Cos(3. * T), 1.15 * R * FMath::Sin(3. * T),
			-54.5 + 1.57 * FMath::Sin(4. * T));
	};
	for (double Side : {-1., 1.})
	{
		TArray<FVector> Path;
		Path.Add(Side < 0. ? FClimbRope::Tie(FVector::ZeroVector) : FVector(16., 5., -60.));
		Path.Add(Side < 0. ? FVector(19.2, 1.2, -54.) : FVector(18.9, 4.2, -56.));
		for (int32 J = 0; J <= 128; ++J)
		{
			const double T = FMath::Lerp(.21, 2. * UE_DOUBLE_PI - .21, J / 128.);
			const FVector Tangent = Curve(T + .001) - Curve(T - .001);
			Path.Add(Curve(T) + Side * .56 * (Tangent ^ FVector::UpVector).GetSafeNormal());
		}
		Path.Add({16.2, -3.1 - Side * .58, -56.6});
		Path.Add({12., -3. - Side * .58, -57.2});
		Path.Add({8.5, -1.7, -56. + Side * .6});
		Path.Add({8., 0., -56. + Side * .6});
		if (Side > 0.) Path.Add({8., 0., -56.6});
		const int32 Start = Mesh.P.Num();
		Mesh.Tube(Path, Radius, Sheath, Sides);
		double D = 0.;
		for (int32 J = 0; J < Path.Num(); ++J)
		{
			if (J) D += FVector::Distance(Path[J], Path[J - 1]);
			Weave(Mesh, Start + J * Sides, D);
		}
	}
	Mesh.Rod({16., 5., -60.}, {16.42, 4.88, -59.42}, .55, Webbing);
}
}

void FClimbRope::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	Line.Initialize(Owner, Surface);
	Knot.Initialize(Owner, Surface);
	Tube.Initialize(Owner, Surface);
	FRappelDevice::Build(Tube);
	FClimbMesh Mesh;
	BuildKnot(Mesh);
	Mesh.Upload(*Knot.Mesh.Get());
}

void FClimbRope::Draw(const FTransform& Belt)
{
	if (!Line.Mesh.IsValid()) return;
	const FVector Eye = Belt.GetLocation();
	Knot.Mesh->SetWorldTransform(Belt);
	TArray<FVector> Path;
	TArray<double> Distance;
	if (Device.bMounted)
	{
		Path.Add(Tie(Eye, Belt.GetRotation()));
		Distance.Add(0.);
		// In through one lip, under the locking bar and back up the
		// other lip. The incoming loaded span starts at the outlet.
		const FVector Thread[] = {{2.8, -2.7, -4.}, {1.8, -2.8, .8}, {0., -2.6, 2.4},
			{-1.1, -1.7, 2.5}, {-1.1, -.96, 1.5}, {-1.12, -.96, -2.6},
			{-.77, -.96, -3.4}, {0., -.96, -3.68}, {.77, -.96, -3.4}, {1.1, -.96, -2.6}};
		for (const FVector& Local : Thread)
		{
			const FVector P = Belt.TransformPosition(FRappelDevice::Front + Local);
			Distance.Add(Distance.Last() + FVector::Dist(Path.Last(), P));
			Path.Add(P);
		}
	}
	const double Prefix = Distance.IsEmpty() ? 0. : Distance.Last() + 4.1;
	for (int32 K = 0; K <= Clips.Num(); ++K)
	{
		const FRopeSpan& Span = Spans[K == 0 ? 0 : Clips[K - 1] + 1];
		const auto& Nodes = Span.Nodes;
		Path.Add(Nodes[0].P);
		Distance.Add(Prefix + Span.Start);
		for (int32 J = 1; J < Nodes.Num(); ++J)
		{
			const FVector A = Nodes[J - 1].P, B = Nodes[J].P;
			const FVector TA = (B - Nodes[FMath::Max(0, J - 2)].P) * .5;
			const FVector TB = (Nodes[FMath::Min(J + 1, Nodes.Num() - 1)].P - A) * .5;
			const int32 Detail = FVector::DistSquared(Eye, A) < 165. * 165. ? 5 : 1;
			for (int32 L = 1; L <= Detail; ++L)
			{
				const double T = double(L) / Detail;
				Path.Add(Detail == 1 ? B : FMath::CubicInterp(A, TA, B, TB, T));
				Distance.Add(Prefix + Span.Start + Span.Rest * (J - 1 + T) / (Nodes.Num() - 1));
			}
		}
	}
	FClimbMesh Mesh(Path.Num() * Sides);
	Mesh.Tube(Path, Radius, Sheath, Sides);
	for (int32 J = 0; J < Path.Num(); ++J) Weave(Mesh, J * Sides, Distance[J]);
	auto& Component = *Line.Mesh.Get();
	if (const auto* Section = Component.GetProcMeshSection(0))
	{
		if (Section->ProcVertexBuffer.Num() != Mesh.P.Num()) Component.ClearAllMeshSections();
	}
	Mesh.Upload(Component);
	Component.SetVisibility(true);
}
