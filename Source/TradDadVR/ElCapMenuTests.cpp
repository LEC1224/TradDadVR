#include "VanMenu.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCap.h"
#include "ClimbRoutes.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElCapTopoTest, "TradDadVR.Climbing.ElCapitan.Topo",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FElCapTopoTest::RunTest(const FString& Parameters)
{
	FVanMenu Camp;
	FClimbMotion Motion;
	Protection::FRack Gear;
	constexpr int32 LastBelay = ElCap::PitchCount - 2;
	constexpr int32 BookIndex = FVanMenu::ElCapBook;

	for (const bool bDesktop : {false, true})
	{
		const int32 Hand = bDesktop ? 0 : 1;
		auto Reach = [&](FVector Target, bool bPress)
		{
			FClimbInput Input[2];
			Input[Hand] = {Target - Motion.Origin, 0.f, true, Motion.BodyRotation};
			Input[Hand].Trigger = !bDesktop && bPress ? 1.f : 0.f;
			const FVector Eye = Motion.Origin + Motion.BodyRotation.RotateVector({bDesktop ? -15. : 0., 0., 163.});
			return Camp.Update(Eye, Motion.BodyRotation, Motion, Input, Gear, bDesktop && bPress, false, .6f);
		};
		const FVector Tip = FVanMenu::Site.GetRotation().RotateVector(FClimbingHand::PointingTip(Hand == 0));
		auto Open = [&](int32 J)
		{
			Camp.Enter(EPlayScene::Cabin, Motion, Gear);
			Camp.Walk(Motion, FVanMenu::Site.TransformVector({95., 0., 0.}));
			const auto& Book = Camp.Books[J];
			const FVector Cover = Book.Home.TransformPosition({-7., J % 2 ? -8. : 8., 0.});
			Reach(Cover, false);
			Reach(Cover, true);
			TestTrue(TEXT("The nearest cover opens directly at its inner edge"), Book.IsReady());
		};

		Camp.SetElCapBelay(INDEX_NONE);
		for (int32 J = 0; J < UE_ARRAY_COUNT(Destinations); ++J)
		{
			Open(J);
			const auto& Book = Camp.Books[J];
			const FVector Map = Book.Pose.TransformPosition({-2., 0., -3.}) - Tip;
			TestTrue(TEXT("Holding select does not start the climb"), !Reach(Map, true) &&
				Book.Highlighted == FTopoBook::EChoice::Visit);
			Reach(Map, false);
			TestTrue(TEXT("A fresh press on the map visits this destination"),
				Reach(Map, true) == EPlayScene::Crag && Camp.Destination == Destinations[J].Level &&
				Camp.ResumeBelay == INDEX_NONE && Camp.ArrivalRoute == INDEX_NONE);
			const auto Routes = ClimbRoutes::For(Destinations[J].Level);
			for (int32 I = 0; I < Routes.Num(); ++I)
			{
				Open(J);
				const double Y = 88. + (I + .5) * 535. / Routes.Num();
				const FVector Row = Book.Pose.TransformPosition({-7., -16., (350. - Y) * FTopoBook::CmPerPixel}) - Tip;
				TestTrue(TEXT("The opening press only highlights the row"), !Reach(Row, true) &&
					Book.HighlightedRoute == I && Book.Highlighted == FTopoBook::EChoice::None);
				Reach(Row, false);
				TestTrue(Routes[I].Name, Reach(Row, true) == EPlayScene::Crag && Camp.ArrivalRoute == I &&
					Camp.Destination == Routes[I].Level && Camp.ResumeBelay == INDEX_NONE);
			}
		}
		for (const int32 Belay : {0, LastBelay})
		for (const bool bContinue : {true, false})
		{
			Camp.SetElCapBelay(Belay);
			Open(BookIndex);
			const auto& Book = Camp.Books[BookIndex];
			const FVector Margin = Book.Pose.TransformPosition({-2., 0., 0.}) - Tip;
			const FVector Button = Book.Pose.TransformPosition({-2., 0., bContinue ? 4.4 : -4.4}) - Tip;
			Reach(Margin, false);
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
