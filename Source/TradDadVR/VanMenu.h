#pragma once

#include "SaveMenu.h"
#include "TrainingGym.h"

enum class EPlayScene : uint8 { Cabin, Table, Crag, Gym };

struct FDestination
{
	EClimbLevel Level;
	const TCHAR* Name;
	const TCHAR* Style;
	uint32 Ink;
};

inline constexpr FDestination Destinations[] = {
	{EClimbLevel::Hallinden, TEXT("Hallinden"), TEXT("Mixed cracks"), 0xb54a29},
	{EClimbLevel::BirchSlab, TEXT("Birch Slab"), TEXT("Hand jams"), 0x16645a},
	{EClimbLevel::RavensEdge, TEXT("Raven's Edge"), TEXT("Hands and fists"), 0x304966},
	{EClimbLevel::ElCapitan, TEXT("El Capitan"), TEXT("20 pitches"), 0x57374d}
};

class SWidget;
class UTexture2D;
class UWidgetComponent;

struct FTopoBook
{
	enum class EChoice { None, Yes, No };
	static constexpr int32 Tutorial = INDEX_NONE;
	static constexpr double CmPerPixel = 17. / 500.;
	Protection::FModel Pages, Cover;
	TWeakObjectPtr<UWidgetComponent> Title, Topo, Notes;
	FTransform Home = FTransform::Identity;
	FTransform Pose = FTransform::Identity;
	float Open = 0.f;
	EChoice Highlighted = EChoice::None;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, int32 Index, const FVector& Shelf);
	// Both the van and the guide at the crag use this binding. Each supplies its own print.
	void Bind(AActor* Owner, UMaterialInterface* Surface, const FTransform& Rest, uint32 Ink);
	static void Print(UWidgetComponent& Panel, const TSharedRef<SWidget>& Page);
	void Draw(const FTransform& Frame, bool bVisible);
	bool InReach(const FVector& Palm) const;
	EChoice ChoiceAt(const FVector& Palm) const;
	void HighlightChoice(EChoice Choice, int32 Belay = INDEX_NONE);

private:
	int32 PageIndex = Tutorial;
	int32 PrintedBelay = INDEX_NONE;
};

struct FVanMenu
{
	inline static const FTransform Site{FRotator(0., 180., 0.), FVector(-365., 0., 44.)};
	inline static const FVector Shelf{41., -76., 133.};
	inline static const FVector Kitchen{-25., -61., 92.58};
	inline static const FVector Seat{102., 49., 70.};
	inline static const FVector Door{9., 104., 87.};
	// Frame the guide beside the rack and the centre seam on arrival.
	inline static const FVector Approach{-405., 0., 0.};

	enum class ETarget { None, Catalog, Board, Shelf, Harness, Door, Book, Tutorial, Yes, No, Continue, Start };
	EPlayScene Scene = EPlayScene::Cabin;
	EClimbLevel Destination = Destinations[0].Level;
	// A new climb starts at the approach unless the reader chose a belay.
	int32 ResumeBelay = INDEX_NONE;
	int32 ElCapBelay() const { return SavedBelay; }
	void SetElCapBelay(int32 Belay);
	Protection::FLoadout Standard = Protection::FLoadout::Starter();
	Protection::FModel Van, Harness, Bulbs;
	FTopoBook Books[UE_ARRAY_COUNT(Destinations)];
	FTopoBook Guide, Catalog;
	FCareer Career;
	inline static const FVector Store{-58., -61., 92.58};
	int32 Page = 0, Focus = INDEX_NONE;
	TWeakObjectPtr<UTexture2D> GearPrints;
	bool bShopping = false, bReturns = false;
	FTrainingGym Gym;
	void PrintCatalog();
	void RefreshGuides();
	FClimberSave Slot{};
	void LoadClimber(FClimberSave Selected, const FCareer& Data);
	bool CanOpenMenu() const { return Scene == EPlayScene::Cabin && !bBrowsing && !bReadingGuide && !bShopping && TravelTime == 0.f && GuideTravel == 0.f; }
	uint32 SandboxTicks[UE_ARRAY_COUNT(Destinations)] = {};
	FCampLabel Prompt;
	ETarget Hover = ETarget::None;
	int32 BookIndex = INDEX_NONE;
	bool bBrowsing = false;
	bool bReadingGuide = false;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath);
	void Enter(EPlayScene Next, FClimbMotion& Motion, Protection::FRack& Gear);
	void Walk(FClimbMotion& Motion, const FVector& Travel) const;
	TOptional<EPlayScene> Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
		const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt, float Across = 0.f);
	void LoadStandard();
	bool SaveStandard(const Protection::FLoadout& Kit);

private:
	friend class FClimbMenuTest;
	int32 SavedBelay = INDEX_NONE;
	FString SaveSlot = TEXT("StandardRack");
	FBox HarnessReach = FBox::BuildAABB(Seat, {34.,33.,23.});
	bool bSaveFailed = false;
	float TravelTime = 0.f;
	float GuideTravel = 0.f;
	FTransform GuideReading = FTransform::Identity;
	FTransform Reading = FTransform::Identity;
	bool bPressed[2] = {}, bGripped[2] = {};
	bool bSelecting = false;
	bool bClosing = false;

	void BuildVan(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath);
	void DrawBooks(float Dt);
};
