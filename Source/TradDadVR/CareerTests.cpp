#include "Career.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerTest, "TradDadVR.Climbing.Career.Progression",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerTest::RunTest(const FString& Parameters)
{
	using L = EClimbLevel;
	using R = FCareer::EResult;
	FCareer C;
	TestTrue(TEXT("Sandbox equipment"), C.Length() == 80 && C.Limit() == 13);
	C.bActive = true;
	const auto Birch = ClimbRoutes::For(L::BirchSlab);
	const auto Main = ClimbRoutes::For(L::Hallinden);
	const auto Wall = ClimbRoutes::For(L::ElCapitan);
	TestTrue(TEXT("Nuts only"), C.Length() == 20 && C.Limit() == 5 && C.Owned[10] == 1 && C.Owned[11] == 0);
	TestEqual(TEXT("Highway uses all three ledges"), C.Pitch(Main[2]), 20);
	TestEqual(TEXT("Second pitch controls the whole corner"), C.Pitch(Main[4]), 35);
	TestEqual(TEXT("Longest El Cap pitch"), C.Pitch(Wall[0]), 55);
	TestFalse(TEXT("No credit"), C.Buy(0));
	for (const auto& Route : Birch)
	{
		if (Route.Id == 9) TestTrue(TEXT("Cam unlock"), C.Buy(21));
		TestTrue(TEXT("Birch available"), C.Lock(Route).IsEmpty());
		C.Award(Route, R::Go);
	}
	for (const auto& Route : ClimbRoutes::For(L::RavensEdge))
	{
		TestTrue(TEXT("Raven available"), C.Lock(Route).IsEmpty());
		C.Award(Route, R::Go);
	}
	TestTrue(TEXT("Duplicate cam and rope"), C.Buy(21) && C.Owned[15] == 2 && C.Buy(0));
	TestFalse(TEXT("30 m cannot start a 20 + 35"), C.Lock(Main[4]).IsEmpty());
	TestTrue(TEXT("40 m opens the corner but not Tango"), C.Buy(1) && C.Lock(Main[4]).IsEmpty() && !C.Lock(Main[0]).IsEmpty());
	C.Award(Main[4], R::Go);
	TestTrue(TEXT("Go payouts reach 60 m"), C.Buy(2));
	for (const auto& Route : Main)
	{
		TestTrue(TEXT("Hallinden available"), C.Lock(Route).IsEmpty());
		C.Award(Route, R::Go);
	}
	TestTrue(TEXT("Big walls reachable with falls"), C.Buy(22) && C.Buy(23) && C.Lock(Wall[1]).IsEmpty());
	TestEqual(TEXT("Improvement pays difference"), C.Award(Birch[0], R::Redpoint), 15);
	TestEqual(TEXT("No downgrade"), C.Award(Birch[0], R::Go), 0);
	TestEqual(TEXT("First try premium"), C.Award(Wall[0], R::Onsight), 480);
	TestEqual(TEXT("No repeats"), C.Award(Wall[0], R::Redpoint), 0);
	TestTrue(TEXT("Harness tiers"), C.Buy(4) && C.Limit() == 9 && C.Buy(5) && C.Limit() == 13);
	Protection::FLoadout Kit;
	Kit.Add(15, 0);
	TestTrue(TEXT("Return only an unracked purchase"), C.ReturnPiece(15, Kit) && !C.ReturnPiece(15, Kit) && !C.ReturnPiece(0, Kit));
	C.XP = 1200;
	for (int32 I = 0; I < 5; ++I) TestTrue(TEXT("Training"), C.Train(true));
	TestTrue(TEXT("Level cap"), !C.Train(true) && C.XP == 0);
	const FString Slot = TEXT("TestCareer") + FGuid::NewGuid().ToString();
	TestTrue(TEXT("Save career"), C.Save(Slot));
	C.Belays[1] = 9;
	C.BelayFalls[1] = true;
	C.bDirty = true;
	TestTrue(TEXT("Save next belay"), C.Save(Slot));
	FCareer Loaded;
	Loaded.Load(Slot);
	TestTrue(TEXT("Equipment, results and XP survive restart"), Loaded.bActive &&
		Loaded.Owned == C.Owned && Loaded.Strength == 5 && Loaded.Cash == C.Cash &&
		Loaded.Best[Wall[0].Id] == R::Onsight && Loaded.Belays[1] == 9 && Loaded.BelayFalls[1]);
	UGameplayStatics::SaveDataToSlot({1}, Slot + TEXT("B"), 0);
	FCareer Recovered;
	Recovered.Load(Slot);
	TestTrue(TEXT("Interrupted write preserves last career"), Recovered.Strength == 5 && Recovered.Belays[1] == INDEX_NONE);
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(Slot + Suffix, 0);
	return true;
}
#endif
