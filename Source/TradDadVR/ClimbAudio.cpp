#include "ClimbAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "ProtectionRack.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/ConstructorHelpers.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#endif

namespace ClimbAudio
{
constexpr int32 Rate = 24000;
constexpr int32 SamplesPerMs = Rate / 1000;
constexpr int32 Length = 480 * SamplesPerMs;

// A damped sine. The recurrence avoids evaluating sin and exp for every
// sample when both hands catch at once on the headset.
struct FResonance
{
	float A, B, Previous, Current = 0.f;

	FResonance(float Hz, float DecayMs)
	{
		const float Phase = UE_TWO_PI * Hz / Rate;
		const float Radius = FMath::Exp(-1.f / (DecayMs * SamplesPerMs));
		A = 2.f * Radius * FMath::Cos(Phase);
		B = Radius * Radius;
		Previous = -FMath::Sin(Phase) / Radius;
	}

	float Next()
	{
		const float Result = Current;
		Current = A * Current - B * Previous;
		Previous = Result;
		return Result;
	}
};

static TArray<int16> Synthesize(float Quality, int32 Seed)
{
	const float Q = FMath::Clamp(Quality, 0.f, 1.f);
	FRandomStream Random(Seed);
	const float Size = Random.FRandRange(.88f, 1.14f);
	FResonance Palm(118.f * Size, 14.f), Skin(220.f * Size, 18.f);
	// Stagger the pads hitting stone, with the palm settling on the third impact.
	const int32 Hits[] = {0, Random.RandRange(8, 15) * SamplesPerMs, Random.RandRange(26, 34) * SamplesPerMs,
		Random.RandRange(48, 65) * SamplesPerMs, Random.RandRange(77, 96) * SamplesPerMs};
	constexpr float Strength[] = {.23f, .14f, .27f, .12f, .08f};
	uint32 NextHit = 0;
	float Envelope = 0.f, Grit = 0.f;
	float High = 0.f, Mid = 0.f, Low = 0.f;

	// Choose notes from one chord so two grips sound good together. A secure
	// catch brings the partial into tune and rings out with a delayed fifth.
	constexpr float Notes[] = {392.f, 523.25f, 659.26f, 783.99f, 1046.5f};
	const float Hz = Notes[FMath::RoundToInt(4.f * Q)];
	FResonance Bell(Hz, 45.f + 83.f * Q);
	FResonance Partial(Hz * (2.15f - .15f * Q), 26.f + 17.f * Q);
	FResonance Fifth(1.5f * Hz, 67.f + 33.f * Q);

	TArray<int16> PCM;
	PCM.SetNumUninitialized(Length);
	for (int32 I = 0; I < Length; ++I)
	{
		float Value = 0.f;
		if (I < 180 * SamplesPerMs)
		{
			if (NextHit < UE_ARRAY_COUNT(Hits) && I == Hits[NextHit])
			{
				Envelope += Strength[NextHit++];
			}
			// Two bands of friction noise. Individual grains briefly brighten the rub.
			High += .5f * (Random.FRandRange(-1.f, 1.f) - High);
			Mid += .135f * (High - Mid);
			Low += .047f * (Mid - Low);
			Grit *= .96f;
			if (Random.FRand() < .012f) Grit += .9f * Random.FRand();
			Value = Envelope * ((.16f + Grit) * (High - Mid) + 1.2f * (Mid - Low));
			if (I >= Hits[2]) Value += .188f * Palm.Next() + .064f * Skin.Next();
			Value *= FMath::Min(1.f, float(I) / SamplesPerMs);
			Envelope *= .99815f;
		}
		const int32 Ring = I - 54 * SamplesPerMs;
		if (Ring >= 0)
		{
			float Tone = Bell.Next() + (.25f + .2f * Q) * Partial.Next();
			const int32 Bloom = Ring - 44 * SamplesPerMs;
			if (Bloom >= 0)
			{
				Tone += .54f * Q * Q * Fifth.Next() * FMath::Min(1.f, float(Bloom) / (7 * SamplesPerMs));
			}
			Value += (.059f + .071f * Q) * Tone * FMath::Min(1.f, float(Ring) / (2 * SamplesPerMs));
		}
		// Fade the last 20 ms to zero and reserve half the headroom for the other hand.
		Value *= FMath::Min(1.f, float(Length - 1 - I) / (20 * SamplesPerMs));
		PCM[I] = int16(32767.f * FMath::Clamp(Value, -.5f, .5f));
	}
	return PCM;
}

static USoundWaveProcedural* MakeWave(const TArray<int16>& PCM)
{
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->NumChannels = 1;
	Wave->SetSampleRate(Rate);
	Wave->Duration = float(PCM.Num()) / Rate;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * int32(sizeof(int16)));
	return Wave;
}

static void PlayQuality(UObject* WorldContext, const FVector& Position, float Quality, USoundAttenuation* Spatial)
{
	// Each grip needs its own queue. Sharing a procedural wave would make
	// simultaneous left and right sounds consume one another's samples.
	USoundWaveProcedural* Wave = MakeWave(Synthesize(Quality, FMath::Rand()));
	if (UAudioComponent* Source = UGameplayStatics::SpawnSoundAtLocation(WorldContext, Wave, Position,
		FRotator::ZeroRotator, .24f, 1.f, 0.f, Spatial))
	{
		// An empty procedural queue produces silence indefinitely. Explicitly
		// stop the auto-destroy component after the last mixer block drains.
		Source->StopDelayed(Wave->Duration + .05f);
	}
}

static TArray<int16> FallSound(bool bImpact, int32 Seed)
{
	// Four seconds covers a drop from the tallest summit. Blend two bands
	// of turbulent air, or a short gravel scrape over a damped landing.
	TArray<int16> PCM;
	PCM.SetNumUninitialized(bImpact ? 300 * SamplesPerMs : 4 * Rate);
	FRandomStream Random(Seed);
	FResonance Thud(82.f, 48.f), Stone(143.f, 23.f);
	float Low = 0.f, Mid = 0.f, High = 0.f, Envelope = 1.f;
	for (int32 I = 0; I < PCM.Num(); ++I)
	{
		High += .55f * (Random.FRandRange(-1.f, 1.f) - High);
		Mid += .105f * (High - Mid);
		Low += .02f * (Mid - Low);
		float Value = .92f * (Mid - Low) + .16f * (High - Mid);
		if (bImpact)
		{
			Value = (.43f * Thud.Next() + .18f * Stone.Next()) + Envelope * (Value + .15f * High);
			Envelope *= .9991f;
		}
		Value *= FMath::Min(1.f, float(I) / ((bImpact ? 2 : 80) * SamplesPerMs));
		Value *= FMath::Min(1.f, float(PCM.Num() - 1 - I) / (20 * SamplesPerMs));
		PCM[I] = int16(32767.f * FMath::Clamp(Value, -.85f, .85f));
	}
	return PCM;
}

void FFall::Update(UObject* WorldContext, double Speed, bool bImpact)
{
	if (!GEngine || !GEngine->UseSound()) return;
	if (bImpact)
	{
		Stop();
		const float Volume = .13f + .72f * FMath::SmoothStep(0., 1600., Speed);
		USoundWaveProcedural* Hit = MakeWave(FallSound(true, FMath::Rand()));
		if (UAudioComponent* Source = UGameplayStatics::SpawnSound2D(WorldContext, Hit, Volume))
			Source->StopDelayed(Hit->Duration + .05f);
		return;
	}
	if (Speed < 250.) return;
	const float Volume = .03f + .72f * FMath::SmoothStep(250., 2800., Speed);
	if (Wind.IsValid()) Wind->SetVolumeMultiplier(Volume);
	else Wind = UGameplayStatics::SpawnSound2D(WorldContext, MakeWave(FallSound(false, FMath::Rand())), Volume);
}

void FFall::Stop()
{
	if (Wind.IsValid()) Wind->FadeOut(.06f, 0.f);
	Wind.Reset();
}

static float BreathingTarget(const FClimbMotion& Motion, const float (&PreviousGrip)[2])
{
	if (Motion.IsResting() || Motion.bOnLedge) return .18f * (1.f - Motion.StaminaFraction());
	// A hard move can take the climber's breath away with a full reserve.
	// Combine the sources without ever pushing the loop past full intensity.
	float Target = 1.f - Motion.StaminaFraction() * (1.f - .58f * Motion.Exertion) * (1.f - .96f * Motion.Fear);
	for (int32 I = 0; I < 2; ++I)
	{
		const FClimbAnchor& Hand = Motion.Hands[I];
		// A tired hand resting on a jug or reaching for gear is safe. A
		// weakening one should sound urgent before its last haptic warning.
		if (Hand.IsHolding() && Hand.GripStrength < PreviousGrip[I])
			Target = FMath::Max(Target, 1.f - FMath::SmoothStep(.2f, .46f, Hand.GripStrength));
	}
	return Target;
}

static int32 BreathingStage(int32 Current, float Intensity)
{
	// Different thresholds on the way back keep a handoff from restarting
	// the same breath over and over.
	if (Intensity >= (Current == 2 ? .67f : .78f)) return 2;
	if (Intensity >= (Current > 0 ? .27f : .38f)) return 1;
	return 0;
}

static void Loop(UObject* Context, TWeakObjectPtr<UAudioComponent>& Playing, USoundWave* Wave,
	float Volume, float Pitch = 1.f)
{
	if (UAudioComponent* Source = Playing.Get())
	{
		if (FMath::Abs(Source->VolumeMultiplier - Volume) > .001f) Source->SetVolumeMultiplier(Volume);
		if (FMath::Abs(Source->PitchMultiplier - Pitch) > .002f) Source->SetPitchMultiplier(Pitch);
	}
	else if (UAudioComponent* NewLoop = UGameplayStatics::CreateSound2D(Context, Wave, Volume, Pitch))
	{
		Playing = NewLoop;
		NewLoop->FadeIn(.16f);
	}
}
}

UClimbAudioComponent::UClimbAudioComponent()
{
	Spatial = CreateDefaultSubobject<USoundAttenuation>(TEXT("ClimbAttenuation"));
	Spatial->Attenuation.bSpatialize = true;
	Spatial->Attenuation.AttenuationShapeExtents.X = 120.f;
	Spatial->Attenuation.FalloffDistance = 360.f;
	Breaths[0] = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/BreathCalm")).Object;
	Breaths[1] = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/BreathEffort")).Object;
	Breaths[2] = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/BreathFear")).Object;
	Woods = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Woods")).Object;
	Wind = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Wind")).Object;
	Raven = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Raven")).Object;
	GrabEdge = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/GrabEdge")).Object;
	GrabJam = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/GrabJam")).Object;
	GrabPalm = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/GrabPalm")).Object;
	CamRock = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/CamRock")).Object;
	NutRock = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/NutRock")).Object;
	Trigger = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Trigger")).Object;
	Clip = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Clip")).Object;
	RopeClip = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/RopeClip")).Object;
	RopeCatch = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/RopeCatch")).Object;
	GearRip[0] = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/GearRipA")).Object;
	GearRip[1] = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/GearRipB")).Object;
	Tension = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Tension")).Object;
	Strain = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Strain")).Object;
	SlipGasp = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/SlipGasp")).Object;
	FallScream = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/FallScream")).Object;
	CliffGust = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/CliffGust")).Object;
	Songbirds = ConstructorHelpers::FObjectFinder<USoundWave>(TEXT("/Game/Audio/Songbirds")).Object;
}

void UClimbAudioComponent::At(USoundWave* Sound, const FVector& Position, float Volume, float Pitch)
{
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Position, Volume * FMath::FRandRange(.88f, 1.f),
		Pitch * FMath::FRandRange(.93f, 1.07f), 0.f, Spatial);
}

void UClimbAudioComponent::Grab(const FClimbAnchor& Hand)
{
	if (!GEngine || !GEngine->UseSound()) return;
	const FVector& P = Hand.Contact.Point;
	if (Hand.Grip == EClimbGrip::Sloper) At(GrabPalm, P, .28f);
	else if (IsJam(Hand.Grip)) At(GrabJam, P, .74f, IsFist(Hand.Grip) ? .83f : 1.f);
	else At(GrabEdge, P, .64f, .9f);
	// Keep the familiar purchase cue behind the much closer skin impact.
	ClimbAudio::PlayQuality(this, P, Hand.Contact.Quality, Spatial);
}

void UClimbAudioComponent::Voice(USoundWave* Sound, float Volume, float Pitch)
{
	if (Vocal.IsValid()) Vocal->FadeOut(.065f, 0.f);
	Vocal.Reset();
	VoiceLevel = Volume;
	if (Sound) Vocal = UGameplayStatics::SpawnSound2D(this, Sound, Volume, Pitch);
}

void UClimbAudioComponent::Flight(double Speed, bool bLanding)
{
	if (PeakFallSpeed == 0.)
	{
		PauseBackground(true);
		Voice(nullptr);
	}
	// Cross each threshold once, even if a rope stretches and rebounds.
	// The first gasp is enough for a short drop. Never start a cry on impact.
	if (bLanding) Voice(nullptr);
	else if (Speed >= 440. && PeakFallSpeed < 440.)
		Voice(FallScream, .29f, FMath::FRandRange(.77f, .84f));
	else if (Speed >= 125. && PeakFallSpeed < 125.)
		Voice(SlipGasp, .24f, .91f);
	PeakFallSpeed = FMath::Max(PeakFallSpeed, Speed);
}

void UClimbAudioComponent::Update(const FClimbMotion& Motion, const float (&PreviousGrip)[2],
	const Protection::FRack& Gear, const FVector& Head, float Dt, bool bLanding, bool bIndoors)
{
	if (!GEngine || !GEngine->UseSound()) return;
	SetPaused(false);
	// All hardware is operated within arm's reach. Keep the positive gate
	// confirmation in both ears, even when looking away or beginning a fall.
	// The two ElevenLabs takes have 115 and 80 ms of lead-in respectively.
	GateTime = FMath::Max(0.f, GateTime - Dt);
	for (const auto& Sound : Gear.Sounds)
	{
		if (Sound.Type == Protection::EGearSound::Rip)
		{
			// Let each rope whip finish over the next piece pulling out.
			// Keep both audible in flight when ordinary contacts are muted.
			ActiveRips.RemoveAllSwap([](const auto& Source) { return !Source.IsValid(); });
			const float Volume = ActiveRips.IsEmpty() ? .96f : .80f;
			if (auto* Source = UGameplayStatics::SpawnSound2D(this, GearRip[NextRip], Volume, FMath::FRandRange(.96f, 1.04f)))
				ActiveRips.Add(Source);
			NextRip = 1 - NextRip;
			GateTime = .32f;
			continue;
		}
		const bool bRope = Sound.Type == Protection::EGearSound::RopeClip;
		const bool bRack = Sound.Type == Protection::EGearSound::RackClip;
		if (!bRope && !bRack && Sound.Type != Protection::EGearSound::Clip) continue;
		const float Pitch = bRack ? FMath::FRandRange(1.16f, 1.22f) : FMath::FRandRange(.97f, 1.03f);
		Gate = UGameplayStatics::SpawnSound2D(this, bRope ? RopeClip.Get() : Clip.Get(),
			bRack ? .72f : bRope ? 1.16f : 1.06f, Pitch, bRope ? .060f : .095f);
		GateTime = .32f;
	}
	if (Motion.IsFalling())
	{
		bWasResting = false;
		Flight(Motion.FallSpeed, bLanding);
		return;
	}
	if (PeakFallSpeed > 0.)
	{
		Voice(nullptr);
		if (!Motion.HasFooting() && PeakFallSpeed >= 125.)
		{
			At(RopeCatch, Motion.Origin + Head - FVector(0., 0., 55.),
				.4f + .38f * float(FMath::SmoothStep(125., 900., PeakFallSpeed)));
			Intensity = FMath::Max(Intensity, .91f);
		}
		VoiceCooldown = 3.f;
		PeakFallSpeed = 0.;
		PauseBackground(false);
	}
	// Make room for the second gate strike, then ease the background back.
	const float Bed = 1.f - .63f * FMath::SmoothStep(0.f, .16f, GateTime);
	const float Target = ClimbAudio::BreathingTarget(Motion, PreviousGrip);
	// A slipping hand needs an immediate response. Let the climber catch
	// their breath gradually after they find another hold or step onto a ledge.
	const bool bResting = Motion.IsResting() || Motion.bOnLedge;
	if (bResting && !bWasResting)
	{
		// The calm loop opens with a single relieved exhale. Cut it in
		// the quiet gap before the next inhale, independent of the loop.
		Voice(Breaths[0], .72f, .9f);
		if (Vocal.IsValid()) Vocal->StopDelayed(1.7f);
		VoiceCooldown = 2.f;
	}
	bWasResting = bResting;
	const float Speed = Target > Intensity ? 15.f : bResting ? 3.f : 1.15f;
	Intensity = FMath::Lerp(Target, Intensity, FMath::Exp(-Speed * Dt));
	// A long quiet interval chosen on easier terrain should not outlast
	// a sudden runout. Leave enough room to finish each vocal.
	VoiceCooldown = FMath::Min(VoiceCooldown, FMath::Lerp(18.f, 3.1f, Motion.Panic)) - Dt;
	if (!bResting && VoiceCooldown <= 0.f && Motion.Fear >= .5f && (Motion.Exertion > 0.f || Motion.Panic > .65f))
	{
		const bool bStraining = Motion.Exertion > .55f || Motion.StaminaFraction() < .32f || Motion.Panic > .7f;
		Voice(bStraining ? Strain : Tension, .18f + .23f * Motion.Fear + .15f * Motion.Panic, FMath::FRandRange(.96f, 1.08f));
		const float Interval = FMath::Lerp(FMath::Lerp(15.f, 6.f, Motion.Fear), 2.8f, Motion.Panic);
		VoiceCooldown = Interval * FMath::FRandRange(.86f, 1.22f);
	}
	const int32 Stage = ClimbAudio::BreathingStage(BreathStage, Intensity);
	if (Stage != BreathStage)
	{
		if (BreathLoop.IsValid()) BreathLoop->FadeOut(.16f, 0.f);
		BreathLoop.Reset();
		BreathStage = Stage;
	}
	const float Pitch = .89f + .23f * Intensity + .17f * Motion.Panic;
	const float BreathLevel = (.08f + .42f * Intensity + .23f * Motion.Panic) *
		(Vocal.IsValid() && Vocal->IsPlaying() ? .42f : 1.f);
	if (Vocal.IsValid() && !FMath::IsNearlyEqual(Vocal->VolumeMultiplier, Bed * VoiceLevel))
		Vocal->SetVolumeMultiplier(Bed * VoiceLevel);
	ClimbAudio::Loop(this, BreathLoop, Breaths[Stage], Bed * BreathLevel, Pitch);

	// Birds recede below the climber while exposed rock picks up more wind.
	const float Height = FMath::SmoothStep(0.f, 2100.f, float(Motion.Origin.Z));
	ClimbAudio::Loop(this, ForestLoop, Woods, Bed * (bIndoors ? .14f : FMath::Lerp(.52f, .085f, Height)));
	ClimbAudio::Loop(this, WindLoop, Wind, Bed * (bIndoors ? .012f : FMath::Lerp(.05f, .19f, Height)));
	if (!bIndoors) AmbientTimer -= Dt;
	if (AmbientTimer <= 0.f)
	{
		const double Side = FMath::RandBool() ? 1. : -1.;
		const bool bRaven = FMath::FRand() < .26f;
		const bool bGust = !bRaven && FMath::FRand() < Height;
		USoundWave* Sound = bRaven ? Raven.Get() : bGust ? CliffGust.Get() : Songbirds.Get();
		const FVector Position = Motion.Origin + Head + FVector(-120., 210. * Side, bGust ? 80. : -50.);
		Ambient = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Position, FRotator::ZeroRotator,
			bGust ? .25f : .115f, FMath::FRandRange(.9f, 1.08f), 0.f, Spatial);
		AmbientTimer = FMath::FRandRange(16.f, 35.f);
	}
	for (const Protection::FGearSound& Sound : Gear.Sounds)
	{
		switch (Sound.Type)
		{
		case Protection::EGearSound::CamContact: At(CamRock, Sound.Position, Bed * .48f); break;
		case Protection::EGearSound::NutContact: At(NutRock, Sound.Position, Bed * .34f); break;
		case Protection::EGearSound::Retract: At(Trigger, Sound.Position, Bed * .21f); break;
		case Protection::EGearSound::Rip:
		case Protection::EGearSound::RackClip:
		case Protection::EGearSound::Clip:
		case Protection::EGearSound::RopeClip: break; // already played above
		}
	}
}

void UClimbAudioComponent::SetPaused(bool bPause)
{
	if (bPaused == bPause) return;
	bPaused = bPause;
	if (Vocal.IsValid()) Vocal->SetPaused(bPause);
	if (Gate.IsValid()) Gate->SetPaused(bPause);
	for (auto Source : ActiveRips) if (Source.IsValid()) Source->SetPaused(bPause);
	PauseBackground(bPause || PeakFallSpeed > 0.);
}

void UClimbAudioComponent::PauseBackground(bool bPause)
{
	for (auto Source : {ForestLoop, WindLoop, BreathLoop, Ambient})
		if (Source.IsValid()) Source->SetPaused(bPause);
}

void UClimbAudioComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto Source : {ForestLoop, WindLoop, BreathLoop, Ambient, Vocal, Gate})
		if (Source.IsValid()) Source->Stop();
	for (auto Source : ActiveRips) if (Source.IsValid()) Source->Stop();
	ActiveRips.Reset();
	Super::EndPlay(Reason);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbSoundscapeTest, "TradDadVR.Climbing.Soundscape",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbSoundscapeTest::RunTest(const FString& Parameters)
{
	const auto* Sounds = GetDefault<UClimbAudioComponent>();
	for (const auto& Wave : {Sounds->Woods, Sounds->Wind, Sounds->Breaths[0], Sounds->Breaths[1], Sounds->Breaths[2]})
		TestTrue(TEXT("Ambience and breathing have long looping waves"), Wave && Wave->bLooping && Wave->Duration > 6.f);
	for (const auto& Wave : {Sounds->Raven, Sounds->GrabEdge, Sounds->GrabJam, Sounds->GrabPalm, Sounds->CamRock,
		Sounds->NutRock, Sounds->Clip, Sounds->Trigger, Sounds->RopeClip, Sounds->RopeCatch,
		Sounds->GearRip[0], Sounds->GearRip[1],
		Sounds->Tension, Sounds->Strain, Sounds->SlipGasp, Sounds->FallScream, Sounds->CliffGust, Sounds->Songbirds})
		TestTrue(TEXT("Each cue is a mono one-shot"), Wave && !Wave->bLooping &&
			Wave->NumChannels == 1 && Wave->Duration > .1f && Wave->Duration < 8.f);

	FClimbMotion Motion;
	float Previous[2] = {1.f, 1.f};
	auto Stage = [&]() { return ClimbAudio::BreathingStage(0, ClimbAudio::BreathingTarget(Motion, Previous)); };
	TestEqual(TEXT("At rest"), Stage(), 0);
	Motion.Exertion = 1.f;
	TestEqual(TEXT("A hard pull is audible even at full stamina"), Stage(), 1);
	Motion.Exertion = 0.f;
	Motion.Fear = .9f;
	TestEqual(TEXT("High exposure alone can cause panicked breaths"), Stage(), 2);
	Motion.Fear = 0.f;
	Motion.Stamina = 52.f;
	Motion.SetMaxStamina(180.f);
	TestEqual(TEXT("Sustained effort uses the upgraded reserve fraction"), Stage(), 1);
	Motion.Stamina = 20.f;
	TestEqual(TEXT("Near exhaustion"), Stage(), 2);
	Motion.Place(false);
	for (int32 I : {0, 1})
	{
		FClimbAnchor& Hand = Motion.Hands[I];
		Hand.GripStrength = .21f;
		TestEqual(TEXT("A free hand can rest quietly"), Stage(), 0);
		Hand.Grip = EClimbGrip::Ledge;
		TestEqual(TEXT("One slipping arm overrides full stamina"), Stage(), 2);
		Previous[I] = .2f;
		TestEqual(TEXT("A jug that is restoring grip relieves the alarm"), Stage(), 0);
		Hand = {};
	}
	TestTrue(TEXT("Handoffs don't chatter at the transition"),
		ClimbAudio::BreathingStage(2, .73f) == 2 && ClimbAudio::BreathingStage(1, .73f) == 1);
	// Exercise the live mixer without opening an output device on the PC.
	if (FParse::Param(FCommandLine::Get(), TEXT("DeterministicAudio")))
	{
		UWorld* World = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
			if (Context.WorldType == EWorldType::Game) World = Context.World();
		if (!TestNotNull(TEXT("Run in game world"), World)) return false;
		AActor* Probe = World->SpawnActor<AActor>();
		auto* Audio = NewObject<UClimbAudioComponent>(Probe);
		Audio->RegisterComponent();
		Protection::FRack Gear;
		auto Update = [&]() { Audio->Update(Motion, Previous, Gear, FVector(0., 0., 163.), .5f); };
		Audio->SetPaused(true);
		const int32 Dormant = Probe->GetComponents().Num();
		Update();
		TestTrue(TEXT("Listener starts the forest, wind and quiet breathing"),
			Audio->ForestLoop.IsValid() && Audio->WindLoop.IsValid() && Audio->BreathLoop.IsValid() &&
			Audio->BreathLoop->Sound == Sounds->Breaths[0]);
		TestEqual(TEXT("First tracked update adds three listener components"), Probe->GetComponents().Num(), Dormant + 3);
		const auto Forest = Audio->ForestLoop, Wind = Audio->WindLoop, Breath = Audio->BreathLoop;
		for (int32 Cycle = 0; Cycle < 3; ++Cycle)
		{
			Audio->SetPaused(true);
			Update();
			TestTrue(TEXT("Resume keeps the original listener loops"),
				Audio->ForestLoop == Forest && Audio->WindLoop == Wind && Audio->BreathLoop == Breath);
			TestEqual(TEXT("Resume adds no more components"), Probe->GetComponents().Num(), Dormant + 3);
		}
		Motion.Stamina = 90.f;
		Update();
		TestTrue(TEXT("Exertion changes the playing loop"),
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->Sound == Sounds->Breaths[1]);
		Motion.Hands[0].Grip = EClimbGrip::Ledge;
		Motion.Hands[0].GripStrength = .14f;
		Update();
		TestTrue(TEXT("Grip danger selects frightened breathing"),
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->Sound == Sounds->Breaths[2]);
		Motion.Fear = .8f;
		Motion.Exertion = .25f;
		Update();
		TestTrue(TEXT("Fear prompts a worried vocal"), Audio->Vocal.IsValid() && Audio->Vocal->Sound == Sounds->Tension);
		const auto First = Audio->Vocal;
		Motion.Exertion = .91f;
		Update();
		TestTrue(TEXT("A hard pull cannot repeat or interrupt the vocal"), Audio->Vocal == First);
		Audio->VoiceCooldown = 0.f;
		Update();
		TestTrue(TEXT("Straining under load changes the vocal"), Audio->Vocal.IsValid() && Audio->Vocal->Sound == Sounds->Strain);
		const float FearPitch = Audio->BreathLoop->PitchMultiplier;
		Motion.Panic = 1.f;
		Motion.Fear = 1.f;
		Motion.Exertion = .1f;
		Audio->VoiceCooldown = 0.f;
		Update();
		TestTrue(TEXT("A severe runout speeds breathing and strains even on an easy hold"),
			Audio->BreathLoop->PitchMultiplier > FearPitch + .1f && Audio->Vocal.IsValid() &&
			Audio->Vocal->Sound == Sounds->Strain && Audio->Vocal->VolumeMultiplier > .5f && Audio->VoiceCooldown < 3.5f);
		Motion.FallSpeed = 190.;
		Update();
		TestTrue(TEXT("Short slips start with a gasp"), Audio->Vocal.IsValid() && Audio->Vocal->Sound == Sounds->SlipGasp);
		TestTrue(TEXT("Flight suspends breath and scenery loops"),
			Audio->ForestLoop.IsValid() && Audio->ForestLoop->bIsPaused &&
			Audio->WindLoop.IsValid() && Audio->WindLoop->bIsPaused &&
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->bIsPaused);
		Motion.FallSpeed = 750.;
		Update();
		const auto Cry = Audio->Vocal;
		TestTrue(TEXT("Long falls escalate into a scream"), Cry.IsValid() && Cry->Sound == Sounds->FallScream);
		Audio->SetPaused(true);
		TestTrue(TEXT("The menu pauses the cry"), Cry.IsValid() && Cry->bIsPaused);
		Motion.FallSpeed = 230.;
		Update();
		Motion.FallSpeed = 510.;
		Update();
		TestTrue(TEXT("Resuming or bouncing cannot restart the scream"),
			Cry.IsValid() && !Cry->bIsPaused && Audio->Vocal == Cry);
		Motion.FallSpeed = 0.;
		Motion.Origin.Z = 600.;
		Update();
		TestTrue(TEXT("A rope catch cuts the cry and resumes breathing"),
			!Audio->Vocal.IsValid() && Audio->PeakFallSpeed == 0. && Audio->BreathLoop.IsValid() && !Audio->BreathLoop->bIsPaused);
		Motion.FallSpeed = 900.;
		Audio->Update(Motion, Previous, Gear, FVector(0., 0., 163.), .1f, true);
		TestFalse(TEXT("Impact cannot start another cry"), Audio->Vocal.IsValid());
		Motion.Place(false);
		Update();
		TestTrue(TEXT("Listener resumes on landing"), Audio->ForestLoop.IsValid() && !Audio->ForestLoop->bIsPaused);
		const float WoodsLevel = Audio->ForestLoop->VolumeMultiplier;
		Gear.Sounds.Add({Protection::EGearSound::Clip, Motion.Origin});
		Update();
		TestTrue(TEXT("Racking and rappel clicks are heard above the woods"), Audio->Gate.IsValid() &&
			Audio->Gate->Sound == Sounds->Clip && Audio->ForestLoop->VolumeMultiplier < .5f * WoodsLevel);
		Gear.Sounds.Reset();
		Update();
		TestTrue(TEXT("Gate leaves the woods mix intact after the click"),
			FMath::IsNearlyEqual(Audio->ForestLoop->VolumeMultiplier, WoodsLevel));
		Motion.bOnLedge = true;
		Motion.Stamina = 10.f;
		Update();
		const auto Exhale = Audio->Vocal;
		TestTrue(TEXT("Entering a rest plays the calm exhale"), Exhale.IsValid() &&
			Exhale->Sound == Sounds->Breaths[0] && Exhale->VolumeMultiplier > .6f);
		Update();
		TestTrue(TEXT("Staying put eases breathing without repeating the cue"),
			Audio->Vocal == Exhale && Audio->BreathStage == 0);
		Motion.bOnLedge = false;
		Motion.FallSpeed = 75.;
		Gear.Sounds.Add({Protection::EGearSound::RopeClip, Motion.Origin});
		Update();
		TestTrue(TEXT("A gear or anchor clip survives a simultaneous slip"),
			Audio->Gate.IsValid() && Audio->Gate->Sound == Sounds->RopeClip);
		Gear.Sounds.Reset();
		Gear.Sounds.Add({Protection::EGearSound::Rip, Motion.Origin});
		Update();
		Update();
		const auto& Rips = Audio->ActiveRips;
		if (TestTrue(TEXT("Two failures in flight play overlapping sounds"),
			Rips.Num() == 2 && Rips[0].IsValid() && Rips[1].IsValid()))
		{
			TestTrue(TEXT("A cascade alternates metal and rope recordings"),
				Rips[0]->Sound == Sounds->GearRip[0] && Rips[1]->Sound == Sounds->GearRip[1] &&
				Rips[0]->Sound != Rips[1]->Sound);
			Audio->SetPaused(true);
			TestTrue(TEXT("The menu pauses both tails"), Rips[0]->bIsPaused && Rips[1]->bIsPaused);
		}
		Probe->Destroy();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbAudioTest, "TradDadVR.Climbing.GrabAudio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbAudioTest::RunTest(const FString& Parameters)
{
	using namespace ClimbAudio;
	const TArray<int16> Weak = Synthesize(0.f, 17);
	const TArray<int16> Strong = Synthesize(1.f, 17);
	const TArray<int16> Repeat = Synthesize(1.f, 28);
	const int32 AttackBytes = 50 * SamplesPerMs * sizeof(int16);
	TestTrue(TEXT("Skin contact precedes the quality cue"), FMemory::Memcmp(Weak.GetData(), Strong.GetData(), AttackBytes) == 0);
	TestTrue(TEXT("Repeated impacts vary"), FMemory::Memcmp(Strong.GetData(), Repeat.GetData(), AttackBytes) != 0);
	int64 LastEnergy = 0;
	for (float Q : {0.f, .25f, .5f, .75f, 1.f})
	{
		const TArray<int16> Sound = Synthesize(Q, 17);
		TestTrue(TEXT("No edge clicks"), Sound[0] == 0 && Sound.Last() == 0);
		TestFalse(TEXT("Two catches fit within PCM headroom"), Sound.ContainsByPredicate(
			[](int16 Sample) { return FMath::Abs(int32(Sample)) > 16383; }));
		int64 Energy = 0;
		for (int32 I = 180 * SamplesPerMs; I < Sound.Num(); ++I) Energy += int64(Sound[I]) * Sound[I];
		TestTrue(TEXT("Better catches ring out more strongly"), Energy > LastEnergy);
		LastEnergy = Energy;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFallAudioTest, "TradDadVR.Climbing.FallAudio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFallAudioTest::RunTest(const FString& Parameters)
{
	for (bool bImpact : {true, false})
	{
		const TArray<int16> Samples = ClimbAudio::FallSound(bImpact, 31);
		TestTrue(TEXT("Fall sounds start and finish silently"), Samples[0] == 0 && Samples.Last() == 0);
		TestTrue(TEXT("Fall sounds have audible body and leave room for mixing"),
			Samples.ContainsByPredicate([](int16 S) { return FMath::Abs(int32(S)) > 4000; }) &&
			!Samples.ContainsByPredicate([](int16 S) { return FMath::Abs(int32(S)) > 28000; }));
		if (!bImpact) TestTrue(TEXT("Wind covers the tallest free fall"), Samples.Num() > 3.5 * ClimbAudio::Rate);
	}
	return true;
}
#endif
