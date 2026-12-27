#include "Career.h"
#include "VanMenu.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerTest, "TradDadVR.Climbing.Career.Progression",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerTest::RunTest(const FString& Parameters)
{
	using L = EClimbLevel;
	using R = FCareer::EResult;
	const FString Slot = TEXT("TestCareer") + FGuid::NewGuid().ToString();
	FCareer C;
	TestFalse(TEXT("New profile is empty"), C.Load(Slot));
	TestTrue(TEXT("Sandbox equipment"), C.Length() == 80 && C.Limit() == 13);
	C.bActive = true;
	const auto Birch = ClimbRoutes::For(L::BirchSlab);
	const auto Main = ClimbRoutes::For(L::Hallinden);
	const auto Wall = ClimbRoutes::For(L::ElCapitan);
	const auto HallerRoutes = ClimbRoutes::For(L::Haller);
	if (!TestEqual(TEXT("Häller progression entries"), HallerRoutes.Num(), 7)) return false;
	TestEqual(TEXT("Minaret starts on the ledge"), C.Pitch(HallerRoutes[0]), 20);
	TestEqual(TEXT("Tor Line requires the longer second pitch"), C.Pitch(HallerRoutes[3]), 33);
	TestEqual(TEXT("Canapé splits at the bolted ledge"), C.Pitch(HallerRoutes[6]), 20);
	TestFalse(TEXT("Nuts alone do not open Häller"), C.Lock(HallerRoutes[0]).IsEmpty());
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
	TestFalse(TEXT("The first cam alone cannot open Canapé"), C.Lock(HallerRoutes[6]).IsEmpty());
	TestTrue(TEXT("A second cam opens both short pitches on the initial rope"),
		C.Buy(21) && C.Owned[15] == 2 && C.Lock(HallerRoutes[6]).IsEmpty() && C.Lock(HallerRoutes[0]).IsEmpty());
	TestTrue(TEXT("30 m suffices for Rätt Lätt but not Tor Line"),
		C.Buy(0) && C.Lock(HallerRoutes[1]).IsEmpty() && !C.Lock(HallerRoutes[3]).IsEmpty());
	TestFalse(TEXT("30 m cannot start a 20 + 35"), C.Lock(Main[4]).IsEmpty());
	TestTrue(TEXT("40 m opens the corner but not Tango"), C.Buy(1) && C.Lock(Main[4]).IsEmpty() && !C.Lock(Main[0]).IsEmpty());
	for (const auto& Route : HallerRoutes)
		TestTrue(FString::Printf(TEXT("40 m and two cams open %s"), Route.Name), C.Lock(Route).IsEmpty());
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
	TestEqual(TEXT("Spent XP stays in the lifetime total"), C.EarnedXP(), 1200);
	TestTrue(TEXT("Save career"), C.Save());
	// The seven new routes use existing unused mask bits and result slots.
	// Alternate between this older record and one with Häller progress.
	C.Tried |= 1u << HallerRoutes[0].Id;
	TestEqual(TEXT("Häller pays the Bohuslän base"), C.Award(HallerRoutes[0], R::Go), 100);
	TestEqual(TEXT("Häller pays only the improvement"), C.Award(HallerRoutes[0], R::Redpoint), 50);
	TestEqual(TEXT("The last route has an independent result"), C.Award(HallerRoutes[6], R::Onsight), 200);
	C.Belays[1] = 9;
	C.BelayFalls[1] = true;
	C.bDirty = true;
	TestTrue(TEXT("Save next belay"), C.Save());
	FCareer Loaded;
	Loaded.Load(Slot);
	TestTrue(TEXT("Equipment, results and XP survive restart"), Loaded.bActive &&
		Loaded.Owned == C.Owned && Loaded.Strength == 5 && Loaded.Cash == C.Cash &&
		Loaded.Best[Wall[0].Id] == R::Onsight && Loaded.Belays[1] == 9 && Loaded.BelayFalls[1]);
	TestTrue(TEXT("Häller results and attempt bits survive restart"), Loaded.Tried == C.Tried &&
		Loaded.Best[HallerRoutes[0].Id] == R::Redpoint && Loaded.Best[HallerRoutes[6].Id] == R::Onsight);
	UGameplayStatics::SaveDataToSlot({1}, Slot + TEXT("B"), 0);
	FCareer Recovered;
	Recovered.Load(Slot);
	TestTrue(TEXT("Interrupted write preserves last career"), Recovered.Strength == 5 && Recovered.Belays[1] == INDEX_NONE);
	TestTrue(TEXT("Recovery preserves legacy progress without granting new ascents"),
		Recovered.Best[Wall[0].Id] == R::Onsight && !Recovered.Tried &&
		Recovered.Best[HallerRoutes[0].Id] == R::None && Recovered.Best[HallerRoutes[6].Id] == R::None);
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(Slot + Suffix, 0);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveSelectorTest, "TradDadVR.Climbing.Career.SaveSelector",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSaveSelectorTest::RunTest(const FString& Parameters)
{
	FSaveMenu Menu;
	TArray<FString> Files;
	TArray<FClimberSave> Saves;
	for (int32 I = 0; I < 15; ++I)
	{
		auto& S = Saves.Add_GetRef(FClimberSave::Create(I % 3 != 0));
		if (S.bCareer)
		{
			FCareer C;
			C.Load(S.CareerName());
			C.bActive = C.bDirty = true;
			C.Cash = I * 100;
			C.XP = I * 300;
			TestTrue(TEXT("Independent career created"), C.Save());
			Files.Add(S.CareerName() + TEXT("A"));
			Files.Add(S.CareerName() + TEXT("B"));
		}
		else
		{
			FVanMenu Sandbox;
			Sandbox.LoadClimber(S, FCareer{});
			Protection::FLoadout Rack;
			Rack.Add(I, 1);
			TestTrue(TEXT("Independent sandbox created"), Sandbox.SaveStandard(Rack));
			Files.Add(S.RackName());
		}
	}
	Menu.Open();
	for (const auto& S : Saves)
		TestTrue(TEXT("Discovery finds each game on disk"),
			Menu.Entries.ContainsByPredicate([&](const auto& E) { return E.Game == S; }));
	Menu.Discover(Files);
	TestEqual(TEXT("All saves visible exactly once"), Menu.Entries.Num(), Saves.Num());
	TestFalse(TEXT("Held select ignored"), Menu.Update(0,0,true,false));
	for (int32 I = 0; I < Menu.Entries.Num(); ++I)
	{
		const auto& E = Menu.Entries[I];
		const int32 Original = Saves.IndexOfByKey(E.Game);
		if (E.Game.bCareer) TestTrue(TEXT("Independent totals"), E.Cash == Original * 100 && E.Earned == Original * 300);
		else
		{
			FVanMenu Reload;
			Reload.LoadClimber(E.Game, FCareer{});
			TestTrue(TEXT("Each sandbox restores its own rack and best gear"),
				Reload.Standard[0].Size==Original && Reload.Standard.LoopLimit==13 && Reload.Career.Length()==80);
		}
		TestTrue(TEXT("Selection remains visible"), Menu.Selection == I + 2 && I >= Menu.First && I < Menu.First + Menu.VisibleRows);
		Menu.Update(0,0,false,false);
		Menu.Update(0,-1,false,false);
	}
	Menu.Update(0,0,false,false);
	Menu.Update(1,0,false,false);
	TestTrue(TEXT("New sandbox"), Menu.Selection == 1 && Menu.Update(0,0,true,false));
	for (auto& S : Saves)
		if (S.bCareer) UGameplayStatics::DeleteGameInSlot(S.CareerName() + TEXT("A"), 0);
		else UGameplayStatics::DeleteGameInSlot(S.RackName(), 0);
	TestEqual(TEXT("Original career"), FClimberSave{true}.CareerName(), FString(TEXT("Career1")));
	TestEqual(TEXT("Original sandbox"), FClimberSave{}.RackName(), FString(TEXT("StandardRack")));
	return true;
}
#endif
