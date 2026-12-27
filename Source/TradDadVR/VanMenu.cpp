#include "VanMenu.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "CampMesh.h"
#include "CatalogPage.h"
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
	static constexpr uint8 Version = 2;
	Protection::FLoadout Kit;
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
		if (Data[0] == Version)
		{
			Start = Header;
			End -= Checksum;
			if (End < Start || End - Start != 2 * Data[1]) return;
			const uint32 Stored = FPlatformMemory::ReadUnaligned<uint32>(&Data[End]);
			if (INTEL_ORDER32(Stored) != FCrc::MemCrc32(Data.GetData(), End)) return;
			Serial = INTEL_ORDER32(FPlatformMemory::ReadUnaligned<uint32>(&Data[2]));
		}
		else if (Data[0] != 1) return; // v1 only stored the version and pairs

		if ((End - Start) % 2 || End - Start > 2 * Protection::FLoadout::Capacity) return;
		// Subtract before comparing so the sequence can wrap.
		if (bLoaded && int32(Serial - Sequence) <= 0) return;
		Protection::FLoadout Candidate;
		for (int32 J = Start; J < End; J += 2)
			if (Candidate.Add(Data[J], Data[J + 1]) == INDEX_NONE) return;
		Kit = Candidate;
		Sequence = Serial;
		NextSlot = Alternate;
		bLoaded = true;
	}

	bool Write(const Protection::FLoadout& Rack) const
	{
		if (bReadError) return false;
		TArray<uint8> Data;
		Data.Reserve(Header + 2 * Protection::FLoadout::Capacity + Checksum);
		Data.AddZeroed(Header);
		Data[0] = Version;
		FPlatformMemory::WriteUnaligned(&Data[2], INTEL_ORDER32(Sequence + 1u));
		for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J)
		{
			if (Rack[J].Size == INDEX_NONE) continue;
			++Data[1];
			Data.Add(uint8(Rack[J].Size));
			Data.Add(uint8(Rack[J].Side));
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

namespace
{
constexpr int32 ElCapBook = 3;
static_assert(Destinations[ElCapBook].Level == EClimbLevel::ElCapitan);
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
	if (!Saved.bLoaded) return;
	if (Career.bActive)
	{
		auto Remaining = Career.Owned;
		for (int32 I = 0; I < Protection::FLoadout::Capacity; ++I)
			if (Saved.Kit[I].Size != INDEX_NONE && --Remaining[Saved.Kit[I].Size] < 0) return;
		for (int32 Side : {0,1}) if (Saved.Kit.Count(Side) > Career.Limit()) return;
	}
	Standard = Saved.Kit;
}

bool FVanMenu::SaveStandard(const Protection::FLoadout& Kit)
{
	bSaveFailed = !FRackSave(SaveSlot).Write(Kit);
	if (!bSaveFailed) Standard = Kit;
	return !bSaveFailed;
}

void FVanMenu::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath)
{
	LoadClimber({}, FCareer{});
	Catalog.Bind(Owner, Surface, FTransform(FRotator(-90., -94., 0.), Store, FVector(1.45)) * Site, 0x123e40);
	PrintCatalog();
	BuildVan(Owner, Surface, Trim, Sheath);
	Gym.Initialize(Owner, Trim);
	Prompt.Initialize(Owner);
	Guide.Initialize(Owner, Surface, FTopoBook::Tutorial, Kitchen);
	for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
		Books[J].Initialize(Owner, Surface, J, Shelf);
}

void FVanMenu::Enter(EPlayScene Next, FClimbMotion& Motion, Protection::FRack& Gear)
{
	Scene = Next;
	bBrowsing = bSaveFailed = false;
	bReadingGuide = false;
	Guide.Open = GuideTravel = 0.f;
	TravelTime = 0.f;
	Hover = ETarget::None;
	BookIndex = INDEX_NONE;
	Prompt.Hide();
	bPressed[0] = bPressed[1] = bSelecting = bClosing = true;
	const bool bGym = Scene == EPlayScene::Gym;
	Gym.Show(bGym);
	bGripped[0] = bGripped[1] = true;
	const bool bVan = !bGym && Scene != EPlayScene::Crag;
	const bool bInside = Scene == EPlayScene::Cabin;
	if (bVan) ResumeBelay = INDEX_NONE;
	if (bInside) Books[ElCapBook].HighlightChoice(FTopoBook::EChoice::None, SavedBelay);
	bShopping = false;
	Catalog.Open = 0.f;
	Catalog.Draw(Catalog.Home, bInside);
	if (bInside)
	{
		PrintCatalog();
		RefreshGuides();
	}
	Guide.Draw(Guide.Home, bVan);
	Guide.HighlightChoice(FTopoBook::EChoice::None);
	for (auto* Part : {&Van, &Harness, &Bulbs})
		if (Part->Mesh.IsValid()) Part->Mesh->SetVisibility(bVan);
	for (FTopoBook& Book : Books)
	{
		Book.Open = 0.f;
		Book.Draw(Book.Home, bVan);
	}
	Harness.Highlight(FLinearColor::Transparent);
	Gear.Loadout = Standard;
	const bool bLimited = Career.bActive && (bVan || Destination != EClimbLevel::BirchTutorial);
	Gear.Mat.Owned = bLimited ? Career.Owned : TArray<int32>();
	Gear.Mat.Available = Gear.Mat.Owned;
	if (bLimited)
		for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J)
			if (Standard[J].Size != INDEX_NONE) --Gear.Mat.Available[Standard[J].Size];
	Motion.bCareerExposure = bLimited;
	Motion.GripDuration = bLimited ? 1.f + .14f * Career.Strength : 1.f;
	Motion.SetBoldness(bLimited ? 1.f + .2f * Career.Boldness : 1.f);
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

void FVanMenu::DrawBooks(float Dt)
{
	TravelTime = FMath::Clamp(TravelTime + Dt * (bBrowsing ? 2.45f : -3.2f), 0.f, 1.f);
	const float T = FMath::SmoothStep(0.f, 1.f, TravelTime);
	constexpr int32 Count = UE_ARRAY_COUNT(Books);
	for (int32 J = 0; J < Count; ++J)
		Books[J].Open = FMath::FInterpConstantTo(Books[J].Open, J == BookIndex ? 1.f : 0.f, Dt, 3.8f);
	for (int32 J = 0; J < Count; ++J)
	{
		FTopoBook& Book = Books[J];
		// An open cover needs an extra page on its left. Fan the other
		// volumes out on both sides, keeping the right page under the hand.
		double Before = 0., After = 0.;
		for (int32 K = 0; K < J; ++K) Before += Books[K].Open;
		for (int32 K = J + 1; K < Count; ++K) After += Books[K].Open;
		const double Spacing = 21. - 3. * (Before + Book.Open + After);
		const double Across = (J - .5 * (Count - 1)) * Spacing + 8. * Before + 6. * Book.Open - 13. * After;
		const FVector Offset(-.002 * Across * Across, Across, 0.);
		const FRotator Facing(-14., Across * .68 + 14. * Book.Open, 0.);
		const FTransform Display = FTransform(Facing, Offset, FVector(1. - .18 * (Before + After))) * Reading;
		FTransform Frame;
		Frame.Blend(Book.Home, Display, T);
		Book.Draw(Frame, true);
	}
}

TOptional<EPlayScene> FVanMenu::Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
	const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt, float Across)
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
	if (bShopping)
	{
		int32 Row = INDEX_NONE;
		bool bAction = false;
		for (int32 I : {0,1})
		{
			const bool Click = !bPressed[I] && Input[I].Trigger >= .56f;
			bPressed[I] = Input[I].Trigger >= (bPressed[I] ? .26f : .56f);
			if (!Input[I].bTracked) continue;
			const FVector P = Catalog.Pose.InverseTransformPosition(Motion.Origin + Input[I].Palm);
			if (P.X < -16. || P.X > 5. || FMath::Abs(P.Y) > 8.5) continue;
			const int32 N = CatalogPage::Target(250. + P.Y / FTopoBook::CmPerPixel,
				350. - P.Z / FTopoBook::CmPerPixel, Page>0 && Career.bActive);
			if (N == INDEX_NONE || (!Click && Row != INDEX_NONE)) continue;
			Row = N;
			bAction = Click || bAccept;
			if (Click) break;
		}
		if (bCancel || (bAction && Row == CatalogPage::Close))
		{
			bShopping = false;
			Catalog.Open = 0.f;
			Catalog.Draw(Catalog.Home, true);
			return {};
		}
		if (bAction)
		{
			if (Row == CatalogPage::Prev || Row == CatalogPage::Next)
			{
				const int32 Count = CatalogPage::Count();
				Page = (Page + (Row == CatalogPage::Next ? 1 : Count-1)) % Count;
				if (!Page) bReturns = false;
			}
			else if (Row == CatalogPage::Toggle) bReturns = !bReturns;
			else if (Career.bActive)
			{
				const int32 Item = CatalogPage::Item(Page, Row);
				if (Item != INDEX_NONE && (bReturns ? Career.ReturnPiece(Item-6,Standard) : Career.Buy(Item)))
				{
					Standard.LoopLimit = Career.Limit();
					Career.Save();
					if (Item<4) RefreshGuides();
				}
			}
		}
		if (bAction || Focus != Row)
		{
			Focus = Row;
			PrintCatalog();
		}
		return {};
	}
	const ETarget Last = Hover;
	const int32 Previous = BookIndex;
	Hover = ETarget::None;
	// Keep the last page open so the reader can lower their hand and
	// see the whole cliff. Selecting it still requires a hand in reach.
	bool bActivate = false;
	for (int32 I : {0, 1})
	{
		const auto& Sample = Input[I];
		if (!Sample.bTracked) continue;
		bool bClick = Sample.Trigger >= .56f && !bPressed[I];
		const bool bGrip = Sample.Squeeze >= .56f && !bGripped[I];
		bGripped[I] = Sample.Squeeze >= (bGripped[I] ? .26f : .56f);
		bPressed[I] = Sample.Trigger >= (bPressed[I] ? .26f : .56f);
		if (Gear.Hands[I].IsCarrying()) continue;
		const FVector Palm = Motion.Origin + Sample.Palm;
		const FVector Local = Site.InverseTransformPosition(Palm);
		ETarget Target = ETarget::None;
		int32 Index = INDEX_NONE;
		if (bReadingGuide)
		{
			const auto Choice = Guide.ChoiceAt(Palm);
			if (Choice == FTopoBook::EChoice::Yes) Target = ETarget::Yes;
			if (Choice == FTopoBook::EChoice::No) Target = ETarget::No;
		}
		else if (GuideTravel > 0.f) continue;
		else if (bBrowsing)
		{
			if (TravelTime < .96f) continue;
			// A palm can reach two covers near the spine. Prefer the
			// nearest page centre even when a neighbour is still moving.
			double Best = UE_DOUBLE_BIG_NUMBER;
			for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
			{
				const auto& Book = Books[J];
				if (!Book.InReach(Palm)) continue;
				const double Distance = FMath::Abs(Book.Pose.InverseTransformPosition(Palm).Y);
				if (Distance < Best)
				{
					Best = Distance;
					Index = J;
					Target = ETarget::Book;
				}
			}
			if (Index == ElCapBook && SavedBelay != INDEX_NONE)
			{
				const auto Choice = Books[Index].ChoiceAt(Palm);
				if (Choice == FTopoBook::EChoice::Yes) Target = ETarget::Continue;
				if (Choice == FTopoBook::EChoice::No) Target = ETarget::Start;
			}
		}
		else if (bCabin)
		{
			if (Career.bActive && FBox::BuildAABB({9.,84.,191.}, {39.,15.,14.}).IsInside(Local)) Target = ETarget::Board;
			else if (FBox::BuildAABB(Store + FVector(0.,0.,6.), {17.,20.,12.}).IsInside(Local)) Target = ETarget::Catalog;
			else if (FBox::BuildAABB(Kitchen + FVector(0., 0., 6.), {16., 20., 12.}).IsInside(Local))
				Target = ETarget::Tutorial;
			else if (FBox::BuildAABB(Shelf, {43., 30., 41.}).IsInside(Local)) Target = ETarget::Shelf;
			else if (HarnessReach.IsInside(Local))
				Target = ETarget::Harness;
		}
		else if (FBox::BuildAABB(Door, {64., 22., 97.}).IsInside(Local) && !Gear.Mat.Over(Palm)) Target = ETarget::Door;
		if (Target == ETarget::Board && bGrip) bClick = true;
		if (Target == ETarget::None || (Hover != ETarget::None && !bClick)) continue;
		Hover = Target;
		BookIndex = Index;
		bActivate = bClick || bAccept;
		if (bClick) break;
	}

	if (Last != Hover || BookIndex != Previous) bSaveFailed = false;
	if (Last != Hover && bReadingGuide)
		Guide.HighlightChoice(Hover == ETarget::Yes ? FTopoBook::EChoice::Yes :
			Hover == ETarget::No ? FTopoBook::EChoice::No : FTopoBook::EChoice::None);
	if (Last != Hover && bBrowsing && SavedBelay != INDEX_NONE)
		Books[ElCapBook].HighlightChoice(Hover == ETarget::Continue ? FTopoBook::EChoice::Yes :
			Hover == ETarget::Start ? FTopoBook::EChoice::No : FTopoBook::EChoice::None, SavedBelay);
	Harness.Highlight(Hover == ETarget::Harness ? FLinearColor(.25f, .17f, .055f, .13f) : FLinearColor::Transparent);
	if (Hover == ETarget::Catalog)
		Prompt.Show(TEXT("Gear catalog"), Site.TransformPosition(Store + FVector(0.,0.,25.)), Eye);
	else if (Hover == ETarget::Board)
		Prompt.Show(TEXT("Train strength or boldness"), Site.TransformPosition({9.,75.,166.}), Eye);
	else if (Hover == ETarget::Tutorial)
		Prompt.Show(TEXT("Open Climbing 101"), Site.TransformPosition(Kitchen + FVector(0., 0., 22.)), Eye);
	else if (Hover == ETarget::Shelf)
		Prompt.Show(TEXT("Pick your climbing destination"), Site.TransformPosition(Shelf + FVector(0., 20., 25.)), Eye);
	else if (Hover == ETarget::Harness)
		Prompt.Show(TEXT("Show your gear and build your standard rack"), Site.TransformPosition(Seat + FVector(-18., -17., 37.)), Eye);
	else if (Hover == ETarget::Door)
		Prompt.Show(bSaveFailed ? TEXT("Save failed. Select the door to retry.") : TEXT("Save rack and return to van"),
			Site.TransformPosition(Door + FVector(0., 13., 19.)), Eye);
	else Prompt.Hide();

	if (bCancel && bReadingGuide)
		bReadingGuide = false;
	else if (bCancel && bBrowsing)
	{
		bBrowsing = false;
		BookIndex = INDEX_NONE;
		Books[ElCapBook].HighlightChoice(FTopoBook::EChoice::None, SavedBelay);
	}
	else if (bActivate)
	{
		switch (Hover)
		{
		case ETarget::Board:
			return EPlayScene::Gym;
		case ETarget::Catalog:
		{
			bShopping = true;
			bReturns = false;
			Focus = INDEX_NONE;
			Page = 0;
			PrintCatalog();
			Catalog.Open = 1.f;
			const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
			const FVector Goal = Site.InverseTransformPosition(Eye + Yaw.RotateVector({49.,11.,-16.}));
			Catalog.Draw(FTransform(FRotator(-19., Yaw.Yaw, 0.),
				Site.TransformPosition(Goal.BoundToBox({-88., -54., 122.}, {58., 68., 191.})), FVector(1.45)), true);
			Prompt.Hide();
			break;
		}
		case ETarget::Tutorial:
		{
			bReadingGuide = true;
			Guide.HighlightChoice(FTopoBook::EChoice::None);
			const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
			const FVector Goal = Site.InverseTransformPosition(Eye + Yaw.RotateVector({49., 11., -16.}));
			GuideReading = FTransform(FRotator(-19., Yaw.Yaw, 0.),
				Site.TransformPosition(Goal.BoundToBox({-88., -54., 122.}, {58., 68., 191.})), Guide.Home.GetScale3D());
			Prompt.Hide();
			break;
		}
		case ETarget::No:
			bReadingGuide = false;
			break;
		case ETarget::Yes:
			ResumeBelay = INDEX_NONE;
			Destination = EClimbLevel::BirchTutorial;
			return EPlayScene::Crag;
		case ETarget::Shelf:
		{
			bBrowsing = true;
			const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
			// A reader standing right against the shelf needs the guides
			// between the spines and their eyes, not inside the cabinets.
			const FVector Goal = Site.InverseTransformPosition(Eye + Yaw.RotateVector({53., 0., -14.}));
			const FVector Clear = Goal.BoundToBox({-95., -54., 94.}, {66., 71., 194.});
			Reading = FTransform(Yaw, Site.TransformPosition(Clear));
			Prompt.Hide();
			break;
		}
		case ETarget::Continue:
		case ETarget::Start:
		case ETarget::Book:
			// The spine, margins and opening animation are never a
			// choice between starting over and continuing at height.
			if (Hover == ETarget::Book && BookIndex == ElCapBook && SavedBelay != INDEX_NONE) break;
			if (Career.bActive)
			{
				bool bOpen = false;
				for (const auto& R : ClimbRoutes::For(Destinations[BookIndex].Level))
					bOpen |= Career.Lock(R).IsEmpty();
				if (!bOpen) break;
			}
			ResumeBelay = Hover == ETarget::Continue ? SavedBelay : INDEX_NONE;
			Destination = Destinations[BookIndex].Level;
			return EPlayScene::Crag;
		case ETarget::Harness:
			return EPlayScene::Table;
		case ETarget::Door:
			if (SaveStandard(Gear.Loadout)) return EPlayScene::Cabin;
			break;
		default:
			break;
		}
	}
	if (bBrowsing || TravelTime > 0.f) DrawBooks(Dt);
	if (bReadingGuide || GuideTravel > 0.f)
	{
		GuideTravel = FMath::FInterpConstantTo(GuideTravel, bReadingGuide ? 1.f : 0.f, Dt, 1.8f);
		FTransform Frame;
		Frame.Blend(Guide.Home, GuideReading, FMath::SmoothStep(0.f, .77f, GuideTravel));
		Guide.Open = FMath::SmoothStep(.47f, 1.f, GuideTravel);
		Guide.Draw(Frame, true);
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
