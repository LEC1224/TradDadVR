#include "ClimbBolts.h"

#include "Algo/BinarySearch.h"
#include "ClimbBelay.h"
#include "ElCapRoute.h"
#include "Haller.h"
#include "IndianCreek.h"
#include "ProceduralMeshComponent.h"

namespace ClimbBolts
{
// Survey inside the fine wall, then retain a wider band on the way out.
// Verify the render pool can hold every bolt in that band, even on a
// traverse where multiple clips share nearly the same elevation.
constexpr double Enter = 475., Leave = 640.;
static constexpr bool Fits(const auto& Sites)
{
	for (int32 J = 1; J < UE_ARRAY_COUNT(Sites); ++J)
	{
		if (Sites[J].Z < Sites[J - 1].Z) return false;
		if (J >= FLine::Capacity && Sites[J].Z - Sites[J - FLine::Capacity].Z <= 2. * Leave) return false;
	}
	return true;
}

TConstArrayView<FSite> Survey(EClimbLevel Level)
{
	constexpr int32 Main = ElCap::Main;
	static constexpr FSite FreeRider[] = {
		// Freeblast's first blank step and low roof, then two long slabs.
		{Main, 985, 19}, {Main, 4480, -24},
		{Main, 6295, -17}, {Main, 6560, 17}, {Main, 6855, 15}, {Main, 7140, -18},
		{Main, 7440, -16}, {Main, 7710, 19}, {Main, 8005, -16}, {Main, 8325, 17},
		{Main, 9695, 18}, {Main, 9990, -16}, {Main, 10265, -19}, {Main, 10575, 16},
		{Main, 10870, 18}, {Main, 11155, -17}, {Main, 11490, 15}, {Main, 11790, -16},
		{Main, 12115, 19},
		// Step off Heart Ledges and two clips in the Monster Offwidth.
		{Main, 27060, 25}, {Main, 42580, -26}, {Main, 43880, 27},
		// Boulder Problem, then the runout on Upper Enduro.
		{Main, 51790, -23}, {Main, 52035, 18}, {Main, 52305, 24}, {Main, 63190, -25},
		// Round Table, Scotty Burk and the last squeeze roof.
		{Main, 68500, 25}, {Main, 78520, 27}, {Main, 83640, -26}
	};
	static constexpr FSite Nose[] = {
		// Boot Flake, two clips below the Great Roof hand traverse, then
		// longer runouts between the last three bolts on the summit slabs.
		{Main, 41055, 24}, {Main, 41465, -19}, {Main, 41915, 21},
		{Main, 69304, 173}, {Main, 69315, 353},
		{Main, 87045, 22}, {Main, 87695, -19}, {Main, 88445, 23}
	};
	// Switchback's first constriction. Updraft starts on the face, and
	// Needlepoint's fine seam thins out to less than a centimetre.
	static constexpr FSite Birch[] = {{2, 258, 22}};
	static constexpr FSite Raven[] = {{2, 234, -18}, {7, 792, 20}, {7, 1020, -22}};
	static constexpr FSite Canape[] = {
		{Haller::Canape, 370, -24}, {Haller::Canape, 650, 22},
		{Haller::Canape, 935, -18}, {Haller::Canape, 1310, 20}
	};
	static constexpr FSite EastTower[] = {{IndianCreek::Star, 884, -29}, {IndianCreek::Star, 1375, 25}};
	static_assert(Fits(Canape) && Fits(FreeRider) && Fits(Nose) && Fits(Birch) && Fits(Raven) && Fits(EastTower));
	switch (Level)
	{
	case EClimbLevel::Haller: return Canape;
	case EClimbLevel::IndianCreek: return EastTower;
	case EClimbLevel::Freerider: return FreeRider;
	case EClimbLevel::ElCapitan: return Nose;
	case EClimbLevel::BirchSlab: return Birch;
	case EClimbLevel::RavensEdge: return Raven;
	default: return {};
	}
}

bool FBolt::Place(const AClimbingCrag& Wall, const FSite& Site)
{
	if (Stud.Z > 0.) return true;
	const FVector Line = FClimbCrack::All(Wall.GetClimbLevel())[Site.Seam].Point(Site.Z);
	// Keep the hanger on solid granite, off a crimp or an open slot.
	for (double Rise : {0., 4., -4., 8., -8.})
	for (double Shift : {0., 4., -4., 8., -8., 12., -12.})
	{
		// Preserve the slight height gain across the Great Roof traverse.
		if (Rise != 0. && FMath::Abs(Site.Offset) > 100.) continue;
		FClimbContact Surface;
		if (!Wall.FindSloper(Line + FVector(0., Site.Offset + Shift, Rise), Surface, true)) continue;
		Protection::FQuickdraw Pose(Protection::HangerEye(Surface.Point));
		if (!Pose.HangFromBolt(Wall)) continue;
		Stud = Surface.Point;
		Draw = Pose;
		return true;
	}
	return false;
}

void FLine::FSlot::Light(float Time)
{
	FlashTime = Time;
	Model.Highlight(Protection::Flash(Protection::EGrade::Perfect, Time));
}

void FLine::FSlot::Hide()
{
	Index = INDEX_NONE;
	if (FlashTime > 0.f) Light(0.f);
	if (Model.Mesh.IsValid()) Model.Mesh->SetVisibility(false);
}

void FLine::Initialize(AActor* Owner, UMaterialInterface* Hardware)
{
	for (auto& Slot : Slots)
	{
		Slot.Model.Initialize(Owner, Hardware);
		Slot.Hide();
	}
}

void FLine::Hide()
{
	for (auto& Slot : Slots) if (Slot.Index != INDEX_NONE) Slot.Hide();
}

void FLine::Use(EClimbLevel Level)
{
	// Invalidate the old indices before switching to a shorter bolt list.
	Hide();
	Sites = Survey(Level);
	Bolts.Reset();
	Bolts.SetNum(Sites.Num());
}

void FLine::Update(const AClimbingCrag& Wall, double EyeZ, float Dt)
{
	if (Sites.IsEmpty()) return;
	for (auto& Slot : Slots)
	{
		if (Slot.Index == INDEX_NONE) continue;
		if (FMath::Abs(EyeZ - Sites[Slot.Index].Z) > Leave) Slot.Hide();
		else if (Slot.FlashTime > 0.f) Slot.Light(FMath::Max(0.f, Slot.FlashTime - Dt));
	}
	const int32 First = Algo::LowerBoundBy(Sites, EyeZ - Enter, &FSite::Z);
	for (int32 J = First; J < Sites.Num() && Sites[J].Z <= EyeZ + Enter; ++J)
	{
		FSlot* Free = nullptr;
		for (auto& Slot : Slots)
		{
			if (Slot.Index == J) { Free = nullptr; break; }
			if (Slot.Index == INDEX_NONE) Free = &Slot;
		}
		if (!Free || !Bolts[J].Place(Wall, Sites[J])) continue;
		Free->Index = J;
		if (Free->Model.Mesh.IsValid())
		{
			Free->Model.BuildBolt(Bolts[J].Stud, Bolts[J].Draw);
			Free->Model.Mesh->SetVisibility(true);
		}
	}
}

void FLine::Clip(int32 Index)
{
	for (auto& Slot : Slots)
		if (Slot.Index == Index) Slot.Light(Protection::FlashSeconds);
}
}
