#include "ClimbRoutes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCap.h"
#include "ClimbLedges.h"
#include "Haller.h"
#include "IndianCreek.h"
#include "Josemity.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "VanMenu.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFaultTest, "TradDadVR.Climbing.Routes.SwedishFaults",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFaultTest::RunTest(const FString& Parameters)
{
	using L = EClimbLevel;
	// A trace on the topo continues around a block. Where the banks
	// meet there must be neither a phantom opening nor a scoring gap.
	for (const L Level : {L::BirchSlab, L::RavensEdge, L::Greggered, L::Haller, L::Hallinden})
	{
		for (const auto& Line : ClimbRoutes::For(Level))
		{
			const auto& Seam = Line.Crack();
			double Left = Line.Point(0.).Y, Right = Left;
			int32 Closed = 0, Breaks = 0;
			bool bClear = true, bFollow = true;
			for (double H = 5.; H < Line.Height(); H += 1.)
			{
				const FVector Site = Line.Point(H);
				Left = FMath::Min(Left, Site.Y);
				Right = FMath::Max(Right, Site.Y);
				bFollow &= Line.OnLine(Site);
				if (Seam.IsOpen(Site.Z))
				{
					if (Closed >= 32) ++Breaks;
					Closed = 0;
					continue;
				}
				++Closed;
				const auto Gap = Seam.Section(Site.X + 12., Site.Z);
				bClear &= FMath::Abs(Gap.Y - Gap.X) < .01 && Seam.DepthAt(Site.Z) == 0.;
			}
			AddInfo(FString::Printf(TEXT("%s spans %.0f cm across the wall, %d closed stretches"), Line.Name,
				Right - Left, Breaks));
			TestTrue(FString::Printf(TEXT("Continuous scoring on %s"), Line.Name), bFollow);
			TestTrue(FString::Printf(TEXT("Closed stone prevents insertion on %s"), Line.Name), bClear);
			if (Level == L::Greggered)
				TestTrue(FString::Printf(TEXT("Offset nut seams on %s"), Line.Name), Breaks >= 2 && Right - Left > 100.);
			if (Level == L::BirchSlab || Level == L::RavensEdge)
			{
				TestTrue(FString::Printf(TEXT("Follow the bend on %s"), Line.Name), Right - Left > 65.);
				if (Line.Seam == 4) TestEqual(TEXT("Keep the full central jam sequence"), Breaks, 0);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRoutesTest, "TradDadVR.Climbing.Routes.Lines",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRoutesTest::RunTest(const FString& Parameters)
{
	using namespace ClimbRoutes;
	FAttempt Attempt;
	Attempt.Start(EClimbLevel::BirchTutorial, 2);
	TestTrue(TEXT("The lesson cannot start a scored attempt"), !Attempt.Line && !Attempt.Finish(FVector::ZeroVector));
	FCareer Student;
	Student.bActive = true;
	for (const auto& Practice : For(EClimbLevel::BirchTutorial))
	{
		TestTrue(TEXT("Practice gear is independent of purchases"), Student.Lock(Practice).IsEmpty());
		TestEqual(TEXT("Practice routes have no payout"), Student.Award(Practice, FCareer::EResult::Onsight), 0);
	}
	const auto& Prismaster = For(EClimbLevel::Hallinden)[1];
	TestTrue(TEXT("Prize Master's fourth section ends on its own 19 m shelf"),
		Prismaster.MiddleStation() == ClimbLedges::PrismasterStation && Prismaster.FirstPitch() == 1900. &&
		Prismaster.SectionHeight(4) == 1900. && Prismaster.Height() - Prismaster.FirstPitch() == 3600.);
	const auto& Ettan = For(EClimbLevel::Hallinden)[3];
	const auto& Twin = FClimbCrack::All(Ettan.Level)[6];
	const FVector Right = Twin.Point(Twin.BaseZ + 2120.) + FVector(0., 52., 0.);
	TestTrue(TEXT("A reach to the right of Tvåan's blocks still follows the second crack"),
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
	const auto HallerRoutes = For(EClimbLevel::Haller);
	if (!TestEqual(TEXT("Seven Håller lines"), HallerRoutes.Num(), 7)) return false;
	const auto& Minaret = HallerRoutes[0];
	const auto& Tor = HallerRoutes[3];
	const auto& Canape = HallerRoutes[6];
	TestTrue(TEXT("Dinaret stays trad while Canopy has running bolts"),
		Minaret.FixedDraws() == 0 && Canape.FixedDraws() > 1);
	TestTrue(TEXT("Dinaret starts on the big ledge and counts only the climbing above it"),
		Minaret.Seam == Haller::Minaret && Minaret.Point(0.).Z == Haller::Terrace && Minaret.Height() == 2000.);
	Attempt.Start(EClimbLevel::Haller, 0);
	Attempt.Catch(Minaret.Point(-1.));
	TestEqual(TEXT("Approach holds do not start Dinaret"), Attempt.SectionsClimbed(), 0);
	TestTrue(TEXT("The two Håller belays belong to different routes"),
		Tor.MiddleStation() == ClimbLedges::TorStation && Tor.MiddleHeight() == Haller::TorBelay &&
		Canape.MiddleStation() == ClimbLedges::CanapeStation && Canape.MiddleHeight() == Haller::CanapeBelay);
	TestTrue(TEXT("The fifth section of Odin Line ends at the 22 m belay"),
		Tor.SectionCount() == 12 && Tor.SectionHeight(5) == Haller::TorBelay);
	const auto Creek = For(EClimbLevel::IndianCreek);
	if (!TestEqual(TEXT("Seven Indian Creek lines"), Creek.Num(), 7)) return false;
	// Each tower has a low saddle separating it from the central
	// buttress. Sample the full run between adjacent starts so moving a
	// line does not leave a test checking an unrelated spot in space.
	for (const int32 Tower : {0, 6})
	{
		const auto& Outer = Creek[Tower];
		const auto& Inner = Creek[Tower == 0 ? 1 : 5];
		float Low = IndianCreek::HighPoint;
		for (int32 I = 1; I < 100; ++I)
			Low = FMath::Min(Low, IndianCreek::Rim(FMath::Lerp(Outer.Point(0.).Y, Inner.Point(0.).Y, I / 100.)));
		TestTrue(FString::Printf(TEXT("Low saddle beside %s"), Outer.Name),
			Low < Outer.FirstPitch() && Low < Inner.Height());
	}
	TestTrue(TEXT("Dry Lightning and Evening Star have separate 22 and 24 m ledges"),
		Creek[0].FirstPitch() == 2200. && Creek[6].FirstPitch() == 2400. &&
		Creek[0].MiddleStation() != Creek[6].MiddleStation());
	for (int32 I = 1; I < 6; ++I)
		TestFalse(TEXT("The five central lines are single pitches"), Creek[I].HasMiddleBelay());
	TestTrue(TEXT("Evening Star's two fixed draws are below the belay"),
		Creek[6].FixedDraws() == 2 && Creek[6].FixedDraws(1) == 0);
	for (const auto& Line : Creek)
	{
		const auto& Slot = Line.Crack();
		TestEqual(TEXT("Splitters terminate on their own skyline"), IndianCreek::Rim(Slot.Point(Slot.Height).Y), Slot.Height);
		double Min = FClimbCrack::Depth, Max = 0.;
		bool bParallel = true;
		for (double Z = 5.; Z < Slot.Height; Z += 10.)
		{
			const auto Front = Slot.Section(Slot.MouthX(Z) + 2., Z);
			const auto Back = Slot.Section(Slot.MouthX(Z) + 22., Z);
			const double Gap = Back.Y - Back.X;
			Min = FMath::Min(Min, Gap);
			Max = FMath::Max(Max, Gap);
			bParallel &= Front.Equals(Back, .01) && Gap > 0.;
		}
		TestTrue(FString::Printf(TEXT("Continuous parallel banks on %s"), Line.Name), bParallel);
		if (Line.Seam == IndianCreek::Wire) TestTrue(TEXT("Pure finger splitter"), Max < 2.5 && Max - Min < .2);
		if (Line.Seam == IndianCreek::Sundial) TestTrue(TEXT("Hands through the bulge"), Min > 4. && Max < 5.2 &&
			Slot.MouthX(1310.) - Slot.MouthX(1570.) > 90.);
	}
	const auto& Reality = For(EClimbLevel::Josemity)[0];
	TestTrue(TEXT("15 m includes the roof, with a 9 m vertical gain"),
		Reality.Length() == 1500. && Reality.Height() == 900. && FCareer::Pitch(Reality) == 15);
	Attempt.Start(Reality.Level, 0);
	Attempt.Catch(Reality.Point(155.));
	Attempt.Catch(Reality.Point(520.));
	const auto& Slot = Josemity::RoofSlot();
	for (double D : {5., 12., 20.})
		Attempt.Catch(Slot.Frame().TransformPosition(Slot.Point(134.) + FVector(D,0.,0.)));
	Attempt.Catch(Reality.Point(Josemity::Jug));
	TestTrue(TEXT("A deep jam and the lip cannot skip the middle of the ceiling"),
		Attempt.SectionsClimbed() == 3 && !Attempt.Finish(Reality.Point(Reality.Height())));
	uint64 Ids = 0;
	for (const auto& Crag : Destinations)
	{
		const auto Routes = For(Crag.Level);
		const bool bSeven = Crag.Level == EClimbLevel::Haller || Crag.Level == EClimbLevel::IndianCreek;
		TestEqual(TEXT("One page per crag"), Routes.Num(), Crag.Level == EClimbLevel::Josemity ? 1 : IsElCap(Crag.Level) ? 2 : bSeven ? 7 : 5);
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const auto& Route = Routes[I];
			if (!TestTrue(TEXT("Route ID fits the logbook"), Route.Id < RouteCapacity)) return false;
			const uint64 Bit = Route.Bit();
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
				for (int32 J = 1; J <= Route.SectionCount(); ++J)
				{
					const double Rise = Route.SectionHeight(J) - Route.SectionHeight(J - 1);
					TestTrue(TEXT("Each scoring section is at most 5 m high"), Rise > 0. && Rise <= 500.001);
				}
				const double First = Attempt.NextHeight();
				TestFalse(TEXT("Still in the first section"), Attempt.MissedSection(First - 1.));
				Attempt.Catch(Route.Crack().Point(First + 10.));
				TestTrue(TEXT("A skipped start must be revisited"), Attempt.MissedSection(First));
				Attempt.Catch(Route.Crack().Point(First - 10.));
				TestTrue(TEXT("Downclimbing to the gap restores the attempt"),
					!Attempt.MissedSection(First + 10.) && Attempt.SectionsClimbed() == 1);
				Attempt.Start(Crag.Level, I);
				const auto& Other = Routes[(I + 1) % Routes.Num()];
				const FVector Adjacent = Routes.Num() == 1 ? FVector(0., 180., 0.) : FVector::ZeroVector;
				auto Follow = [&](const FRoute& Line, double Start, FVector Offset = FVector::ZeroVector)
				{
					for (double Z = Start; Z < Line.Height(); Z += 50.)
					{
						if (Line.Level == EClimbLevel::Josemity && Z - 50. < Josemity::Heel && Z >= Josemity::Heel)
						{
							// Height samples miss the whole horizontal roof.
							for (double Out = 70.; Out < Josemity::Run; Out += 105.)
								Attempt.Catch(Slot.Frame().TransformPosition(Slot.Point(Out)) + Offset);
						}
						Attempt.Catch(Line.Point(Z) + Offset);
					}
				};
				Follow(Other, 150., Adjacent);
				TestFalse(TEXT("Traversing in at the rim is insufficient"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				Follow(Route, .65 * Route.Height());
				TestFalse(TEXT("The bottom section matters"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				Follow(Route, 150.);
				TestFalse(TEXT("A neighbouring finish does not count"), Attempt.Finish(Other.Point(Other.Height()) + Adjacent));
				TestFalse(TEXT("Walking along the rim does not change the result"), Attempt.Finish(Top));
				Attempt.Start(Crag.Level, I);
				if (Route.HasMiddleBelay())
				{
					const int32 Station = Route.MiddleStation();
					const int32 Wrong = Station == 0 ? 1 : 0;
					Attempt.Start(Crag.Level, I, Wrong);
					TestEqual(TEXT("Respawn rejects a neighbouring belay"), Attempt.Belay, INDEX_NONE);
					TestFalse(TEXT("A skipped first pitch cannot be clipped"), Attempt.Clip(Station));
					const int32 Lower = FMath::CeilToInt(Route.FirstPitch() / 500.);
					for (int32 J = 1; J <= Lower; ++J)
						Attempt.Catch(Route.Point(Route.SectionHeight(J) - 20.));
					TestEqual(TEXT("A first pitch ends on its own ledge"), Attempt.SectionsClimbed(), Lower);
					TestFalse(TEXT("A neighbouring station cannot start pitch two"), Attempt.Clip(Wrong));
					auto Skip = Attempt;
					for (int32 J = Lower + 1; J <= Route.SectionCount(); ++J)
						Skip.Catch(Route.Point(Route.SectionHeight(J) - 20.));
					TestEqual(TEXT("Every section climbed without a belay"), Skip.SectionsClimbed(), Route.SectionCount());
					TestFalse(TEXT("The changeover is required"), Skip.Finish(Top));
					TestTrue(TEXT("Both draws start pitch two"), Attempt.Clip(Station));
					TestFalse(TEXT("A belay cannot be counted twice"), Attempt.Clip(Station));
					Attempt.Start(Crag.Level, I, Attempt.Belay);
					TestEqual(TEXT("Respawn keeps only the first pitch"), Attempt.SectionsClimbed(), Lower);
					Follow(Route, Route.FirstPitch() + 150.);
				}
				else Follow(Route, 150.);
				TestTrue(TEXT("The guide and the actual catches agree on the section count"),
					Attempt.SectionsClimbed() == Route.SectionCount() && !Attempt.MissedSection(Top.Z + 10.));
			}
			auto Lower = Attempt;
			TestFalse(TEXT("A low shoulder is not the selected rim"), Lower.Finish(Top - FVector(0., 0., 150.)));
			TestTrue(FString::Printf(TEXT("Finish %s"), Route.Name), Attempt.Finish(Top));
			TestFalse(TEXT("One tick per mantle"), Attempt.Finish(Top));
		}
	}
	TestEqual(TEXT("All permanent IDs accounted for"), Ids, (uint64(1) << 37) - 1u);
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
	Book.Record(For(EClimbLevel::BirchTutorial)[0]);
	TestEqual(TEXT("The lesson earns no First Step tick"), Book.Count(), 0);
	Book.Record(For(EClimbLevel::Hallinden)[0]);
	Book.Record(For(EClimbLevel::ElCapitan)[1]);
	Book.Load();
	TestFalse(TEXT("Verified logbook save"), Book.Pending());
	TestEqual(TEXT("Each crag has its own check marks"), Book.Ticks(EClimbLevel::Hallinden), 1u);
	TestEqual(TEXT("The Snout and Slow Rider are independent"), Book.Ticks(EClimbLevel::Freerider), 2u);
	TestEqual(TEXT("Earlier ticks leave Håller blank"), Book.Ticks(EClimbLevel::Haller), 0u);
	TestEqual(TEXT("The lesson has no check marks"), Book.Ticks(EClimbLevel::BirchTutorial), 0u);
	TestTrue(TEXT("Simulate an interrupted write"), UGameplayStatics::SaveDataToSlot(TArray<uint8>{1}, Other, 0));
	Book.Load();
	TestEqual(TEXT("Recover the previous ascent"), Book.Ticks(EClimbLevel::Hallinden), 1u);
	TestEqual(TEXT("No ticks from a damaged save"), Book.Ticks(EClimbLevel::ElCapitan), 0u);
	// A version-one sandbox with all 17 previous climbs, including Slow Rider.
	const TArray<uint8> Legacy{1, 0xff, 0xff, 1, 0, 0, 0, 0xfe, 0xff};
	TestTrue(TEXT("Load a pre-Håller mask"), UGameplayStatics::SaveDataToSlot(Legacy, Slot, 0));
	Book.Load();
	TestTrue(TEXT("All earlier IDs are still in use"), Book.Count() == 17 &&
		Book.Ticks(EClimbLevel::ElCapitan) == 3u && !Book.Ticks(EClimbLevel::Haller));
	TestEqual(TEXT("Birch Slab completions stay out of the lesson"), Book.Ticks(EClimbLevel::BirchTutorial), 0u);
	Book.Record(For(EClimbLevel::Haller)[6]);
	TestEqual(TEXT("Old ticks leave the new Hyllan page blank"), Book.Ticks(EClimbLevel::Greggered), 0u);
	Book.Load();
	TestEqual(TEXT("Canopy uses the seventh tick on the page"), Book.Ticks(EClimbLevel::Haller), 64u);
	TestEqual(TEXT("Håller ticks preserve earlier ascents"), Book.Ticks(EClimbLevel::Hallinden), 31u);
	for (const auto& Crag : Destinations)
		for (const auto& Route : For(Crag.Level)) Book.Record(Route);
	Book.Load();
	TestEqual(TEXT("All 37 routes have independent ticks"), Book.Count(), 37);
	for (const auto& Crag : Destinations)
		TestEqual(TEXT("All ticks survive reloading"), Book.Ticks(Crag.Level), (1u << For(Crag.Level).Num()) - 1u);
	return true;
}
#endif
