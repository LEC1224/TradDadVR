#include "ClimbRoutes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCap.h"
#include "ClimbLedges.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "VanMenu.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRoutesTest, "TradDadVR.Climbing.Routes.Lines",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRoutesTest::RunTest(const FString& Parameters)
{
	using namespace ClimbRoutes;
	FAttempt Attempt;
	Attempt.Start(EClimbLevel::BirchTutorial, 2);
	TestFalse(TEXT("The lesson cannot tick a route"), Attempt.Finish(FVector::ZeroVector));
	const auto& Ettan = For(EClimbLevel::Hallinden)[3];
	const auto& Twin = FClimbCrack::All(Ettan.Level)[6];
	const FVector Right = Twin.Point(Twin.BaseZ + 2120.) + FVector(0., 52., 0.);
	TestTrue(TEXT("A reach to the right of Ettan's blocks still follows the second crack"),
		Right.Y > Ettan.Crack().Point(Right.Z).Y + 100. && Ettan.OnLine(Right) && Ettan.OffsetFrom(Right) == -52.);
	TestFalse(TEXT("Climbing past the second crack can still go off route"), Ettan.OnLine(Right + FVector(0., 60., 0.)));
	TestTrue(TEXT("Follow the face between the two cracks at the crux"),
		Ettan.OnLine(.5 * (Twin.Point(Twin.BaseZ + 3090.) + Ettan.Point(3090.))));
	const auto Yosemite = For(EClimbLevel::ElCapitan);
	TestTrue(TEXT("The guide separates the Great Roof and Round Table traverses"),
		Yosemite[0].FixedDraws(15) == 2 && Yosemite[1].FixedDraws(15) == 1);
	TestTrue(TEXT("More bolts on the slabs than on the Boulder Problem"),
		Yosemite[1].FixedDraws(1) > 3 && Yosemite[1].FixedDraws(2) > 3 && Yosemite[1].FixedDraws(11) == 3);
	const auto Slab = For(EClimbLevel::BirchSlab);
	TestTrue(TEXT("Only Switchback shows the Birch start bolt"), Slab[1].FixedDraws() == 1 && Slab[2].FixedDraws() == 0);
	uint32 Ids = 0;
	for (const auto& Crag : Destinations)
	{
		const auto Routes = For(Crag.Level);
		TestEqual(TEXT("One page per crag"), Routes.Num(), IsElCap(Crag.Level) ? 2 : 5);
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const auto& Route = Routes[I];
			const uint32 Bit = 1u << Route.Id;
			TestFalse(TEXT("Distinct tick per line"), (Ids & Bit) != 0);
			Ids |= Bit;
			const FVector Top = Route.Point(Route.Height());
			Attempt.Start(Crag.Level, I);
			if (IsElCap(Crag.Level))
			{
				TestFalse(TEXT("Skipping stations cannot advance the logbook"), Attempt.Clip(3));
				TestFalse(TEXT("Top-out alone cannot finish a big wall"), Attempt.Finish(Top));
				Attempt.Start(Route.Level, I, 7);
				TestEqual(TEXT("Resume keeps the selected line"), Attempt.Line->Level, Route.Level);
				for (int32 J = 8; J < ElCap::PitchCount - 1; ++J)
				{
					TestEqual(TEXT("Next pitch target"), Attempt.NextHeight(), double(ElCap::Top(J)));
					TestTrue(TEXT("Double-clipped stations count in order"), Attempt.Clip(J));
				}
			}
			else
			{
				const double First = Attempt.NextHeight();
				TestFalse(TEXT("Still in the first section"), Attempt.MissedSection(First - 1.));
				Attempt.Catch(Route.Crack().Point(First + 10.));
				TestTrue(TEXT("A skipped start must be revisited"), Attempt.MissedSection(First));
				Attempt.Catch(Route.Crack().Point(First - 10.));
				TestTrue(TEXT("Downclimbing to the gap restores the attempt"),
					!Attempt.MissedSection(First + 10.) && Attempt.SectionsClimbed() == 1);
				Attempt.Start(Crag.Level, I);
				const auto& Other = Routes[(I + 1) % Routes.Num()];
				auto Follow = [&](const FRoute& Line, double Start)
				{
					for (double Z = Start; Z < Line.Height(); Z += 50.)
						Attempt.Catch(Line.Point(Z));
				};
				Follow(Other, 150.);
				TestFalse(TEXT("Traversing in at the rim is insufficient"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				Follow(Route, .65 * Route.Height());
				TestFalse(TEXT("The bottom section matters"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				Follow(Route, 150.);
				TestFalse(TEXT("A neighbouring finish does not count"), Attempt.Finish(Other.Point(Other.Height())));
				TestFalse(TEXT("Walking along the rim does not change the result"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				Follow(Route, 150.);
				if (Route.HasMiddleBelay())
				{
					auto Skip = Attempt;
					TestFalse(TEXT("The changeover is required"), Skip.Finish(Top));
					TestFalse(TEXT("A neighbouring station cannot start pitch two"), Attempt.Clip(0));
					TestTrue(TEXT("Both draws start pitch two"), Attempt.Clip(ClimbLedges::CornerStation));
					Attempt.Start(Crag.Level, I, Attempt.Belay);
					TestEqual(TEXT("Respawn keeps only the first twenty metres"), Attempt.SectionsClimbed(), 4);
					Follow(Route, Hallinden::CornerPitch + 150.);
				}
				TestTrue(TEXT("The guide and the actual catches agree on the section count"),
					Attempt.SectionsClimbed() == Route.SectionCount() && !Attempt.MissedSection(Top.Z + 10.));
			}
			auto Lower = Attempt;
			TestFalse(TEXT("A low shoulder is not the selected rim"), Lower.Finish(Top - FVector(0., 0., 150.)));
			TestTrue(FString::Printf(TEXT("Finish %s"), Route.Name), Attempt.Finish(Top));
			TestFalse(TEXT("One tick per mantle"), Attempt.Finish(Top));
		}
	}
	TestEqual(TEXT("All permanent IDs accounted for"), Ids, (1u << 17) - 1u);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteTicksTest, "TradDadVR.Climbing.Routes.Logbook",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRouteTicksTest::RunTest(const FString& Parameters)
{
	using namespace ClimbRoutes;
	const FString Slot = TEXT("TicksTest_") + FGuid::NewGuid().ToString();
	const FString Other = Slot + TEXT("_B");
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Other, 0);
	};
	FLogbook Book;
	Book.Slot = Slot;
	Book.Load();
	Book.Record(For(EClimbLevel::Hallinden)[0]);
	Book.Record(For(EClimbLevel::ElCapitan)[1]);
	Book.Load();
	TestFalse(TEXT("Verified logbook save"), Book.Pending());
	TestEqual(TEXT("Each crag has its own check marks"), Book.Ticks(EClimbLevel::Hallinden), 1u);
	TestEqual(TEXT("The Nose and Free Rider are independent"), Book.Ticks(EClimbLevel::Freerider), 2u);
	TestEqual(TEXT("The lesson has no check marks"), Book.Ticks(EClimbLevel::BirchTutorial), 0u);
	TestTrue(TEXT("Simulate an interrupted write"), UGameplayStatics::SaveDataToSlot(TArray<uint8>{1}, Other, 0));
	Book.Load();
	TestEqual(TEXT("Recover the previous ascent"), Book.Ticks(EClimbLevel::Hallinden), 1u);
	TestEqual(TEXT("No ticks from a damaged save"), Book.Ticks(EClimbLevel::ElCapitan), 0u);
	for (const auto& Crag : Destinations)
		for (const auto& Route : For(Crag.Level)) Book.Record(Route);
	Book.Load();
	for (const auto& Crag : Destinations)
		TestEqual(TEXT("All ticks survive reloading"), Book.Ticks(Crag.Level), IsElCap(Crag.Level) ? 3u : 31u);
	return true;
}
#endif
