#include "VanMenu.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCap.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElCapTopoTest, "TradDadVR.Climbing.ElCapitan.Topo",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FElCapTopoTest::RunTest(const FString& Parameters)
{
	FVanMenu Camp;
	FClimbMotion Motion;
	Protection::FRack Gear;
	const FVector Shelf = FVanMenu::Site.TransformPosition(FVanMenu::Shelf + FVector(-8., 7., 6.));
	constexpr int32 LastBelay = ElCap::PitchCount - 2;
	constexpr int32 BookIndex = UE_ARRAY_COUNT(Destinations) - 1;
	static_assert(Destinations[BookIndex].Level == EClimbLevel::ElCapitan);

	for (const bool bDesktop : {false, true})
	{
		const int32 Hand = bDesktop ? 0 : 1;
		auto Reach = [&](FVector Target, bool bPress)
		{
			FClimbInput Input[2];
			Input[Hand] = {Target - Motion.Origin, 0.f, true};
			Input[Hand].Trigger = !bDesktop && bPress ? 1.f : 0.f;
			const FVector Eye = Motion.Origin + Motion.BodyRotation.RotateVector({bDesktop ? -15. : 0., 0., 163.});
			return Camp.Update(Eye, Motion.BodyRotation, Motion, Input, Gear, bDesktop && bPress, false, .6f);
		};
		auto Browse = [&]()
		{
			Camp.Enter(EPlayScene::Cabin, Motion, Gear);
			Camp.Walk(Motion, FVanMenu::Site.TransformVector({95., 0., 0.}));
			Reach(Shelf, false);
			Reach(Shelf, true);
		};

		// Check the closed and opened poses, including the two outer
		// books where adjacent reach boxes overlap near their spines.
		Camp.SetElCapBelay(INDEX_NONE);
		for (int32 J = 0; J < UE_ARRAY_COUNT(Destinations); ++J)
		{
			Browse();
			const auto& Book = Camp.Books[J];
			const FVector Title = Book.Pose.TransformPosition({-12., 0., -3.});
			TestTrue(TEXT("Holding select opens the intended book without starting"),
				!Reach(Title, true) && Camp.BookIndex == J && Book.Open == 1.f);
			Reach(Title, false);
			TestTrue(TEXT("The page remains under the hand after it opens"),
				Reach(Title, true) == EPlayScene::Crag && Camp.Destination == Destinations[J].Level &&
				Camp.ResumeBelay == INDEX_NONE);
		}

		// Moving left shifts the next title to make room for its foldout.
		// The palm is still over the selected guide after the books move.
		Browse();
		Reach(Camp.Books[BookIndex].Pose.TransformPosition({-12., 0., 0.}), false);
		for (int32 J = BookIndex - 1; J >= 0; --J)
		{
			const FVector Palm = Camp.Books[J].Pose.TransformPosition({-12., 0., 0.});
			Reach(Palm, false);
			Reach(Palm, false);
			TestTrue(TEXT("Moving to the previous guide keeps the page in reach"),
				Camp.BookIndex == J && Camp.Hover == FVanMenu::ETarget::Book);
		}

		for (const int32 Belay : {0, LastBelay})
		for (const bool bContinue : {true, false})
		{
			Camp.SetElCapBelay(Belay);
			Browse();
			const auto& Book = Camp.Books[BookIndex];
			const FVector Title = Book.Pose.TransformPosition({-12., 0., 0.});
			Reach(Title, false);
			const FVector Margin = Book.Pose.TransformPosition({-8., 0., 0.});
			const FVector Button = Book.Pose.TransformPosition({-8., 0., bContinue ? 4.4 : -4.4});
			TestTrue(TEXT("The space between buttons cannot choose a start"), !Reach(Margin, true));
			TestTrue(TEXT("Sliding onto the button with select held does not choose"), !Reach(Button, true));
			Reach(Button, false);
			TestTrue(TEXT("The highlighted button determines where the climb starts"),
				Reach(Button, true) == EPlayScene::Crag && Camp.Destination == EClimbLevel::ElCapitan &&
				Camp.ResumeBelay == (bContinue ? Belay : INDEX_NONE));
			TestTrue(TEXT("Selecting a start does not erase the saved station"), Camp.ElCapBelay() == Belay);
		}
		Camp.SetElCapBelay(LastBelay + 1);
		TestTrue(TEXT("There is no belay above the summit"), Camp.ElCapBelay() == INDEX_NONE);
	}
	return true;
}
#endif
