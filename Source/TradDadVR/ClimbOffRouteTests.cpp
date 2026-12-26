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
				const int32 Type = Chip.bSloper ? 1 : FMath::Abs(Tilt) > 1. ? 2 : 0;
				const bool bTrySwing = !bSwung && Type == 0 && Level == EClimbLevel::Hallinden &&
					Chip.Bounds.Min.Z > 2550. && Chip.Bounds.Min.Y > 1900. && Chip.Bounds.Max.Y < 4050.;
				if (Tried[Type] >= 32 && !bTrySwing) continue;
				++Tried[Type];
				FVector Target = .5 * (V[Lip + 1].Position + V[Lip + 2].Position);
				if (Chip.bSloper) Target = .5 * Target + .25 * (V[Lip - W + 1].Position + V[Lip - W + 2].Position);
				const FQuat Turn(FVector::ForwardVector, Tilt);
				FTransform Pose;
				auto Catch = [&]()
				{
					for (double Pitch : {59., 45., 72.})
					for (double X : {-6., -8., -4.5, -9.5})
					for (double Z : {-4., -3., -5., -2., -6.})
					{
						const FVector Offset = Turn.RotateVector(Chip.bSloper ? FVector(-1.5, 0., 0.) : FVector(X, 0., Z));
						const FQuat Rotation = Chip.bSloper ? FQuat::Identity : Turn * FRotator(Pitch, 0., 0.).Quaternion();
						Pose = FTransform(Rotation, Target + Offset);
						FClimbContact Contact;
						const auto Grip = Cliff->FindFaceGrip(Pose, true, Contact);
						if (Contact.bOffRoute && Contact.Quality > 0.f && Grip != EClimbGrip::Free &&
							(Chip.bSloper ? Grip == EClimbGrip::Sloper : Contact.FingerCount >= 2)) return true;
						if (Chip.bSloper) return false;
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
	TestTrue(TEXT("Caught a chip on the open Hallinden slab"), bSwung);
	return true;
}
#endif
