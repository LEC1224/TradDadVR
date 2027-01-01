#include "Career.h"
#include "VanMenu.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Misc/ScopeExit.h"
#include "Serialization/MemoryWriter.h"

namespace
{
// Write the original records independently of the current serializer. Each
// format had a 32-bit attempt mask and exactly 32 one-byte results.
enum class ELegacyCareer { FlatPrices, SizePrices, Technique, Difficulty };

bool WriteLegacyCareer(const FString& File, FCareer Old, ELegacyCareer Version, int32 Spent = 0)
{
	TArray<uint8> Data;
	FMemoryWriter Writer(Data);
	int32 Serial = 1;
	uint32 Tried = uint32(Old.Tried);
	Writer << Serial << Old.bActive << Old.Cash << Old.XP << Old.Rope << Old.Harness << Old.Strength << Old.Boldness << Tried;
	Writer.Serialize(Old.Best, 32);
	for (auto& Count : Old.Owned) Writer << Count;
	for (auto& Station : Old.Belays) Writer << Station;
	for (auto& Fell : Old.BelayFalls) Writer << Fell;
	if (Version >= ELegacyCareer::SizePrices)
	{
		Writer << Spent;
		int32 NoLegacyStock = 0;
		for (int32 I = 0; I < Old.Owned.Num(); ++I) Writer << NoLegacyStock;
	}
	if (Version >= ELegacyCareer::Technique) Writer << Old.Technique;
	if (Version >= ELegacyCareer::Difficulty) Writer << Old.Difficulty;
	uint32 CRC = FCrc::MemCrc32(Data.GetData(), Data.Num());
	Writer << CRC;
	return UGameplayStatics::SaveDataToSlot(Data, File + TEXT("A"), 0);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerRouteCapacityTest, "TradDadVR.Climbing.Career.RouteCapacity",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerRouteCapacityTest::RunTest(const FString& Parameters)
{
	using namespace ClimbRoutes;
	using R = FCareer::EResult;
	const FString File = TEXT("RouteCapacity") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT
	{
		for (const TCHAR* Suffix : {TEXT("A"), TEXT("B"), TEXT("Ticks"), TEXT("Ticks_B")})
			UGameplayStatics::DeleteGameInSlot(File + Suffix, 0);
	};
	FCareer Old;
	Old.bActive = true;
	Old.Difficulty = FClimbDifficulty::Preset(FClimbDifficulty::EMode::TradDad);
	Old.Technique = 3;
	Old.Owned[15] = 4;
	Old.Belays[0] = 8;
	Old.BelayFalls[0] = true;
	Old.Best[0] = R::Redpoint;
	Old.Best[29] = R::Onsight;
	Old.Tried = 1u | (1u << 29);
	FCareer Current;
	if (!TestTrue(TEXT("Load the last 32-result career"), WriteLegacyCareer(File, Old, ELegacyCareer::Difficulty, 420) &&
		Current.Load(File))) return false;
	TestTrue(TEXT("Legacy attempts, grades, equipment, training and belays keep their offsets"), Current.Tried == Old.Tried &&
		Current.Best[0] == R::Redpoint && Current.Best[29] == R::Onsight && Current.Best[32] == R::None &&
		Current.Owned == Old.Owned && Current.Difficulty == Old.Difficulty && Current.EarnedXP() == 420 &&
		Current.Technique == 3 && Current.Belays[0] == 8 && Current.BelayFalls[0]);
	// Exercise all boundaries even before a named route uses the final ID.
	auto Route = For(EClimbLevel::BirchSlab)[0];
	for (int32 Id : {31, 32, RouteCapacity - 1})
	{
		Route.Id = uint8(Id);
		TestTrue(TEXT("New route is untried"), !(Current.Tried & Route.Bit()));
		Current.Tried |= Route.Bit();
		TestTrue(TEXT("New result pays once"), Current.Award(Route, R::Go) > 0 && !Current.Award(Route, R::Go));
	}
	FCareer Reloaded;
	if (!TestTrue(TEXT("Both blocks persist together"), Current.Save() && Reloaded.Load(File) &&
		Reloaded.Tried == Current.Tried && Reloaded.Best[0] == R::Redpoint && Reloaded.Best[29] == R::Onsight &&
		Reloaded.Best[31] == R::Go && Reloaded.Best[32] == R::Go && Reloaded.Best[RouteCapacity - 1] == R::Go)) return false;
	TArray<uint8> Data;
	if (!UGameplayStatics::LoadDataFromSlot(Data, File + TEXT("B"), 0) || Data.Num() < 5) return false;
	Data[Data.Num() - 5] ^= 1;
	TestTrue(TEXT("Damage to the last result restores the old career"), UGameplayStatics::SaveDataToSlot(Data, File + TEXT("B"), 0) &&
		Reloaded.Load(File) && Reloaded.Tried == Old.Tried && Reloaded.Best[29] == R::Onsight && Reloaded.Best[32] == R::None);

	FLogbook Book;
	Book.Slot = File + TEXT("Ticks");
	const FString Backup = Book.Slot + TEXT("_B");
	const TArray<uint8> Legacy{1, 1, 0, 0, 0x20, 0xfe, 0xff, 0xff, 0xdf};
	if (!UGameplayStatics::SaveDataToSlot(Legacy, Book.Slot, 0)) return false;
	Book.Load();
	Book.Record(Route);
	Book.Load();
	TestTrue(TEXT("Version one and two logbooks merge without aliasing"), Book.Count() == 3 &&
		Book.Ticks(EClimbLevel::Hallinden) == 1u && Book.Ticks(EClimbLevel::Josemity) == 1u);
	if (!UGameplayStatics::LoadDataFromSlot(Data, Backup, 0) || Data.Num() != 17) return false;
	Data.Last() ^= 0x80;
	if (!UGameplayStatics::SaveDataToSlot(Data, Backup, 0)) return false;
	Book.Load();
	TestEqual(TEXT("Damaged high bits leave the old ticks intact"), Book.Count(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerDifficultyTest, "TradDadVR.Climbing.Career.Difficulty",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerDifficultyTest::RunTest(const FString& Parameters)
{
	using D = FClimbDifficulty;
	using M = D::EMode;
	const FString File = TEXT("Mode") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(File + Suffix, 0); };
	FCareer C;
	C.Load(File);
	C.bActive = true;
	C.Technique = 3;
	C.Cash = 550;
	C.XP = 420;
	TestTrue(TEXT("Load pre-difficulty save as Sport Climber including Technique"), WriteLegacyCareer(File, C, ELegacyCareer::Technique) &&
		C.Load(File) && C.Difficulty == D{} && C.Technique == 3 && C.Cash == 550 && C.XP == 420);

	FSaveMenu Menu;
	Menu.Discover({});
	auto Click = [&](FVector2D P)
	{
		Menu.Update(0,0,false,false,&P);
		return Menu.Update(0,0,true,false,&P);
	};
	TestFalse(TEXT("New save opens picker"),Click({200,148}));
	TestFalse(TEXT("Custom previews before writing"),Click({1100,250}));
	TestFalse(TEXT("Edit rules opens the editor"),Click({600,816}));
	Click({1100,379});
	Click({1100,507});
	Click({506,121});
	FVector2D Drag(1042,121);
	Menu.Update(0,0,false,false,&Drag,false,true);
	Click({1042,635});
	TestEqual(TEXT("Drag to maximum price"),Menu.Setup.CareerRules().Prices,150);
	TestTrue(TEXT("Fatal falls and drops toggled independently"),Menu.Setup.CustomCareer.bDrop && Menu.Setup.CustomCareer.bFatal);
	TestEqual(TEXT("Red chance cannot exceed yellow"),Menu.Setup.CustomCareer.Worst,80);
	TestFalse(TEXT("Done returns to the preview"),Click({960,820}));
	TestTrue(TEXT("Explicit start only"),Click({960,820}) && Menu.Setup.Difficulty == M::Custom && Menu.Setup.bCareer);
	FSaveMenu Desktop;
	Desktop.Discover({});
	auto Key = [&](float X, float Y, bool bAccept = false)
	{
		Desktop.Update(0,0,false,false);
		return Desktop.Update(X,Y,bAccept,false);
	};
	Key(0,0,true);
	Key(1,0);
	Key(0,-1);
	Key(-1,0);
	Key(0,-1);
	TestTrue(TEXT("Desktop can choose and start Boulder Bro Sandbox"), Key(0,0,true) &&
		!Desktop.Setup.bCareer && Desktop.Setup.Difficulty == M::BoulderBro);
	Key(0,1);
	for (int32 I=0; I<3; ++I) Key(1,0);
	Key(0,-1);
	Key(0,0,true);
	for (int32 I=0; I<4; ++I) Key(0,-1);
	Key(-1,0);
	Key(0,-1);
	TestTrue(TEXT("Skip both hold chance sliders when gear cannot rip"), !Desktop.Setup.SandboxRules().Gear.bRip &&
		Desktop.Setup.Focus == 7 && Desktop.Setup.Page == FSaveSetup::EPage::Custom);
	Key(0,1);
	TestEqual(TEXT("Up returns to gear failure switch"),Desktop.Setup.Focus,4);
	for (auto Mode : {M::BoulderBro,M::SportClimber,M::TradDad,M::Custom})
	{
		const auto Rules = Mode == M::Custom ? Menu.Setup.CareerRules() : D::Preset(Mode);
		C.Difficulty = Rules;
		C.bDirty = true;
		TestTrue(TEXT("Mode and settings survive both slot copies"),C.Save() && C.Load(File) && C.Difficulty == Rules);
		const int32 Price = C.Price(6);
		TestTrue(TEXT("Matching refund for duplicates"),C.Buy(6) && C.Refund(0,{}) == Price && C.ReturnPiece(0,{}) && C.Cash == 550);
		const int32 Direct = C.Price(3);
		C.Rope = 1;
		const int32 Remainder = C.Price(3);
		C.Rope = 0;
		TestEqual(TEXT("No trade-in rounding penalty"), C.Price(0)+Remainder,Direct);
		TestEqual(TEXT("Difficulty affects XP"),C.Cost(0),2*Rules.Training);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerPriceTest, "TradDadVR.Climbing.Career.Prices",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerPriceTest::RunTest(const FString& Parameters)
{
	FCareer C;
	C.bActive = true;
	Protection::FLoadout Empty;
	const auto Sizes = Protection::Catalogue();
	for (int32 I = 0; I < Sizes.Num(); ++I)
	{
		const int32 Item = 6 + I, Price = C.Price(Item);
		const int32 Initial = C.Owned[I];
		for (int32 J = 0; J < Sizes.Num(); ++J)
			if (Sizes[J].bCam == Sizes[I].bCam && Sizes[J].Width < Sizes[I].Width)
				TestTrue(TEXT("Larger protection costs more, including the two appended microcams"), C.Price(6 + J) < Price);
		C.Cash = Price - 1;
		TestTrue(TEXT("One dollar short"), !C.Buy(Item) && C.Cash == Price - 1 && C.Owned[I] == Initial);
		C.Cash = 2 * Price;
		TestTrue(TEXT("Duplicate purchases cost the same"), C.Buy(Item) && C.Buy(Item) &&
			C.Cash == 0 && C.Owned[I] == Initial + 2);
		TestTrue(TEXT("Full refunds stop at the starting inventory"), C.ReturnPiece(I, Empty) &&
			C.Cash == Price && C.ReturnPiece(I, Empty) && C.Cash == 2 * Price && !C.ReturnPiece(I, Empty));
	}
	TestTrue(TEXT("Nut range"), C.Price(6) == 20 && C.Price(16) == 30);
	TestTrue(TEXT("Cam range"), C.Price(6 + 21) == 80 && C.Price(6 + 20) == 120);
	TestTrue(TEXT("Rope prices unchanged"), C.Price(0) == 60 && C.Price(1) == 150 &&
		C.Price(2) == 300 && C.Price(3) == 450);
	C.Cash = 600;
	TestTrue(TEXT("Full credit for the nine-piece harness"), C.Price(5) == 600 && C.Buy(4) &&
		C.Cash == 480 && C.Price(5) == 480 && C.Buy(5) && C.Cash == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerBudgetTest, "TradDadVR.Climbing.Career.GoBudget",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerBudgetTest::RunTest(const FString& Parameters)
{
	using L = EClimbLevel;
	FCareer C;
	C.bActive = true;
	// Take the lowest payout on every available line, even with the most
	// expensive cam choice. Don't borrow rewards from locked routes.
	auto FinishOpenRoutes = [&]()
	{
		for (L Level : {L::BirchSlab, L::RavensEdge, L::Hallinden, L::Haller, L::Greggered})
			for (const auto& Route : ClimbRoutes::For(Level))
				if (C.Lock(Route).IsEmpty()) C.Award(Route, FCareer::EResult::Go);
	};
	constexpr int32 LargeCam = 6 + 20;
	FinishOpenRoutes();
	TestTrue(TEXT("Nuts alone fund two cams"), C.Cash == 420 && C.Buy(LargeCam) && C.Buy(LargeCam));
	FinishOpenRoutes();
	TestTrue(TEXT("Short pitches fund the longest rope"), C.Buy(3));
	FinishOpenRoutes();
	TestTrue(TEXT("All smaller crags fund the best harness and two more cams"),
		C.Buy(5) && C.Buy(LargeCam) && C.Buy(LargeCam) && C.Cash == 220);
	for (const auto& Route : ClimbRoutes::For(L::ElCapitan))
		TestTrue(TEXT("Both big walls open without a single clean ascent"), C.Lock(Route).IsEmpty());
	C = FCareer{};
	C.bActive = true;
	C.Difficulty = FClimbDifficulty::Preset(FClimbDifficulty::EMode::TradDad);
	FinishOpenRoutes();
	TestTrue(TEXT("Trad Dad can still unlock the first wide routes on GOs"), C.Buy(LargeCam) && C.Buy(LargeCam));
	FinishOpenRoutes();
	TestTrue(TEXT("Trad Dad can afford the longest rope"), C.Buy(3));
	FinishOpenRoutes();
	TestTrue(TEXT("Even on hard, GOs cover the last harness and four cams before injuries"),
		C.Buy(5) && C.Buy(LargeCam) && C.Buy(LargeCam));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerCreekTest, "TradDadVR.Climbing.Career.IndianCreek",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerCreekTest::RunTest(const FString& Parameters)
{
	using R = FCareer::EResult;
	const auto Routes = ClimbRoutes::For(EClimbLevel::IndianCreek);
	if (!TestEqual(TEXT("Five single pitches and two tower routes"), Routes.Num(), 7)) return false;
	FCareer C;
	const FString File = TEXT("Creek") + FGuid::NewGuid().ToString();
	ON_SCOPE_EXIT { for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(File + Suffix, 0); };
	C.Load(File);
	C.bActive = true;
	// Advance from the starter rack with the minimum payout on each
	// beginner line. The first 18 m splitter needs no rope upgrade.
	for (const auto& Crag : Destinations)
		for (const auto& Route : ClimbRoutes::For(Crag.Level))
			if (Route.IsBeginner() && C.Lock(Route).IsEmpty()) C.Award(Route, R::Go);
	constexpr int32 FingerCam = 6 + 13;
	TestTrue(TEXT("One cam cannot start Copper Wire"), C.Buy(FingerCam) && !C.Lock(Routes[1]).IsEmpty());
	TestTrue(TEXT("The 20 m rope reaches Copper Wire with two cams"), C.Buy(FingerCam) && C.Lock(Routes[1]).IsEmpty());
	TestTrue(TEXT("The 24 m splitter still needs a rope upgrade"), !C.Lock(Routes[2]).IsEmpty());
	TestTrue(TEXT("Copper Wire pays for the 30 m upgrade"), C.Award(Routes[1], R::Go) == 100 && C.Buy(0));
	TestTrue(TEXT("Both towers use their longer pitch"), C.Pitch(Routes[0]) == 26 && C.Pitch(Routes[6]) == 30);
	for (const auto& Route : Routes)
		TestEqual(Route.Name, C.Lock(Route).IsEmpty(), C.Pitch(Route) <= 30);
	TestTrue(TEXT("A finish on a 30 m pitch opens the last splitter"),
		!C.Lock(Routes[5]).IsEmpty() && C.Award(Routes[6], R::Go) == 100 && C.Buy(1) && C.Lock(Routes[5]).IsEmpty());
	C.Tried |= Routes[1].Bit() | Routes[6].Bit();
	TestTrue(TEXT("Reload independently across the old 32-bit boundary"), C.Save() && C.Load(File) &&
		C.Best[Routes[1].Id] == R::Go && C.Best[Routes[6].Id] == R::Go && C.Best[Routes[2].Id] == R::None &&
		C.Tried == (Routes[1].Bit() | Routes[6].Bit()));
	TestTrue(TEXT("A redpoint pays only the improvement"), C.Award(Routes[6], R::Redpoint) == 50 &&
		!C.Award(Routes[6], R::Go) && C.Award(Routes[5], R::Onsight) == 200);
	return true;
}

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
	const auto& Reality = ClimbRoutes::For(L::Josemity)[0];
	TestFalse(TEXT("The roof needs cams"), C.Lock(Reality).IsEmpty());
	if (!TestEqual(TEXT("Håller progression entries"), HallerRoutes.Num(), 7)) return false;
	TestEqual(TEXT("Dinaret starts on the ledge"), C.Pitch(HallerRoutes[0]), 20);
	TestEqual(TEXT("Odin Line requires the longer second pitch"), C.Pitch(HallerRoutes[3]), 33);
	TestEqual(TEXT("Canopy splits at the bolted ledge"), C.Pitch(HallerRoutes[6]), 20);
	for (const auto& Route : ClimbRoutes::For(L::Greggered))
		TestTrue(TEXT("Every Hyllan line opens on the starter rope and nuts"),
			Route.IsBeginner() && C.Lock(Route).IsEmpty() && Route.FixedDraws() == 0 &&
			C.Pitch(Route) >= 12 && C.Pitch(Route) <= 17);
	TestFalse(TEXT("Nuts alone do not open Håller"), C.Lock(HallerRoutes[0]).IsEmpty());
	TestTrue(TEXT("Nuts only"), C.Length() == 20 && C.Limit() == 5 && C.Owned[10] == 1 && C.Owned[11] == 0);
	TestEqual(TEXT("Sideways to Hell uses all three ledges"), C.Pitch(Main[2]), 20);
	TestEqual(TEXT("Prize Master requires its longer second pitch"), C.Pitch(Main[1]), 36);
	TestEqual(TEXT("Second pitch controls the whole corner"), C.Pitch(Main[4]), 35);
	TestEqual(TEXT("Longest Captain Rock pitch"), C.Pitch(Wall[0]), 55);
	TestFalse(TEXT("No credit"), C.Buy(0));
	for (const auto& Route : Birch)
	{
		if (Route.Id == 7) TestFalse(TEXT("Two Birch GOs cannot buy even the smallest cam"), C.Buy(6 + 21));
		if (Route.Id == 9) TestTrue(TEXT("Cam unlock"), C.Buy(21));
		TestTrue(TEXT("Birch available"), C.Lock(Route).IsEmpty());
		C.Award(Route, R::Go);
	}
	for (const auto& Route : ClimbRoutes::For(L::RavensEdge))
	{
		TestTrue(TEXT("Raven available"), C.Lock(Route).IsEmpty());
		C.Award(Route, R::Go);
	}
	TestFalse(TEXT("The first cam alone cannot open Canopy"), C.Lock(HallerRoutes[6]).IsEmpty());
	TestTrue(TEXT("A second cam opens both short pitches on the initial rope"),
		C.Buy(21) && C.Owned[15] == 2 && C.Lock(HallerRoutes[6]).IsEmpty() && C.Lock(HallerRoutes[0]).IsEmpty());
	TestTrue(TEXT("Two cams and the starter rope open the roof"), C.Lock(Reality).IsEmpty() && C.Pitch(Reality) == 15);
	TestTrue(TEXT("30 m suffices for Right Lite but not Odin Line"),
		C.Buy(0) && C.Lock(HallerRoutes[1]).IsEmpty() && !C.Lock(HallerRoutes[3]).IsEmpty());
	TestFalse(TEXT("30 m cannot start a 20 + 35"), C.Lock(Main[4]).IsEmpty());
	TestFalse(TEXT("30 m cannot start Prize Master"), C.Lock(Main[1]).IsEmpty());
	TestTrue(TEXT("40 m opens both corners and keeps Foxtrot Tutor locked"),
		C.Buy(1) && C.Lock(Main[1]).IsEmpty() && C.Lock(Main[4]).IsEmpty() && !C.Lock(Main[0]).IsEmpty());
	for (const auto& Route : HallerRoutes)
		TestTrue(FString::Printf(TEXT("40 m and two cams open %s"), Route.Name), C.Lock(Route).IsEmpty());
	C.Award(Main[2], R::Go);
	C.Award(Main[4], R::Go);
	TestTrue(TEXT("Go payouts reach 60 m"), C.Buy(2));
	for (const auto& Route : Main)
	{
		TestTrue(TEXT("Lindhallen available"), C.Lock(Route).IsEmpty());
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
	for (int32 Cost : {200, 350, 500, 650, 800})
	{
		C.XP += Cost - 1;
		TestTrue(TEXT("One XP short of training"), !C.Train(FCareer::ESkill::Strength) && C.XP == Cost - 1);
		++C.XP;
		TestTrue(TEXT("Train at the exact cost"), C.Train(FCareer::ESkill::Strength) && C.XP == 0);
	}
	TestTrue(TEXT("Level cap"), !C.Train(FCareer::ESkill::Strength) && C.XP == 0);
	TestEqual(TEXT("Spent XP stays in the lifetime total"), C.EarnedXP(), 2500);
	TestTrue(TEXT("Save career"), C.Save());
	// Alternate between this older record and one with Håller progress.
	C.Tried |= HallerRoutes[0].Bit();
	TestEqual(TEXT("Håller pays the Bohuslän base"), C.Award(HallerRoutes[0], R::Go), 100);
	TestEqual(TEXT("Håller pays only the improvement"), C.Award(HallerRoutes[0], R::Redpoint), 50);
	TestEqual(TEXT("The last route has an independent result"), C.Award(HallerRoutes[6], R::Onsight), 200);
	C.Belays[1] = 9;
	C.BelayFalls[1] = true;
	C.bDirty = true;
	TestTrue(TEXT("Save next belay"), C.Save());
	FCareer Loaded;
	Loaded.Load(Slot);
	TestTrue(TEXT("Equipment, results and XP survive restart"), Loaded.bActive &&
		Loaded.Owned == C.Owned && Loaded.Strength == 5 && Loaded.EarnedXP() == 2500 && Loaded.Cash == C.Cash &&
		Loaded.Best[Wall[0].Id] == R::Onsight && Loaded.Belays[1] == 9 && Loaded.BelayFalls[1]);
	TestTrue(TEXT("Håller results and attempt bits survive restart"), Loaded.Tried == C.Tried &&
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCareerLegacyPriceTest, "TradDadVR.Climbing.Career.LegacyPrices",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCareerLegacyPriceTest::RunTest(const FString& Parameters)
{
	// Reproduce a flat-price save with two Strength upgrades, one Boldness
	// upgrade, a spare nut and a red cam. Its last field was the fall flags.
	const FString Slot = TEXT("LegacyPrices") + FGuid::NewGuid().ToString();
	FCareer Old;
	Old.bActive = true;
	Old.Strength = 2;
	Old.Boldness = 1;
	Old.XP = 500;
	Old.Cash = 200;
	++Old.Owned[0];
	++Old.Owned[15];
	TestTrue(TEXT("Write original save"), WriteLegacyCareer(Slot, Old, ELegacyCareer::FlatPrices));
	FCareer C;
	TestTrue(TEXT("Old levels and balances survive repricing"), C.Load(Slot) && C.Strength == 2 &&
		C.Boldness == 1 && C.XP == 500 && C.EarnedXP() == 845 && C.Cash == 200 && C.Owned == Old.Owned);
	TestTrue(TEXT("Original career gets basic technique"), C.Technique == 1);
	TestTrue(TEXT("New prices apply to future training and purchases"), C.Train(FCareer::ESkill::Strength) && C.XP == 0 &&
		C.EarnedXP() == 845 && C.Buy(6 + 15) && C.Cash == 200 - C.Price(6 + 15) && C.Save());
	FCareer Reloaded;
	Protection::FLoadout Empty;
	TestTrue(TEXT("Newest copy refunds first after a restart"), Reloaded.Load(Slot) && Reloaded.EarnedXP() == 845 &&
		Reloaded.ReturnPiece(15, Empty) && Reloaded.Cash == 200);
	TestTrue(TEXT("Existing purchases refund exactly their old cost"), Reloaded.ReturnPiece(15, Empty) &&
		Reloaded.Cash == 236 && Reloaded.ReturnPiece(0, Empty) && Reloaded.Cash == 248 && !Reloaded.ReturnPiece(0, Empty));
	TestTrue(TEXT("Replacing the old cam does not revive its old price"), Reloaded.Buy(6 + 15) &&
		Reloaded.ReturnPiece(15, Empty) && Reloaded.Cash == 248);
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(Slot + Suffix, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTechniqueSaveTest, "TradDadVR.Climbing.Career.Technique",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTechniqueSaveTest::RunTest(const FString& Parameters)
{
	const FString File = TEXT("Technique") + FGuid::NewGuid().ToString();
	FCareer C;
	C.Load(File);
	C.bActive = true;
	C.XP = 2500;
	TestTrue(TEXT("New career has basic technique and no training cost"), C.Technique == 1 && C.EarnedXP() == 2500);
	TestTrue(TEXT("Save one prior purchase"), C.Train(FCareer::ESkill::Boldness) &&
		WriteLegacyCareer(File, C, ELegacyCareer::SizePrices, 200));
	TestTrue(TEXT("Existing profiles keep XP and levels"), C.Load(File) && C.Technique == 1 &&
		C.Boldness == 1 && C.XP == 2300 && C.EarnedXP() == 2500);
	for (int32 Level = 1; Level < 5; ++Level)
		TestTrue(TEXT("Each technique upgrade buys exactly one tier"), C.Train(FCareer::ESkill::Technique) &&
			C.Technique == Level + 1 && C.EarnedXP() == 2500);
	TestTrue(TEXT("Maximum training persists"), !C.Train(FCareer::ESkill::Technique) && C.Save() &&
		C.Load(File) && C.Technique == 5 && C.XP == 0 && C.EarnedXP() == 2500);
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(File + Suffix, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeleteSaveTest, "TradDadVR.Climbing.Career.DeleteSave",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDeleteSaveTest::RunTest(const FString& Parameters)
{
	// Share an ID to exercise the same mode isolation as unprefixed legacy
	// games. Never use a real save or empty ID for destructive tests.
	const FClimberSave Career = FClimberSave::Create(true), Sandbox{false, Career.Id};
	const TArray<FString> Slots = {Career.CareerName()+TEXT("A"), Career.CareerName()+TEXT("B"),
		Career.RackName(), Career.RackName()+TEXT("_B"), Sandbox.RackName(), Sandbox.RackName()+TEXT("_B"),
		Sandbox.Name(TEXT("RouteTicks")), Sandbox.Name(TEXT("RouteTicks_B")),
		Sandbox.Name(TEXT("ElCapitan")), Sandbox.Name(TEXT("ElCapitan_B")),
		Sandbox.Name(TEXT("FreeRider")), Sandbox.Name(TEXT("FreeRider_B"))};
	ON_SCOPE_EXIT
	{
		for (const auto& Slot : Slots)
			if (UGameplayStatics::DoesSaveGameExist(Slot,0)) UGameplayStatics::DeleteGameInSlot(Slot,0);
	};
	for (const auto& Slot : Slots)
		if (!TestTrue(TEXT("Create disposable copies"),UGameplayStatics::SaveDataToSlot({1},Slot,0))) return false;
	FSaveMenu Menu;
	Menu.Current = Sandbox;
	Menu.Discover({});
	Menu.Entries.SetNum(7);
	Menu.Entries[5].Game = Career;
	Menu.Entries[5].bUnreadable = true;
	Menu.Entries[6].Game = Sandbox;
	Menu.First = 5;
	const FVector2D Bin(1184,307), Yes(655,250), No(242,250);
	auto Point = [&](FVector2D P, bool bClick)
	{
		TestFalse(TEXT("Delete cannot start a game"),Menu.Update(0,0,bClick,false,&P));
	};
	TestTrue(TEXT("Separate load and delete with a gap"),Menu.PointAt({1080,307})==6 &&
		Menu.PointAt({1130,307})==INDEX_NONE && Menu.PointAt(Bin)==FSaveMenu::Trash(5));
	Point(Bin,false);
	Point(Bin,true);
	Point(Yes,true);
	TestTrue(TEXT("A held click cannot confirm"),Menu.Confirm.bOpen && Menu.Confirm.Detail.Contains(Career.Label()));
	Point(No,false);
	Point(No,true);
	TestTrue(TEXT("Cancel returns to the same page"),!Menu.Confirm.bOpen && Menu.First==5);
	for (const auto& Slot : Slots) TestTrue(TEXT("Cancel preserves data"),UGameplayStatics::DoesSaveGameExist(Slot,0));
	Point(Bin,false);
	Point(Bin,true);
	Menu.Entries.Swap(5,6);
	Point(Yes,false);
	Point(Yes,true);
	TestTrue(TEXT("A reordered row still removes only the requested game"),
		Menu.Current && *Menu.Current==Sandbox && Menu.Entries.Num()==6 && Menu.Entries.Last().Game==Sandbox);
	for (int32 I=0; I<Slots.Num(); ++I)
		TestEqual(TEXT("Only career files removed"),UGameplayStatics::DoesSaveGameExist(Slots[I],0),I>=4);
	Menu.Update(0,0,false,false,nullptr,true);
	Menu.Update(0,0,false,true);
	TestTrue(TEXT("Back cancels confirmation and keeps selector open"),Menu.bOpen && !Menu.Confirm.bOpen && Menu.Current.IsSet());
	Menu.Update(0,0,false,false,nullptr,true);
	Menu.Update(0,0,false,false);
	Menu.Update(1,0,false,false);
	Menu.Update(0,0,true,false);
	Menu.Update(0,0,false,true);
	TestTrue(TEXT("Deleting the current save requires a new selection"),Menu.bOpen && !Menu.Current && Menu.Entries.Num()==5 && Menu.First==0);
	for (const auto& Slot : Slots) TestFalse(TEXT("All backups gone"),UGameplayStatics::DoesSaveGameExist(Slot,0));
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
			C.Technique = 1 + I % 5;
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
		if (E.Game.bCareer) TestTrue(TEXT("Independent totals"), E.Cash == Original * 100 &&
			E.Earned == Original * 300 && E.Technique == 1 + Original % 5);
		else
		{
			FVanMenu Reload;
			Reload.LoadClimber(E.Game, FCareer{});
			TestTrue(TEXT("Each sandbox restores its own rack and best gear"),
				Reload.Standard[0].Size==Original && Reload.Standard.LoopLimit==13 && Reload.Career.Length()==80);
		}
		TestTrue(TEXT("Selection remains visible"), Menu.Selection == I + 1 && I >= Menu.First && I < Menu.First + Menu.VisibleRows);
		Menu.Update(0,0,false,false);
		Menu.Update(0,-1,false,false);
	}
	Menu.Update(0,0,false,false);
	Menu.Update(1,0,false,false);
	TestTrue(TEXT("One creation panel"), Menu.Selection == 0 && !Menu.Update(0,0,true,false) &&
		Menu.Setup.Page == FSaveSetup::EPage::Configure);
	for (auto& S : Saves)
		if (S.bCareer) UGameplayStatics::DeleteGameInSlot(S.CareerName() + TEXT("A"), 0);
		else UGameplayStatics::DeleteGameInSlot(S.RackName(), 0);
	TestEqual(TEXT("Original career"), FClimberSave{true}.CareerName(), FString(TEXT("Career1")));
	TestEqual(TEXT("Original sandbox"), FClimberSave{}.RackName(), FString(TEXT("StandardRack")));
	return true;
}
#endif
