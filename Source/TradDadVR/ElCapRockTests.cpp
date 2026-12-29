#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCapTestRoutes.h"
#include "CragWall.h"
#include "ElCapRoute.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProtectionRack.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapRouteTest, "TradDadVR.Climbing.ElCapitan.Survey",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FElCapRouteTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapRouteTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Level = ElCap::TestRoute(Parameters);
	const auto Cracks = FClimbCrack::All(Level);
	const auto& Line = Cracks[ElCap::Main];
	TestEqual(TEXT("900 m of real altitude"), Line.Height, 90000.f);
	if (Level == EClimbLevel::Freerider)
	{
		const auto& NoseLine = ElCap::Survey()[ElCap::Main];
		for (float Lip : ElCap::Belays)
			TestTrue(TEXT("Slow Rider has its own rock and anchors"), FVector::Dist(Line.Point(Lip), NoseLine.Point(Lip)) > 100.);
		int32 FistMoves = 0, Stacks = 0;
		for (float Z = ElCap::Bottom(9); Z < ElCap::Top(9); Z += 20.f)
		{
			const float Width = ElCap::Read(Line, Z).Width;
			if (Width >= FClimbContact::FistWidthCm) ++FistMoves;
			if (Width >= 8.55f) ++Stacks;
		}
		TestTrue(TEXT("The Monster takes sustained fists and thumb stacks"), FistMoves > 100 && Stacks > 0);
		TestTrue(TEXT("The Boulder Problem leaves the seam above a pin scar"), !Line.IsOpen(52000.) &&
			ElCap::Read(Line, 50700.).Width < 3.4f);
		for (float Z : {6500.f, 9900.f})
		{
			TestTrue(TEXT("Freeblast slabs recede at least 1 m over 10 m of climbing"),
				Line.MouthX(Z + 1000.) - Line.MouthX(Z) > 100.);
			for (int32 I = ElCap::Main - 1; I <= ElCap::Main + 1; ++I)
				for (float H = Z; H < Z + 1000.f; H += 20.f)
					TestFalse(TEXT("No through cracks on the polished panels"), Cracks[I].IsOpen(H));
		}
		TestTrue(TEXT("Cross left below Round Table"), Line.Point(66500.).Y - Line.Point(71900.).Y > 800.);
	}
	else
	{
		const auto& Rail = ElCap::Traverses(Level)[0];
		TestTrue(TEXT("Great Roof exits to the right of a horizontal traverse"), Rail.ToY - Rail.FromY > 370.);
	}
	float Sum = 0.f;
	double Shortest = DBL_MAX, Longest = 0.;
	int32 Finger = 0, Hand = 0, Fist = 0;
	for (int32 P = 0; P < ElCap::PitchCount; ++P)
	{
		const float Base = ElCap::Bottom(P), End = ElCap::Top(P);
		TestTrue(TEXT("Pitch is 30 to 60 m"), End - Base >= 3000.f && End - Base <= 6000.f);
		Sum += End - Base;
		// Include every turn in the surveyed fracture and the full 90 cm
		// step from the previous lip to the start of the next crack.
		double Length = 0.;
		auto Last = Line.Point(Base);
		if (P > 0)
		{
			Length += 90.;
			Last.X += 90.;
		}
		for (float Z = Base + ElCap::Interval; Z <= End; Z += ElCap::Interval)
		{
			const auto Next = Line.Point(Z);
			Length += FVector::Distance(Last, Next);
			Last = Next;
		}
		Shortest = FMath::Min(Shortest, Length);
		Longest = FMath::Max(Longest, Length);
		TestTrue(FString::Printf(TEXT("Pitch %d seam length %.2f m within 30 to 60 m"), P + 1, .01 * Length),
			Length >= 3000. && Length <= 6000.);
		TestEqual(TEXT("A belay is the start of the next pitch"), ElCap::PitchAt(Base), P);
		if (P > 0) TestTrue(TEXT("A real step separates the two mouths at the station"),
			FMath::IsNearlyEqual(Line.MouthX(Base + .01) - Line.MouthX(Base), 90., .02));
		int32 Gaps = 0, MaxGap = 0;
		for (float Z = Base + 16.f; Z < End - 10.f; Z += 8.f)
		{
			const auto S = ElCap::Read(Line, Z);
			const FVector Palm = Line.Point(Z) + FVector(S.Width < 3.4f ? -6.5 : 4., 0., 0.);
			const FRotator Rotation = S.Width >= 6.f ? FRotator(72., 0., 0.) : FRotator(S.Width < 3.4f ? 0. : 20., 0., 90.);
			FTransform Frame(Rotation, Palm);
			FClimbContact Contact;
			const auto Grip = FClimbingHand::MeasureJam(Frame, false, EClimbGrip::Free, Contact, Level);
			if (Grip == EClimbGrip::FingerJam) ++Finger;
			else if (IsFist(Grip)) ++Fist;
			else if (IsJam(Grip)) ++Hand;
			// The ascent test requires face grips and horizontal handoffs
			// through the designed interruptions. Check ordinary cracks here.
			Gaps = IsJam(Grip) || ElCap::MoveAt(Level, Z, 65.f) != ElCap::EMove::Crack ? 0 : Gaps + 1;
			MaxGap = FMath::Max(MaxGap, Gaps);
			for (int32 I = 1; I < Cracks.Num(); ++I)
			{
				const bool bDoubleCrack = Level == EClimbLevel::Freerider && I == ElCap::Main && Z < 940.f;
				if (Cracks[I].Point(Z).Y - Cracks[I - 1].Point(Z).Y < (bDoubleCrack ? 48. : 95.))
				{
					AddError(FString::Printf(TEXT("Crowded columns at %.2f m"), Z * .01f));
					return false;
				}
			}
		}
		TestTrue(*FString::Printf(TEXT("P%d: longest missing series %d cm"), P + 1, MaxGap * 8), MaxGap * 8 <= 32);
	}
	AddInfo(FString::Printf(TEXT("Surveyed crack length per pitch %.2f to %.2f m"), .01 * Shortest, .01 * Longest));
	AddInfo(FString::Printf(TEXT("Survey grips: %d finger, %d hand, %d fist"), Finger, Hand, Fist));
	TestTrue(TEXT("Three distinct techniques across the wall"), Finger > 0 && Hand > 0 && Fist > 0);
	TestEqual(TEXT("No unaccounted space between pitches"), Sum, 90000.f);
	return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapRockTest, "TradDadVR.Climbing.ElCapitan.Wall",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FElCapRockTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapRockTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Route = ElCap::TestRoute(Parameters);
	AClimbingCrag* Wall = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) Wall = *It;
	}
	if (!TestNotNull(TEXT("Game world has a crag"), Wall)) return false;
	const auto Previous = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Previous); };
	const double Begin = FPlatformTime::Seconds();
	Wall->SetClimbLevel(Route);
	const double Ready = FPlatformTime::Seconds();
	if (!TestEqual(TEXT("One independently bounded face per pitch"), Wall->PitchFaces.Num(), ElCap::PitchCount)) return false;
	for (const auto& Face : Wall->PitchFaces)
	{
		const auto* Section = Face->GetProcMeshSection(0);
		TestTrue(TEXT("No distant component spans more than one pitch"),
			Section && Section->SectionLocalBox.GetSize().Z <= 6000. && Face->Bounds.BoxExtent.Z <= 3000.);
	}
	const int32 Pool = Wall->Tiles.Num();
	TestTrue(TEXT("A bounded group of tiles covers the entire climb"), Pool > 0 && Pool < 12);
	const auto& Line = ElCap::Survey(Route)[ElCap::Main];
	int32 MaxVertices = 0;
	bool bNut = false, bCam = false;
	for (float Eye : {163.f, 863.f, 1252.f, 1703.f, 1170.f, 35590.f, 69524.f, 77742.f, 89950.f, 90163.f, 163.f})
	{
		Wall->UpdateDetail(Eye);
		TestEqual(TEXT("Reuses the tile pool"), Wall->Tiles.Num(), Pool);
		int32 Vertices = 0;
		for (const auto& Band : Wall->Bands)
		{
			const auto& V = Band.Surface().ProcVertexBuffer;
			Vertices += V.Num();
			const int32 Row = (Band.Rows / 2) * Crag::Stride + Crag::HalfColumns;
			const FVector A = V[Row - Crag::MouthColumn].Position;
			const FVector B = V[Row + Crag::MouthColumn].Position;
			const auto Mouth = Line.Section(A.X, A.Z);
			TestTrue(TEXT("Visible lips match the jam solver"), FMath::Abs(A.Y - Mouth.X) < .02 &&
				FMath::Abs(B.Y - Mouth.Y) < .02 && (!Line.IsOpen(A.Z) || FMath::Abs(A.X - Line.MouthX(A.Z)) < .02));
			for (const auto& Next : Wall->Bands)
			{
				if (Next.Bottom != Band.Top || Band.LipStride) continue;
				const auto& Above = Next.Surface().ProcVertexBuffer;
				for (int32 U = 0; U < Crag::Stride; ++U)
				{
					if (!V[Band.Rows * Crag::Stride + U].Position.Equals(Above[U].Position, .001))
					{
						AddError(FString::Printf(TEXT("Open edge at %.2f m, column %d"), Band.Top / 100., U));
						return false;
					}
				}
			}
			for (const auto& Joint : *Band.Splits)
			{
				if (bNut && bCam) break;
				const auto& Crack = Joint.Crack;
				if (Crack.Height < 14.) continue;
				const double Z = Crack.Height * .5;
				for (const auto& Size : Protection::Catalogue())
				{
					if (Size.bCam ? bCam : bNut) continue;
					FVector P = Crack.Point(Z) + FVector(4.5, 0., 0.);
					const FVector2D Gap = Crack.Section(P.X, Z);
					P.Y = .5 * (Gap.X + Gap.Y);
					const FVector Axle = Crack.Point(Z - 1.) - Crack.Point(Z + 1.);
					const FQuat Orientation = FRotationMatrix::MakeFromZX(FVector::ForwardVector, Axle).ToQuat();
					FTransform Head = FTransform(Orientation, P) * Crack.Frame();
					if (Size.bCam) Protection::OpenCam(Crack, Size, Head, 1., 0.);
					if (Protection::Evaluate(Crack, Size, Head, 0.).bSeated)
						(Size.bCam ? bCam : bNut) = true;
				}
			}
		}
		MaxVertices = FMath::Max(MaxVertices, Vertices);
		for (double Dz : {-600., 0., 600.})
		{
			const double Z = FMath::Clamp(Eye + Dz, 9., 89999.);
			for (double Y : {-960., -54., 51., 841.})
			{
				FClimbContact Contact;
				const FVector Probe = Line.Point(Z) + FVector(0., Y, 0.);
				TestTrue(*FString::Printf(TEXT("Rock within reach at Y %.2f, Z %.2f"), Probe.Y, Z),
					Wall->FindSloper(Probe, Contact, true) || FMath::Abs(Probe.Y - Wall->CrackAt(Probe).Point(Z).Y) < 12.);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Wall ready %.2f ms; at most %d resident fine vertices; cross joint nut %d, cam %d"),
		(Ready - Begin) * 1000., MaxVertices, bNut, bCam));
	TestTrue(TEXT("Horizontal protection can bear on the actual folds"), bNut || bCam);
	TestTrue(TEXT("Resident mesh stays below half a million vertices"), MaxVertices < 500000);
	for (const auto& Rail : ElCap::Traverses(Route))
	{
		if (!Rail.RoofDepth) continue;
		Wall->UpdateDetail(Rail.Z);
		const double Mid = .5 * (Rail.FromY + Rail.ToY);
		const double Under = Wall->FaceDepth({Rail.X, Mid, Rail.Z - 15.});
		const double Over = Wall->FaceDepth({Rail.X, Mid, Rail.Z + 115.});
		const double Exit = Wall->FaceDepth({Rail.X, Rail.ToY + FMath::Sign(Rail.ToY - Rail.FromY) * 25., Rail.Z + 115.});
		TestTrue(FString::Printf(TEXT("Roof at %.2f m projects %.1f cm over the traverse, exit clearance %.1f cm"),
			Rail.Z * .01, Under - Over, Exit - Under),
			Under - Over > .45 * Rail.RoofDepth && FMath::Abs(Exit - Under) < 14.);
		if (Route == EClimbLevel::ElCapitan)
		{
			// Inspect the actual curled edges on the streamed surface. A
			// level extrusion or texture-only break should fail this check.
			int32 Flakes = 0;
			double Low = Rail.Z, High = Rail.Z;
			for (const auto& Band : Wall->Bands)
			{
				if (Rail.Z < Band.Bottom || Rail.Z >= Band.Top) continue;
				const auto& V = Band.Surface().ProcVertexBuffer;
				for (int32 Row = Crag::RowsPerBed - 1; Row < Band.Rows; Row += Crag::RowsPerBed)
				{
					bool bUnder = false;
					for (int32 U = 0; U < Crag::Stride; ++U)
					{
						const int32 Front = Row * Crag::Stride + U;
						const FVector& Lip = V[Front].Position;
						if (Lip.Y < Rail.FromY || Lip.Y > Rail.ToY || FMath::Abs(Lip.Z - Rail.Z) > 26.) continue;
						const FVector& Back = V[Front - Crag::Stride].Position;
						const bool bCurl = Lip.Z < Back.Z && Back.X > Lip.X + 4.;
						if (bCurl)
						{
							if (!bUnder) ++Flakes;
							Low = FMath::Min(Low, Lip.Z);
							High = FMath::Max(High, Lip.Z);
						}
						bUnder = bCurl;
					}
				}
			}
			AddInfo(FString::Printf(TEXT("Great Roof has %d separate undercuts spanning %.1f cm in height"), Flakes, High - Low));
			TestTrue(TEXT("The undercling line breaks into distinct rising and falling flakes"),
				Flakes >= 4 && High - Low > 13.);
		}
		for (float H = 60.f; H <= 148.f; H += .5f)
		{
			const FVector Eye(Rail.X - 43., Rail.ToY, Rail.Z + H);
			const double Clearance = Wall->FaceDepth(Eye) - Eye.X;
			if (!TestTrue(FString::Printf(TEXT("Exit at %.3f m has %.2f cm of head room"), Eye.Z * .01, Clearance),
				Clearance > 21.)) break;
		}
	}
	Wall->UpdateDetail(163.);
	// Read the same cell in all three states. A stale coarse depth must
	// not conceal a flake when the fine band arrives, or survive swapping
	// it back out. Both ends of a 50 m pitch need rope collision.
	const FVector Probe = Line.Point(68652.) + FVector(0., -51., 0.);
	const double Far = Wall->RockFront(Probe);
	TestTrue(TEXT("Distant geometry provides a finite rock front"), FMath::Abs(Far) < 1200.);
	Wall->UpdateDetail(Probe.Z);
	FClimbContact Surface;
	const double Near = Wall->RockFront(Probe);
	TestTrue(TEXT("Resident depth is recomputed from detailed triangles"),
		Wall->FindSloper(Probe, Surface, true) && Near <= Surface.Point.X + .01 &&
		FMath::Abs(Near - Far) > .01);
	Wall->UpdateDetail(Probe.Z + 5000.);
	TestEqual(TEXT("Distant depth recovers when the band is released"), Wall->RockFront(Probe), Far);
	double Along = 0.;
	const FVector A(Far + 8., Probe.Y - 1., Probe.Z);
	TestTrue(TEXT("A distant rope segment cannot pass through a slab"),
		Wall->RopeIntrusion(A, A + FVector(0., 2., 0.), Along) > 0.);
	double Floor;
	TestTrue(TEXT("Top out onto the real summit mesh"), Wall->WalkHeight(Line.Point(ElCap::Height) +
		FVector(142., 68., 0.), true, Floor) && FMath::Abs(Floor - ElCap::Height) < 10.);
	return true;
}
#endif
