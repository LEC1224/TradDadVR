#pragma once

#include "CoreMinimal.h"

class UWidgetComponent;
class UMaterialInterface;

// A small world-space sign, drawn again only when its text changes.
struct FCampLabel
{
	void Initialize(AActor* Owner);
	void SetMaterial(UMaterialInterface* Material);
	void Show(const FString& Text, const FVector& Position, const FVector& Eye, double Height = 4.);
	void Hide();

private:
	TWeakObjectPtr<UWidgetComponent> Panel;
	FString Last;
};
