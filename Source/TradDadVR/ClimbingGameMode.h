#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ClimbingGameMode.generated.h"

class UMaterialInterface;

UCLASS()
class TRADDADVR_API AClimbingGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AClimbingGameMode();
	virtual void StartPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Stone;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Granite;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Sky;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Dome;
};
