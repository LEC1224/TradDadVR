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
// Cut the fine triangles in vertical XZ planes. Two exposed banks need
// neither shared vertices nor matching triangulation to enclose a gap.
constexpr double Spacing = 2.;
constexpr double MinDepth = 1.4;
constexpr double MaxWidth = 16.;

struct FSegment
{
	FVector2D A, B; // Ordered from the outside of the wall inwards.

	double Height(double X) const
	{
		return FMath::Lerp(A.Y, B.Y, (X - A.X) / (B.X - A.X));
	}
};

struct FSection
{
	TArray<FSegment> Floor, Roof, Stone;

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
		if (N.Z * N.Z < .36 * N.SizeSquared()) return;
		(P.X < Q.X ? Floor : Roof).Add(Edge);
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
	bool Blocked(double Front, double Back, const FSegment& Low, const FSegment& High) const
	{
		constexpr double Wear = .10;
		const double Lip = Low.Height(Front), Ceiling = High.Height(Front);
		const double Bottom = FMath::Min(Lip, Low.Height(Back)) + Wear;
		const double Top = FMath::Max(Ceiling, High.Height(Back)) - Wear;
		for (const FSegment& E : Stone)
		{
			if (E.A.X >= Back - .001 || FMath::Max(E.A.Y, E.B.Y) <= Bottom || FMath::Min(E.A.Y, E.B.Y) >= Top) continue;
			if (E.A.X < Front)
			{
				const double Z = E.B.X <= Front ? E.B.Y : E.Height(Front);
				if (FMath::Max(E.A.Y, Z) > Lip + Wear && FMath::Min(E.A.Y, Z) < Ceiling - Wear) return true;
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
			const double A = Low.Height(Front), B = High.Height(Front);
			const double C = Low.Height(Back), D = High.Height(Back);
			const double Width = B - A;
			if (Width < .7 || Width > MaxWidth || D < C - .001 || Blocked(Front, Back, Low, High)) continue;

			// Continue the nearest overlapping opening in the preceding
			// slice. A sealed slice ends the run even if it reopens later.
			const double Mid = .5 * (A + B);
			int32 Index = INDEX_NONE;
			double Best = UE_DOUBLE_BIG_NUMBER;
			for (int32 I = 0; I < Runs.Num(); ++I)
			{
				const auto& Last = Runs[I].Stations.Last();
				const double Rise = FMath::Abs(Last.Offset + Mid);
				const double Shift = FMath::Abs(Last.Relief - Front);
				const double Score = Rise + .4 * Shift + .5 * FMath::Abs(Last.Width - Width);
				if (Score >= Best || Rise >= .5 * (Last.Width + Width) ||
					Rise > Spacing * 1.3 || Shift > Spacing * 2. ||
					Last.Relief >= Back || Last.Relief + Last.Recess <= Front) continue;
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
}

void Crag::IndexGaps(const FProcMeshSection& Surface, FClimbBand& Band)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_IndexGaps);
	using namespace Gaps;
	const auto& V = Surface.ProcVertexBuffer;
	const auto& Indices = Surface.ProcIndexBuffer;
	auto Point = [&](int32 I) -> const FVector& { return V[Indices[I]].Position; };

	// Most of the cliff has no underside. Mark just the height intervals
	// below downward-facing triangles, then reuse the existing face bounds
	// for the narrow phase. Neither pass runs during play.
	const int32 First = FMath::CeilToInt(Band.Bounds.Min.Y / Spacing);
	const int32 End = FMath::CeilToInt(Band.Bounds.Max.Y / Spacing);
	TArray<TArray<FVector2D, TInlineAllocator<4>>> Windows;
	Windows.SetNum(End - First);
	for (int32 I = 0; I < Band.Rows * (Stride - 1) * 6; I += 3)
	{
		const FVector& A = Point(I);
		const FVector& B = Point(I + 1);
		const FVector& C = Point(I + 2);
		const FVector N = (C - A) ^ (B - A);
		if (N.Z >= 0. || N.Z * N.Z < .36 * N.SizeSquared()) continue;
		const int32 Begin = FMath::CeilToInt(FMath::Min3(A.Y, B.Y, C.Y) / Spacing);
		const int32 Stop = FMath::CeilToInt(FMath::Max3(A.Y, B.Y, C.Y) / Spacing);
		for (int32 J = Begin; J < Stop; ++J)
			Windows[J - First].Emplace(FMath::Min3(A.Z, B.Z, C.Z) - MaxWidth, FMath::Max3(A.Z, B.Z, C.Z));
	}

	FSection Slice;
	TArray<FCrossJoint> Runs, Next;
	for (int32 J = First; J < End; ++J)
	{
		const auto& Heights = Windows[J - First];
		if (Heights.IsEmpty())
		{
			Finish(Runs, Band);
			continue;
		}
		const double Y = J * Spacing;
		auto Covers = [Y](const FBox& Bounds) { return Bounds.Min.Y <= Y && Y < Bounds.Max.Y; };
		for (const auto& Group : Band.Face)
		{
			if (!Covers(Group.Bounds)) continue;
			for (const auto& Strip : Group.Strips)
			{
				if (!Covers(Strip.Bounds)) continue;
				for (int32 Cell = 0; Cell < Band.Rows / RowsPerBed; ++Cell)
				{
					const FBox& Box = Strip.Beds[Cell];
					if (!Covers(Box) || !Heights.ContainsByPredicate([&](const FVector2D& H)
						{ return Box.Min.Z <= H.Y && Box.Max.Z >= H.X; })) continue;
					int32 I = (Cell * RowsPerBed * (Stride - 1) + Strip.Column) * 6;
					for (int32 K = 0; K < RowsPerBed; ++K, I += (Stride - 1) * 6)
					{
						Slice.Cut(Y, Point(I), Point(I + 1), Point(I + 2));
						Slice.Cut(Y, Point(I + 3), Point(I + 4), Point(I + 5));
					}
				}
			}
		}
		Slice.Append(Y, Runs, Next);
		Finish(Runs, Band);
		Swap(Runs, Next);
	}
	Finish(Runs, Band);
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
	auto Sample = [](int32 Lower, int32 Upper, double Obstruction)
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
				for (double Y : {-12., 12.})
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
