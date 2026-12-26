#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Protection.h"

// Opt in with -Filter TradDadVR.Performance. Assertions cover the workload,
// never a time budget. Compare timings on the same machine and build target.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbContactBenchmark, "TradDadVR.Performance.Contacts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

static AClimbingCrag* BenchmarkCrag()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) return *It;
	}
	return nullptr;
}

bool FClimbContactBenchmark::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = BenchmarkCrag();
	if (!TestNotNull(TEXT("Run in game world"), Wall)) return false;
	if (!TestTrue(TEXT("Start at Hallinden"), Wall->GetClimbLevel() == EClimbLevel::Hallinden)) return false;

	auto Measure = [this](const TCHAR* Name, int32 Count, auto Query)
	{
		auto Pass = [&]()
		{
			double Sum = 0.;
			for (int32 I = 0; I < Count; ++I) Sum += Query(I);
			return Sum;
		};
		const double Reference = Pass();
		TestTrue(*FString::Printf(TEXT("%s exercises contacts"), Name), Reference > 0. && FMath::IsFinite(Reference));
		TArray<double, TInlineAllocator<5>> Times;
		for (int32 Run = 0; Run < 5; ++Run)
		{
			const double Start = FPlatformTime::Seconds();
			const double Result = Pass();
			Times.Add((FPlatformTime::Seconds() - Start) * 1.e6 / Count);
			TestEqual(*FString::Printf(TEXT("%s repeats deterministically"), Name), Result, Reference);
		}
		Times.Sort();
		AddInfo(FString::Printf(TEXT("Benchmark %s: median %.3f us/query, %d queries, checksum %.9f"),
			Name, Times[2], Count, Reference));
	};

	TArray<FTransform> Palms;
	for (int32 Z = 40; Z <= 955; Z += 11)
	for (int32 Y = -73; Y <= 73; Y += 8)
	{
		FClimbContact Surface;
		if (!Wall->FindSloper(FVector(-6., Y, Z), Surface, true)) continue;
		const FVector Point = Surface.Point - FVector(1.5, 0., 0.);
		Palms.Emplace(FRotator(59., 0., 0.), Point);
		Palms.Emplace((-Surface.Normal).Rotation(), Point);
	}
	if (!TestTrue(TEXT("Sampled both sides of the route"), Palms.Num() >= 500)) return false;
	Measure(TEXT("SeatFaceGrip"), Palms.Num(), [&](int32 I)
	{
		FTransform Palm = Palms[I];
		FClimbContact Hit;
		const EClimbGrip Grip = Wall->SeatFaceGrip(Palm, (I & 2) != 0, Hit);
		return int32(Grip) + double(Hit.Quality) + Hit.FingerCount + Hit.Point.Z * .0001;
	});

	using namespace Protection;
	const FClimbCrack& Crack = FClimbCrack::Nearest(0.);
	for (int32 Index : {8, NutCount + 4})
	{
		const FSize& Size = Catalogue()[Index];
		TArray<FTransform> Poses;
		for (int32 I = 0; I < 512; ++I)
		{
			const double Height = (Size.bCam ? 165. : 144.) + (I % 17 - 8) * .5;
			const FVector Offset(1. + I % 9, (I % 11 - 5) * .07, 0.);
			Poses.Emplace(FRotator(-25., 0., 0.), Crack.Point(Height) + Offset);
		}
		Measure(Size.bCam ? TEXT("Cam") : TEXT("Nut"), Poses.Num(), [&](int32 I)
		{
			const FFit Fit = Evaluate(Crack, Size, Poses[I], 0.);
			return Fit.Contact + Fit.Depth + Fit.Size + double(Fit.bTouching) + double(Fit.bSeated);
		});
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbGeometryBenchmark, "TradDadVR.Performance.Geometry",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbGeometryBenchmark::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = BenchmarkCrag();
	if (!TestNotNull(TEXT("Run in game world"), Wall)) return false;
	if (!TestTrue(TEXT("Start at Hallinden"), Wall->GetClimbLevel() == EClimbLevel::Hallinden)) return false;

	// Count the geometry held by the game and enabled for submission before
	// any per-view culling. This does not measure rendered triangles or GPU time.
	TInlineComponentArray<UProceduralMeshComponent*> Meshes(Wall);
	for (auto* Mesh : Meshes)
	{
		int32 Vertices = 0, Triangles = 0, Enabled = 0;
		uint64 Bytes = 0;
		for (int32 I = 0; I < Mesh->GetNumSections(); ++I)
		{
			const FProcMeshSection& S = *Mesh->GetProcMeshSection(I);
			Vertices += S.ProcVertexBuffer.Num();
			Triangles += S.ProcIndexBuffer.Num() / 3;
			if (S.bSectionVisible) Enabled += S.ProcIndexBuffer.Num() / 3;
			Bytes += S.ProcVertexBuffer.GetAllocatedSize() + S.ProcIndexBuffer.GetAllocatedSize();
		}
		AddInfo(FString::Printf(TEXT("Benchmark %s: %d vertices, %d triangles, %d enabled, %.2f MiB of mesh arrays"),
			*Mesh->GetName(), Vertices, Triangles, Enabled, Bytes / (1024. * 1024.)));
	}
	return TestTrue(TEXT("Procedural environment is present"), !Meshes.IsEmpty());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeMeshBenchmark, "TradDadVR.Performance.RopeMesh",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeMeshBenchmark::RunTest(const FString& Parameters)
{
	// Rebuild the lead and free tail with their real tube layout. Vary the
	// start of the rope to rule out caching the entire surface between frames.
	constexpr int32 Rings = 320, Tail = 15, Sides = 8, Frames = 120;
	TArray<FVector> Path;
	for (int32 I = 0; I < Rings; ++I)
		Path.Emplace(-34. + 2. * FMath::Cos(.12 * I), 11. * FMath::Sin(.06 * I), 2900. - 9. * I);
	const auto Build = [&](int32 Frame)
	{
		Path[0].Y = .05 * (Frame % 40);
		FClimbMesh Mesh((Rings + Tail) * (Sides + 1));
		Mesh.Tube(Path, .53, FLinearColor::White, Sides, FVector::RightVector, 0., 6.66, FClimbMesh::ECaps::EndOnly);
		Mesh.Tube(MakeConstArrayView(Path.GetData(), Tail), .53, FLinearColor::White, Sides,
			FVector::UpVector, 0., 6.66, FClimbMesh::ECaps::EndOnly);
		return Mesh.P[Frame].Y + Mesh.N[Frame].X + Mesh.UV.Last().Y + Mesh.Indices.Num();
	};
	double Reference = 0.;
	for (int32 I = 0; I < Frames; ++I) Reference += Build(I);
	TArray<double, TInlineAllocator<5>> Times;
	for (int32 Pass = 0; Pass < 5; ++Pass)
	{
		const double Start = FPlatformTime::Seconds();
		double Result = 0.;
		for (int32 I = 0; I < Frames; ++I) Result += Build(I);
		Times.Add((FPlatformTime::Seconds() - Start) * 1.e6 / Frames);
		TestEqual(TEXT("The moving rope is repeatable"), Result, Reference);
	}
	Times.Sort();
	AddInfo(FString::Printf(TEXT("Benchmark RopeMesh: median %.3f us/frame for %d rings, checksum %.9f"),
		Times[2], Rings + Tail, Reference));
	return FMath::IsFinite(Reference);
}
#endif
