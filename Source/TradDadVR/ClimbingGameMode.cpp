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
	Sky = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Daylight")).Object;
	Dome = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere")).Object;
}

void AClimbingGameMode::StartPlay()
{
	AClimbingCrag* Crag = GetWorld()->SpawnActor<AClimbingCrag>();
	Crag->Build(Stone);

	UStaticMeshComponent* SkyMesh = NewObject<UStaticMeshComponent>(Crag);
	SkyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyMesh->SetCastShadow(false);
	SkyMesh->SetStaticMesh(Dome);
	SkyMesh->SetMaterial(0, Sky);
	SkyMesh->SetWorldScale3D(FVector(3000.));
	SkyMesh->RegisterComponent();

	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(Crag);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetWorldRotation(FVector(.69, .47, -.72).Rotation());
	Sun->SetIntensity(3.35f);
	Sun->SetLightColor(FLinearColor(1.f, .91f, .8f));
	Sun->DynamicShadowDistanceMovableLight = 1800.f;
	Sun->DynamicShadowCascades = 3;
	Sun->RegisterComponent();

	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(Crag);
	Haze->SetFogDensity(.012f);
	Haze->SetFogHeightFalloff(.043f);
	Haze->SetFogInscatteringColor(FLinearColor(.61f, .72f, .83f));
	Haze->SetStartDistance(1400.f);
	Haze->SetFogMaxOpacity(.77f);
	Haze->SetFogCutoffDistance(110000.f);
	Haze->RegisterComponent();

	USkyLightComponent* Fill = NewObject<USkyLightComponent>(Crag);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetLowerHemisphereColor(FLinearColor(.33f, .27f, .21f));
	Fill->SetIntensity(.61f);
	Fill->SetCastShadows(false);
	Fill->RegisterComponent();
	Super::StartPlay();
}
