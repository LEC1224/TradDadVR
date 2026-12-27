#include "ClimbRoutes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Career.h"
#include "ClimbRope.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GearTestPlacement.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreggeredNutTest, "TradDadVR.Climbing.Protection.GreggeredNuts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGreggeredNutTest::RunTest(const FString& Parameters)
{
	using namespace GearTestPlacement;
	constexpr EClimbLevel Level = EClimbLevel::Greggered;
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	Wall->SetClimbLevel(Level);

	// A new career owns eleven wires, but can carry just five on each
	// side. Take the same ten smallest nuts to every route.
	FCareer Starter;
	Starter.bActive = true;
	FLoadout Kit;
	Kit.LoopLimit = Starter.Limit();
	const int32 Count = 2 * Kit.LoopLimit;
	for (int32 Id = 0; Id < Count; ++Id)
		if (!TestTrue(TEXT("Rack a starter nut"), Id < NutCount && Starter.Owned[Id] && Kit.Add(Id, Id % 2) == Id))
			return false;
	const auto Routes = ClimbRoutes::For(Level);
	TestEqual(TEXT("Five routes for a nut rack"), Routes.Num(), 5);
	for (const auto& Route : Routes)
	{
		FRack Gear(Kit);
		const auto& Crack = Route.Crack();
		double Last = Crack.BaseZ;
		int32 Perfect = 0;
		FString Found;
		while (Crack.Height - Last > 200.)
		{
			// Start at standing reach. Read the changing width along the
			// line and try the remaining wires in their normal orientation.
			const bool bStart = Last == Crack.BaseZ;
			const double Target = Last + (bStart ? 122. : 170.);
			const double Range = bStart ? 30. : 40.;
			double Best = Range;
			int32 Copy = INDEX_NONE;
			FPiece Seat;
			double Below = Width(Crack, Target - Range - 1.);
			for (double Z = Target - Range; Z <= Target + Range; Z += 1.)
			{
				const double Here = Width(Crack, Z);
				for (int32 J = 0; J < Count; ++J)
				{
					if (Gear.Pieces[J].Location != ELocation::Rack) continue;
					const auto& Size = Gear.Size(J);
					if (Below > Size.Width || Here <= Size.Width) continue;
					// Sweep from air, release and let the nut fall to a stop.
					FPiece Trial;
					FTransform Entry;
					if (!Place(Crack, Size, Z, false, Trial, &Entry) || Trial.Fit.Grade() < EGrade::Good) continue;
					const FVector P = Trial.Head.GetLocation();
					const double Error = FMath::Abs(P.Z - Target);
					if (Error >= Best || !Route.OnLine(P) || &Wall->CrackAt(P) != &Crack ||
						&Wall->CrackAt(Entry.GetLocation()) != &Crack) continue;
					Trial.ResolveDraw(*Wall);
					if (!FClimbRope::Accessible(Trial.Draw(), *Wall)) continue;
					Best = Error;
					Seat = Trial;
					Copy = J;
				}
				Below = Here;
			}
			if (Copy == INDEX_NONE) break;
			Gear.Pieces[Copy] = Seat;
			Last = Seat.Head.GetLocation().Z;
			Perfect += Seat.Fit.Grade() == EGrade::Perfect;
			Found += FString::Printf(TEXT(" %.1fmm@%.2fm"), Gear.Size(Copy).Width * 10., (Last - Crack.BaseZ) / 100.);
		}
		const int32 Used = Count - Gear.OnLoop(0) - Gear.OnLoop(1);
		AddInfo(FString::Printf(TEXT("%s used %d nuts (%d perfect) %s"), Route.Name, Used, Perfect, *Found));
		TestTrue(FString::Printf(TEXT("%s takes one rack of nuts to within 2 m of the rim"), Route.Name),
			Crack.Height - Last <= 200. && Used >= 7 && Perfect * 2 >= Used);
	}
	return true;
}
#endif
