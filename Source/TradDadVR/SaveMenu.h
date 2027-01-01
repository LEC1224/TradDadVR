#pragma once

#include "Career.h"

class UWidgetComponent;

// Each new game gets a permanent identifier, independent of list order.
// An empty ID addresses the original unprefixed files in that mode.
struct FClimberSave
{
	bool bCareer = false;
	FString Id;

	static FClimberSave Create(bool bCareer);
	FString CareerName() const { return Name(TEXT("Career1")); }
	FString RackName() const { return Name(bCareer ? TEXT("CareerRack") : TEXT("StandardRack")); }
	FString Name(const FString& Base) const { return Id.IsEmpty() ? Base : Id + TEXT("_") + Base; }
	FString Label() const;
	bool DeleteFiles() const;
	bool operator==(const FClimberSave&) const = default;
};

struct FConfirmDialog
{
	enum class EResult { Waiting, Cancel, Accept };
	FString Title, Detail, Action;
	int32 Focus = 0;
	bool bOpen = false;

	void Open(FString Question, FString Info, FString Button);
	EResult Update(float Across, bool bSelect, bool bBack, const FVector2D* Point);
	void Draw(UWidgetComponent& Panel, bool bVR) const;

private:
	bool bDown = true, bCentered = false;
};

struct FSaveSetup
{
	enum class EPage { Saves, Configure, Custom };
	EPage Page = EPage::Saves;
	bool bCareer = true;
	using EMode = FClimbDifficulty::EMode;
	EMode Difficulty = EMode::SportClimber;
	// Keep the two drafts independent while comparing modes and presets.
	FClimbDifficulty CustomCareer = FClimbDifficulty::Preset(EMode::Custom);
	FSandboxSettings CustomSandbox = FSandboxSettings::Preset(EMode::Custom);
	FClimbDifficulty CareerRules() const
	{
		return Difficulty == EMode::Custom ? CustomCareer : FClimbDifficulty::Preset(Difficulty);
	}
	FSandboxSettings SandboxRules() const
	{
		return Difficulty == EMode::Custom ? CustomSandbox : FSandboxSettings::Preset(Difficulty);
	}
	int32 Focus = 0, Drag = INDEX_NONE;
	bool bCentered = false;
	bool Update(float Across, float Vertical, bool bAccept, bool bCancel, const FVector2D* Point,
		bool bHeld, bool& Changed);
};

struct FSaveMenu
{
	static constexpr int32 VisibleRows = 5;
	static constexpr int32 Previous = -2, Next = -3;
	// Negative targets keep destructive actions distinct from load and create.
	static constexpr int32 Trash(int32 Index) { return -4 - Index; }
	static constexpr int32 TrashX = 1136;
	int32 PointAt(FVector2D Pixel) const;
	FConfirmDialog Confirm;
	FSaveSetup Setup;
	struct FEntry
	{
		FClimberSave Game;
		FClimbDifficulty::EMode Mode = FClimbDifficulty::EMode::SportClimber;
		int32 Climbs = 0, Earned = 0, Strength = 0, Boldness = 0, Technique = 1, Cash = 0;
		bool bUnreadable = false;
		bool bClassic = false;
	};
	TArray<FEntry> Entries;
	TOptional<FClimberSave> Current;
	// Zero opens New save. Existing saves are one-based.
	int32 Selection = 0, First = 0;
	bool bOpen = false, bChanged = false;
	FString Error;
	// Level the row baselines while keeping the panel perpendicular to the sightline.
	static FTransform PanelPose(const FVector& Eye, const FQuat& View);
	void Open();
	void Discover(const TArray<FString>& Files);
	bool Update(float Across, float Vertical, bool bSelect, bool bBack, const FVector2D* Point = nullptr,
		bool bDelete = false, bool bHeld = false);
	void Draw(UWidgetComponent& Panel, bool bVR) const;

private:
	bool bSelected = true, bClosing = true, bCentered = false;
	FClimberSave PendingDelete;
	void AskDelete(int32 Index);
	void DeleteConfirmed();
};
