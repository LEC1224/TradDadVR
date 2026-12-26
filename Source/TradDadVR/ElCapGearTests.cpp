#include "ProtectionRack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbBolts.h"
#include "ElCapTestRoutes.h"
#include "ElCapRoute.h"
#include "GearTestPlacement.h"
#include "Misc/AutomationTest.h"

// Opt in with Automation RunTests TradDadVR.Endurance.ElCapitanGear.
// Exercise the rock contact and placement solvers without a renderer or
// a player's saved rack. Quickdraw access is a separate rope interaction.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapGearTest, "TradDadVR.Endurance.ElCapitanGear",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace ElCapGear
{
using namespace Protection;

using namespace GearTestPlacement;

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
	// Count the whole catalogue and fixed clips together. A long blank
	// slab lined with bolts is well protected even without any cam sites.
	TArray<double> ProtectionZ;
	for (const auto& Bolt : ClimbBolts::Survey(Route)) ProtectionZ.Add(Bolt.Z);
	TArray<int32> Fits;
	Fits.Init(0, Sizes.Num());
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
		ProtectionZ.Append(Cams.All.Heights);
		ProtectionZ.Append(Nuts.All.Heights);
		ProtectionZ.Add(Top);
		for (int32 Id = 0; Id < Sizes.Num(); ++Id)
		{
			const auto& Counts = (Sizes[Id].bCam ? Cams : Nuts).BySize[Id];
			Fits[Id] += Counts.Good;
		}
		const bool bSparse = Nuts.Starter.Sites < 3 || Nuts.Starter.Largest > .5 * (Top - Base);
		if (bSparse) ++Sparse;
		AddInfo(FString::Printf(TEXT("P%02d %s | cams %s | nuts %s%s"), P + 1, ElCap::PitchName(P, Route),
			*CamReport, *NutReport, bSparse ? TEXT(" (sparse on starter rack)") : TEXT("")));
		if (TestTrue(FString::Printf(TEXT("P%02d has an insertable starter cam graded okay or better on the main seam"), P + 1),
			Cams.Starter.Sites > 0)) ++Protected;
	}
	AddInfo(FString::Printf(TEXT("%d/%d pitches take starter cams. %d have fewer than three starter nut sites or a gap over half a pitch. %d trials in %.2f s."),
		Protected, ElCap::PitchCount, Sparse, Trials, FPlatformTime::Seconds() - Begin));
	bool bAllSizes = true;
	for (int32 Id = 0; Id < Sizes.Num(); ++Id)
	{
		const auto& Size = Sizes[Id];
		bAllSizes &= TestTrue(FString::Printf(TEXT("%.1f mm %s has several good or perfect placements on the route (%d)"),
			10. * Size.Width, Size.bCam ? TEXT("cam") : TEXT("nut"), Fits[Id]), Fits[Id] >= 3);
	}
	// Use vertical separation so a few long traverses can't bias the
	// result. Assign each gap to the third containing its midpoint.
	ProtectionZ.Sort();
	double Last = 0., Longest[3]{}, Runout[3]{};
	for (double Z : ProtectionZ)
	{
		const int32 Third = FMath::Min(2, int32(1.5 * (Last + Z) / ElCap::Height));
		Longest[Third] = FMath::Max(Longest[Third], Z - Last);
		Runout[Third] += FMath::Max(0., Z - Last - 400.);
		Last = Z;
	}
	for (int32 I = 0; I < 3; ++I)
		AddInfo(FString::Printf(TEXT("%d-%d m main line including fixed clips: longest gap %.2f m, %.2f m climbed above 4 m of runout"),
			I * 300, (I + 1) * 300, Longest[I] * .01, Runout[I] * .01));
	return TestTrue(TEXT("The total distance above four metres of runout grows in each third"),
		Runout[0] < Runout[1] && Runout[1] < Runout[2]) && Protected == ElCap::PitchCount && bAllSizes;
}
#endif
