#include "ProtectionRack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCapTestRoutes.h"
#include "ElCapRoute.h"
#include "Misc/AutomationTest.h"

// Opt in with Automation RunTests TradDadVR.Endurance.ElCapitanGear.
// Exercise the rock contact and placement solvers without a renderer or
// a player's saved rack. Quickdraw access is a separate rope interaction.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapGearTest, "TradDadVR.Endurance.ElCapitanGear",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace ElCapGear
{
using namespace Protection;

constexpr double Depth = 6.;

// The gap across a leaning joint is smaller than the horizontal distance
// between its lips. These estimates only choose trials, never the grade.
FVector Bearing(const FClimbCrack& Crack, double Z)
{
	return Crack.Point(Z + 2.) - Crack.Point(Z - 2.);
}

double Width(const FClimbCrack& Crack, double Z)
{
	const FVector Rise = Bearing(Crack, Z);
	const FVector2D Edges = Crack.Section(Crack.MouthX(Z) + Depth, Z);
	return (Edges.Y - Edges.X) * Rise.Z / FVector2D(Rise.Y, Rise.Z).Size();
}

// Start outside the lip. Sweep the entire retracted head or nut through
// the bevel using the same clearance checks as a tracked hand.
bool Place(const FClimbCrack& Crack, const FSize& Size, double Z, bool bWide, FPiece& Piece)
{
	const double Entry = Size.bCam ? Z : Z + 7.;
	if (!Crack.IsOpen(Entry)) return false;
	FVector P = Crack.Point(Entry);
	P.X += Depth;
	const FVector2D Gap = Crack.Section(P.X, Entry);
	P.Y = .5 * (Gap.X + Gap.Y);
	const FQuat Along = FRotationMatrix::MakeFromXZ(FVector::ForwardVector, Bearing(Crack, Z)).ToQuat();
	FQuat Rotation = Along * FRotator(Size.bCam ? -22. : -15., 0., 0.).Quaternion();
	if (bWide) Rotation *= FQuat(FVector::UpVector, UE_DOUBLE_HALF_PI);
	Piece.Location = ELocation::InHand;
	Piece.Head = FTransform(Rotation, P - FVector(Depth + Size.Width + 2.5, 0., 0.));
	if (Size.bCam)
		for (double& Pull : Piece.Fit.Pull) Pull = 1.;
	if (!MoveHeld(Crack, Size, Piece.Fit, Piece.Head, FTransform(Rotation, P), false)) return false;

	if (Size.bCam) OpenCam(Crack, Size, Piece.Head, 1., 0.);
	Piece.Fit = Evaluate(Crack, Size, Piece.Head, 0.);
	if (Size.bCam)
	{
		if (!Piece.Fit.bSeated) return false;
		Piece.Seat();
	}
	else
	{
		// A nut must enter loose and move under gravity before it bears.
		// Evaluate checks opposed contacts and narrowing below the seat.
		Piece.Release(Size, Crack);
		if (Piece.Location != ELocation::Sliding) return false;
		for (int32 Frame = 0; Frame < 30 && Piece.Location == ELocation::Sliding; ++Frame)
			Piece.Fall(Size, Crack, 1.f / 90.f);
		if (Entry - Piece.Head.GetLocation().Z < .1) return false;
	}
	return Piece.Location == ELocation::Placed && Piece.Fit.Grade() >= EGrade::Okay;
}

struct FCounts
{
	int32 Good = 0, Okay = 0;
	void Add(EGrade Grade)
	{
		if (Grade >= EGrade::Good) ++Good;
		else if (Grade == EGrade::Okay) ++Okay;
	}
};

struct FSeries
{
	TArray<double> Heights;
	int32 Sites = 0;
	double Largest = 0.;

	void Finish(double Base, double Top)
	{
		Heights.Sort();
		double Last = Base, Cluster = Base;
		for (double Z : Heights)
		{
			Largest = FMath::Max(Largest, Z - Last);
			Last = Z;
			// Several sizes can work at one height. Count a second site
			// only when the two heads would be at least 12 cm apart.
			if (Z - Cluster >= 12.)
			{
				Cluster = Z;
				++Sites;
			}
		}
		Largest = FMath::Max(Largest, Top - Last);
	}
};

struct FResults
{
	TArray<FCounts> BySize;
	FCounts Flanks;
	FSeries All, Starter;

	FResults() { BySize.SetNum(Catalogue().Num()); }

	void Record(const FPiece& Piece, int32 Size, bool bMain, bool bStarter)
	{
		const EGrade Grade = Piece.Fit.Grade();
		if (!bMain)
		{
			Flanks.Add(Grade);
			return;
		}
		BySize[Size].Add(Grade);
		All.Heights.Add(Piece.Head.GetLocation().Z);
		if (bStarter) Starter.Heights.Add(Piece.Head.GetLocation().Z);
	}

	FString Report(const TArray<int32>& Kit, double Base, double Top)
	{
		All.Finish(Base, Top);
		Starter.Finish(Base, Top);
		FString Sizes;
		for (int32 Id = 0; Id < BySize.Num(); ++Id)
		{
			const auto& Counts = BySize[Id];
			if (!Counts.Good && !Counts.Okay) continue;
			Sizes += FString::Printf(TEXT(" %.1f%s=%d/%d"), Catalogue()[Id].Width * 10.,
				Kit.Contains(Id) ? TEXT("*") : TEXT(""), Counts.Good, Counts.Okay);
		}
		return FString::Printf(TEXT("%d/%d sites, %.2f/%.2f m max gap [%s ], flanks %d/%d"),
			Starter.Sites, All.Sites, Starter.Largest * .01, All.Largest * .01,
			Sizes.IsEmpty() ? TEXT(" none") : *Sizes, Flanks.Good, Flanks.Okay);
	}
};
}

void FElCapGearTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapGearTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Route = ElCap::TestRoute(Parameters);
	using namespace ElCapGear;
	const double Begin = FPlatformTime::Seconds();
	const auto Sizes = Catalogue();
	const auto Loadout = FLoadout::Starter();
	TArray<int32> Kit;
	for (int32 I = 0; I < FLoadout::Capacity; ++I)
		if (Loadout[I].Size != INDEX_NONE) Kit.AddUnique(Loadout[I].Size);

	AddInfo(TEXT("Main seam sites and largest gaps (including both pitch ends) show starter/all. Widths in mm, * on starter rack. Counts show good or perfect/okay. Flanks are separate adjacent seams."));
	const auto Cracks = ElCap::Survey(Route);
	int32 Protected = 0, Sparse = 0, Trials = 0;
	for (int32 P = 0; P < ElCap::PitchCount; ++P)
	{
		const double Base = ElCap::Bottom(P), Top = ElCap::Top(P);
		FResults Cams, Nuts;
		for (int32 Line : {ElCap::Main, ElCap::Main - 1, ElCap::Main + 1})
		{
			const auto& Crack = Cracks[Line];
			const bool bMain = Line == ElCap::Main;
			// Start above the belay hardware. Sample cams every 24 cm
			// on the line and 48 cm on its neighbours. For a nut, seed
			// a drop just over each widening past either physical taper.
			const double Low = Base + 180.;
			double Below = Width(Crack, Low - ElCap::Interval);
			for (double Z = Low; Z < Top - 40.; Z += ElCap::Interval)
			{
				const double Here = Width(Crack, Z);
				const bool bCamSample = int32(Z - Low) % (bMain ? 24 : 48) == 0;
				for (int32 Id = 0; Id < Sizes.Num(); ++Id)
				{
					const FSize& Size = Sizes[Id];
					bool bWide = false;
					if (Size.bCam)
					{
						if (!bCamSample || Here < Size.Closed() || Here > .95 * Size.Width) continue;
					}
					else
					{
						const double Wide = 2. * Size.NutPoint(1., 0., 1.).X;
						bWide = Below <= Wide && Here > Wide;
						if (!bWide && !(Below <= Size.Width && Here > Size.Width)) continue;
					}
					FPiece Piece;
					++Trials;
					if (Place(Crack, Size, Z, bWide, Piece))
						(Size.bCam ? Cams : Nuts).Record(Piece, Id, bMain, Kit.Contains(Id));
				}
				Below = Here;
			}
		}
		const FString CamReport = Cams.Report(Kit, Base, Top);
		const FString NutReport = Nuts.Report(Kit, Base, Top);
		const bool bSparse = Nuts.Starter.Sites < 3 || Nuts.Starter.Largest > .5 * (Top - Base);
		if (bSparse) ++Sparse;
		AddInfo(FString::Printf(TEXT("P%02d %s | cams %s | nuts %s%s"), P + 1, ElCap::PitchName(P, Route),
			*CamReport, *NutReport, bSparse ? TEXT(" (sparse on starter rack)") : TEXT("")));
		if (TestTrue(FString::Printf(TEXT("P%02d has an insertable starter cam graded okay or better on the main seam"), P + 1),
			Cams.Starter.Sites > 0)) ++Protected;
	}
	AddInfo(FString::Printf(TEXT("%d/%d pitches take starter cams. %d have fewer than three starter nut sites or a gap over half a pitch. %d trials in %.2f s."),
		Protected, ElCap::PitchCount, Sparse, Trials, FPlatformTime::Seconds() - Begin));
	return Protected == ElCap::PitchCount;
}
#endif
