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
	float Target = 1.f - Motion.StaminaFraction();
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

void UClimbAudioComponent::Update(const FClimbMotion& Motion, const float (&PreviousGrip)[2],
	const Protection::FRack& Gear, const FVector& Head, float Dt)
{
	if (!GEngine || !GEngine->UseSound()) return;
	// Leave the existing fall wind and impact on their own during flight.
	SetPaused(Motion.IsFalling());
	if (bPaused) return;
	const float Target = ClimbAudio::BreathingTarget(Motion, PreviousGrip);
	// A slipping hand needs an immediate response. Let the climber catch
	// their breath gradually after they find another hold or step onto a ledge.
	const float Speed = Target > Intensity ? 12.f : .65f;
	Intensity = FMath::Lerp(Target, Intensity, FMath::Exp(-Speed * Dt));
	const int32 Stage = ClimbAudio::BreathingStage(BreathStage, Intensity);
	if (Stage != BreathStage)
	{
		if (BreathLoop.IsValid()) BreathLoop->FadeOut(.16f, 0.f);
		BreathLoop.Reset();
		BreathStage = Stage;
	}
	const float Pitch = .91f + .18f * Intensity;
	ClimbAudio::Loop(this, BreathLoop, Breaths[Stage], .055f + .37f * Intensity, Pitch);

	// Birds recede below the climber while exposed rock picks up more wind.
	const float Height = FMath::SmoothStep(0.f, 2100.f, float(Motion.Origin.Z));
	ClimbAudio::Loop(this, ForestLoop, Woods, FMath::Lerp(.46f, .085f, Height));
	ClimbAudio::Loop(this, WindLoop, Wind, FMath::Lerp(.034f, .15f, Height));
	BirdTimer -= Dt;
	if (BirdTimer <= 0.f)
	{
		const double Side = FMath::RandBool() ? 1. : -1.;
		At(Raven, Motion.Origin + Head + FVector(-120., 210. * Side, 95.), .105f, .92f);
		BirdTimer = FMath::FRandRange(35.f, 85.f);
	}
	for (const Protection::FGearSound& Sound : Gear.Sounds)
	{
		switch (Sound.Type)
		{
		case Protection::EGearSound::CamContact: At(CamRock, Sound.Position, .48f); break;
		case Protection::EGearSound::NutContact: At(NutRock, Sound.Position, .34f); break;
		case Protection::EGearSound::Retract: At(Trigger, Sound.Position, .21f); break;
		case Protection::EGearSound::Clip: At(Clip, Sound.Position, .68f); break;
		}
	}
}

void UClimbAudioComponent::SetPaused(bool bPause)
{
	if (bPaused == bPause) return;
	bPaused = bPause;
	for (auto Source : {ForestLoop, WindLoop, BreathLoop})
		if (Source.IsValid()) Source->SetPaused(bPause);
}

void UClimbAudioComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto Source : {ForestLoop, WindLoop, BreathLoop})
		if (Source.IsValid()) Source->Stop();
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
		Sounds->NutRock, Sounds->Clip, Sounds->Trigger})
		TestTrue(TEXT("Each positional sound is a mono one-shot"), Wave && !Wave->bLooping &&
			Wave->NumChannels == 1 && Wave->Duration > .1f && Wave->Duration < 4.f);

	FClimbMotion Motion;
	float Previous[2] = {1.f, 1.f};
	auto Stage = [&]() { return ClimbAudio::BreathingStage(0, ClimbAudio::BreathingTarget(Motion, Previous)); };
	TestEqual(TEXT("At rest"), Stage(), 0);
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
		Update();
		TestTrue(TEXT("Listener starts the forest, wind and quiet breathing"),
			Audio->ForestLoop.IsValid() && Audio->WindLoop.IsValid() && Audio->BreathLoop.IsValid() &&
			Audio->BreathLoop->Sound == Sounds->Breaths[0]);
		Motion.Stamina = 90.f;
		Update();
		TestTrue(TEXT("Exertion changes the playing loop"),
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->Sound == Sounds->Breaths[1]);
		Motion.Hands[0].Grip = EClimbGrip::Ledge;
		Motion.Hands[0].GripStrength = .14f;
		Update();
		TestTrue(TEXT("Grip danger selects frightened breathing"),
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->Sound == Sounds->Breaths[2]);
		Motion.FallSpeed = 750.;
		Update();
		TestTrue(TEXT("Only the existing fall mix continues in flight"),
			Audio->ForestLoop.IsValid() && Audio->ForestLoop->bIsPaused &&
			Audio->WindLoop.IsValid() && Audio->WindLoop->bIsPaused &&
			Audio->BreathLoop.IsValid() && Audio->BreathLoop->bIsPaused);
		Motion.Place(false);
		Update();
		TestTrue(TEXT("Listener resumes on landing"), Audio->ForestLoop.IsValid() && !Audio->ForestLoop->bIsPaused);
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
