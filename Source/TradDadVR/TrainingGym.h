#pragma once

#include "Career.h"

class UWidgetComponent;

struct FTrainingGym
{
	inline static const FTransform Site{FRotator(0.,180.,0.), FVector(-1800., 0., 3200.)};
	Protection::FModel Room, Stand;
	TWeakObjectPtr<UWidgetComponent> Panel;
	FTransform Board = FTransform::Identity;

	void Initialize(AActor* Owner, UMaterialInterface* Trim);
	void Show(bool bVisible);
	bool Update(FCareer& Career, const FVector& Eye, const FClimbInput (&Input)[2],
		bool bAccept, bool bCancel, float Across);

private:
	int32 Selected = 0, Focus = INDEX_NONE;
	bool bReady = false, bCentered = false, bPressed[2] = {};
};
