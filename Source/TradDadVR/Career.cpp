#include "Career.h"
#include "ElCap.h"
#include "ClimbLedges.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/Crc.h"

FCareer::FCareer()
{
	Owned.SetNumZeroed(Protection::Catalogue().Num());
	LegacyOwned.SetNumZeroed(Owned.Num());
	for (int32 I = 0; I < Protection::NutCount; ++I) Owned[I] = 1;
}

int32 FCareer::Pitch(const ClimbRoutes::FRoute& Route)
{
	double Rise = Route.Length();
	if (IsElCap(Route.Level))
	{
		Rise = 0.;
		for (int32 I = 0; I < ElCap::PitchCount; ++I)
			Rise = FMath::Max(Rise, double(ElCap::Top(I) - ElCap::Bottom(I)));
	}
	else if (Route.Level == EClimbLevel::Hallinden && Route.Seam == 4)
	{
		double Start = 0.;
		Rise = 0.;
		for (double Station : ClimbLedges::Heights)
		{
			Rise = FMath::Max(Rise, Station - Start);
			Start = Station;
		}
		Rise = FMath::Max(Rise, Route.Height() - Start);
	}
	else if (Route.HasMiddleBelay())
	{
		const double First = Route.FirstPitch();
		Rise = FMath::Max(First, Rise - First);
	}
	return FMath::CeilToInt(Rise / 100.);
}

static bool IsBohusRoute(const ClimbRoutes::FRoute& Route)
{
	return Route.Level == EClimbLevel::Hallinden || Route.Level == EClimbLevel::Haller;
}

FString FCareer::Lock(const ClimbRoutes::FRoute& Route) const
{
	if (!bActive || Route.Level == EClimbLevel::BirchTutorial) return {};
	if (Pitch(Route) > Length()) return FString::Printf(TEXT("Longest pitch  %d m"), Pitch(Route));
	// Wider jams introduce cams before the long routes.
	int32 Required = IsElCap(Route.Level) ? 4 : (IsBohusRoute(Route) || Route.Level == EClimbLevel::Josemity) ? 2 :
		(Route.Id == 9 || Route.Id == 11 || Route.Id == 12) ? 1 : 0;
	for (int32 I = Protection::NutCount; I < Owned.Num(); ++I) Required -= Owned[I];
	return Required > 0 ? FString::Printf(TEXT("Need %d more cam%s"), Required, Required == 1 ? TEXT("") : TEXT("s")) : FString();
}

// First six entries are upgrades. Trade in the previous tier at full value.
int32 FCareer::Price(int32 Item) const
{
	if (Item < 0) return 0;
	auto Scale = [this](int32 Amount) { return FMath::DivideAndRoundNearest(Amount * Difficulty.Prices, 100); };
	if (Item < 4) return FMath::Max(0, Scale(RopePrices[Item + 1]) - Scale(RopePrices[Rope]));
	if (Item < 6) return FMath::Max(0, Scale(HarnessPrices[Item - 3]) - Scale(HarnessPrices[Harness]));

	// Spread each price range evenly by width rank. The two smallest cams
	// have the highest saved IDs, so catalogue order would invert their prices.
	const auto Sizes = Protection::Catalogue();
	if (!Sizes.IsValidIndex(Item - 6)) return 0;
	const auto& Size = Sizes[Item - 6];
	int32 Rank = 0, Count = 0;
	for (const auto& Other : Sizes)
	{
		if (Other.bCam != Size.bCam) continue;
		++Count;
		if (Other.Width < Size.Width) ++Rank;
	}
	const int32 Low = Size.bCam ? 80 : 20, High = Size.bCam ? 120 : 30;
	return Scale(Low + FMath::DivideAndRoundNearest((High - Low) * Rank, FMath::Max(1, Count - 1)));
}

bool FCareer::Buy(int32 Item)
{
	const int32 Amount = Price(Item);
	if (!bActive || Amount <= 0 || Cash < Amount) return false;
	Cash -= Amount;
	if (Item < 4) Rope = Item + 1;
	else if (Item < 6) Harness = Item - 3;
	else ++Owned[Item - 6];
	bDirty = true;
	return true;
}

// With finite route payouts a shopping mistake must not strand the player.
int32 FCareer::Refund(int32 Size, const Protection::FLoadout& Rack) const
{
	if (!bActive || !Owned.IsValidIndex(Size) || Owned[Size] <= int32(Size < Protection::NutCount)) return 0;
	int32 Available = Owned[Size];
	for (int32 I = 0; I < Protection::FLoadout::Capacity; ++I)
		if (Rack[I].Size == Size) --Available;
	if (Available <= 0) return 0;
	// Return newer duplicates first. Older gear keeps its original refund.
	if (Owned[Size] <= LegacyOwned[Size]) return Size < Protection::NutCount ? 12 : 36;
	return Price(Size + 6);
}

bool FCareer::ReturnPiece(int32 Size, const Protection::FLoadout& Rack)
{
	const int32 Amount = Refund(Size, Rack);
	if (!Amount) return false;
	Cash += Amount;
	--Owned[Size];
	LegacyOwned[Size] = FMath::Min(LegacyOwned[Size], Owned[Size]);
	bDirty = true;
	return true;
}

bool FCareer::Train(ESkill Skill)
{
	int32& Level = Skill == ESkill::Strength ? Strength : Skill == ESkill::Boldness ? Boldness : Technique;
	if (!bActive || Level >= MaxLevel) return false;
	const int32 Amount = Cost(Level);
	if (XP < Amount) return false;
	XP -= Amount;
	SpentXP += Amount;
	++Level;
	bDirty = true;
	return true;
}

int32 FCareer::Award(const ClimbRoutes::FRoute& Route, EResult Result)
{
	if (Route.Level == EClimbLevel::BirchTutorial) return 0;
	auto& Previous = Best[Route.Id];
	if (!bActive || Result <= Previous) return 0;
	const int32 Base = IsElCap(Route.Level) ? 240 : (IsBohusRoute(Route) || Route.Level == EClimbLevel::Josemity) ? 100 :
		(Route.Level == EClimbLevel::BirchSlab || Route.Level == EClimbLevel::Greggered) ? 30 : 50;
	auto Value = [Base](EResult Style)
	{
		return Style == EResult::None ? 0 : Base * (1 + int32(Style)) / 2;
	};
	const int32 Paid = Value(Result) - Value(Previous);
	Previous = Result;
	Cash += Paid;
	bDirty = true;
	return Paid;
}

void FCareer::Serialize(FArchive& Ar)
{
	// Keep every original field at its previous byte offset. The extra
	// attempts and results follow all previously released layouts.
	constexpr int32 FirstBlock = 32;
	uint32 Low = uint32(Tried);
	Ar << Sequence << bActive << Cash << XP << Rope << Harness << Strength << Boldness << Low;
	Ar.Serialize(Best, FirstBlock * sizeof(EResult));
	if (Ar.IsLoading()) Tried = Low;
	for (auto& Count : Owned) Ar << Count;
	for (auto& Station : Belays) Ar << Station;
	for (auto& Fell : BelayFalls) Ar << Fell;
	// Before size-based pricing, only the CRC followed the belay flags.
	if (Ar.IsLoading() && Ar.TotalSize() - Ar.Tell() == sizeof(uint32))
	{
		LegacyOwned = Owned;
		for (int32 Level : {Strength, Boldness})
			for (int32 I = 0; I < Level && I < MaxLevel; ++I) SpentXP += 90 + I * 75;
		return;
	}
	Ar << SpentXP;
	for (auto& Count : LegacyOwned) Ar << Count;
	// Both older layouts end with a checksum. The starting Technique
	// level is free and does not change the player's earned XP.
	if (Ar.IsSaving() || Ar.TotalSize() - Ar.Tell() > int64(sizeof(uint32))) Ar << Technique;
	// All previous formats inherit Sport Climber, including the first
	// Technique saves which have only their checksum after the level.
	if (Ar.IsSaving() || Ar.TotalSize() - Ar.Tell() > int64(sizeof(uint32))) Ar << Difficulty;
	if (Ar.IsSaving() || Ar.TotalSize() - Ar.Tell() > int64(sizeof(uint32)))
	{
		uint32 High = uint32(Tried >> FirstBlock);
		Ar << High;
		Ar.Serialize(Best + FirstBlock, (ClimbRoutes::RouteCapacity - FirstBlock) * sizeof(EResult));
		if (Ar.IsLoading()) Tried |= uint64(High) << FirstBlock;
	}
}

static FString CareerSlot(const FString& Prefix, int32 Serial)
{
	return Prefix + (Serial % 2 ? TEXT("A") : TEXT("B"));
}

bool FCareer::Save()
{
	if (!bDirty) return true;
	++Sequence;
	TArray<uint8> Data, Check;
	FMemoryWriter Writer(Data);
	Serialize(Writer);
	uint32 CRC = FCrc::MemCrc32(Data.GetData(), Data.Num());
	Writer << CRC;
	const FString Slot = CareerSlot(Prefix, Sequence);
	if (!UGameplayStatics::SaveDataToSlot(Data, Slot, 0) ||
		!UGameplayStatics::LoadDataFromSlot(Check, Slot, 0) || Data != Check)
	{
		--Sequence;
		return false;
	}
	bDirty = false;
	return true;
}

bool FCareer::Load(const FString& Slot)
{
	*this = FCareer();
	Prefix = Slot;
	for (int32 I : {0, 1})
	{
		TArray<uint8> Data;
		if (!UGameplayStatics::LoadDataFromSlot(Data, CareerSlot(Prefix, I), 0) || Data.Num() < 4) continue;
		FCareer Candidate;
		Candidate.Prefix = Slot;
		FMemoryReader Reader(Data);
		Candidate.Serialize(Reader);
		uint32 CRC = 0;
		Reader << CRC;
		if (!Reader.IsError() && Reader.AtEnd() && CRC == FCrc::MemCrc32(Data.GetData(), Data.Num() - 4)
			&& Candidate.Sequence > Sequence && Candidate.Strength >= 0 && Candidate.Strength <= MaxLevel
			&& Candidate.Technique >= 1 && Candidate.Technique <= MaxLevel && Candidate.Difficulty.Valid()
			&& Candidate.Boldness >= 0 && Candidate.Boldness <= MaxLevel && Candidate.Rope >= 0
			&& Candidate.Rope < UE_ARRAY_COUNT(Ropes) && Candidate.Harness >= 0
			&& Candidate.Harness < UE_ARRAY_COUNT(HarnessPrices)) *this = Candidate;
	}
	return Sequence > 0;
}
