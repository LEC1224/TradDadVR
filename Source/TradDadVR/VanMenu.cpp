#include "VanMenu.h"

#include "CampMesh.h"
#include "Kismet/GameplayStatics.h"

void FVanMenu::LoadStandard()
{
	// Version followed by (catalogue ID, hip) pairs. No placement state,
	// transient hand IDs or clips belong in a new simulation.
	TArray<uint8> Data;
	if (!UGameplayStatics::LoadDataFromSlot(Data, SaveSlot, 0) || Data.IsEmpty() || Data[0] != 1 ||
		Data.Num() % 2 != 1 || Data.Num() > 1 + 2 * Protection::FLoadout::Capacity) return;
	Protection::FLoadout Kit;
	for (int32 J = 1; J < Data.Num(); J += 2)
		if (Kit.Add(Data[J], Data[J + 1]) == INDEX_NONE) return;
	Standard = Kit;
}

bool FVanMenu::SaveStandard(const Protection::FLoadout& Kit)
{
	TArray<uint8> Data{1};
	for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J)
	{
		if (Kit[J].Size == INDEX_NONE) continue;
		Data.Add(uint8(Kit[J].Size));
		Data.Add(uint8(Kit[J].Side));
	}
	bSaveFailed = !UGameplayStatics::SaveDataToSlot(Data, SaveSlot, 0);
	if (!bSaveFailed) Standard = Kit;
	return !bSaveFailed;
}

void FVanMenu::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath)
{
	LoadStandard();
	BuildVan(Owner, Surface, Trim, Sheath);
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
	const bool bVan = Scene != EPlayScene::Crag;
	const bool bInside = Scene == EPlayScene::Cabin;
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
	if (Gear.Belt.Mesh.IsValid()) Gear.Belt.Mesh->SetVisibility(!bInside);
	for (auto& Model : Gear.Models) Model.Mesh->SetVisibility(false);
	if (bInside) Gear.Mat.Hide();
	else if (bVan) Gear.Mat.Place(FTransform(FVector(64., 197., 45.)) * Site, true);
	else Gear.Mat.Place(Protection::FGearMat::Approach);
	if (bVan)
	{
		Motion.Origin = Site.TransformPosition(bInside ? FVector(-64., 0., 0.) : FVector(4., 197., -44.));
		Motion.BodyRotation = Site.GetRotation();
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
	for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
	{
		FTopoBook& Book = Books[J];
		Book.Open = FMath::FInterpConstantTo(Book.Open, J == BookIndex ? 1.f : 0.f, Dt, 3.8f);
		// The cover pivots towards the reader. Slide the books on its
		// left along the arc to make room for the opened board.
		double Shift = 0.;
		for (int32 K = J + 1; K < UE_ARRAY_COUNT(Books); ++K) Shift += 8. * Books[K].Open;
		const double Across = (J - 1) * 25. - Shift + 6. * Book.Open;
		const FVector Offset(-.004 * Across * Across - 4. * Book.Open, Across, 0.);
		const FTransform Display = FTransform(FRotator(-14., Across * .59, 0.), Offset) * Reading;
		FTransform Frame;
		Frame.Blend(Book.Home, Display, T);
		Book.Draw(Frame, true);
	}
}

TOptional<EPlayScene> FVanMenu::Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
	const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt)
{
	const bool bCabin = Scene == EPlayScene::Cabin;

	const bool bAccept = bSelect && !bSelecting;
	const bool bCancel = bBack && !bClosing;
	bSelecting = bSelect;
	bClosing = bBack;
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
		const bool bClick = Sample.Trigger >= .56f && !bPressed[I];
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
			if (TravelTime >= .96f)
				for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
					if (Books[J].InReach(Palm)) { Target = ETarget::Book; Index = J; break; }
		}
		else if (bCabin)
		{
			if (FBox::BuildAABB(Kitchen + FVector(0., 0., 6.), {16., 20., 12.}).IsInside(Local))
				Target = ETarget::Tutorial;
			else if (FBox::BuildAABB(Shelf, {43., 30., 41.}).IsInside(Local)) Target = ETarget::Shelf;
			else if (HarnessReach.IsInside(Local))
				Target = ETarget::Harness;
		}
		else if (FBox::BuildAABB(Door, {64., 22., 97.}).IsInside(Local) && !Gear.Mat.Over(Palm)) Target = ETarget::Door;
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
	Harness.Highlight(Hover == ETarget::Harness ? FLinearColor(.25f, .17f, .055f, .13f) : FLinearColor::Transparent);
	if (Hover == ETarget::Tutorial)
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
	}
	else if (bActivate)
	{
		switch (Hover)
		{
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
			Destination = EClimbLevel::BirchTutorial;
			return EPlayScene::Crag;
		case ETarget::Shelf:
		{
			bBrowsing = true;
			const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
			// A reader standing right against the shelf needs the guides
			// between the spines and their eyes, not inside the cabinets.
			const FVector Goal = Site.InverseTransformPosition(Eye + Yaw.RotateVector({49., 0., -14.}));
			const FVector Clear = Goal.BoundToBox({-95., -54., 94.}, {66., 71., 194.});
			Reading = FTransform(Yaw, Site.TransformPosition(Clear));
			Prompt.Hide();
			break;
		}
		case ETarget::Book:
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
