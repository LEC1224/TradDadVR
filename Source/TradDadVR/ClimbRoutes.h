#pragma once

#include "ClimbCrack.h"

namespace ClimbRoutes
{
inline constexpr int32 RouteCapacity = 64;

// The book, starting position and scoring all read the same physical seam.
// Id is a permanent bit in the player's logbook, independent of page order.
struct FRoute
{
	const TCHAR* Name;
	const TCHAR* Grade;
	const TCHAR* Style;
	EClimbLevel Level;
	int32 Seam;
	uint8 Id;
	int32 Partner = INDEX_NONE;

	uint64 Bit() const { return uint64(1) << Id; }
	FString Description() const { return FString::Printf(TEXT("%s   •   %s"), Grade, Style); }
	const FClimbCrack& Crack() const { return FClimbCrack::All(Level)[Seam]; }
	double Height() const { return Crack().Height - Crack().BaseZ; }
	double Length() const; // Guide distance including horizontal travel
	double SectionZ(const FVector& Point) const;
	FVector Point(double Z) const { return Crack().Point(Crack().BaseZ + Z); }
	// Each small route has at least two sections. Count from the toe, with
	// an exact break at the ledge on a two-pitch line. Captain Rock uses belays.
	int32 SectionCount() const;
	double SectionHeight(int32 Completed) const;
	int32 MiddleStation() const;
	bool HasMiddleBelay() const { return MiddleStation() != INDEX_NONE; }
	double MiddleHeight() const; // world Z, only on two-pitch lines
	double FirstPitch() const { return MiddleHeight() - Crack().BaseZ; }
	double OffsetFrom(const FVector& P) const;
	bool OnLine(const FVector& Hold) const;
	int32 FixedDraws(int32 Pitch = 0) const;
	// First Step and Double Take have low nut constrictions. Switchback
	// also has a fixed draw at the first constriction.
	bool IsBeginner() const
	{
		return Level == EClimbLevel::Greggered ||
			(Level == EClimbLevel::BirchSlab && (Seam == 0 || Seam == 2 || Seam == 5));
	}
	bool IsExpert() const;
};

TConstArrayView<FRoute> For(EClimbLevel Level);
const TCHAR* CragName(EClimbLevel Level);

struct FAttempt
{
	const FRoute* Line = nullptr;
	int32 Index = INDEX_NONE;
	int32 Belay = INDEX_NONE;
	bool bFinished = false;
	bool bComplete = false;

	void Start(EClimbLevel Level, int32 Choice, int32 Station = INDEX_NONE);
	void Catch(const FVector& Hold);
	bool Clip(int32 Station);
	bool Finish(const FVector& Landing);
	int32 SectionsClimbed() const { return Passed; }
	bool MissedSection(double Z) const { return !bFinished && Passed < Sections && Z >= NextHeight(); }
	// If a section was skipped, the player can still downclimb to it.
	double NextHeight() const;

private:
	int32 Sections = 0;
	int32 Passed = 0;
};

struct FLogbook
{
	void Load();
	uint32 Ticks(EClimbLevel Level) const;
	void Record(const FRoute& Route);
	void Flush();
	int32 Count() const { return FMath::CountBits64(Mask); }
	bool Pending() const { return bDirty; }

	FString Slot = TEXT("RouteTicks");

private:
	uint64 Mask = 0;
	bool bDirty = false;
};
}
