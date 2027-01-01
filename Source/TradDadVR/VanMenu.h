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
	{EClimbLevel::Hallinden, TEXT("Lindhallen"), TEXT("Mixed cracks"), 0xb54a29},
	{EClimbLevel::BirchSlab, TEXT("Birch Slab"), TEXT("Hand jams"), 0x16645a},
	{EClimbLevel::RavensEdge, TEXT("Raven's Edge"), TEXT("Hands and fists"), 0x304966},
	{EClimbLevel::ElCapitan, TEXT("Captain Rock"), TEXT("20 pitches"), 0x57374d},
	{EClimbLevel::Haller, TEXT("Håller"), TEXT("Steep granite"), 0x855026},
	{EClimbLevel::Greggered, TEXT("Groggyred"), TEXT("Nut placements"), 0x506829},
	{EClimbLevel::Josemity, TEXT("Josemity Classics"), TEXT("6 m roof"), 0x266079},
	{EClimbLevel::IndianCreek, TEXT("Indian Creek"), TEXT("Sandstone splitters"), 0x953824}
};

class SWidget;
class UTexture2D;
class UWidgetComponent;

// Physical button edges belong to the hand, even while a book is moving.
struct FBookHand
{
	FVector Palm = FVector::ZeroVector, Tip = FVector::ZeroVector;
	bool bTracked = false, bPull = false, bGrab = false;
	bool bPointing = false, bOnClose = false;
	double Depth = UE_DOUBLE_BIG_NUMBER;
	TOptional<FVector2D> Page, Notes;

	void Read(const FClimbInput& Sample, const FVector& Origin, bool bLeft, bool bFree = true);
	bool Clicked() const { return bPull || bGrab; }

private:
	bool bTriggerDown = true, bGripDown = true;
};

struct FTopoBook
{
	enum class EChoice { None, Yes, No, Visit, Locked };
	static constexpr int32 Tutorial = INDEX_NONE;
	static constexpr double CmPerPixel = 17. / 500.;
	static constexpr uint32 Gold = 0xffbb4a;
	inline static const FVector CloseCentre{-1.6, -8.5, -15.85};
	Protection::FModel Pages, Cover;
	TWeakObjectPtr<UWidgetComponent> Title, Topo, Notes, CloseButton;
	FTransform Home = FTransform::Identity;
	FTransform Pose = FTransform::Identity;
	float Open = 0.f;
	bool bReading = false;
	EChoice Highlighted = EChoice::None;
	int32 HighlightedRoute = INDEX_NONE;

	int32 PageIndex = Tutorial;
	void Initialize(AActor* Owner, UMaterialInterface* Surface);
	// Both the van and the guide at the crag use this binding. Each supplies its own print.
	void Bind(AActor* Owner, UMaterialInterface* Surface, const FTransform& Rest, uint32 Ink);
	static void Print(UWidgetComponent& Panel, const TSharedRef<SWidget>& Page);
	void PrintCover(const TSharedRef<SWidget>& Art);
	void HighlightCover(bool bHover);
	void Rest(bool bVisible);
	void Lift(const FTransform& Goal, const FVector& Eye, const FTransform& From);
	void Animate(float Dt, bool bFromShelf = false);
	bool IsOut() const { return bReading || Travel > 0.f; }
	bool IsReady() const { return bReading && Travel >= 1.f; }
	bool InReach(const FVector& Palm) const;
	void Aim(FBookHand (&Hands)[2], const FVector& Eye, float Dt);
	void HighlightClose(bool bHover);
	EChoice ChoiceAt(const FVector2D& Page) const;
	void HighlightChoice(EChoice Choice, int32 Belay = INDEX_NONE);

private:
	void Draw(const FTransform& Frame, bool bVisible);
	TWeakPtr<SWidget> CoverOutline;
	FTransform LiftFrom = FTransform::Identity, Reading = FTransform::Identity;
	FVector ReaderStart = FVector::ZeroVector;
	float Travel = 0.f, AwayTime = 0.f;
	bool bCloseHighlighted = false;
	int32 PrintedBelay = INDEX_NONE;
};

struct FClimbingTips : FTopoBook
{
	static constexpr int32 Count = 5;
	int32 Spread = 0;
	int32 Turn = 0;
	void BindTips(AActor* Owner, UMaterialInterface* Surface);
	int32 TurnAt(FVector2D Pixel) const;
	void Browse(int32 Direction, bool bActivate);

private:
	void PrintSpread(bool bBoth);
};

struct FVanMenu
{
	inline static const FTransform Site{FRotator(0., 180., 0.), FVector(-365., 0., 44.)};
	inline static const FVector Shelf{41., -72., 120.35};
	static constexpr int32 ElCapBook = 3;
	static_assert(Destinations[ElCapBook].Level == EClimbLevel::ElCapitan);
	inline static const FVector Kitchen{-25., -61., 92.58};
	inline static const FVector LowerShelf{32., -66.4, 94.4};
	inline static const FVector Seat{102., 49., 70.};
	inline static const FVector Door{9., 104., 87.};
	inline static const FBox DoorFace = FBox::BuildAABB(Door + FVector(0.,2.,0.), {64.,3.,97.});
	// Frame the guide beside the rack and the centre seam on arrival.
	inline static const FVector Approach{-405., 0., 0.};

	enum class ETarget { None, Catalog, Board, Bed, Harness, Door, Book, Tutorial, Tips, TurnPage, Yes, No, Visit, Route, Continue, Start, Product, Close };
	EPlayScene Scene = EPlayScene::Cabin;
	EClimbLevel Destination = Destinations[0].Level;
	// A shelf row selects a fresh start. The map and Continue keep their own arrivals.
	int32 ArrivalRoute = INDEX_NONE;
	int32 ResumeBelay = INDEX_NONE;
	int32 ElCapBelay() const { return SavedBelay; }
	void SetElCapBelay(int32 Belay);
	Protection::FLoadout Standard = Protection::FLoadout::Starter();
	Protection::FModel Van, Harness, Bulbs, Bed, SlidingDoor, ParkedVan;
	inline static const FBox Mattress{FVector(-226.,-92.,70.),FVector(-110.,92.,94.)};
	FConfirmDialog Quit;
	inline static const FBox Exterior{FVector(-236.,-105.,12.),FVector(236.,105.,264.)};
	FTransform Parking = FTransform::Identity;
	void Park(const AClimbingCrag& Wall);
	bool BlocksWalk(const FVector& Feet) const;
	FTopoBook Books[UE_ARRAY_COUNT(Destinations)];
	FTopoBook Guide, Catalog;
	FClimbingTips Tips;
	FCareer Career;
	TOptional<FSandboxSettings> Sandbox; // Unset for original practice saves and careers.
	inline static const FVector Store{-58., -61., 92.58};
	int32 Page = 0, Focus = INDEX_NONE;
	TWeakObjectPtr<UTexture2D> GearPrints;
	bool bReturns = false;
	FTrainingGym Gym;
	void PrintCatalog();
	void RefreshGuides();
	FClimberSave Slot{};
	void LoadClimber(FClimberSave Selected, const FCareer& Data);
	bool HasBookOut() const;
	bool CanOpenMenu() const { return Scene == EPlayScene::Cabin && !Quit.bOpen && !HasBookOut(); }
	bool IsPointing(int32 I) const { return Hands[I].bPointing; }
	void WaitForRelease();
	uint32 SandboxTicks[UE_ARRAY_COUNT(Destinations)] = {};
	FCampLabel Prompt;
	ETarget Hover = ETarget::None;

	FVanMenu();
	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath);
	void Enter(EPlayScene Next, FClimbMotion& Motion, Protection::FRack& Gear);
	void Walk(FClimbMotion& Motion, const FVector& Travel) const;
	TOptional<EPlayScene> Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
		const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt, float Across = 0.f,
		int32 AimHand = INDEX_NONE);
	void LoadStandard();
	bool SaveStandard(const Protection::FLoadout& Kit);

private:
	friend class FClimbMenuTest;
	int32 SavedBelay = INDEX_NONE;
	FString SaveSlot = TEXT("StandardRack");
	FBox HarnessReach = FBox::BuildAABB(Seat, {34.,33.,23.});
	bool bSaveFailed = false;
	FBookHand Hands[2];
	bool bSelecting = false;
	bool bClosing = false;

	void BuildParkedVan(AActor* Owner, UMaterialInterface* Surface);
	void BuildVan(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath);
	FTopoBook* CoverAt(const FVector& Palm);
	void OpenBook(FTopoBook& Book, const FVector& Eye, const FQuat& Look);
	void PrintGuide(FTopoBook& Book, int32 Highlight);
	void BrowseCatalog(int32 Row, bool bAction);
};
