#include "VanMenu.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "CampMesh.h"
#include "CatalogPage.h"
#include "ClimbRoutes.h"
#include "RouteBook.h"
#include "HAL/PlatformMemory.h"
#include "ElCap.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ByteSwap.h"
#include "Misc/Crc.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace
{
// SaveDataToSlot can truncate a file before reporting a failed write. Always
// write the other slot so the newest verified rack survives an interruption.
struct FRackSave
{
	// v2: version, count, little-endian sequence, (catalogue ID, hip) pairs,
	// then a little-endian CRC32 covering the header and all pairs.
	static constexpr int32 Header = 6;
	static constexpr int32 Checksum = 4;
	static constexpr uint8 RackVersion = 2, SandboxVersion = 3;
	// v3 appends the mode, three levels and four gear settings before the CRC.
	static constexpr int32 SettingsSize = 8;
	Protection::FLoadout Kit;
	TOptional<FSandboxSettings> Sandbox;
	FString NextSlot;
	uint32 Sequence = 0;
	bool bLoaded = false;
	bool bReadError = false;

	explicit FRackSave(const FString& Slot) : NextSlot(Slot)
	{
		const FString Other = Slot + TEXT("_B");
		Read(Slot, Other);
		Read(Other, Slot);
	}

	void Read(const FString& Slot, const FString& Alternate)
	{
		if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) return;
		TArray<uint8> Data;
		if (!UGameplayStatics::LoadDataFromSlot(Data, Slot, 0))
		{
			// A temporary read error doesn't prove the slot is safe to overwrite.
			bReadError = true;
			return;
		}
		if (Data.IsEmpty()) return;

		int32 Start = 1, End = Data.Num();
		uint32 Serial = 0;
		TOptional<FSandboxSettings> Settings;
		if (Data[0] == RackVersion || Data[0] == SandboxVersion)
		{
			Start = Header;
			End -= Checksum;
			const int32 Extra = Data[0] == SandboxVersion ? SettingsSize : 0;
			if (End < Start + Extra || End - Start != 2 * Data[1] + Extra) return;
			const uint32 Stored = FPlatformMemory::ReadUnaligned<uint32>(&Data[End]);
			if (INTEL_ORDER32(Stored) != FCrc::MemCrc32(Data.GetData(), End)) return;
			Serial = INTEL_ORDER32(FPlatformMemory::ReadUnaligned<uint32>(&Data[2]));
			if (Extra)
			{
				End -= Extra;
				const uint8* P = Data.GetData() + End;
				if (P[4] > 1 || P[5] > 1) return;
				auto S = FSandboxSettings::Preset(FClimbDifficulty::EMode(P[0]));
				S.Strength = P[1];
				S.Boldness = P[2];
				S.Technique = P[3];
				S.Gear.bDrop = P[4] != 0;
				S.Gear.bRip = P[5] != 0;
				S.Gear.Worst = P[6];
				S.Gear.Yellow = P[7];
				if (!S.Valid()) return;
				Settings = S;
			}
		}
		else if (Data[0] != 1) return; // v1 only stored the version and pairs

		if ((End - Start) % 2 || End - Start > 2 * Protection::FLoadout::Capacity) return;
		// Subtract before comparing so the sequence can wrap.
		if (bLoaded && int32(Serial - Sequence) <= 0) return;
		Protection::FLoadout Candidate;
		for (int32 J = Start; J < End; J += 2)
			if (Candidate.Add(Data[J], Data[J + 1]) == INDEX_NONE) return;
		Kit = Candidate;
		Sandbox = Settings;
		Sequence = Serial;
		NextSlot = Alternate;
		bLoaded = true;
	}

	bool Write(const Protection::FLoadout& Rack, const TOptional<FSandboxSettings>& Settings = {}) const
	{
		if (bReadError || (Settings && !Settings->Valid())) return false;
		TArray<uint8> Data;
		Data.Reserve(Header + 2 * Protection::FLoadout::Capacity + SettingsSize + Checksum);
		Data.AddZeroed(Header);
		Data[0] = Settings ? SandboxVersion : RackVersion;
		FPlatformMemory::WriteUnaligned(&Data[2], INTEL_ORDER32(Sequence + 1u));
		for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J)
		{
			if (Rack[J].Size == INDEX_NONE) continue;
			++Data[1];
			Data.Add(uint8(Rack[J].Size));
			Data.Add(uint8(Rack[J].Side));
		}
		if (Settings)
		{
			const auto& S = *Settings;
			const uint8 Bytes[] = {uint8(S.Gear.Mode), uint8(S.Strength), uint8(S.Boldness), uint8(S.Technique),
				uint8(S.Gear.bDrop), uint8(S.Gear.bRip), uint8(S.Gear.Worst), uint8(S.Gear.Yellow)};
			static_assert(UE_ARRAY_COUNT(Bytes) == SettingsSize);
			Data.Append(Bytes, SettingsSize);
		}
		const uint32 Crc = FCrc::MemCrc32(Data.GetData(), Data.Num());
		const int32 End = Data.AddUninitialized(Checksum);
		FPlatformMemory::WriteUnaligned(&Data[End], INTEL_ORDER32(Crc));
		TArray<uint8> Written;
		return UGameplayStatics::SaveDataToSlot(Data, NextSlot, 0) &&
			UGameplayStatics::LoadDataFromSlot(Written, NextSlot, 0) && Written == Data;
	}
};
}

TOptional<FSandboxSettings> FSandboxSettings::ReadRack(const FString& Slot)
{
	return FRackSave(Slot).Sandbox;
}

void FVanMenu::SetElCapBelay(int32 Belay)
{
	SavedBelay = Belay >= 0 && Belay < ElCap::PitchCount - 1 ? Belay : INDEX_NONE;
	if (Scene == EPlayScene::Cabin)
		Books[ElCapBook].HighlightChoice(FTopoBook::EChoice::None, SavedBelay);
}

void FVanMenu::LoadClimber(FClimberSave Selected, const FCareer& Data)
{
	Slot = Selected;
	Career = Data;
	Career.bActive = Slot.bCareer;
	SaveSlot = Slot.RackName();
	Standard = Protection::FLoadout::Starter();
	if (Career.bActive)
	{
		Standard = {};
		// Leave a mix of sizes for the first visit to the mat.
		for (int32 I : {2, 5, 8, 9}) Standard.Add(I, I % 2);
	}
	LoadStandard();
	Standard.LoopLimit = Career.Limit();
}

void FVanMenu::LoadStandard()
{
	const FRackSave Saved(SaveSlot);
	Sandbox.Reset();
	if (!Saved.bLoaded) return;
	if (Career.bActive)
	{
		auto Remaining = Career.Owned;
		for (int32 I = 0; I < Protection::FLoadout::Capacity; ++I)
			if (Saved.Kit[I].Size != INDEX_NONE && --Remaining[Saved.Kit[I].Size] < 0) return;
		for (int32 Side : {0,1}) if (Saved.Kit.Count(Side) > Career.Limit()) return;
	}
	else Sandbox = Saved.Sandbox;
	Standard = Saved.Kit;
}

bool FVanMenu::SaveStandard(const Protection::FLoadout& Kit)
{
	bSaveFailed = !FRackSave(SaveSlot).Write(Kit, Sandbox);
	if (!bSaveFailed) Standard = Kit;
	return !bSaveFailed;
}

void FVanMenu::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath)
{
	LoadClimber({}, FCareer{});
	Catalog.Bind(Owner, Surface, Catalog.Home, 0x123e40);
	PrintCatalog();
	BuildVan(Owner, Surface, Trim, Sheath);
	BuildParkedVan(Owner, Surface);
	Gym.Initialize(Owner, Trim);
	Prompt.Initialize(Owner);
	Guide.Initialize(Owner, Surface);
	Tips.BindTips(Owner, Surface);
	for (FTopoBook& Book : Books) Book.Initialize(Owner, Surface);
}

void FVanMenu::WaitForRelease()
{
	Hands[0] = Hands[1] = {};
	bSelecting = bClosing = true;
}

bool FVanMenu::HasBookOut() const
{
	if (Guide.IsOut() || Tips.IsOut() || Catalog.IsOut()) return true;
	for (const auto& Book : Books)
		if (Book.IsOut()) return true;
	return false;
}

void FVanMenu::Enter(EPlayScene Next, FClimbMotion& Motion, Protection::FRack& Gear)
{
	Scene = Next;
	ArrivalRoute = INDEX_NONE;
	Quit = {};
	bSaveFailed = false;
	Hover = ETarget::None;
	Prompt.Hide();
	WaitForRelease();
	const bool bGym = Scene == EPlayScene::Gym;
	Gym.Show(bGym);
	const bool bVan = !bGym && Scene != EPlayScene::Crag;
	const bool bInside = Scene == EPlayScene::Cabin;
	if (ParkedVan.Mesh.IsValid()) ParkedVan.Mesh->SetVisibility(Scene == EPlayScene::Crag);
	ParkedVan.Highlight(FLinearColor::Transparent);
	if (bVan) ResumeBelay = INDEX_NONE;
	if (bInside) Books[ElCapBook].HighlightChoice(FTopoBook::EChoice::None, SavedBelay);
	Catalog.Rest(bInside);
	if (bInside)
	{
		PrintCatalog();
		RefreshGuides();
	}
	Guide.Rest(bVan);
	Tips.Rest(bVan);
	Guide.HighlightChoice(FTopoBook::EChoice::None);
	for (auto* Part : {&Van, &Harness, &Bulbs, &Bed, &SlidingDoor})
		if (Part->Mesh.IsValid()) Part->Mesh->SetVisibility(bVan);
	for (FTopoBook& Book : Books) Book.Rest(bVan);
	Harness.Highlight(FLinearColor::Transparent);
	Bed.Highlight(FLinearColor::Transparent);
	SlidingDoor.Highlight(FLinearColor::Transparent);
	Gear.Loadout = Standard;
	const bool bLimited = Career.bActive && (bVan || Destination != EClimbLevel::BirchTutorial);
	const bool bClimb = Scene == EPlayScene::Crag && Destination != EClimbLevel::BirchTutorial;
	const bool bFixed = bClimb && !Career.bActive && Sandbox.IsSet();
	Gear.Rules = bFixed ? Sandbox->Gear : bClimb && Career.bActive ? Career.Difficulty :
		FClimbDifficulty::Preset(FClimbDifficulty::EMode::BoulderBro);
	Gear.Mat.Owned = bLimited ? Career.Owned : TArray<int32>();
	Gear.Mat.Available = Gear.Mat.Owned;
	if (bLimited)
		for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J)
			if (Standard[J].Size != INDEX_NONE) --Gear.Mat.Available[Standard[J].Size];
	// Stamina, fear and rest positions use the same skills in either mode.
	// The tutorial and legacy Sandbox keep the original practice mechanics.
	const int32 Strength = bFixed ? Sandbox->Strength : bLimited ? Career.Strength : 0;
	const int32 Boldness = bFixed ? Sandbox->Boldness : bLimited ? Career.Boldness : 0;
	Motion.bUseSkills = bLimited || bFixed;
	Motion.Technique = bFixed ? Sandbox->Technique : bLimited ? Career.Technique : 1;
	Motion.bRunoutMastery = Strength == FCareer::MaxLevel && Boldness == FCareer::MaxLevel;
	Motion.GripDuration = FCareer::GripDuration(Strength);
	Motion.SetBoldness(FCareer::FearTolerance(Boldness));
	if (Gear.Belt.Mesh.IsValid()) Gear.Belt.Mesh->SetVisibility(!bInside && !bGym);
	for (auto& Model : Gear.Models) Model.Mesh->SetVisibility(false);
	if (bInside || bGym) Gear.Mat.Hide();
	else if (bVan) Gear.Mat.Place(FTransform(FVector(64., 197., 45.)) * Site, true);
	else Gear.Mat.Place(Protection::FGearMat::Approach);
	if (bVan)
	{
		Motion.Origin = Site.TransformPosition(bInside ? FVector(-64., 0., 0.) : FVector(4., 197., -44.));
		Motion.BodyRotation = Site.GetRotation();
	}
	else if (bGym)
	{
		Motion.Origin = Gym.Site.GetLocation();
		Motion.BodyRotation = Gym.Site.GetRotation();
	}
	else Motion.Origin = Approach;
	Motion.GroundZ = Motion.Origin.Z;
	Motion.bWalked = true; // preserve the arrival stance on a tracking reset
}

void FVanMenu::Walk(FClimbMotion& Motion, const FVector& Travel) const
{
	const FVector Here = Site.InverseTransformPosition(Motion.Origin);
	const FVector Step = Site.InverseTransformVector(Travel);
	if (Scene == EPlayScene::Cabin)
	{
		// Stop the sticks at the counter, swivel seats, bunk and door.
		const FVector P = Here + .63 * Step;
		Motion.Origin = Site.TransformPosition(P.BoundToBox({-100., -26., 0.}, {55., 73., 0.}));
	}
	else
	{
		Motion.Origin = Site.TransformPosition((Here + Step).BoundToBox({-160., 130., -44.}, {195., 318., -44.}));
	}
}

FTopoBook* FVanMenu::CoverAt(const FVector& Palm)
{
	// A palm can overlap two covers near their spines.
	FTopoBook* Nearest = nullptr;
	double Best = UE_DOUBLE_BIG_NUMBER;
	auto Check = [&](FTopoBook& Book)
	{
		if (!Book.InReach(Palm)) return;
		const double Distance = FVector::DistSquared(Book.Home.GetLocation(), Palm);
		if (Distance < Best)
		{
			Best = Distance;
			Nearest = &Book;
		}
	};
	Check(Guide);
	Check(Tips);
	Check(Catalog);
	for (auto& Book : Books) Check(Book);
	return Nearest;
}

void FVanMenu::OpenBook(FTopoBook& Book, const FVector& Eye, const FQuat& Look)
{
	const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
	const FVector Goal = Site.InverseTransformPosition(Eye + Yaw.RotateVector({49., 12., -16.}));
	const FTransform Display(FRotator(-19., Yaw.Yaw + 13.5, 0.),
		Site.TransformPosition(Goal.BoundToBox({-88., -54., 122.}, {58., 68., 191.})), FVector(1.45));
	Book.Lift(Display, Eye, Book.Home);
	if (&Book == &Tips)
	{
		Tips.Browse(0, false);
		return;
	}
	if (&Book == &Catalog)
	{
		bReturns = false;
		Focus = INDEX_NONE;
		Page = 0;
		PrintCatalog();
		return;
	}
	bool bLocked = Career.bActive && Book.PageIndex != FTopoBook::Tutorial;
	if (bLocked)
	{
		for (const auto& R : ClimbRoutes::For(Destinations[Book.PageIndex].Level))
			if (Career.Lock(R).IsEmpty()) { bLocked = false; break; }
	}
	Book.HighlightChoice(bLocked ? FTopoBook::EChoice::Locked : FTopoBook::EChoice::None,
		&Book == &Books[ElCapBook] ? SavedBelay : INDEX_NONE);
}

void FVanMenu::BrowseCatalog(int32 Row, bool bAction)
{
	if (bAction)
	{
		if (Row == CatalogPage::Prev || Row == CatalogPage::Next)
		{
			const int32 Count = CatalogPage::Count();
			Page = (Page + (Row == CatalogPage::Next ? 1 : Count - 1)) % Count;
			if (!Page) bReturns = false;
		}
		else if (Row == CatalogPage::Toggle) bReturns = !bReturns;
		else if (Career.bActive)
		{
			const int32 Item = CatalogPage::Item(Page, Row);
			if (Item != INDEX_NONE && (bReturns ? Career.ReturnPiece(Item - 6, Standard) : Career.Buy(Item)))
			{
				Standard.LoopLimit = Career.Limit();
				Career.Save();
				RefreshGuides();
			}
		}
	}
	if (bAction || Focus != Row)
	{
		Focus = Row;
		PrintCatalog();
	}
}

TOptional<EPlayScene> FVanMenu::Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
	const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt, float Across,
	int32 AimHand)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Van);
	const bool bCabin = Scene == EPlayScene::Cabin;
	const bool bAccept = bSelect && !bSelecting;
	const bool bCancel = bBack && !bClosing;
	bSelecting = bSelect;
	bClosing = bBack;
	if (Scene == EPlayScene::Gym)
	{
		if (Gym.Update(Career, Eye, Input, bAccept, bCancel, Across)) return EPlayScene::Cabin;
		return {};
	}

	for (int32 I : {0, 1})
		Hands[I].Read(Input[I], Motion.Origin, I == 0, !Gear.Hands[I].IsCarrying());
	FTopoBook* Reader = Guide.bReading ? &Guide : Tips.bReading ? &Tips : Catalog.bReading ? &Catalog : nullptr;
	for (auto& Book : Books)
		if (Book.bReading) Reader = &Book;
	if (Reader) Reader->Aim(Hands, Eye, Dt);
	TConstArrayView<ClimbRoutes::FRoute> Routes;
	if (Reader && Reader->PageIndex != FTopoBook::Tutorial)
		Routes = ClimbRoutes::For(Destinations[Reader->PageIndex].Level);

	using EChoice = FTopoBook::EChoice;
	const ETarget Last = Hover;
	Hover = ETarget::None;
	FTopoBook* Covers[2] = {};
	FTopoBook* Pickup = nullptr;
	double NearestDepth = UE_DOUBLE_BIG_NUMBER;
	bool bPressed = false;
	int32 Row = INDEX_NONE;
	for (int32 I : {0, 1})
	{
		const auto& Hand = Hands[I];
		if (!Hand.bTracked) continue;
		ETarget Target = ETarget::None;
		FTopoBook* Nearest = nullptr;
		int32 Item = INDEX_NONE;
		if (Hand.bOnClose) Target = ETarget::Close;
		else if (Hand.Notes)
		{
			Item = FRouteBook::RowAt(*Hand.Notes, Routes.Num(), Reader->HighlightedRoute);
			if (Routes.IsValidIndex(Item) && Career.Lock(Routes[Item]).IsEmpty()) Target = ETarget::Route;
		}
		else if (Hand.Page && Reader == &Tips)
		{
			Item = Tips.TurnAt(*Hand.Page);
			if (Item) Target = ETarget::TurnPage;
		}
		else if (Hand.Page && Reader == &Catalog)
		{
			Item = CatalogPage::Target(Hand.Page->X, Hand.Page->Y, Page > 0 && Career.bActive);
			if (Item >= CatalogPage::Rows || CatalogPage::Item(Page, Item) != INDEX_NONE) Target = ETarget::Product;
		}
		else if (Hand.Page)
		{
			const EChoice Choice = Reader->ChoiceAt(*Hand.Page);
			if (Choice == EChoice::Yes) Target = Reader == &Guide ? ETarget::Yes : ETarget::Continue;
			if (Choice == EChoice::No) Target = Reader == &Guide ? ETarget::No : ETarget::Start;
			if (Choice == EChoice::Visit) Target = ETarget::Visit;
		}
		else if (bCabin)
		{
			Nearest = Covers[I] = CoverAt(Hand.Palm);
			if (Nearest) Target = Nearest == &Guide ? ETarget::Tutorial : Nearest == &Tips ? ETarget::Tips :
				Nearest == &Catalog ? ETarget::Catalog : ETarget::Book;
			else if (!Reader)
			{
				const FVector Local = Site.InverseTransformPosition(Hand.Palm);
				if (Career.bActive && FBox::BuildAABB({9.,84.,191.}, {39.,15.,14.}).IsInside(Local)) Target = ETarget::Board;
				else if (HarnessReach.IsInside(Local)) Target = ETarget::Harness;
				else if ((I == AimHand || Mattress.ExpandBy(14.).IsInside(Local)) && CanOpenMenu()) Target = ETarget::Bed;
			}
		}
		else if (Scene == EPlayScene::Table && (I == AimHand ||
			(FBox::BuildAABB(Door, {64., 22., 97.}).IsInside(Site.InverseTransformPosition(Hand.Palm)) &&
				!Gear.Mat.Over(Hand.Palm)))) Target = ETarget::Door;

		if (Target == ETarget::None) continue;
		// Prefer a press on its own target, then the closer fingertip over
		// a hand resting on another cover. Never transfer a press between hands.
		// A grip over the pile or a hip still belongs to the rack. A trigger
		// can always select the door from the hand pointing at it.
		const bool bDoorGrip = I == AimHand && Gear.Hands[I].Near == INDEX_NONE && !Gear.Mat.Over(Hand.Palm);
		const bool bClick = Hand.bPull || (Hand.bGrab && Target != ETarget::Harness &&
			(Target != ETarget::Door || bDoorGrip));
		if (bPressed || (Hover != ETarget::None && !bClick && Hand.Depth >= NearestDepth)) continue;
		bPressed = bClick;
		NearestDepth = Hand.Depth;
		Hover = Target;
		Pickup = Nearest;
		Row = Item;
	}

	const bool bActivate = bPressed || (bAccept && Hover != ETarget::None);
	if (Last != Hover) bSaveFailed = false;
	Harness.Highlight(Hover == ETarget::Harness ? FLinearColor(.25f, .17f, .055f, .13f) : FLinearColor::Transparent);
	SlidingDoor.Highlight(Hover == ETarget::Door ? FLinearColor(.008f,.25f,.055f,.24f) : FLinearColor::Transparent);
	Bed.Highlight(Hover == ETarget::Bed ? FLinearColor(.22f, .14f, .025f, .16f) : FLinearColor::Transparent);
	if (Hover == ETarget::Bed)
		Prompt.Show(TEXT("Quit game"), Site.TransformPosition({-162.,0.,119.}), Eye, 6.);
	else if (Hover == ETarget::Board)
		Prompt.Show(TEXT("Train strength or boldness"), Site.TransformPosition({9.,75.,166.}), Eye);
	else if (Hover == ETarget::Harness)
		Prompt.Show(TEXT("Show your gear and build your standard rack"), Site.TransformPosition(Seat + FVector(-18., -17., 37.)), Eye);
	else if (Hover == ETarget::Door)
		Prompt.Show(bSaveFailed ? TEXT("Save failed. Select the door to retry.") : TEXT("Save rack and return to van"),
			Site.TransformPosition(Door + FVector(0., 13., 19.)), Eye, 6.);
	else Prompt.Hide();

	if (Reader)
	{
		if (bCancel || (bActivate && (Pickup || Hover == ETarget::Close || Hover == ETarget::No)))
			Reader->bReading = false;
		Reader->HighlightClose(Hover == ETarget::Close);
		if (Reader == &Tips)
		{
			if (Reader->bReading) Tips.Browse(Hover == ETarget::TurnPage ? Row : 0, bActivate);
		}
		else if (Reader == &Catalog)
		{
			if (Reader->bReading) BrowseCatalog(Row, bActivate && Hover == ETarget::Product);
		}
		else if (Reader->Highlighted != EChoice::Locked)
		{
			const EChoice Choice = Hover == ETarget::Yes || Hover == ETarget::Continue ? EChoice::Yes :
				Hover == ETarget::No || Hover == ETarget::Start ? EChoice::No :
				Hover == ETarget::Visit ? EChoice::Visit : EChoice::None;
			Reader->HighlightChoice(Choice, Reader == &Books[ElCapBook] ? SavedBelay : INDEX_NONE);
			const int32 Route = Reader->bReading && Hover == ETarget::Route ? Row : INDEX_NONE;
			if (Reader->HighlightedRoute != Route) PrintGuide(*Reader, Route);
			if (Reader->bReading && bActivate && (Choice != EChoice::None || Route != INDEX_NONE))
			{
				ArrivalRoute = Route;
				ResumeBelay = Hover == ETarget::Continue ? SavedBelay : INDEX_NONE;
				// Captain Rock's two routes share a book but load different faces.
				Destination = Route != INDEX_NONE ? Routes[Route].Level :
					Reader == &Guide ? EClimbLevel::BirchTutorial : Destinations[Reader->PageIndex].Level;
				return EPlayScene::Crag;
			}
		}
		if (!Reader->bReading)
			for (auto& Hand : Hands) Hand.bPointing = false;
	}

	if (!bCancel && bActivate)
	{
		if (Pickup) OpenBook(*Pickup, Eye, Look);
		else if (Hover == ETarget::Bed)
		{
			Quit.Open(TEXT("Quit Trad Dad VR?"), TEXT("Your progress is saved."), TEXT("Quit"));
			Bed.Highlight(FLinearColor::Transparent);
			Prompt.Hide();
			WaitForRelease();
		}
		else if (Hover == ETarget::Board) return EPlayScene::Gym;
		else if (Hover == ETarget::Harness) return EPlayScene::Table;
		else if (Hover == ETarget::Door && SaveStandard(Gear.Loadout)) return EPlayScene::Cabin;
	}
	if (bCabin)
	{
		auto UpdateBook = [&](FTopoBook& Book, bool bFromShelf = false)
		{
			Book.HighlightCover(!Book.IsOut() && (&Book == Covers[0] || &Book == Covers[1]));
			Book.Animate(Dt, bFromShelf);
		};
		UpdateBook(Tips, true);
		UpdateBook(Guide);
		UpdateBook(Catalog);
		for (auto& Book : Books) UpdateBook(Book, true);
	}
	return {};
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRackSaveTest, "TradDadVR.Climbing.Protection.RackSave",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRackSaveTest::RunTest(const FString& Parameters)
{
	const FString Slot = TEXT("TestRack_") + FGuid::NewGuid().ToString();
	const FString Other = Slot + TEXT("_B");
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Other, 0);
	};
	auto HasLegacyRack = [&]()
	{
		const FRackSave Saved(Slot);
		return Saved.bLoaded && Saved.Kit.Count(0) == 0 && Saved.Kit.Count(1) == 1 && Saved.Kit[0].Size == 8;
	};
	TestFalse(TEXT("No save leaves the default rack alone"), FRackSave(Slot).bLoaded);
	if (!TestTrue(TEXT("Seed v1 rack"), UGameplayStatics::SaveDataToSlot({1, 8, 1}, Slot, 0))) return false;
	TestTrue(TEXT("Existing v1 racks still load"), HasLegacyRack());

	Protection::FLoadout Full;
	for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J) Full.Add(8, J % 2);
	if (!TestTrue(TEXT("Upgrade without overwriting v1"), FRackSave(Slot).Write(Full))) return false;
	const FRackSave Upgraded(Slot);
	TestTrue(TEXT("Both full loops survive migration"), Upgraded.bLoaded &&
		Upgraded.Kit.Count(0) == Protection::FLoadout::Limit && Upgraded.Kit.Count(1) == Protection::FLoadout::Limit);
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("New record occupies the alternate slot"), UGameplayStatics::LoadDataFromSlot(Bytes, Other, 0) &&
		Bytes.Num() == FRackSave::Header + 2 * Protection::FLoadout::Capacity + FRackSave::Checksum)) return false;
	Bytes[FRackSave::Header] ^= 1; // still a valid catalogue ID
	TestTrue(TEXT("CRC catches a valid-looking edit"), UGameplayStatics::SaveDataToSlot(Bytes, Other, 0) && HasLegacyRack());
	Bytes[FRackSave::Header] ^= 1;
	Bytes.SetNum(FRackSave::Header + 2); // interrupted after one complete pair
	TestTrue(TEXT("A partial write keeps the previous rack"), UGameplayStatics::SaveDataToSlot(Bytes, Other, 0) && HasLegacyRack());
	TestTrue(TEXT("Retry repairs the damaged slot"), FRackSave(Slot).Write(Full));
	TestTrue(TEXT("An intentionally empty rack saves"), FRackSave(Slot).Write({}));
	const FRackSave Empty(Slot);
	TestTrue(TEXT("The primary slot can become newest again"), Empty.bLoaded &&
		Empty.Kit.Count(0) == 0 && Empty.Kit.Count(1) == 0 && Empty.NextSlot == Other);
	TestTrue(TEXT("Simulate a torn primary header"), UGameplayStatics::SaveDataToSlot({2}, Slot, 0));
	const FRackSave Recovered(Slot);
	TestTrue(TEXT("Recover the last intact v2 rack"), Recovered.bLoaded &&
		Recovered.Kit.Count(1) == Protection::FLoadout::Limit && Recovered.NextSlot == Slot);
	TestTrue(TEXT("Reject a v1 rack with an invalid second pair"), UGameplayStatics::SaveDataToSlot({1, 8, 1, 8, 2}, Other, 0) &&
		!FRackSave(Slot).bLoaded);
	return true;
}
#endif
