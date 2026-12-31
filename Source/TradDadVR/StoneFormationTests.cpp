#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BirchBlockTests.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFormationTest, "TradDadVR.Climbing.Formation",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFormationTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };

	Wall->SetClimbLevel(EClimbLevel::BirchSlab);
	const FTransform Frame = Wall->GetActorTransform();
	// Follow the oblique split between the taller two stones. Discover
	// the opening from the outside, then use an actual moving wrist and
	// the folded, inserted, released cam used by the interactive demo.
	int32 Shared = 0;
	for (double Z = 172.; Z <= 196.; Z += 2.)
	{
		double U = 0.;
		const auto* Slot = FBirchBlockSample::BetweenPlates(**Wall, Z, U);
		if (!Slot) continue;
		const FBirchBlockSample Sample{*Slot, U};
		FClimbMotion Motion;
		Protection::FPiece Piece;
		if (Sample.Jam(**Wall, {0., 0., 163.}, Motion) && Sample.PlaceRed(**Wall, Piece) &&
			&Wall->CrackAt(Piece.Head.GetLocation()) == Slot) ++Shared;
	}
	TestTrue(TEXT("A hand and a cam both fit between the two independent plates"), Shared >= 3);

	for (const bool Shallow : {false, true})
	{
		const FTransform Pose(FRotator(59., 0., 0.), FBirchBlockSample::SilverPlate(Shallow));
		FClimbMotion Motion;
		const auto& Held = Motion.Hands[1];
		TestTrue(TEXT("A single exposed plate takes both a deep curl and a shallow edge"),
			FBirchBlockSample::TakeFace(**Wall, {0., 0., 163.}, Pose * Frame, Motion) &&
			Held.Grip == EClimbGrip::Ledge && Held.Contact.IsCrimp(Held.Grip) == Shallow &&
			(Shallow ? Held.Contact.DepthCm < 3.f : Held.Contact.DepthCm > 4.f));
	}

	// Measure actual controller approaches. Only count the contact when
	// the pads resolve back to triangles of this piece, clear of a seam.
	int32 Pieces = 0, Crimps = 0, Jugs = 0, Slopers = 0, Gaps = 0, PadChecks = 0, Blocked = 0;
	// Turn the wrist just inside the small cavity. The exposed lip to
	// the side should still behave as an ordinary edge.
	FClimbContact Fingers;
	FTransform Wrist(FRotator(59., 0., 0.), FVector(17., 146.5, 206.));
	const EClimbGrip Curl = Wall->FindFaceGrip(Wrist * Frame, false, Fingers);
	TestTrue(TEXT("Three pads curl under a close ceiling"), Fingers.bFingerPocket &&
		Fingers.FingerCount == 3 && Curl == EClimbGrip::Ledge && !Fingers.IsCrimp(Curl));
	FClimbMotion Pocket;
	TestTrue(TEXT("A tracked hand takes the same pocket"),
		FBirchBlockSample::TakeFace(**Wall, {0., 0., 163.}, Wrist * Frame, Pocket) &&
		Pocket.Hands[1].Contact.bFingerPocket);
	Wrist.AddToTranslation(FVector(0., -5., 0.));
	TestTrue(TEXT("A neighbouring lip with exposed fingers stays an edge"),
		Wall->FindFaceGrip(Wrist * Frame, false, Fingers) == EClimbGrip::Ledge && !Fingers.bFingerPocket);
	const FTransform AbovePlate(FVector(10.248, 510.227, 178.291));
	TestTrue(TEXT("A projecting lip obstructs the heel below this smooth patch"),
		Wall->FindFaceGrip(AbovePlate * Frame, false, Fingers) != EClimbGrip::Sloper);
	for (const auto& Band : Wall->Bands)
	{
		const auto& Mesh = Band.Surface();
		const auto& I = Mesh.ProcIndexBuffer;
		const auto& V = Mesh.ProcVertexBuffer;
		auto Vertex = [&](int32 K) { return V[I[K]].Position; };
		Gaps += Band.Splits->Num();

		for (const FStonePart& Part : Band.Parts)
		{
			const FVector Centre = Part.Bounds.GetCenter();
			if (Centre.Z > 730.) continue;
			bool Crimp = false, Jug = false, Sloper = false;
			++Pieces;
			auto OnPart = [&](const FVector& WorldPoint)
			{
				const FVector P = Frame.InverseTransformPosition(WorldPoint);
				if (!Part.Bounds.ExpandBy(.8).IsInsideOrOn(P)) return false;
				const auto& Seam = FClimbCrack::NearestAt(P, EClimbLevel::BirchSlab);
				if (FMath::Abs(P.Y - Seam.Point(P.Z).Y) < 23.) return false;
				for (int32 K = Part.First; K < Part.End; K += 3)
					if (FMath::ClosestPointOnTriangleToPoint(P, Vertex(K), Vertex(K+1), Vertex(K+2)).Equals(P, .8)) return true;
				return false;
			};
			auto Grasp = [&](const FTransform& Pose, EClimbGrip Expected, FClimbContact& Pads)
			{
				FClimbMotion Motion;
				if (!FBirchBlockSample::TakeFace(**Wall, {0., 0., 163.}, Pose * Frame, Motion)) return false;
				const auto& Held = Motion.Hands[1];
				if (Held.Grip != Expected || !OnPart(Held.Contact.Point)) return false;
				Pads = Held.Contact;
				for (int32 Finger = 0; Finger < 4; ++Finger)
				{
					if (Expected != EClimbGrip::Ledge || Pads.FingerDepth[Finger] <= 0.) continue;
					FClimbContact Surface;
					const FVector CentrePad = Pads.Pads[Finger];
					if (!Wall->FindSloper(CentrePad, Surface, true)) continue;
					++PadChecks;
					if (Frame.InverseTransformVectorNoScale(CentrePad - Surface.Point).X > .051 && ++Blocked <= 3)
						AddInfo(FString::Printf(TEXT("Blocked pad %s behind %s on hold %s"),
							*CentrePad.ToString(), *Surface.Point.ToString(), *Pads.Point.ToString()));
				}
				return true;
			};
			for (int32 K = Part.First; K < Part.End; K += 3)
			{
				const FVector A = Vertex(K), B = Vertex(K+1), C = Vertex(K+2);
				const FVector N = ((C - A) ^ (B - A)).GetSafeNormal();
				if (N.Z < .26) continue;
				const FVector P = (A + B + C) / 3.;
				FClimbContact Pads;
				const FTransform Palm(P - FVector(1., 0., 0.));
				if (!Sloper && N.X < -.39 && Wall->FindFaceGrip(Palm * Frame, false, Pads) == EClimbGrip::Sloper &&
					Grasp(Palm, EClimbGrip::Sloper, Pads))
					Sloper = true;
				if (N.Z < .64 || (Jug && Crimp)) continue;
				const FVector Lip = A.X <= B.X && A.X <= C.X ? A : B.X < C.X ? B : C;
				for (double Reach : {4., 6., 8.})
				for (double Drop : {3., 5., 7.})
				{
					const FTransform Pose(FRotator(59., 0., 0.), Lip - FVector(Reach, 0., Drop));
					const auto Grip = Wall->FindFaceGrip(Pose * Frame, false, Pads);
					if (Grip != EClimbGrip::Ledge || !OnPart(Pads.Point) || !Grasp(Pose, Grip, Pads)) continue;
					Crimp |= Pads.IsCrimp(Grip);
					Jug |= Pads.Quality > .68f && !Pads.bFingerPocket && !Pads.IsCrimp(Grip);
				}
			}
			Crimps += Crimp;
			Jugs += Jug;
			Slopers += Sloper;
		}
	}
	AddInfo(FString::Printf(TEXT("Birch pieces %d, shallow %d, deep %d, palms %d, gaps %d, shared hand and gear %d"),
		Pieces, Crimps, Jugs, Slopers, Gaps, Shared));
	AddInfo(FString::Printf(TEXT("Checked %d individual loaded pads against the rock"), PadChecks));
	TestTrue(TEXT("Sampled pad clearance on multiple pieces"), PadChecks >= 20);
	TestEqual(TEXT("Each loaded pad remains outside the supporting wall"), Blocked, 0);
	TestTrue(TEXT("Multiple shallow edges well away from seams"), Crimps >= 3);
	TestTrue(TEXT("Multiple deep grips well away from seams"), Jugs >= 3);
	return TestTrue(TEXT("Multiple open palm supports well away from seams"), Slopers >= 3);
}
#endif
