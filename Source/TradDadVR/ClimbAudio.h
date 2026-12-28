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
		const FVector& Head, float Dt, bool bLanding = false, bool bIndoors = false);
	void SetPaused(bool bPause);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FClimbSoundscapeTest;
	friend class FClimbSceneSoak;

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
	UPROPERTY()
	TObjectPtr<USoundWave> RopeClip;
	UPROPERTY()
	TObjectPtr<USoundWave> RopeCatch;
	UPROPERTY()
	TObjectPtr<USoundWave> GearRip[2];
	UPROPERTY()
	TObjectPtr<USoundWave> Tension;
	UPROPERTY()
	TObjectPtr<USoundWave> Strain;
	UPROPERTY()
	TObjectPtr<USoundWave> SlipGasp;
	UPROPERTY()
	TObjectPtr<USoundWave> FallScream;
	UPROPERTY()
	TObjectPtr<USoundWave> CliffGust;
	UPROPERTY()
	TObjectPtr<USoundWave> Songbirds;

	TWeakObjectPtr<UAudioComponent> ForestLoop, WindLoop, BreathLoop;
	TWeakObjectPtr<UAudioComponent> Vocal, Ambient, Gate;
	TArray<TWeakObjectPtr<UAudioComponent>, TInlineAllocator<3>> ActiveRips;
	int32 NextRip = 0;
	float GateTime = 0.f;
	float VoiceLevel = 0.f;
	int32 BreathStage = 0;
	float Intensity = 0.f;
	float AmbientTimer = 7.f;
	float VoiceCooldown = 0.f;
	bool bWasResting = false;
	double PeakFallSpeed = 0.;
	bool bPaused = false;

	void PauseBackground(bool bPause);
	void Voice(USoundWave* Sound, float Volume = 0.f, float Pitch = 1.f);
	void Flight(double Speed, bool bLanding);
	void At(USoundWave* Sound, const FVector& Position, float Volume, float Pitch = 1.f);
};
