#include "ClimbingGameMode.h"

#include "ClimbingCrag.h"
#include "ClimbingPawn.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AClimbingGameMode::AClimbingGameMode()
{
	DefaultPawnClass = AClimbingPawn::StaticClass();
	Stone = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Stone")).Object;
	Granite = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Granite")).Object;
	Sky = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Daylight")).Object;
	Dome = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere")).Object;
}

void AClimbingGameMode::StartPlay()
{
	AClimbingCrag* Crag = GetWorld()->SpawnActor<AClimbingCrag>();
	Crag->Build(Granite, Stone);

	UStaticMeshComponent* SkyMesh = NewObject<UStaticMeshComponent>(Crag);
	SkyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyMesh->SetCastShadow(false);
	SkyMesh->SetStaticMesh(Dome);
	SkyMesh->SetMaterial(0, Sky);
	SkyMesh->SetWorldScale3D(FVector(3000.));
	SkyMesh->RegisterComponent();

	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(Crag);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetWorldRotation(FVector(.53, .65, -.75).Rotation());
	Sun->SetIntensity(3.35f);
	Sun->SetShadowAmount(.82f);
	Sun->SetLightColor(FLinearColor(1.f, .95f, .89f));
	Sun->DynamicShadowDistanceMovableLight = 1800.f;
	Sun->DynamicShadowCascades = 3;
	Sun->RegisterComponent();

	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(Crag);
	Haze->SetFogDensity(.00225f);
	Haze->SetFogHeightFalloff(.019f);
	Haze->SetFogInscatteringColor(FLinearColor(.35f, .49f, .67f));
	Haze->SetStartDistance(1400.f);
	Haze->SetFogMaxOpacity(.71f);
	Haze->SetFogCutoffDistance(138000.f);
	Haze->RegisterComponent();

	USkyLightComponent* Fill = NewObject<USkyLightComponent>(Crag);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetLowerHemisphereColor(FLinearColor(.36f, .29f, .23f));
	Fill->SetIntensity(.96f);
	Fill->SetCastShadows(false);
	Fill->RegisterComponent();
	Super::StartPlay();
}
