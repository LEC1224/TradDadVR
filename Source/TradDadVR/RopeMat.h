#pragma once

#include "ProtectionRack.h"

// The loose rope is scenery. Only the spans up to the ground pin participate
// in clipping, grabbing, fall arrest and taking in slack.
struct FRopeMat
{
	Protection::FModel Cloth, Flakes;
	int32 Metres = 80;

	void Initialize(AActor* Owner, UMaterialInterface* Canvas, UMaterialInterface* Sheath);
	void Hide();
	void Update(const AClimbingCrag& Wall, const FVector& Pin, double PaidCm);
	void Join(TArray<FVector>& Strand) const;
	static TArray<FVector> Stopper();

private:
	int32 Stage = INDEX_NONE;
	int32 LaidMetres = 0;
	FVector Feed = FVector::ZeroVector;
	FVector Tip = FVector::ZeroVector;
};
