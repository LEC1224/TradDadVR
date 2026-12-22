#include "ClimbAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#if WITH_DEV_AUTOMATION_TESTS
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

void Play(UObject* WorldContext, const FVector& Position, float Quality)
{
	if (!GEngine || !GEngine->UseSound()) return;

	// Each grip needs its own queue. Sharing a procedural wave would make
	// simultaneous left and right sounds consume one another's samples.
	const TArray<int16> PCM = Synthesize(Quality, FMath::Rand());
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->NumChannels = 1;
	Wave->SetSampleRate(Rate);
	Wave->Duration = float(Length) / Rate;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * int32(sizeof(int16)));
	USoundAttenuation* Spatial = NewObject<USoundAttenuation>(Wave);
	Spatial->Attenuation.bSpatialize = true;
	Spatial->Attenuation.AttenuationShapeExtents.X = 120.f;
	Spatial->Attenuation.FalloffDistance = 250.f;
	if (UAudioComponent* Source = UGameplayStatics::SpawnSoundAtLocation(WorldContext, Wave, Position,
		FRotator::ZeroRotator, 1.f, 1.f, 0.f, Spatial))
	{
		// An empty procedural queue produces silence indefinitely. Explicitly
		// stop the auto-destroy component after the last mixer block drains.
		Source->StopDelayed(Wave->Duration + .05f);
	}
}
}

#if WITH_DEV_AUTOMATION_TESTS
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
#endif
