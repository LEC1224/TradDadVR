#include "ClimbRope.h"

#include "ClimbMesh.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
constexpr int32 Sides = 8;
constexpr double Radius = .53;
// A 256 x 512 braid tile wraps the circumference once and follows the
// length of the rope. Its mip chain filters out the yarns at a distance.
constexpr double RepeatCm = 6.66;

FVector RopeTangent(const TArray<FRopeSpan::FParticle>& Nodes, int32 I)
{
	const FVector Before = Nodes[I].P - Nodes[FMath::Max(0, I - 1)].P;
	const FVector After = Nodes[FMath::Min(I + 1, Nodes.Num() - 1)].P - Nodes[I].P;
	const FVector In = Before.GetSafeNormal(), Out = After.GetSafeNormal();
	if ((In | Out) > -.55)
	{
		// A short bend at the edge of the palm can border a much longer
		// link. Limit its handles so it cannot double back on itself.
		const FVector Handle = (Before + After) * .5;
		if (I == 0 || I == Nodes.Num() - 1) return Handle;
		return Handle.GetClampedToMaxSize(1.45 * FMath::Min(Before.Size(), After.Size()));
	}
	// A bight reverses direction on the rounded fingers. Keep a finite
	// bend even when the two tension directions nearly cancel.
	FVector Turn = (In + Out).GetSafeNormal();
	if (Turn.IsNearlyZero())
	{
		FVector Other;
		In.FindBestAxisVectors(Turn, Other);
	}
	return Turn * FMath::Min3(5., Before.Size(), After.Size());
}

// Dressed figure-eight follow-through, in belt space (cm). Each row is
// one station across the two adjacent strands, laid out with rope-radius
// clearance in 3D. Traverse the second column backwards after the eye.
TArray<FVector> TiePath()
{
	struct FTurn { FVector Standing, Retraced; };
	static const FTurn Turns[] = {
		// Standing part and tail leave shoulder to shoulder.
		{{19.000, 0.000, -55.000}, {19.000, -1.080, -55.000}},
		{{18.116, -0.042, -54.887}, {18.176, -1.120, -54.909}},
		{{17.251, -0.130, -54.812}, {17.343, -1.204, -54.890}},
		{{16.388, -0.224, -54.860}, {16.536, -1.266, -55.106}},
		{{15.625, -0.310, -55.203}, {15.703, -1.388, -55.213}},
		{{15.104, -0.495, -55.829}, {14.870, -1.479, -55.451}},
		{{14.568, -0.570, -56.404}, {14.104, -1.404, -55.898}},
		// Turn under the eye, then across the front of the knot.
		{{13.887, -0.241, -56.615}, {13.353, -1.013, -56.079}},
		{{13.395, 0.312, -56.353}, {12.741, -0.422, -55.907}},
		{{13.268, 0.776, -55.716}, {12.348, 0.246, -55.518}},
		{{13.245, 1.057, -54.956}, {12.215, 0.747, -54.852}},
		{{13.302, 1.141, -54.170}, {12.338, 0.681, -54.014}},
		{{13.602, 0.802, -53.541}, {12.744, 0.150, -53.469}},
		{{14.114, 0.240, -53.318}, {13.322, -0.494, -53.344}},
		{{14.710, -0.325, -53.387}, {13.946, -1.089, -53.389}},
		{{15.316, -0.882, -53.612}, {14.544, -1.636, -53.596}},
		{{15.881, -1.471, -53.944}, {15.021, -2.113, -54.054}},
		{{16.330, -2.097, -54.411}, {15.354, -2.431, -54.731}},
		// Pass behind the first wrap and around the standing part.
		{{16.622, -2.425, -55.200}, {15.592, -2.463, -55.520}},
		{{16.783, -2.522, -56.095}, {15.813, -2.078, -56.259}},
		{{17.071, -2.149, -56.851}, {16.121, -1.645, -56.941}},
		{{17.440, -1.397, -57.137}, {16.460, -1.015, -57.385}},
		{{17.719, -0.548, -57.088}, {16.721, -0.208, -57.326}},
		{{17.893, 0.247, -56.788}, {16.873, 0.569, -56.938}},
		{{17.909, 0.733, -56.100}, {16.953, 1.189, -56.308}},
		{{17.834, 0.960, -55.296}, {16.824, 1.318, -55.436}},
		{{17.710, 0.974, -54.502}, {16.636, 0.954, -54.614}},
		// Return over the standing part in the second paired collar.
		{{17.692, 0.600, -53.831}, {16.636, 0.394, -53.915}},
		{{17.888, -0.077, -53.533}, {16.874, -0.413, -53.697}},
		{{18.238, -0.810, -53.627}, {17.232, -1.182, -53.745}},
		{{18.602, -1.536, -53.929}, {17.574, -1.856, -54.003}},
		{{18.839, -2.093, -54.568}, {17.781, -2.307, -54.570}},
		{{18.827, -2.073, -55.454}, {17.789, -2.309, -55.276}},
		{{18.544, -1.404, -55.997}, {17.592, -1.858, -55.763}},
		{{17.967, -0.683, -55.989}, {17.141, -1.377, -56.049}},
		{{17.264, -0.153, -55.920}, {16.554, -0.895, -56.252}},
		{{16.564, 0.269, -55.834}, {15.976, -0.331, -56.512}},
		// Pass through the far collar and open up toward the tie-in.
		{{15.908, 0.660, -55.645}, {15.414, 0.300, -56.535}},
		{{15.257, 0.771, -55.219}, {14.735, 0.507, -56.127}},
		{{14.612, 0.580, -54.726}, {14.228, 0.158, -55.644}},
		{{13.902, 0.227, -54.440}, {13.982, -0.487, -55.246}},
		{{13.140, -0.062, -54.483}, {13.426, -0.980, -54.975}},
		{{12.390, -0.297, -54.533}, {12.622, -1.195, -55.085}},
		{{11.390, -0.080, -54.780}, {11.793, -1.162, -55.246}},
		{{10.630, 0.690, -55.250}, {10.840, -1.290, -55.400}},
	};
	TArray<FVector> Controls;
	for (const FTurn& Turn : Turns) Controls.Add(Turn.Standing);
	// A single bight around the upright tie-in webbing.
	Controls.Append({{9.89, 1.45, -55.74}, {8.94, 1.51, -56.13}, {8.18, .99, -56.3},
		{7.95, 0., -56.3}, {8.18, -.99, -56.3}, {8.94, -1.51, -56.13}, {9.93, -1.48, -55.74}});
	for (int32 J = UE_ARRAY_COUNT(Turns) - 1; J >= 0; --J) Controls.Add(Turns[J].Retraced);
	// The finished tail peels down beside the live rope.
	Controls.Append({{19.96, -1.1, -55.11}, {20.56, -1.35, -55.85}, {20.55, -1.76, -57.18},
		{20.13, -2.36, -59.86}, {19.9, -2.52, -61.34}});

	TArray<FVector> Path;
	Path.Reserve(4 * Controls.Num());
	Path.Add(Controls[0]);
	for (int32 J = 1; J < Controls.Num(); ++J)
	{
		const FVector A = Controls[J - 1], B = Controls[J];
		const FVector TA = (B - Controls[FMath::Max(0, J - 2)]) * .5;
		const FVector TB = (Controls[FMath::Min(J + 1, Controls.Num() - 1)] - A) * .5;
		for (int32 L = 1; L <= 4; ++L) Path.Add(FMath::CubicInterp(A, TA, B, TB, L * .25));
	}
	return Path;
}

void BuildKnot(FClimbMesh& Mesh)
{
	const TArray<FVector> Path = TiePath();
	constexpr int32 KnotSides = 10;
	Mesh.Tube(Path, Radius, FLinearColor::White, KnotSides, FVector::RightVector, 0., -RepeatCm);
	// Shade contact between wraps once at creation. The mobile renderer
	// uses no self-shadow passes for the player's gear.
	for (int32 I = 0; I < Mesh.P.Num(); ++I)
	{
		Mesh.UV[I].X = 1. - Mesh.UV[I].X;
		const int32 Ring = I / (KnotSides + 1);
		double Occlusion = 0.;
		for (int32 J = 0; J < Path.Num(); J += 2)
		{
			if (FMath::Abs(J - Ring) < 4) continue;
			const FVector D = Path[J] - Mesh.P[I];
			const double D2 = D.SizeSquared();
			if (D2 >= 4.) continue;
			const double Facing = FMath::Max(0., D | Mesh.N[I]);
			Occlusion += Facing * (4. - D2) / FMath::Max(.2, D2);
		}
		const float Shade = float(1. / (1. + .085 * Occlusion));
		const FLinearColor Tint = Ring >= Path.Num() - 3 ? FLinearColor(.07f, .09f, .13f) : FLinearColor::White;
		Mesh.Colors[I] = (Tint * Shade).QuantizeRound();
	}
}
}

void FClimbRope::Initialize(AActor* Owner, UMaterialInterface* Hardware, UMaterialInterface* Sheath)
{
	Line.Initialize(Owner, Sheath);
	Knot.Initialize(Owner, Sheath);
	Tube.Initialize(Owner, Hardware);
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
	if (Device.bMounted)
	{
		Path.Add(Tie(Eye, Belt.GetRotation()));
		// In through one lip, under the locking bar and back up the
		// other lip. The incoming loaded span starts at the outlet.
		const FVector Thread[] = {{2.8, -2.7, -4.}, {1.8, -2.8, .8}, {0., -2.6, 2.4},
			{-1.1, -1.7, 2.5}, {-1.1, -.96, 1.5}, {-1.12, -.96, -2.6},
			{-.77, -.96, -3.4}, {0., -.96, -3.68}, {.77, -.96, -3.4}, {1.1, -.96, -2.6}};
		for (const FVector& Local : Thread)
		{
			const FVector P = Belt.TransformPosition(FRappelDevice::Front + Local);
			Path.Add(P);
		}
	}
	for (int32 K = 0; K <= Clips.Num(); ++K)
	{
		const FRopeSpan& Span = Spans[K == 0 ? 0 : Clips[K - 1] + 1];
		const auto& Nodes = Span.Nodes;
		if (K && FVector::DistSquared(Nodes[0].P, Eye) < 165. * 165.)
		{
			// Finish the wrap around the lower bar between the pinned
			// ends. Keep the centre of the passage inside the carabiner.
			const FVector A = Path.Last();
			for (int32 J = 1; J < 4; ++J)
			{
				const double T = J * .25;
				Path.Add(FMath::Lerp(A, Nodes[0].P, T) + FVector::UpVector * (.23 * FMath::Sin(UE_DOUBLE_PI * T)));
			}
		}
		Path.Add(Nodes[0].P);
		for (int32 J = 1; J < Nodes.Num(); ++J)
		{
			const FVector A = Nodes[J - 1].P, B = Nodes[J].P;
			const bool bAtKnot = K == 0 && J == 1 && !Device.bMounted;
			const int32 Detail = bAtKnot ? 12 : FVector::DistSquared(Eye, A) < 165. * 165. ? 6 : 1;
			// Interpolation must not bow the rope through a finger when
			// both ends of a lifted loop hang on the same side of the hand.
			const bool bInPalm = Span.PalmLinks.Contains(J - 1);
			FVector TA = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J - 1);
			if (bAtKnot && !bInPalm)
			{
				// Leave the knot alongside its tail before bending under load.
				TA = Belt.GetUnitAxis(EAxis::X) * FMath::Min(7., (B - A).Size());
			}
			const FVector TB = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J);
			for (int32 L = 1; L <= Detail; ++L)
			{
				const double T = double(L) / Detail;
				Path.Add(Detail == 1 ? B : FMath::CubicInterp(A, TA, B, TB, T));
			}
		}
	}
	// The textured seam adds one vertex per ring. Six near samples
	// replace nine since tracer detail no longer needs extra geometry.
	FClimbMesh Mesh(Path.Num() * (Sides + 1));
	Mesh.Tube(Path, Radius, FLinearColor::White, Sides, Belt.GetUnitAxis(EAxis::Y), 0., RepeatCm);
	auto& Component = *Line.Mesh.Get();
	if (const auto* Section = Component.GetProcMeshSection(0))
	{
		if (Section->ProcVertexBuffer.Num() != Mesh.P.Num()) Component.ClearAllMeshSections();
	}
	Mesh.Upload(Component);
	Component.SetVisibility(true);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTieInTest, "TradDadVR.Climbing.Rope.TieIn",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTieInTest::RunTest(const FString& Parameters)
{
	const TArray<FVector> Path = TiePath();
	TestTrue(TEXT("No gap to the moving lead"), Path[0].Equals(FClimbRope::Tie(FVector::ZeroVector)));
	int32 Eye = INDEX_NONE;
	double Closest = TNumericLimits<double>::Max();
	for (int32 I = 1; I < Path.Num(); ++I)
	{
		// Count passages through the opening in the upright webbing.
		const FVector& P = Path[I];
		if (P.X > 6.5 && P.X < 9.2 && P.Z < -55. && P.Z > -58. && (P.Y > 0.) != (Path[I - 1].Y > 0.))
		{
			TestEqual(TEXT("Only one pass through the harness"), Eye, INDEX_NONE);
			Eye = I;
		}
		double Arc = 0.;
		for (int32 J = I - 1; J >= 0; --J)
		{
			Arc += FVector::Distance(Path[J], Path[J + 1]);
			if (Arc > 2.8 * Radius) Closest = FMath::Min(Closest, FVector::DistSquared(P, Path[J]));
		}
	}
	// Allow a little compression where two loaded strands meet.
	TestTrue(TEXT("Wraps cannot cut through one another"), Closest > FMath::Square(1.9 * Radius));
	if (!TestTrue(TEXT("Threaded eye with a free tail"), Eye > 0 && 2 * Eye < Path.Num() - 1)) return false;
	for (int32 I = 0; I < Eye && Path[I].X > 11.; ++I)
	{
		if (FVector::Distance(Path[I], Path[2 * Eye - I]) > 3. * Radius)
			return TestTrue(TEXT("Return strand stays beside the original turns"), false);
	}
	return true;
}
#endif
