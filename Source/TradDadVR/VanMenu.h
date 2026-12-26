#pragma once

#include "ProtectionRack.h"

enum class EPlayScene : uint8 { Cabin, Table, Crag };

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
	{EClimbLevel::RavensEdge, TEXT("Raven's Edge"), TEXT("Hands and fists"), 0x304966}
};

class UWidgetComponent;

struct FTopoBook
{
	Protection::FModel Pages, Cover;
	TWeakObjectPtr<UWidgetComponent> Title, Topo, Notes;
	FTransform Home = FTransform::Identity;
	FTransform Pose = FTransform::Identity;
	float Open = 0.f;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, int32 Index, const FVector& Shelf);
	void Draw(const FTransform& Frame, bool bVisible);
	bool InReach(const FVector& Palm) const;
};

struct FVanMenu
{
	inline static const FTransform Site{FRotator(0., 180., 0.), FVector(-365., 0., 44.)};
	inline static const FVector Shelf{41., -76., 133.};
	inline static const FVector Seat{102., 49., 70.};
	inline static const FVector Door{9., 104., 87.};
	inline static const FVector Approach{-295., 0., 0.};

	enum class ETarget { None, Shelf, Harness, Door, Book };
	EPlayScene Scene = EPlayScene::Cabin;
	EClimbLevel Destination = Destinations[0].Level;
	Protection::FLoadout Standard = Protection::FLoadout::Starter();
	Protection::FModel Van, Harness, Steam, Bulbs;
	FTopoBook Books[UE_ARRAY_COUNT(Destinations)];
	FCampLabel Prompt;
	ETarget Hover = ETarget::None;
	int32 BookIndex = INDEX_NONE;
	bool bBrowsing = false;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Mist);
	void Enter(EPlayScene Next, FClimbMotion& Motion, Protection::FRack& Gear);
	void Walk(FClimbMotion& Motion, const FVector& Travel) const;
	TOptional<EPlayScene> Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
		const FClimbInput (&Input)[2], const Protection::FRack& Gear, bool bSelect, bool bBack, float Dt);
	void LoadStandard();
	bool SaveStandard(const Protection::FLoadout& Kit);

private:
	friend class FClimbMenuTest;
	FString SaveSlot = TEXT("StandardRack");
	bool bSaveFailed = false;
	float Time = 0.f;
	float TravelTime = 0.f;
	FTransform Reading = FTransform::Identity;
	bool bPressed[2] = {};
	bool bSelecting = false;
	bool bClosing = false;

	void BuildVan(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Mist);
	void DrawBooks(float Dt);
};
