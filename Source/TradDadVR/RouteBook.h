#pragma once

#include "ClimbMenu.h"
#include "VanMenu.h"

// The book rests beside the gear mat. An open spread belongs to one crag and
// keeps its own copy of the ticks and resume choices until it is put away.
struct FRouteBook
{
	struct FRow
	{
		int32 Route;
		int32 Belay = INDEX_NONE;
		FString Lock = {};
		FCareer::EResult Result = FCareer::EResult::None;
	};

	struct FSpread
	{
		EClimbLevel Level = EClimbLevel::Hallinden;
		TArray<FRow, TInlineAllocator<7>> Rows;
		int32 Selection = 0;
		int32 LessonRoute = INDEX_NONE;
		uint32 Completed = 0;
		bool bShelf = false;
		bool bReadOnly = false;
		bool bHighlight = true;
		FClimbControls Controls;
	};

	static int32 RowAt(const FVector2D& Page, int32 Count, int32 Last);
	static FTransform OnStand(const FTransform& Mat = Protection::FGearMat::Approach);
	void SetStand(const FTransform& Mat);
	FVector Home() const { return Book.Home.GetTranslation(); }
	bool NearStand(const FVector& Eye) const { return FVector::DistSquared2D(Eye, Home()) <= FMath::Square(240.); }
	const TCHAR* ApproachHint() const;
	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Print);
	void Show(EClimbLevel Level, int32 ActiveRoute, uint32 CompletedMask, bool bVR,
		int32 NoseBelay = INDEX_NONE, int32 FreeBelay = INDEX_NONE, const FCareer* Career = nullptr,
		const FTransform& Mat = Protection::FGearMat::Approach);
	void Hide();
	void WaitForRelease();
	bool IsOpen() const { return Book.IsOut(); }
	bool IsPointing(int32 I) const { return Hands[I].bPointing; }
	bool UsesOverlay() const { return bOverlay && Book.IsReady(); }
	// A choice returns a local index into ClimbRoutes::For. Resume then
	// distinguishes a saved belay from the same route's fresh start.
	int32 Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
		const FClimbInput (&Input)[2], bool bAvailable, bool bAccept, bool bBack,
		float Axis, float Dt, bool bShortcut = false);
	bool Resume() const { return bResume; }

private:
	friend class FRouteBookTest;
	friend class FRouteStartTest;
	friend class FRouteTravelTest;
	FTopoBook Book;
	Protection::FModel Stand;
	FSpread Spread;
	int32 InitialRow = 0;
	bool bResume = false, bPointerFocus = false, bOverlay = false;
	bool bAccepting = true, bCentered = false;
	FBookHand Hands[2];
	int32 Hover[2] = {INDEX_NONE, INDEX_NONE};

	void BuildStand(const FTransform& Mat);
	void PrintSpread();
};
