#include "RockGaps.h"

#include "ClimbingCrag.h"
#include "CragWall.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BirchBlockTests.h"
#include "ClimbRope.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace Crag::Gaps
{
// Cut the fine triangles perpendicular to the local run. Two exposed
// banks can enclose a gap without sharing vertices or triangulation.
constexpr double Spacing = 2.;
constexpr double MinDepth = 1.4;
constexpr double MaxWidth = 16.;

// Choose the sweep in which the crack advances faster than it drifts.
// On an exact diagonal only the upright frame owns the opening.
template<bool bUpright>
bool FacesBank(const FVector& N)
{
	if (N.Z == 0. || N.Z * N.Z < .36 * N.SizeSquared()) return false;
	const double Across = FMath::Abs(N.Z);
	const double Along = FMath::Abs(N.Y);
	return bUpright ? Across >= Along : Across > Along;
}

struct FSegment
{
	FVector2D A, B; // Ordered from the outside of the wall inwards.
	double Drift = 0.; // dZ / dY at constant depth.

	double Height(double X) const
	{
		return FMath::Lerp(A.Y, B.Y, (X - A.X) / (B.X - A.X));
	}
};

struct FSection
{
	TArray<FSegment> Floor, Roof, Stone;
	struct FObstruction { FVector Tips[3]; };
	TArray<FObstruction> Between;

	template<bool bUpright>
	void Cut(double Y, const FVector& A, const FVector& B, const FVector& C)
	{
		// Half-open intervals give a shared edge to exactly one triangle.
		if ((A.Y > Y) == (B.Y > Y) && (A.Y > Y) == (C.Y > Y)) return;
		auto At = [Y](const FVector& P, const FVector& Q)
		{
			const FVector V = FMath::Lerp(P, Q, (Y - P.Y) / (Q.Y - P.Y));
			return FVector2D(V.X, V.Z);
		};
		// Follow the triangle winding. The direction of the cut tells
		// us which side of the rock faces into the opening.
		const FVector2D P = A.Y <= Y && B.Y > Y ? At(A, B) : B.Y <= Y && C.Y > Y ? At(B, C) : At(C, A);
		const FVector2D Q = A.Y > Y && B.Y <= Y ? At(A, B) : B.Y > Y && C.Y <= Y ? At(B, C) : At(C, A);
		if (P.Equals(Q, .00001)) return;
		const FSegment Edge = P.X < Q.X ? FSegment{P, Q} : FSegment{Q, P};
		Stone.Add(Edge);
		if (Edge.B.X - Edge.A.X <= FMath::Abs(P.Y - Q.Y)) return;
		const FVector N = (C - A) ^ (B - A);
		if (!FacesBank<bUpright>(N)) return;
		(P.X < Q.X ? Floor : Roof).Add({Edge.A, Edge.B, -N.Y / N.Z});
	}

	// A bearing surface often spans a number of triangles. Keep its
	// corners where a straight span would smooth away a real constriction.
	static void Join(TArray<FSegment>& Edges)
	{
		Edges.Sort([](const FSegment& L, const FSegment& R) { return L.A.X < R.A.X; });
		for (int32 I = 0; I < Edges.Num(); ++I)
		{
			FSegment& E = Edges[I];
			if (E.B.X <= E.A.X) continue;
			for (int32 J = I + 1; J < Edges.Num(); ++J)
			{
				FSegment& Next = Edges[J];
				if (Next.A.X > E.B.X + .0001) break;
				if (Next.B.X <= Next.A.X || !Next.A.Equals(E.B, .0001)) continue;
				const FSegment Together{E.A, Next.B};
				if (FMath::Abs(Together.Height(E.B.X) - E.B.Y) > .09) continue;
				E.B = Next.B;
				Next.B = Next.A;
			}
		}
		Edges.RemoveAllSwap([](const FSegment& E) { return E.B.X - E.A.X < MinDepth; }, EAllowShrinking::No);
	}

	// Check the entire mouth and insertion path. A face blocking just
	// the middle of a recess must still stop a hand or a retracted cam.
	bool Blocked(double Front, double Back, const FSegment& Low, const FSegment& High,
		double& Lip, double& Ceiling) const
	{
		constexpr double Wear = .10;
		const double Bottom = FMath::Min(Lip, Low.Height(Back)) + Wear;
		const double Top = FMath::Max(Ceiling, High.Height(Back)) - Wear;
		for (const FSegment& E : Stone)
		{
			if (E.A.X >= Back - .001 || FMath::Max(E.A.Y, E.B.Y) <= Bottom || FMath::Min(E.A.Y, E.B.Y) >= Top) continue;
			if (E.A.X < Front)
			{
				const double Z = E.B.X <= Front ? E.B.Y : E.Height(Front);
				// One bank can extend past the other. A bevel on that
				// approach narrows the available entrance before the
				// overlap begins. Keep its narrowest clear section.
				const double TopEdge = FMath::Max(E.A.Y, Z), Foot = FMath::Min(E.A.Y, Z);
				if (TopEdge <= Low.Height(Front) + .55) Lip = FMath::Max(Lip, TopEdge);
				else if (Foot >= High.Height(Front) - .55) Ceiling = FMath::Min(Ceiling, Foot);
				else return true;
				if (E.B.X <= Front) continue;
			}
			const double X0 = FMath::Max(E.A.X, Front), X1 = FMath::Min(E.B.X, Back);
			const double Z0 = X0 == E.A.X ? E.A.Y : E.Height(X0);
			const double Z1 = X1 == E.B.X ? E.B.Y : E.Height(X1);
			// The three segments are linear over this interval. A clear
			// segment must stay on the same side of both end sections.
			if (Z0 <= Low.Height(X0) + Wear && Z1 <= Low.Height(X1) + Wear) continue;
			if (Z0 >= High.Height(X0) - Wear && Z1 >= High.Height(X1) - Wear) continue;
			return true;
		}
		return false;
	}

	// A thin flake can lie entirely between two slice planes. Test it
	// against the interpolated aperture before linking the two samples.
	bool Interrupted(const FClimbCrack::FStation& Last, double Y, double Front, double Back,
		double A, double B, double C, double D) const
	{
		for (const auto& Obstacle : Between)
		{
			bool Below = true, Above = true, Behind = true;
			for (const FVector& P : Obstacle.Tips)
			{
				const double T = (P.Y - Y) / Spacing + 1.;
				const double U = FMath::Clamp((P.X - Last.Relief) / Last.Recess, 0., 1.);
				const double V = FMath::Clamp((P.X - Front) / (Back - Front), 0., 1.);
				const double Centre = -Last.Offset - U * Last.Rise;
				const double Half = .5 * (Last.Width + U * Last.Widen);
				Below &= P.Z <= FMath::Lerp(Centre - Half, FMath::Lerp(A, C, V), T) + .10;
				Above &= P.Z >= FMath::Lerp(Centre + Half, FMath::Lerp(B, D, V), T) - .10;
				Behind &= P.X >= FMath::Lerp(double(Last.Relief + Last.Recess), Back, T) - .001;
			}
			if (!Below && !Above && !Behind) return true;
		}
		return false;
	}

	void Append(double Y, TArray<FCrossJoint>& Runs, TArray<FCrossJoint>& Next)
	{
		if (!Floor.IsEmpty() && !Roof.IsEmpty())
		{
			Join(Floor);
			Join(Roof);
		}
		for (const FSegment& Low : Floor)
		for (const FSegment& High : Roof)
		{
			const double Front = FMath::Max(Low.A.X, High.A.X);
			const double Back = FMath::Min(Low.B.X, High.B.X);
			if (Back - Front < MinDepth) continue;
			double A = Low.Height(Front), B = High.Height(Front);
			const double C = Low.Height(Back), D = High.Height(Back);
			if (B - A < .7 || B - A > MaxWidth || D < C - .001 || Blocked(Front, Back, Low, High, A, B)) continue;
			const double Width = B - A;
			if (Width < .7) continue;

			// On narrow diagonals the two mouths can miss one another.
			// In that case both rock planes must predict the displacement.
			const double Mid = .5 * (A + B);
			int32 Index = INDEX_NONE;
			double Best = UE_DOUBLE_BIG_NUMBER;
			for (int32 I = 0; I < Runs.Num(); ++I)
			{
				const auto& Last = Runs[I].Stations.Last();
				const double Rise = FMath::Abs(Last.Offset + Mid);
				const double Shift = FMath::Abs(Last.Relief - Front);
				const double Score = Rise + .4 * Shift + .5 * FMath::Abs(Last.Width - Width);
				if (Score >= Best ||
					Rise > Spacing * 1.3 || Shift > Spacing * 2. ||
					Last.Relief >= Back || Last.Relief + Last.Recess <= Front) continue;
				if (Rise >= .5 * (Last.Width + Width) &&
					(FMath::Abs(Last.Offset + Mid - Spacing * Low.Drift) > .2 ||
					 FMath::Abs(Last.Offset + Mid - Spacing * High.Drift) > .2)) continue;
				if (!Between.IsEmpty() && Interrupted(Last, Y, Front, Back, A, B, C, D)) continue;
				Best = Score;
				Index = I;
			}
			FCrossJoint& Run = Next.AddDefaulted_GetRef();
			if (Index != INDEX_NONE)
			{
				Run = MoveTemp(Runs[Index]);
				Runs.RemoveAtSwap(Index, 1, EAllowShrinking::No);
			}
			else Run.Crack.Y = float(Y);
			// The existing local frame maps +Z along the joint and +Y
			// downwards. Preserve both the centre drift and flare at depth.
			Run.Stations.Add({float(Y - Run.Crack.Y), float(-Mid), float(Width), float(Front), float(Back - Front),
				float(Mid - .5 * (C + D)), float(D - C - Width)});
			Run.Bounds += FVector(Front, Y, A);
			Run.Bounds += FVector(Front, Y, B);
			Run.Bounds += FVector(Back, Y, C);
			Run.Bounds += FVector(Back, Y, D);
		}
		Stone.Reset();
		Between.Reset();
		Floor.Reset();
		Roof.Reset();
	}
};

void Finish(TArray<FCrossJoint>& Runs, FClimbBand& Band)
{
	for (auto& Run : Runs)
	{
		if (Run.Stations.Num() < 2) continue;
		Run.Crack.Height = Run.Stations.Last().Z;
		Run.Crack.Profile = FClimbCrack::EProfile::Cross;
		Run.Crack.Path = Run.Stations;
		Band.Splits->Add(MoveTemp(Run));
	}
	Runs.Reset();
}
// Intersect the actual exterior triangles in two directions. An upright
// slice uses (X,Z,-Y), leaving the winding and +X insertion unchanged.
// A slant can be represented in either sweep, so give each mouth to its
// shallower projection in the wall plane.
template<bool bUpright>
void Measure(const FProcMeshSection& Surface, FClimbBand& Band)
{
	const auto& V = Surface.ProcVertexBuffer;
	const auto& Indices = Surface.ProcIndexBuffer;
	auto Local = [](const FVector& P)
	{
		if constexpr (bUpright) return FVector(P.X, P.Z, -P.Y);
		else return P;
	};
	auto Point = [&](int32 I) { return Local(V[Indices[I]].Position); };
	const FBox Box(Local(Band.Bounds.Min).ComponentMin(Local(Band.Bounds.Max)),
		Local(Band.Bounds.Min).ComponentMax(Local(Band.Bounds.Max)));
	const int32 First = FMath::CeilToInt(Box.Min.Y / Spacing);
	const int32 Count = FMath::CeilToInt(Box.Max.Y / Spacing) - First;
	if (!Count) return;

	// Rasterize an upper bound on the possible opening first. A cell
	// with no surface facing down into it cannot contain a gap. The
	// second pass also sees steep intervening faces that block entry.
	constexpr double Cell = 12.;
	const int32 Rows = 1 + FMath::FloorToInt((Box.Max.Z - Box.Min.Z) / Cell);
	TArray<uint8> Occupied;
	Occupied.SetNumZeroed(Count * Rows);
	// The strips in the wrist index run up the wall. Traverse them a
	// row at a time here so adjacent triangles reuse the same vertices
	// instead of crossing the entire mesh on every column.
	TArray<int32, TInlineAllocator<Stride>> Starts;
	for (const auto& Group : Band.Face)
		for (const auto& Strip : Group.Strips) Starts.Add(Strip.Column * 6);
	auto Triangles = [&](auto Visit)
	{
		for (int32 R = 0; R < Band.Rows; ++R)
		{
			const int32 RowStart = R * (Stride - 1) * 6;
			for (int32 Offset : Starts)
			{
				const int32 Index = RowStart + Offset;
				Visit(Index);
				Visit(Index + 3);
			}
		}
		for (const FStonePart& Part : Band.Parts)
			for (int32 I = Part.First; I < Part.End; I += 3) Visit(I);
		constexpr int32 IndexCount = FClimbChip::Rows * (FClimbChip::Width - 1) * 6;
		for (const FClimbChip& Chip : Band.Chips)
			for (int32 I = Chip.FirstIndex; I < Chip.FirstIndex + IndexCount; I += 3) Visit(I);
	};
	auto Row = [&](double Z) { return FMath::Max(0, FMath::FloorToInt((Z - Box.Min.Z) / Cell)); };
	bool bHasOpposition = false;
	Triangles([&](int32 I)
	{
		const FVector A = Point(I), B = Point(I+1), C = Point(I+2);
		const FVector N = (C - A) ^ (B - A);
		if (N.Z >= 0. || !FacesBank<bUpright>(N)) return;
		const int32 Begin = FMath::CeilToInt(FMath::Min3(A.Y, B.Y, C.Y) / Spacing) - First;
		const int32 End = FMath::CeilToInt(FMath::Max3(A.Y, B.Y, C.Y) / Spacing) - First;
		const int32 Low = Row(FMath::Min3(A.Z, B.Z, C.Z) - MaxWidth);
		const int32 High = Row(FMath::Max3(A.Z, B.Z, C.Z));
		bHasOpposition |= Begin < End;
		for (int32 J = Begin; J < End; ++J)
			FMemory::Memset(Occupied.GetData() + J * Rows + Low, 1, High - Low + 1);
	});
	if (!bHasOpposition) return;
	TArray<TArray<int32>> Columns;
	Columns.SetNum(Count);
	Triangles([&](int32 I)
	{
		const FVector A = Point(I), B = Point(I+1), C = Point(I+2);
		const int32 Begin = FMath::CeilToInt(FMath::Min3(A.Y, B.Y, C.Y) / Spacing) - First;
		const int32 End = FMath::CeilToInt(FMath::Max3(A.Y, B.Y, C.Y) / Spacing) - First;
		const int32 Low = Row(FMath::Min3(A.Z, B.Z, C.Z)), High = Row(FMath::Max3(A.Z, B.Z, C.Z));
		if (Begin == End)
		{
			if (Begin <= 0 || Begin >= Count) return;
			// Keep sub-slice obstructions separate from the cuts at
			// the next column. Index zero is also a valid triangle.
			for (int32 K = Low; K <= High; ++K)
				if (Occupied[Begin * Rows + K] || Occupied[(Begin - 1) * Rows + K])
				{
					Columns[Begin].Add(~I);
					break;
				}
			return;
		}
		for (int32 J = Begin; J < End; ++J)
		for (int32 K = Low; K <= High; ++K)
			if (Occupied[J * Rows + K])
			{
				Columns[J].Add(I);
				break;
			}
	});

	const int32 Previous = Band.Splits->Num();
	FSection Slice;
	TArray<FCrossJoint> Runs, Next;
	for (int32 J = 0; J < Count; ++J)
	{
		const double Y = (J + First) * Spacing;
		for (int32 I : Columns[J])
		{
			if (I >= 0) Slice.Cut<bUpright>(Y, Point(I), Point(I+1), Point(I+2));
			else Slice.Between.Add({{Point(~I), Point((~I)+1), Point((~I)+2)}});
		}
		Slice.Append(Y, Runs, Next);
		Finish(Runs, Band);
		Swap(Runs, Next);
	}
	Finish(Runs, Band);
	if constexpr (bUpright)
	{
		for (int32 I = Previous; I < Band.Splits->Num(); ++I)
		{
			auto& Run = (*Band.Splits)[I];
			const FVector Min = Run.Bounds.Min, Max = Run.Bounds.Max;
			Run.Bounds = FBox(FVector(Min.X, -Max.Z, Min.Y), FVector(Max.X, -Min.Z, Max.Y));
			Run.LocalFrame = MakeShared<FTransform>(FVector(0., 0., Run.Crack.Y));
			Run.Crack.SlotFrame = Run.LocalFrame.Get();
		}
	}
}
}

void Crag::IndexGaps(const FProcMeshSection& Surface, FClimbBand& Band)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_IndexGaps);
	Gaps::Measure<false>(Surface, Band);
	Gaps::Measure<true>(Surface, Band);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRockGapTest, "TradDadVR.Climbing.RockGaps",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRockGapTest::RunTest(const FString& Parameters)
{
	using namespace Crag;
	// Two disconnected, differently sized block faces. Neither face
	// references the other's vertices. Move them between arbitrary rows
	// and leave all the unused triangles degenerate.
	auto Sample = [](int32 Lower, int32 Upper, double Obstruction, bool bNeedle = false)
	{
		FSurface Mesh;
		FClimbBand Band;
		Band.Rows = RowsPerBed;
		auto& Indices = Mesh.Section.ProcIndexBuffer;
		Indices.SetNumZeroed(Band.Rows * (Stride - 1) * 6);
		auto Face = [&](int32 Row, double X0, double Z0, double X1, double Z1)
		{
			if (Row == INDEX_NONE) return;
			const int32 Start = Mesh.Section.ProcVertexBuffer.Num();
			auto Edge = [&](double X, double Z)
			{
				const bool Short = Row == 9 && bNeedle;
				for (double Y : {Short ? .5 : -12., Short ? 1.5 : 12.})
					Mesh.Point({X + .15 * Y, Y, Z + .2 * Y + .04 * X}, FLinearColor::White);
			};
			Edge(X0, Z0);
			Edge(X1, Z1);
			int32 Index = Row * (Stride - 1) * 6;
			for (int32 I : {0, 1, 3, 0, 3, 2}) Indices[Index++] = Start + I;
		};
		Face(Lower, 0., 140., 16., 140.);
		Face(Upper, 15., 144., 1., 144.);
		if (Obstruction < 16.) Face(9, Obstruction, 139., Obstruction, 145.);
		Band.Bounds = Mesh.Section.SectionLocalBox;
		auto& Group = Band.Face.AddDefaulted_GetRef();
		auto& Strip = Group.Strips.AddDefaulted_GetRef();
		Group.Bounds = Strip.Bounds = Band.Bounds;
		Strip.Column = 0;
		Strip.Beds.Add(Band.Bounds);
		IndexGaps(Mesh.Section, Band);
		return Band.Splits;
	};
	for (int32 Row : {0, 3, 7})
	{
		const auto Joints = Sample(Row, 8 - Row, 16.);
		if (!TestEqual(TEXT("One opening between the two blocks"), Joints->Num(), 1)) return false;
		const auto& Slot = (*Joints)[0].Crack;
		for (double Y : {-5., 0., 6.})
		{
			const double Along = Y - Slot.Y;
			const double X = Slot.MouthX(Along);
			const auto Edges = Slot.Section(X + 5., Along);
			const FVector Mid = Slot.Frame().TransformPosition({X + 5., .5 * (Edges.X + Edges.Y), Along});
			TestTrue(TEXT("The usable opening is the overlap of both faces"),
				FMath::IsNearlyEqual(Slot.DepthAt(Along), 14., .001) && FMath::IsNearlyEqual(Edges.Y - Edges.X, 4., .001));
			TestTrue(TEXT("The centre follows the inclination across and into the rock"),
				Mid.Equals(FVector(6. + .15 * Y, Y, 142.24 + .2 * Y), .001));
		}
	}
	TestTrue(TEXT("An exposed shelf has no opposition"), Sample(4, INDEX_NONE, 16.)->IsEmpty());
	TestTrue(TEXT("An isolated underside has no opposition"), Sample(INDEX_NONE, 2, 16.)->IsEmpty());
	TestTrue(TEXT("A hidden recess is inaccessible"), Sample(1, 5, -2.)->IsEmpty());
	TestTrue(TEXT("A third face interrupts the insertion"), Sample(1, 5, 6.)->IsEmpty());
	const auto Divided = Sample(1, 5, 6., true);
	TestEqual(TEXT("A thin obstruction between slices separates the banks"), Divided->Num(), 2);
	for (const FCrossJoint& Run : *Divided)
		TestTrue(TEXT("A hand cannot span the obstruction"), Run.Crack.Y + Run.Crack.Height <= .5 || Run.Crack.Y >= 1.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbStonePairTest, "TradDadVR.Climbing.StonePair",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbStonePairTest::RunTest(const FString& Parameters)
{
	using namespace Crag;
	using namespace Protection;
	// No wall rows, route or marked seam. The two independent surfaces
	// have different front planes, face counts and extents along the slot.
	auto Build = [](double Width, double Slope, double Flare = 0., double Rise = 60., double Lean = 0.)
	{
		FSurface Blocks;
		FClimbBand Band;
		for (int32 Side : {-1, 1})
		{
			auto& Part = Band.Parts.AddDefaulted_GetRef();
			Part.First = Blocks.Section.ProcIndexBuffer.Num();
			const int32 N = Side < 0 ? 2 : 5;
			Blocks.Grid(N, 3, [&](int32 I, int32 J)
			{
				const double Z = 156. + (J / 3. - .5) * Rise + Side;
				const double W = Width + Flare * (Z - 156.);
				const FVector P(23. * I / N + Side - Lean * (Z - 156.), 216. + Side * .5 * W + Slope * (Z - 156.), Z);
				Blocks.Point(P, Granite);
				Part.Bounds += P;
			}, Side > 0);
			Part.End = Blocks.Section.ProcIndexBuffer.Num();
			Band.Bounds += Part.Bounds;
		}
		IndexGaps(Blocks.Section, Band);
		return Band.Splits;
	};
	for (double Slope : {-.9, .9, 1., -1.})
	{
		const auto Diagonal = Build(FMath::Abs(Slope) < 1. ? 1.7 : 4., Slope);
		if (!TestEqual(TEXT("One continuous diagonal opening"), Diagonal->Num(), 1)) return false;
		TestTrue(TEXT("Track both banks across the full diagonal"), (*Diagonal)[0].Crack.Height >= 54.);
	}
	for (double Tilt : {0., .18, -.35})
	{
		auto Runs = Build(4., Tilt);
		if (!TestEqual(TEXT("One unmarked upright opening"), Runs->Num(), 1)) return false;
		const auto& Slot = (*Runs)[0].Crack;
		const FVector Centre(8., 216., 156.);
		const double U = Slot.Frame().InverseTransformPosition(Centre).Z;
		const FVector2D Gap = Slot.Section(8., U);
		TestTrue(TEXT("Actual banks in the shared frame"), !Slot.LoadsOverLip() &&
			Gap.Equals(FVector2D(214., 218.), .001) && FMath::IsNearlyEqual(Slot.DepthAt(U), 21., .001));
		const FQuat Along = FRotationMatrix::MakeFromZX(FVector(0., Tilt, 1.), FVector::ForwardVector).ToQuat();
		for (bool Left : {false, true})
		{
			FTransform Palm(Along * FRotator(0., 0., Left ? -90. : 90.).Quaternion(), Centre - FVector(4., 0., 0.));
			FClimbContact Pads;
			const auto Grip = FClimbingHand::MeasureJam(Palm, Left, EClimbGrip::Free, Pads, EClimbLevel::BirchSlab, &Slot);
			TestTrue(TEXT("A four centimetre separation holds either hand"), Grip == EClimbGrip::HandJam &&
				Pads.Cross == &Slot && Pads.Quality > .3f && Pads.Point.Z > 145.);
		}
		FTransform Cam(Along, Centre);
		OpenCam(Slot, Catalogue()[15], Cam, 1., 0.);
		const FFit Fit = Evaluate(Slot, Catalogue()[15], Cam, 0.);
		TestTrue(TEXT("Upright pair supports a cam under downward load"), Fit.bSeated && Fit.Alignment > .6);
		TestFalse(TEXT("No seat for a small cam without opposition"), Evaluate(Slot, Catalogue()[NutCount], Cam, 0.).bSeated);
	}
	for (const double Tilt : {-.9, .9})
	{
		// The horizontal section is over 3.4 cm wide, but the normal
		// distance between the inclined banks only admits fingers.
		const double Clear = 2.8;
		const auto Runs = Build(Clear * FMath::Sqrt(1. + Tilt * Tilt), Tilt);
		if (!TestEqual(TEXT("One sloping finger crack"), Runs->Num(), 1)) return false;
		const FQuat Along = FRotationMatrix::MakeFromZX(FVector(0., Tilt, 1.), FVector::ForwardVector).ToQuat();
		for (bool Left : {false, true})
		{
			FTransform Palm(Along * FRotator(0., 0., Left ? -90. : 90.).Quaternion(), FVector(-4., 216., 156.));
			FClimbContact Pads;
			const auto Grip = FClimbingHand::MeasureJam(Palm, Left, EClimbGrip::Free, Pads, EClimbLevel::BirchSlab, &(*Runs)[0].Crack);
			TestTrue(TEXT("Aligned fingers measure the perpendicular aperture"),
				Grip == EClimbGrip::FingerJam && FMath::IsNearlyEqual(double(Pads.Width), Clear, .01) && Pads.FingerCount >= 2);
		}
	}
	TestTrue(TEXT("Separated rocks beyond the rack's span do not form a gear slot"), Build(23., 0.)->IsEmpty());
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	for (double Lean : {.6, .8})
	{
		const auto Runs = Build(1.7, 0., 0., 60., Lean);
		if (!TestEqual(TEXT("One opening in the leaning pair"), Runs->Num(), 1)) return false;
		FClimbContact Pads;
		Pads.Cross = &(*Runs)[0].Crack;
		Pads.Point = FVector(8., 216., 156.);
		TestEqual(TEXT("Finger lock follows the local overhang"), Wall->IsSteepOverhang(Pads), Lean > .7);
	}
	// Two short, inclined corners. A wire can enter the upper opening
	// and catch below it. Removing only the taper must let it fall.
	for (const double Flare : {.128, 0.})
	{
		const auto Notches = Build(1.7, 0., Flare, 18.);
		if (!TestEqual(TEXT("One short gap between corners"), Notches->Num(), 1)) return false;
		const auto& Slot = (*Notches)[0].Crack;
		const FSize& NutSize = Catalogue()[4];
		for (const float Rate : {30.f, 90.f, 144.f})
		{
			FPiece Nut;
			Nut.Location = ELocation::InHand;
			Nut.Head = FTransform(FVector(-4., 216., 160.));
			if (!TestTrue(TEXT("Insert above the constriction"), Slide(Slot, NutSize, Nut.Fit, Nut.Head,
				FTransform(FVector(7., 216., 160.))))) return false;
			Nut.Fit = Evaluate(Slot, NutSize, Nut.Head, 0.);
			Nut.Release(NutSize, Slot);
			TestTrue(TEXT("Wire is initially loose"), Nut.Location == ELocation::Sliding);
			for (int32 Tick = 0; Tick < Rate && Nut.Location == ELocation::Sliding; ++Tick)
				Nut.Fall(NutSize, Slot, 1.f / Rate);
			if (Flare > 0.)
				TestTrue(TEXT("Wire catches on the converging corners under downward load"),
					Nut.Location == ELocation::Placed && Nut.Fit.bSeated && Nut.Head.GetLocation().Z < 156.);
			else
				TestTrue(TEXT("Wire falls through parallel corners"), Nut.Location == ELocation::Dropped);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBirchBlockTest, "TradDadVR.Climbing.BirchBlock",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FBirchBlockTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::BirchSlab);

	// Follow the oblique joint under the block to the right of Silver
	// Birch. Find it from open air, just as a tracked hand or head would.
	int32 Open = 0, Jams = 0, Seats = 0, Clips = 0;
	bool bCrimp = false, bJug = false, bUnder = false;
	for (double Y = 42.; Y <= 121.; Y += 2.)
	{
		const FClimbCrack* Slot = nullptr;
		for (double Z = 289.; Z < 354. && !Slot; Z += 3.)
			Slot = Wall->CrossCrack({8., Y, Z});
		if (!Slot) continue;
		const double U = Y - Slot->Y;
		if (U < 5. || U + 5. > Slot->Height) continue;
		const FBirchBlockSample Sample{*Slot, U};
		const FVector Lip = Sample.Lip();
		if (FMath::Abs(Lip.Y - FClimbCrack::NearestAt(Lip, EClimbLevel::BirchSlab).Point(Lip.Z).Y) < 15.) continue;
		++Open;
		// Different wrist approaches to the same rock must find both
		// lips and distinguish shallow and deep finger purchase.
		for (double Out : {3., 5., 7., 9.})
		for (double Offset : {2., 4., 6., 8.})
		{
			if (bCrimp && bJug && bUnder) break;
			FTransform Over(FRotator(59., 0., 0.), Lip - FVector(Out, 0., Offset));
			FTransform Under(FRotator(-45., 0., 180.), Lip - FVector(Out, 0., -Offset));
			FClimbContact Pads;
			const auto Grip = Wall->SeatFaceGrip(Over, false, Pads);
			if (Grip == EClimbGrip::Ledge && FMath::Abs(Pads.Point.Z - Lip.Z) < 5.)
			{
				bCrimp |= Pads.IsCrimp(Grip);
				bJug |= Pads.Quality > .68f;
			}
			bUnder |= Wall->SeatFaceGrip(Under, false, Pads) == EClimbGrip::Undercling &&
				FMath::Abs(Pads.Point.Z - Lip.Z) < 5.;
		}
		FClimbMotion Motion;
		if (!Sample.Jam(**Wall, FVector(0., 0., 163.), Motion)) continue;
		++Jams;
		FPiece Piece;
		if (!Sample.PlaceRed(**Wall, Piece)) continue;
		++Seats;
		TestTrue(TEXT("Gear selects the same gap as the hand"), &Wall->CrackAt(Piece.Head.GetLocation()) == Slot);
		FFit Folded;
		for (double& Pull : Folded.Pull) Pull = 1.;
		const FTransform Aim = Sample.CamTarget();
		FTransform Big = Aim;
		Big.AddToTranslation(FVector(-15., 0., 0.));
		TestFalse(TEXT("The large green cam cannot enter"), Slide(*Slot, Catalogue()[20], Folded, Big, Aim));
		if (Piece.Fit.Grade() >= EGrade::Good && FClimbRope::Accessible(Piece.Draw(), **Wall)) ++Clips;
	}
	TestTrue(TEXT("Shallow curl on the lower bank"), bCrimp);
	TestTrue(TEXT("Deep curl on the lower bank"), bJug);
	TestTrue(TEXT("Palm up under the upper bank"), bUnder);
	AddInfo(FString::Printf(TEXT("Block samples: %d openings, %d jams, %d shared seats, %d good or better clips"),
		Open, Jams, Seats, Clips));
	return TestTrue(TEXT("Several shared seats, including a good reachable clip"), Seats >= 2 && Clips > 0);
}
#endif
