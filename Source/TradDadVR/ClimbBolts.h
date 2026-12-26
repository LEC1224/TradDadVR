#pragma once

#include "ProtectionRack.h"

namespace ClimbBolts
{
// The stud follows its route's lateral drift. All distances in cm.
struct FSite
{
	int32 Seam;
	double Z;
	double Offset;
};

TConstArrayView<FSite> Survey(EClimbLevel Level);

struct FBolt
{
	FVector Stud = FVector::ZeroVector;
	Protection::FQuickdraw Draw{FVector::ZeroVector};

	bool Place(const AClimbingCrag& Wall, const FSite& Site);
};

// Keep the surveyed poses and clip numbers for the whole wall. Only the
// hardware within sight needs a component and its own fading material.
struct FLine
{
	struct FSlot
	{
		Protection::FModel Model;
		int32 Index = INDEX_NONE;
		float FlashTime = 0.f;

		void Hide();
		void Light(float Time);
	};

	static constexpr int32 Capacity = 5;
	FSlot Slots[Capacity];
	TArray<FBolt> Bolts;

	void Initialize(AActor* Owner, UMaterialInterface* Hardware);
	void Use(EClimbLevel Level);
	void Hide();
	void Update(const AClimbingCrag& Wall, double EyeZ, float Dt);
	void Clip(int32 Index);

private:
	TConstArrayView<FSite> Sites;
};
}
