#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElCapRopeBenchmark, "TradDadVR.Performance.ElCapitanRope",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FElCapRopeBenchmark::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	const double Build = FPlatformTime::Seconds();
	Wall->SetClimbLevel(EClimbLevel::ElCapitan);
	const double BuildMs = (FPlatformTime::Seconds() - Build) * 1000.;
	// The enabled count is an upper bound before camera culling. Include
	// the valley, summit, and hidden pitches in the memory total.
	int32 Enabled = 0, Triangles = 0;
	uint64 Bytes = 0;
	const TInlineComponentArray<UProceduralMeshComponent*> Meshes(Wall);
	for (auto* Mesh : Meshes)
	{
		for (int32 I = 0; I < Mesh->GetNumSections(); ++I)
		{
			const auto& S = *Mesh->GetProcMeshSection(I);
			Triangles += S.ProcIndexBuffer.Num() / 3;
			if (Mesh->IsVisible() && S.bSectionVisible) Enabled += S.ProcIndexBuffer.Num() / 3;
			Bytes += S.ProcVertexBuffer.GetAllocatedSize() + S.ProcIndexBuffer.GetAllocatedSize();
		}
	}
	AddInfo(FString::Printf(TEXT("Benchmark Captain Rock built in %.1f ms, %d triangles, %d enabled before culling, %.2f MiB of mesh arrays"),
		BuildMs, Triangles, Enabled, Bytes / 1048576.));

	// Freeze the full 84-link lead in place to isolate the contact pass
	// from solver motion. Start at the harness and work down to the draw.
	auto Measure = [&](int32 Pitch, const FVector& Tie, const FVector& Draw)
	{
		Wall->UpdateDetail(Tie.Z + 55.);
		constexpr int32 Links = 84;
		FVector Line[Links + 1];
		for (int32 J = 0; J <= Links; ++J)
			Line[J] = FMath::Lerp(Tie, Draw, double(J) / Links);
		auto Sweep = [&]()
		{
			double Sum = 0.;
			for (int32 J = 1; J < Links; ++J)
			{
				const double Front = Wall->RockFront(Line[J]);
				if (Front < MAX_flt) Sum += FMath::Abs(Front);
			}
			for (int32 J = 0; J < Links; ++J)
			{
				double T;
				Sum += Wall->RopeIntrusion(Line[J], Line[J + 1], T);
				Sum += T;
			}
			return Sum;
		};

		// Different elevations on the two pitches keep the first sweep cold.
		const double Start = FPlatformTime::Seconds();
		const double First = Sweep();
		const double Cold = FPlatformTime::Seconds() - Start;
		if (!TestTrue(TEXT("Chord samples solid rock"), First > 0. && FMath::IsFinite(First))) return false;
		constexpr int32 Repeats = 100;
		TArray<double, TInlineAllocator<5>> Times;
		for (int32 Batch = 0; Batch < 5; ++Batch)
		{
			const double Begin = FPlatformTime::Seconds();
			for (int32 J = 0; J < Repeats; ++J)
				if (Sweep() != First) return TestTrue(TEXT("Identical chord must reproduce cold contact"), false);
			Times.Add(1.e6 * (FPlatformTime::Seconds() - Begin) / Repeats);
		}
		Times.Sort();
		AddInfo(FString::Printf(TEXT("Benchmark Captain Rock P%02d, %d links, %.1f us cold, %.1f us warm (median of 5 x %d), checksum %.6f"),
			Pitch, Links, Cold * 1.e6, Times[2], Repeats, First));

		// Check tile skips against a separate half-centimetre march. Keep
		// these extra queries out of the measured cache access pattern.
		for (int32 J = 0; J < Links; ++J)
		{
			double T;
			const double Push = Wall->RopeIntrusion(Line[J], Line[J + 1], T);
			for (int32 K = 0; K <= 144; ++K)
			{
				const FVector P = FMath::Lerp(Line[J], Line[J + 1], K / 144.);
				if (P.X + .55 - Push > Wall->RockFront(P) + .001)
					return TestTrue(FString::Printf(TEXT("P%d link %d skipped rock at %s"), Pitch, J, *P.ToString()), false);
			}
		}
		return true;
	};

	// P7, 1.25 m right of the lip. The old 2048-slot hash maps strides of
	// five Y tiles and 103 Z tiles to the same entry (389 * 5 + 103).
	// The P20 centreline also approaches that slope and crosses Y = 0.
	return Measure(7, {65., 719., 32308.}, {210., 452., 26824.}) &&
		Measure(20, {268., 36., 90108.}, {180., -182., 85124.});
}
#endif
