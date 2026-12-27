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
	for (int32 I = 0; I < Protection::NutCount; ++I) Owned[I] = 1;
}

int32 FCareer::Pitch(const ClimbRoutes::FRoute& Route)
{
	double Rise = Route.Height();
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
	if (!bActive) return {};
	if (Pitch(Route) > Length()) return FString::Printf(TEXT("Longest pitch  %d m"), Pitch(Route));
	// Wider jams introduce cams before the long routes.
	int32 Required = IsElCap(Route.Level) ? 4 : IsBohusRoute(Route) ? 2 :
		(Route.Id == 9 || Route.Id == 11 || Route.Id == 12) ? 1 : 0;
	for (int32 I = Protection::NutCount; I < Owned.Num(); ++I) Required -= Owned[I];
	return Required > 0 ? FString::Printf(TEXT("Need %d more cam%s"), Required, Required == 1 ? TEXT("") : TEXT("s")) : FString();
}

// First six entries are upgrades. Trade in the previous tier at full value.
int32 FCareer::Price(int32 Item) const
{
	if (Item < 0) return 0;
	if (Item < 4) return FMath::Max(0, RopePrices[Item + 1] - RopePrices[Rope]);
	if (Item < 6) return FMath::Max(0, HarnessPrices[Item - 3] - HarnessPrices[Harness]);
	return !Owned.IsValidIndex(Item - 6) ? 0 : Item - 6 < Protection::NutCount ? 12 : 36;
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
bool FCareer::CanReturn(int32 Size, const Protection::FLoadout& Rack) const
{
	if (!bActive || !Owned.IsValidIndex(Size) || Owned[Size] <= int32(Size < Protection::NutCount)) return false;
	int32 Available = Owned[Size];
	for (int32 I = 0; I < Protection::FLoadout::Capacity; ++I)
		if (Rack[I].Size == Size) --Available;
	return Available > 0;
}

bool FCareer::ReturnPiece(int32 Size, const Protection::FLoadout& Rack)
{
	if (!CanReturn(Size, Rack)) return false;
	Cash += Price(Size + 6);
	--Owned[Size];
	bDirty = true;
	return true;
}

bool FCareer::Train(bool bPower)
{
	int32& Level = bPower ? Strength : Boldness;
	if (!bActive || Level >= MaxLevel || XP < Cost(Level)) return false;
	XP -= Cost(Level++);
	bDirty = true;
	return true;
}

int32 FCareer::Award(const ClimbRoutes::FRoute& Route, EResult Result)
{
	auto& Previous = Best[Route.Id];
	if (!bActive || Result <= Previous) return 0;
	const int32 Base = IsElCap(Route.Level) ? 240 : IsBohusRoute(Route) ? 100 :
		Route.Level == EClimbLevel::BirchSlab ? 30 : 50;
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
	Ar << Sequence << bActive << Cash << XP << Rope << Harness << Strength << Boldness << Tried;
	Ar.Serialize(Best, sizeof(Best));
	for (auto& Count : Owned) Ar << Count;
	for (auto& Station : Belays) Ar << Station;
	for (auto& Fell : BelayFalls) Ar << Fell;
}

static FString CareerSlot(const FString& Prefix, int32 Serial)
{
	return Prefix + (Serial % 2 ? TEXT("A") : TEXT("B"));
}

int32 FCareer::EarnedXP() const
{
	// Training is the only XP sink. Include spent points on old saves too.
	int32 Total = XP;
	for (int32 Level : {Strength, Boldness})
		for (int32 I = 0; I < Level; ++I) Total += Cost(I);
	return Total;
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
			&& Candidate.Boldness >= 0 && Candidate.Boldness <= MaxLevel && Candidate.Rope >= 0
			&& Candidate.Rope < UE_ARRAY_COUNT(Ropes) && Candidate.Harness >= 0
			&& Candidate.Harness < UE_ARRAY_COUNT(HarnessPrices)) *this = Candidate;
	}
	return Sequence > 0;
}
