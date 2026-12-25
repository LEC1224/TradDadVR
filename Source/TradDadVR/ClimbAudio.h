#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ClimbAudio.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWave;
struct FClimbAnchor;
struct FClimbMotion;
namespace Protection { struct FRack; }

namespace ClimbAudio
{
	struct FFall
	{
		void Update(UObject* WorldContext, double Speed, bool bImpact);
		void Stop();

	private:
		TWeakObjectPtr<UAudioComponent> Wind;
	};
}

// The pawn owns the sound references so Unreal cooks them with the map.
// The three active loops belong to the local listener.
UCLASS()
class UClimbAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UClimbAudioComponent();
	void Grab(const FClimbAnchor& Hand);
	void Update(const FClimbMotion& Motion, const float (&PreviousGrip)[2], const Protection::FRack& Gear,
		const FVector& Head, float Dt);
	void SetPaused(bool bPause);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FClimbSoundscapeTest;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Spatial;
	UPROPERTY()
	TObjectPtr<USoundWave> Breaths[3];
	UPROPERTY()
	TObjectPtr<USoundWave> Woods;
	UPROPERTY()
	TObjectPtr<USoundWave> Wind;
	UPROPERTY()
	TObjectPtr<USoundWave> Raven;
	UPROPERTY()
	TObjectPtr<USoundWave> GrabEdge;
	UPROPERTY()
	TObjectPtr<USoundWave> GrabJam;
	UPROPERTY()
	TObjectPtr<USoundWave> GrabPalm;
	UPROPERTY()
	TObjectPtr<USoundWave> CamRock;
	UPROPERTY()
	TObjectPtr<USoundWave> NutRock;
	UPROPERTY()
	TObjectPtr<USoundWave> Trigger;
	UPROPERTY()
	TObjectPtr<USoundWave> Clip;

	TWeakObjectPtr<UAudioComponent> ForestLoop, WindLoop, BreathLoop;
	int32 BreathStage = 0;
	float Intensity = 0.f;
	float BirdTimer = 18.f;
	bool bPaused = false;

	void At(USoundWave* Sound, const FVector& Position, float Volume, float Pitch = 1.f);
};
