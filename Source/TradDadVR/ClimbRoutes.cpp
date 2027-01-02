#include "ClimbRoutes.h"

#include "ClimbBolts.h"
#include "ClimbLedges.h"
#include "ElCap.h"
#include "Haller.h"
#include "IndianCreek.h"
#include "Josemity.h"
#include "Kismet/GameplayStatics.h"
#include "VanMenu.h"

namespace ClimbRoutes
{
TConstArrayView<FRoute> For(EClimbLevel Level)
{
	// Main Wall in left-to-right order. The grades are guide references,
	// not estimates of difficulty with the game's hand model.
	using L = EClimbLevel;
	static constexpr FRoute MainWall[] = {
		{TEXT("Foxtrot Tutor"), TEXT("7a"), TEXT("Stepped crack"), L::Hallinden, 0, 0},
		{TEXT("Prize Master"), TEXT("6a+"), TEXT("2 pitches, 19 + 36 m"), L::Hallinden, 2, 1},
		{TEXT("Sideways to Hell"), TEXT("6b"), TEXT("Roof and ledges"), L::Hallinden, 4, 2},
		{TEXT("Tvåan"), TEXT("6b"), TEXT("Fists and offwidths"), L::Hallinden, 5, 3, 6},
		{TEXT("I Tredje Hand"), TEXT("5+"), TEXT("2 pitches, 20 + 35 m"), L::Hallinden, 7, 4}
	};
	// Game grades for the two fictional crags.
	static constexpr FRoute Birch[] = {
		{TEXT("First Step"), TEXT("4a"), TEXT("Short, wide pods"), L::BirchSlab, 0, 5},
		{TEXT("Switchback"), TEXT("5b"), TEXT("Narrow zigzag"), L::BirchSlab, 2, 6},
		{TEXT("Silver Birch"), TEXT("4b"), TEXT("Rightward hand crack"), L::BirchSlab, 4, 7},
		{TEXT("Double Take"), TEXT("4c"), TEXT("Stepped hand jams"), L::BirchSlab, 5, 8},
		{TEXT("Bell Mouth"), TEXT("5a"), TEXT("Flared fist jams"), L::BirchSlab, 7, 9}
	};
	// Reuse the printed names, grades and chalk cells. Each lesson has its
	// own physical line, independent of the corresponding logbook entry.
	static constexpr FRoute Lessons[] = {
		{Birch[0].Name, Birch[0].Grade, TEXT("Jugs and crimps"), L::BirchTutorial, 0, Birch[0].Id},
		{Birch[2].Name, Birch[2].Grade, TEXT("Hands, fists and fingers"), L::BirchTutorial, 4, Birch[2].Id},
		{Birch[3].Name, Birch[3].Grade, TEXT("Nut placements"), L::BirchTutorial, 5, Birch[3].Id},
		{Birch[4].Name, Birch[4].Grade, TEXT("Parallel cam slots"), L::BirchTutorial, 7, Birch[4].Id}
	};
	static constexpr FRoute Raven[] = {
		{TEXT("Split Feather"), TEXT("5b"), TEXT("Wide, winding crack"), L::RavensEdge, 0, 10},
		{TEXT("Updraft"), TEXT("5c"), TEXT("Face start to hands"), L::RavensEdge, 2, 11},
		{TEXT("Black Wing"), TEXT("6a+"), TEXT("Overhang and fist jams"), L::RavensEdge, 4, 12},
		{TEXT("Pinion"), TEXT("6a"), TEXT("Stepped constrictions"), L::RavensEdge, 5, 13},
		{TEXT("Needlepoint"), TEXT("6b"), TEXT("Thin seam and edges"), L::RavensEdge, 7, 14}
	};
	static constexpr FRoute Yosemite[] = {
		{TEXT("The Snout"), TEXT("5.14a"), TEXT("Traverse right under the Great Roof"), L::ElCapitan, 4, 15},
		{TEXT("Slow Rider"), TEXT("5.13a"), TEXT("Bolted slabs, offwidths and corners"), L::Freerider, 4, 16}
	};
	// Håller routes in left-to-right order across the three sectors.
	// Keep the earlier logbook bits intact, including both Captain Rock faces.
	static constexpr FRoute HallerWall[] = {
		{TEXT("Dinaret"), TEXT("7c+"), TEXT("Runout arête"), L::Haller, 0, 17},
		{TEXT("Right Lite"), TEXT("7c+"), TEXT("Low crux, runout"), L::Haller, 1, 18},
		{TEXT("Trampolin"), TEXT("6c+"), TEXT("Bulge to traverse"), L::Haller, 2, 19},
		{TEXT("Odin Line"), TEXT("6c+"), TEXT("Hand jam roof"), L::Haller, 4, 20},
		{TEXT("Online"), TEXT("7a"), TEXT("Slab to steep offwidth"), L::Haller, 5, 21},
		{TEXT("Alvedon"), TEXT("6a"), TEXT("Left-facing flake"), L::Haller, 6, 22},
		{TEXT("Canopy"), TEXT("7a"), TEXT("Slab to cracks"), L::Haller, 7, 23}
	};
	// Hyllan, in topo order. Adapt the short trad lines to a longer practice wall.
	static constexpr FRoute Hyllan[] = {
		{TEXT("Pepparkaksbruset"), TEXT("4"), TEXT("Jugs and nut slots"), L::Greggered, 0, 24},
		{TEXT("Fina Ankungen"), TEXT("5"), TEXT("Left-leaning edges"), L::Greggered, 2, 25},
		{TEXT("Farmor"), TEXT("4+"), TEXT("Slab and flakes"), L::Greggered, 4, 26},
		{TEXT("Hänsel"), TEXT("5"), TEXT("Stepped corner"), L::Greggered, 5, 27},
		{TEXT("Två små grisar"), TEXT("5"), TEXT("Three horizontal breaks"), L::Greggered, 7, 28}
	};
	static constexpr FRoute Classics[] = {
		{TEXT("Virtual Reality"), TEXT("5.11d"), TEXT("6 m hand crack roof"), L::Josemity, 0, 29}
	};
	// West tower, the five single-pitch splitters, then the east tower.
	static constexpr FRoute Creek[] = {
		{TEXT("Dry Lightning"), TEXT("5.11-"), TEXT("2 pitches, 22 + 26 m"), L::IndianCreek, 0, 30},
		{TEXT("Copper Wire"), TEXT("5.12-"), TEXT("Finger splitter"), L::IndianCreek, 1, 31},
		{TEXT("Thin Change"), TEXT("5.11d"), TEXT("Fingers to thin hands"), L::IndianCreek, 2, 32},
		{TEXT("Sundial"), TEXT("5.10"), TEXT("Steep hand crack"), L::IndianCreek, 4, 33},
		{TEXT("Red Freight"), TEXT("5.10"), TEXT("Flake to wide hands"), L::IndianCreek, 5, 34},
		{TEXT("Cradle"), TEXT("5.11"), TEXT("Fists to stacks"), L::IndianCreek, 6, 35},
		{TEXT("Evening Star"), TEXT("5.13-"), TEXT("2 pitches, 24 + 30 m"), L::IndianCreek, 7, 36}
	};
	switch (Level)
	{
	case L::IndianCreek: return Creek;
	case L::Josemity: return Classics;
	case L::Greggered: return Hyllan;
	case L::Hallinden: return MainWall;
	case L::BirchSlab: return Birch;
	case L::BirchTutorial: return Lessons;
	case L::RavensEdge: return Raven;
	case L::Haller: return HallerWall;
	case L::ElCapitan:
	case L::Freerider: return Yosemite;
	default: return {};
	}
}

bool FRoute::IsExpert() const
{
	if (Level == EClimbLevel::IndianCreek)
		return Seam == IndianCreek::Wire || Seam == IndianCreek::Cradle || Seam == IndianCreek::Star;
	return IsElCap(Level) || Level == EClimbLevel::Josemity || (Level == EClimbLevel::Haller && (Seam == Haller::Minaret || Seam == Haller::Ratt));
}

int32 FRoute::MiddleStation() const
{
	if (Level == EClimbLevel::IndianCreek)
	{
		if (Seam == IndianCreek::Lightning) return 0;
		if (Seam == IndianCreek::Star) return 1;
	}
	if (Level == EClimbLevel::Hallinden)
	{
		if (Seam == 2) return ClimbLedges::PrismasterStation;
		if (Seam == 7) return ClimbLedges::CornerStation;
	}
	if (Level == EClimbLevel::Haller)
	{
		if (Seam == Haller::Tor) return ClimbLedges::TorStation;
		if (Seam == Haller::Canape) return ClimbLedges::CanapeStation;
	}
	return INDEX_NONE;
}

double FRoute::MiddleHeight() const
{
	return ClimbLedges::For(Level)[MiddleStation()];
}

static int32 SectionsFor(double Rise)
{
	return FMath::CeilToInt(Rise / 500.);
}

double FRoute::Length() const
{
	return Height() + (Level == EClimbLevel::Josemity ? Josemity::Run : 0.);
}

// Pad contacts are several cm inside the roof, greater than the rise of
// an entire scoring section. Project them back onto the mouth by run.
double FRoute::SectionZ(const FVector& P) const
{
	if (Level != EClimbLevel::Josemity || P.Z < Josemity::Heel - 32. || P.Z > Josemity::Lip + FClimbCrack::Depth)
		return P.Z;
	return FMath::Lerp(double(Josemity::Heel), double(Josemity::Lip), FMath::Clamp(-P.X / Josemity::Run, 0., 1.));
}

int32 FRoute::SectionCount() const
{
	if (Level == EClimbLevel::Josemity) return 5;
	if (IsElCap(Level)) return 0;
	if (!HasMiddleBelay()) return FMath::Max(2, SectionsFor(Height()));
	const double First = FirstPitch();
	return SectionsFor(First) + SectionsFor(Height() - First);
}

double FRoute::SectionHeight(int32 Completed) const
{
	const int32 Count = SectionCount();
	if (Completed <= 0) return 0.;
	if (Completed >= Count) return Height();
	if (Level == EClimbLevel::Josemity)
	{
		// Two sections on the flake, two under the roof, then the exit.
		if (Completed <= 2) return Josemity::Heel * Completed / 2.;
		return FMath::Lerp(Josemity::Heel, Josemity::Lip, (Completed - 2) / 3.f);
	}
	if (!HasMiddleBelay()) return Height() * Completed / Count;
	// Odin Line's 22 m ledge would otherwise fall inside a 5 m section.
	// Never require a hold below a ledge when resuming above it.
	const double First = FirstPitch();
	const int32 Lower = SectionsFor(First);
	return Completed <= Lower ? First * Completed / Lower :
		First + (Height() - First) * (Completed - Lower) / (Count - Lower);
}

const TCHAR* CragName(EClimbLevel Level)
{
	if (IsElCap(Level)) Level = EClimbLevel::ElCapitan;
	for (const auto& Crag : Destinations)
		if (Crag.Level == CragOf(Level)) return Crag.Name;
	return TEXT("");
}

int32 FRoute::FixedDraws(int32 Pitch) const
{
	int32 Count = 0;
	for (const auto& Bolt : ClimbBolts::Survey(Level))
	{
		if (Bolt.Seam != Seam) continue;
		const int32 OnPitch = IsElCap(Level) ? ElCap::PitchAt(Bolt.Z) :
			HasMiddleBelay() && Bolt.Z > MiddleHeight() ? 1 : 0;
		if (OnPitch == Pitch) ++Count;
	}
	return Count;
}

double FRoute::OffsetFrom(const FVector& P) const
{
	// Either side of a stack of blocks belongs to the same climb.
	// Keep following the main line where both slots peter out.
	const double Delta = Crack().Point(P.Z).Y - P.Y;
	if (Partner != INDEX_NONE)
	{
		const auto& Twin = FClimbCrack::All(Level)[Partner];
		const double Other = Twin.Point(P.Z).Y - P.Y;
		if (Twin.IsOpen(P.Z) && FMath::Abs(Other) < FMath::Abs(Delta)) return Other;
	}
	return Delta;
}

bool FRoute::OnLine(const FVector& Hold) const
{
	// A nearby edge or a face move past a pinched seam counts. Never
	// award a catch closer to the next full route across the slab.
	const double Distance = FMath::Abs(OffsetFrom(Hold));
	if (Distance > 100.) return false;
	if (Level == EClimbLevel::Josemity && Hold.Z >= Josemity::Heel - 32.)
	{
		if (Hold.Z > Josemity::Lip + FClimbCrack::Depth) return Hold.X < -Josemity::Run + 170.;
		return Distance < 45.;
	}
	for (const auto& Other : For(Level))
		if (Other.Seam != Seam && FMath::Abs(Other.OffsetFrom(Hold)) <= Distance) return false;
	return true;
}

void FAttempt::Start(EClimbLevel Level, int32 Choice, int32 Station)
{
	*this = {};
	if (Level == EClimbLevel::BirchTutorial) return;
	const auto Routes = For(Level);
	if (!Routes.IsValidIndex(Choice)) return;
	Line = &Routes[Choice];
	Index = Choice;
	Sections = Line->SectionCount();
	if (IsElCap(Line->Level) && Station >= 0 && Station < ElCap::PitchCount - 1) Belay = Station;
	if (Line->HasMiddleBelay() && Station == Line->MiddleStation())
	{
		Belay = Station;
		Passed = SectionsFor(Line->FirstPitch());
	}
}

double FAttempt::NextHeight() const
{
	if (!Line) return 0.;
	if (IsElCap(Line->Level)) return ElCap::Top(Belay + 1);
	return Line->Crack().BaseZ + Line->SectionHeight(Passed + 1);
}

void FAttempt::Catch(const FVector& Hold)
{
	if (Passed >= Sections || bFinished) return;
	const double Bottom = Line->Crack().BaseZ + Line->SectionHeight(Passed);
	const double Z = Line->SectionZ(Hold);
	if (Z >= Bottom && Z < NextHeight() && Line->OnLine(Hold)) ++Passed;
}

bool FAttempt::Clip(int32 Station)
{
	if (bFinished || !Line) return false;
	if (Line->HasMiddleBelay())
	{
		if (Station != Line->MiddleStation() || Belay != INDEX_NONE || NextHeight() <= Line->MiddleHeight()) return false;
	}
	else if (!IsElCap(Line->Level) || Station != Belay + 1 || Station >= ElCap::PitchCount - 1) return false;
	Belay = Station;
	return true;
}

bool FAttempt::Finish(const FVector& Landing)
{
	if (!Line || bFinished) return false;
	bFinished = true;
	// Only called once the mantle lands. Walking along the summit
	// afterwards cannot turn a neighbouring top-out into a tick.
	// Allow for a sloping lip and the width of the final reach. A lower
	// shoulder can be close in plan while still missing the route's exit.
	bComplete = FMath::Abs(Landing.Z - Line->Crack().Height) <= 100. &&
		(IsElCap(Line->Level) ? Belay == ElCap::PitchCount - 2 :
			Passed == Sections && (!Line->HasMiddleBelay() || Belay == Line->MiddleStation()) && Line->OnLine(Landing));
	return bComplete;
}

// Two alternating copies, like the belay saves. Merge ticks so replaying a
// climb or recovering a partial write never replaces an unrelated ascent.
static uint64 ReadTicks(const FString& Name)
{
	if (!UGameplayStatics::DoesSaveGameExist(Name, 0)) return 0;
	TArray<uint8> Data;
	if (!UGameplayStatics::LoadDataFromSlot(Data, Name, 0) || Data.IsEmpty()) return 0;
	// Each copy carries its own version. The first update normally
	// leaves a 32-bit backup alongside the new 64-bit log.
	const int32 Bytes = Data[0] == 1 ? 4 : Data[0] == 2 ? 8 : 0;
	if (!Bytes || Data.Num() != 1 + 2 * Bytes) return 0;
	uint64 Bits = 0;
	for (int32 I = 0; I < Bytes; ++I)
	{
		if (Data[1 + Bytes + I] != uint8(~Data[1 + I])) return 0;
		Bits |= uint64(Data[1 + I]) << (8 * I);
	}
	return Bits;
}

void FLogbook::Load()
{
	Mask = ReadTicks(Slot) | ReadTicks(Slot + TEXT("_B"));
	bDirty = false;
}

uint32 FLogbook::Ticks(EClimbLevel Level) const
{
	if (Level == EClimbLevel::BirchTutorial) return 0;
	uint32 Page = 0;
	const auto Routes = For(Level);
	for (int32 I = 0; I < Routes.Num(); ++I)
		if (Mask & Routes[I].Bit()) Page |= 1u << I;
	return Page;
}

void FLogbook::Record(const FRoute& Route)
{
	if (Route.Level == EClimbLevel::BirchTutorial) return;
	const uint64 Bit = Route.Bit();
	bDirty |= (Mask & Bit) == 0;
	Mask |= Bit;
	Flush();
}

void FLogbook::Flush()
{
	if (!bDirty) return;
	const FString Backup = Slot + TEXT("_B");
	const uint64 A = ReadTicks(Slot), B = ReadTicks(Backup);
	Mask |= A | B;
	const FString& Target = A != B && (A | B) == A ? Backup : Slot;
	TArray<uint8> Data{2};
	for (int32 I = 0; I < 8; ++I) Data.Add(uint8(Mask >> (8 * I)));
	for (int32 I = 0; I < 8; ++I) Data.Add(uint8(~Data[1 + I]));
	bDirty = !UGameplayStatics::SaveDataToSlot(Data, Target, 0) || ReadTicks(Target) != Mask;
}
}
