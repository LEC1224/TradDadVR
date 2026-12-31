#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbRope.h"
#include "CragScatter.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbOffRouteTest, "TradDadVR.Climbing.OffRoute",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbOffRouteTest::RunTest(const FString&)
{
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Cliff(World);
	if (!TestTrue(TEXT("Cliff has spawned"), bool(Cliff))) return false;
	const auto Original = Cliff->GetClimbLevel();
	ON_SCOPE_EXIT { Cliff->SetClimbLevel(Original); };

	bool bSwung = false;
	for (const auto Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::RavensEdge,
		EClimbLevel::ElCapitan, EClimbLevel::Freerider})
	{
		Cliff->SetClimbLevel(Level);
		if (IsElCap(Level)) Cliff->UpdateDetail(16000.);
		int32 Tried[3] = {}, Held[3] = {};
		for (const auto& Band : Cliff->Bands)
		{
			const auto& V = Band.Surface().ProcVertexBuffer;
			for (const auto& Chip : Band.Chips)
			{
				if (IsElCap(Level) && FMath::Abs(Chip.Bounds.Min.Z - 16000.) > 1150.) continue;
				if (Chip.Bounds.Min.Z < 240.) continue;
				constexpr int32 W = FClimbChip::Width;
				const int32 Lip = Chip.Start + 2 * W;
				const FVector Direction = V[Lip + 2].Position - V[Lip + 1].Position;
				const double Tilt = FMath::Atan2(Direction.Z, Direction.Y);
				// Choose test approaches from the actual width of the facet
				// projected on the wall. The mesh contains no grip flag.
				const FVector Run = V[Lip + 1].Position - V[Lip - W + 1].Position;
				const bool Broad = FMath::Square(Run.Y) + FMath::Square(Run.Z) >= 16.;
				const int32 Type = Broad ? 1 : FMath::Abs(Tilt) > 1. ? 2 : 0;
				const bool bTrySwing = !bSwung && Type == 0 && Level == EClimbLevel::Hallinden &&
					Chip.Bounds.Min.Z > 2550. && Chip.Bounds.Min.Y > 1900. && Chip.Bounds.Max.Y < 4050.;
				if (Tried[Type] >= 32 && !bTrySwing) continue;
				++Tried[Type];
				FVector Target = .5 * (V[Lip + 1].Position + V[Lip + 2].Position);
				if (Broad) Target = .5 * Target + .25 * (V[Lip - W + 1].Position + V[Lip - W + 2].Position);
				const FQuat Turn(FVector::ForwardVector, Tilt);
				FTransform Pose;
				auto Catch = [&]()
				{
					for (double Pitch : {59., 45., 72.})
					for (double X : {-6., -8., -4.5, -9.5})
					for (double Z : {-4., -3., -5., -2., -6.})
					{
						const FVector Offset = Turn.RotateVector(Broad ? FVector(-1.5, 0., 0.) : FVector(X, 0., Z));
						const FQuat Rotation = Broad ? FQuat::Identity : Turn * FRotator(Pitch, 0., 0.).Quaternion();
						Pose = FTransform(Rotation, Target + Offset);
						FClimbContact Contact;
						const auto Grip = Cliff->FindFaceGrip(Pose, true, Contact);
						if (Contact.bOffRoute && Contact.Quality > 0.f && Grip != EClimbGrip::Free &&
							(Broad ? Grip == EClimbGrip::Sloper : Contact.FingerCount >= 2)) return true;
						if (Broad) return false;
					}
					return false;
				};
				if (!Catch()) continue;
				++Held[Type];
				if (!bTrySwing) continue;
				const FVector Head(0., 0., 163.);
				constexpr float Dt = 1.f / 90.f;
				FClimbMotion M;
				M.Origin = Target - Head - FVector(46., 0., 0.);
				FClimbInput Input[2] = {{Pose.GetLocation() - M.Origin, 1.f, true, Pose.GetRotation()}, {}};
				FClimbRope Rope;
				Rope.AnchorClip = 0;
				Rope.bLoaded = Rope.bHanging = true;
				Rope.Anchor = FClimbRope::Tie(M.Origin + Head) + FVector(-20., 0., 920.);
				Rope.LeadLength = 904.;
				M.Step(**Cliff, Input, Head, Dt, &Rope);
				if (!M.Hands[0].IsHolding() || !M.Hands[0].Contact.bOffRoute) continue;
				TestTrue(TEXT("The rope remains loaded at the catch"), Rope.bLoaded && Rope.bHanging);
				const auto Planted = M;
				for (double Sign : {-1., 0., 1.})
				{
					M = Planted;
					Rope.Velocity = FVector::ZeroVector;
					Rope.SwingTime = 0.;
					Input[0].Palm = Pose.GetLocation() - M.Origin;
					Input[0].Squeeze = 1.f;
					for (int32 I = 0; I < 12; ++I)
					{
						Input[0].Palm.Y -= Sign * 1.85;
						M.Step(**Cliff, Input, Head, Dt, &Rope);
					}
					const double StartY = M.Origin.Y;
					Input[0].Squeeze = 0.f;
					for (int32 I = 0; I < 68; ++I) M.Step(**Cliff, Input, Head, Dt, &Rope);
					const double Travel = M.Origin.Y - StartY;
					AddInfo(FString::Printf(TEXT("Swing %.0f: %.1f cm beyond release"), Sign, Travel));
					TestTrue(TEXT("Only a deliberate pull creates a swing"), Sign ? Sign * Travel > 95. : FMath::Abs(Travel) < 3.);
					TestTrue(TEXT("No new fall or extra slack"), Rope.bHanging && Rope.bLoaded &&
						!M.IsFalling() && Rope.LeadLength == 904. && !M.Hands[0].IsHolding());
				}
				bSwung = true;
			}
		}
		AddInfo(FString::Printf(TEXT("Crag %d grips: %d/%d crimp, %d/%d sloper, %d/%d side"),
			int32(Level), Held[0], Tried[0], Held[1], Tried[1], Held[2], Tried[2]));
		for (int32 K : {0, 1, 2}) TestTrue(TEXT("Off-route features take real hand placements"), Held[K] > 0 && Held[K] * 2 >= Tried[K]);
	}
	TestTrue(TEXT("Caught a chip on the open Lindhallen slab"), bSwung);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbWallPressTest, "TradDadVR.Climbing.WallPress",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbWallPressTest::RunTest(const FString&)
{
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Cliff(World);
	if (!TestTrue(TEXT("Cliff has spawned"), bool(Cliff))) return false;
	const auto Original = Cliff->GetClimbLevel();
	ON_SCOPE_EXIT { Cliff->SetClimbLevel(Original); };
	Cliff->SetClimbLevel(EClimbLevel::Hallinden);

	// Find two bare palm-sized spots with a clear plumb line from the tie.
	// Start close to static extension to minimise recoil.
	const FVector Head(0., 0., 163.);
	const FQuat Flat = FRotator(90., 0., 0.).Quaternion();
	constexpr double Length = 600.;
	const FVector Drop(0., 0., Length + 981. * (Length + 36.) / (245. * 245.));
	FVector Origin, Palms[2];
	auto Panel = [&](double Y)
	{
		for (int32 I : {0, 1})
		{
			FClimbContact Surface;
			if (!Cliff->FindSloper({0., Y + (I ? 14. : -14.), 3100.}, Surface, true) ||
				Surface.bOffRoute || Surface.Normal.X > -.975) return false;
			Palms[I] = Surface.Point - FVector(1.5, 0., 0.);
			FTransform AtWall(Flat, Palms[I]);
			FClimbContact Contact;
			if (Cliff->SeatFaceGrip(AtWall, I == 0, Contact) != EClimbGrip::Free) return false;
		}
		Origin = (Palms[0] + Palms[1]) * .5 + FVector(-41., 0., 18.) - Head;
		const FVector Tie = FClimbRope::Tie(Origin + Head);
		double At;
		return Cliff->RopeIntrusion(Tie, Tie + Drop, At) < .05 && Cliff->FaceDepth(Origin + Head) > Origin.X + 25.;
	};
	bool bFound = false;
	for (double Y = 2210.; Y < 4100. && !bFound; Y += 13.) bFound = Panel(Y);
	if (!TestTrue(TEXT("Found blank granite on Lindhallen"), bFound)) return false;

	auto Run = [&](int32 Hz, int32 Mask, double Speed)
	{
		const float Dt = 1.f / Hz;
		FClimbMotion M;
		M.Origin = Origin;
		FClimbRope Rope;
		Rope.bLoaded = Rope.bHanging = true;
		Rope.AnchorClip = 0;
		Rope.LeadLength = Length;
		Rope.Anchor = FClimbRope::Tie(Origin + Head) + Drop;
		FClimbInput Input[2];
		for (int32 I : {0, 1})
			Input[I] = {Palms[I] - Origin - FVector(3., 0., 0.), 0.f, bool(Mask & (1 << I)), Flat};
		auto Step = [&]() { M.Step(**Cliff, Input, Head, Dt, &Rope); };
		Step();
		if (!Speed)
		{
			Input[0].Palm.X += 7.;
			M.bRebaseGrips = true;
			Step();
			Input[0].bTracked = false;
			Step();
			Input[0].bTracked = true;
			Input[0].Palm.X += 8.;
			Step();
			for (int32 J = 0; J < Hz / 4; ++J) Step();
			const auto& Palm = M.Hands[0];
			const FVector Placed = Palm.PalmWorld.GetLocation();
			TestTrue(FString::Printf(TEXT("An idle hand stays outside the wall (palm %.2f, bed %.2f, preview %d, press %d)"),
				Placed.X, Cliff->FaceDepth(Placed), int32(Palm.Preview), Palm.bWallPress),
				Placed.X < Cliff->FaceDepth(Placed));
			// Gravity is integrated before spring damping, so even a vertical
			// line settles a fraction of a cm from its analytical extension.
			// Compare with identical substeps and no controller contact.
			FClimbMotion Free;
			Free.Origin = Origin;
			FClimbRope Plumb;
			Plumb.bLoaded = Plumb.bHanging = true;
			Plumb.AnchorClip = 0;
			Plumb.LeadLength = Length;
			Plumb.Anchor = Rope.Anchor;
			const FClimbInput Idle[2] = {};
			for (int32 J = 0; J < 4 + Hz / 4; ++J) Free.Step(**Cliff, Idle, Head, Dt, &Plumb);
			TestTrue(TEXT("Idle contact adds no motion during tracking loss or recovery"),
				M.Origin.Equals(Free.Origin, .001) && Rope.Velocity.Equals(Plumb.Velocity, .001));
			Input[0].bUsingGear = true;
			Input[0].Palm.X += 8.;
			Step();
			TestFalse(TEXT("Gear hand cannot push"), M.Hands[0].bWallPress);
			Input[0].bUsingGear = false;
			Input[0].Palm.X += 4.;
			Step();
			Input[0].Palm.X += 33.;
			Step();
			return Origin.X - M.Origin.X;
		}
		bool bContact[2] = {};
		for (int32 J = 0; J < Hz / 5; ++J)
		{
			for (auto& Hand : Input) Hand.Palm.X += Speed * Dt;
			Step();
			for (int32 I : {0, 1}) bContact[I] |= M.Hands[I].bWallPress;
		}
		TestTrue(TEXT("Only the pressing palms brace"), (int32(bContact[0]) + 2 * int32(bContact[1])) == Mask);
		const double Stroke = Origin.X - M.Origin.X;
		for (auto& Hand : Input) Hand.Palm.X -= 20.;
		for (int32 J = 0; J < Hz / 3; ++J) Step();
		const double Travel = Origin.X - M.Origin.X;
		AddInfo(FString::Printf(TEXT("Wall press at %d Hz, hands %d, speed %.0f: %.1f cm during, %.1f cm total"),
			Hz, Mask, Speed, Stroke, Travel));
		TestTrue(TEXT("Outward stroke continues after withdrawal"), Stroke > 3. && Travel > Stroke + 3.);
		TestTrue(TEXT("The loaded rope still supports the climber without a grip or hoist"),
			Rope.bLoaded && Rope.bHanging && Rope.LeadLength == Length && !M.IsFalling() &&
			!M.Hands[0].IsHolding() && !M.Hands[1].IsHolding() && !M.Hands[0].bWallPress && !M.Hands[1].bWallPress &&
			M.Origin.Z < Origin.Z + 4. && FMath::Abs(M.Origin.Y - Origin.Y) < .5);
		return Travel;
	};
	const double One = Run(90, 1, 100.);
	TestTrue(TEXT("A harder push creates more clearance"), One > 25. && One > Run(90, 2, 50.) + 8.);
	TestTrue(TEXT("Pushing together does not double the launch speed"), FMath::Abs(Run(90, 3, 100.) - One) < 2.);
	for (int32 Hz : {60, 120})
		TestTrue(TEXT("Similar motion across refresh rates"), FMath::Abs(Run(Hz, 2, 100.) - One) < 3.);
	TestTrue(TEXT("No kick on rebase, tracking recovery or gear release"), FMath::Abs(Run(90, 1, 0.)) < .25);
	return true;
}
#endif
