#pragma once
#include "ClimbRoutes.h"
#include "ClimbDifficulty.h"
#include "ProtectionRack.h"

struct FCareer
{
	enum class EResult : uint8 { None, Go, Redpoint, Onsight };
	enum class ESkill : uint8 { Strength, Boldness, Technique };
	static constexpr int32 MaxLevel = 5;
	static constexpr int32 Ropes[] = {20, 30, 40, 60, 80};
	static constexpr int32 RopePrices[] = {0, 60, 150, 300, 450};
	static constexpr int32 HarnessPrices[] = {0, 120, 600};
	bool bActive = false;
	FClimbDifficulty Difficulty;
	int32 Cash = 0, XP = 0, Rope = 0, Harness = 0, Strength = 0, Boldness = 0;
	int32 Technique = 1;
	uint64 Tried = 0;
	EResult Best[ClimbRoutes::RouteCapacity] = {};
	TArray<int32> Owned;
	bool BelayFalls[2] = {};
	int32 Belays[2] = {INDEX_NONE, INDEX_NONE};

	FCareer();
	int32 Limit() const { return bActive ? 5 + Harness * 4 : 13; }
	int32 Length() const { return bActive ? Ropes[Rope] : 80; }
	int32 Cost(int32 Level) const { return FMath::DivideAndRoundNearest((200 + Level * 150) * Difficulty.Training, 100); }
	static float GripDuration(int32 Level) { return 1.f + .14f * Level; }
	static float FearTolerance(int32 Level) { return 1.f + .2f * Level; }
	static int32 Pitch(const ClimbRoutes::FRoute& Route);
	FString Lock(const ClimbRoutes::FRoute& Route) const;
	int32 Price(int32 Item) const;
	bool Buy(int32 Item);
	int32 Refund(int32 Size, const Protection::FLoadout& Rack) const;
	bool ReturnPiece(int32 Size, const Protection::FLoadout& Rack);
	bool Train(ESkill Skill);
	int32 Award(const ClimbRoutes::FRoute& Route, EResult Result);
	int32 EarnedXP() const { return XP + SpentXP; }
	bool Save();
	bool Load(const FString& Slot);
	bool bDirty = false;

private:
	FString Prefix = TEXT("Career1");
	int32 Sequence = 0;
	int32 SpentXP = 0;
	TArray<int32> LegacyOwned;
	void Serialize(FArchive& Ar);
};

// Sandbox has a fixed climber and no economy. Only the protection settings
// and skill levels are stored alongside the standard rack.
struct FSandboxSettings
{
	FClimbDifficulty Gear;
	int32 Strength = 3, Boldness = 3, Technique = 3;

	static FSandboxSettings Preset(FClimbDifficulty::EMode Mode)
	{
		using M = FClimbDifficulty::EMode;
		FSandboxSettings S;
		S.Gear = FClimbDifficulty::Preset(Mode);
		S.Gear.bFatal = S.Gear.bHospital = false;
		S.Gear.Prices = S.Gear.Training = 100;
		S.Strength = S.Boldness = S.Technique = Mode == M::BoulderBro ? 5 : Mode == M::SportClimber ? 4 : 3;
		return S;
	}

	bool operator==(const FSandboxSettings&) const = default;
	bool Valid() const
	{
		using M = FClimbDifficulty::EMode;
		if (Gear.Mode > M::Custom) return false;
		if (Gear.Mode != M::Custom)
		{
			auto Expected = Preset(Gear.Mode);
			// Earlier Sandbox saves keep their original fixed levels across rack changes.
			if (Gear.Mode == M::SportClimber && Strength == 3) Expected.Strength = Expected.Boldness = Expected.Technique = 3;
			if (Gear.Mode == M::TradDad && Strength == 1) Expected.Strength = Expected.Boldness = Expected.Technique = 1;
			return *this == Expected;
		}
		return !Gear.bFatal && !Gear.bHospital && Gear.Valid() &&
			FMath::IsWithinInclusive(Strength, 0, FCareer::MaxLevel) &&
			FMath::IsWithinInclusive(Boldness, 0, FCareer::MaxLevel) &&
			FMath::IsWithinInclusive(Technique, 1, FCareer::MaxLevel);
	}

	static TOptional<FSandboxSettings> ReadRack(const FString& Slot);
};
