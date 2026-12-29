#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbLedges.h"
#include "ClimbRoutes.h"
#include "Hallinden.h"
#include "Josemity.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRouteHoldTest, "TradDadVR.Climbing.Routes.Holds",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace RouteHolds
{
const FVector Head(0., 0., 163.);
constexpr float Dt = 1.f / 45.f;

struct FRig
{
	FClimbMotion Motion;
	FClimbInput Input[2];
};

// Probe the next handoff on a copy. Only a catch that supports the entire
// stroke changes the climber or the logbook. Skip the free arm's approach
// animation, retaining normal arm reach, squeeze, release and fatigue.
struct FRun
{
	const AClimbingCrag& Wall;
	const ClimbRoutes::FRoute& Line;
	ClimbRoutes::FAttempt Attempt;
	FRig Rig;
	int32 Moves = 0, Jams = 0, Tried = 0, Attached = 0;
	int32 RoofLocks = 0, Jugs = 0;
	int32 Fists = 0, TwinJams = 0, CruxEdges = 0, RoofJams = 0, Stacks = 0;
	int32 Crimps = 0;

	FRun(const AClimbingCrag& InWall, int32 Choice)
		: Wall(InWall), Line(ClimbRoutes::For(Wall.GetClimbLevel())[Choice])
	{
		Attempt.Start(Line.Level, Choice);
		auto& M = Rig.Motion;
		M.Origin = Line.Point(Head.Z) - Head - FVector(44., 0., 0.);
		if (Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Minaret)
			M.Origin = Wall.RouteStarts()[Choice].Feet;
		M.Origin.Z = M.GroundZ = Wall.GroundHeight(M.Origin);
	}

	// Step across the central stack on Tvåan, use the smaller slot
	// beside the wide bay, then return to the left-hand fist crack.
	double SideStep(double Z) const
	{
		Z -= Line.Crack().BaseZ;
		return Line.Partner == INDEX_NONE ? 0. :
			FMath::SmoothStep(1900., 2070., Z) * (1. - FMath::SmoothStep(2210., 2350., Z));
	}

	FVector Stance(double Z) const
	{
		const double Alpha = SideStep(Z);
		if (!Alpha) return Line.Crack().Point(Z);
		return FMath::Lerp(Line.Crack().Point(Z), FClimbCrack::All(Line.Level)[Line.Partner].Point(Z), Alpha);
	}

	bool Transfer(double Top, double Rise, double Outward = 0.)
	{
		Tried = Attached = 0;
		const bool bLip = Rise == 0. && Outward == 0.;
		const bool bVisor = Line.Level == EClimbLevel::Josemity;
		const bool bJug = bVisor && Outward == 0. && !Jugs && RoofJams > 0;
		const auto& Ceiling = bVisor ? Josemity::RoofSlot() : Haller::RoofSlot();
		const bool bSummit = Top == Line.Crack().Height;
		const int32 I = Moves % 2;
		const double Side = I ? 1. : -1.;
		const FVector Start = Rig.Motion.Origin;
		const FVector Eye = Start + Head;
		const FVector Shoulder(0., Side * 18., 143.);
		const FVector Next = Stance(Eye.Z + Rise);
		auto Try = [&](const FVector& Palm, FQuat Pose)
		{
			const FVector Pull = Outward > 0. ? FVector(-Outward, 0., Rise) : bLip ? FVector(0., 0., Palm.Z + 41. - Eye.Z) :
				Next - Eye - FVector(44., 0., 0.);
			FClimbInput Reach{Palm - Start, 1.f, true, Pose};
			const FVector Arm = Reach.Wrist() - Shoulder;
			if (Reach.Palm.X < 16. || Reach.Palm.X > 68. || Arm.Size() > 75. || (Arm - Pull).Size() > 75.)
				return false;
			++Tried;
			FRig Trial = Rig;
			FClimbMotion& M = Trial.Motion;
			FClimbInput& Hand = Trial.Input[I];
			const FClimbAnchor& Hold = M.Hands[I];
			auto Step = [&]() { return M.Step(Wall, Trial.Input, Head, Dt); };
			Hand = Reach;
			if (Step() != EClimbTransition::None) return false;
			if (Hold.Preview == EClimbGrip::FingerJam)
			{
				Hand.Rotation *= FRotator(0., 0., Side * 30.).Quaternion();
				if (Step() != EClimbTransition::None) return false;
				Hand.Palm.Z -= 4.;
				if (Step() != EClimbTransition::None) return false;
			}
			if (Line.Level == EClimbLevel::Greggered && Hold.Grip != EClimbGrip::Ledge) return false;
			if (!Hold.IsHolding() || !Line.OnLine(Hold.Contact.Point) ||
				(!M.HasFooting() && !M.Hands[1 - I].IsHolding())) return false;
			++Attached;
			if (bJug && Hold.Grip != EClimbGrip::Ledge) return false;
			if (Outward > 0. && ((!bVisor && Hold.Grip != EClimbGrip::HandJam) || Hold.Contact.Cross != &Ceiling))
				return false;
			if (bLip && (Hold.Grip != EClimbGrip::Ledge || FMath::Abs(Hold.Contact.Point.Z - Palm.Z - 5.) > 5.)) return false;
			if (Hold.MaxOriginZ < Start.Z + Pull.Z - 2.) return false;

			// Trying to stand up into the ceiling must neither raise the
			// eyes through it nor propel the player toward the lip.
			if (Outward > 0. && RoofJams == 0)
			{
				FRig Blocked = Trial;
				if (bVisor)
				{
					FRig Standing = Trial;
					const FVector Tall = Head + FVector(0.,0.,29.);
					Standing.Motion.Step(Wall, Standing.Input, Tall, Dt);
					if (FMath::Abs(Standing.Motion.Origin.X - Start.X) > .01 ||
						Ceiling.Frame().InverseTransformPosition(Standing.Motion.Origin + Tall).X > -20.99) return false;
				}
				for (int32 J = 0; J < 10; ++J)
				{
					Blocked.Input[I].Palm.Z -= 4.;
					Blocked.Input[1 - I] = {{17., -24. * Side, 100.}, 0.f, true};
					if (Blocked.Motion.Step(Wall, Blocked.Input, Head, Dt) != EClimbTransition::None)
						return false;
				}
				const FVector Stop = Blocked.Motion.Origin + Head;
				if (!FMath::IsNearlyEqual(Stop.X, Eye.X, .01) || Stop.Z <= Eye.Z ||
					Ceiling.Frame().InverseTransformPosition(Stop).X > -20.99) return false;
			}

			// Lower and shake the free arm while pulling to the next stance.
			const FVector Contact = Hold.Contact.Point;
			const FVector Catch = Hand.Palm;
			const int32 Frames = FMath::CeilToInt(Pull.Size() / (55. * Dt));
			auto Result = EClimbTransition::None;
			for (int32 J = 1; J <= Frames && Result == EClimbTransition::None; ++J)
			{
				Hand.Palm = Catch - Pull * (double(J) / Frames);
				Trial.Input[1 - I] = {{17., -24. * Side + 5. * FMath::Sin(8. * UE_DOUBLE_PI * J * Dt), 100.}, 0.f, true};
				Result = Step();
				if (!Hold.IsHolding() || !Hold.Contact.Point.Equals(Contact, .01)) return false;
				// Wall clearance must not push the climber through the roof.
				if (Outward > 0. && !M.Origin.Equals(Start + Pull * (double(J) / Frames), .01)) return false;
			}
			const auto Expected = bSummit ? EClimbTransition::TopOut : EClimbTransition::Stand;
			if (Result != (bLip ? Expected : EClimbTransition::None) ||
				(!bLip && !FMath::IsNearlyEqual(M.Origin.Z, Start.Z + Rise, .01))) return false;
			Attempt.Catch(Contact);
			if (Hold.Grip == EClimbGrip::Ledge && Hold.Contact.DepthCm <= 2.7f && !bLip) ++Crimps;
			++Moves;
			if (IsJam(Hold.Grip)) ++Jams;
			if (Outward > 0.)
			{
				if (Hold.Grip == EClimbGrip::FingerJam) ++RoofLocks;
				else ++RoofJams;
			}
			if (bJug) ++Jugs;
			if (Hold.Grip == EClimbGrip::ThumbFistStack) ++Stacks;
			if (IsFist(Hold.Grip)) ++Fists;
			if (Line.Partner != INDEX_NONE)
			{
				const auto& Twin = FClimbCrack::All(Line.Level)[Line.Partner];
				if (IsJam(Hold.Grip) && FMath::Abs(Contact.Y - Twin.Point(Contact.Z).Y) < 10.) ++TwinJams;
				if (Hold.Grip == EClimbGrip::Ledge && Contact.Z - Twin.BaseZ > Hallinden::CruxBottom && Contact.Z - Twin.BaseZ < Hallinden::CruxTop)
					++CruxEdges;
			}
			Rig = Trial;
			return true;
		};

		if (Outward > 0.)
		{
			// Reach up into the ceiling, then move out underneath it.
			const auto& Slot = Ceiling;
			const FTransform Frame = Slot.Frame();
			for (double Ahead : {20., 24., 17., 28., 32., 36., 40.})
			{
				const double Along = (Frame.GetLocation().X - Eye.X - Ahead) / Frame.GetUnitAxis(EAxis::X).Z;
				if (Along < 8. || Along > Slot.Height - 12.) continue;
				const auto Edges = Slot.Section(1.5, Along);
				const bool bThin = Edges.Y - Edges.X < FClimbContact::HandWidthCm;
				const FVector Palm = Frame.TransformPosition(Slot.Point(Along) + FVector(bThin ? -6. : 7., 0., 0.));
				for (double Pitch : {0., 12., -12.})
					if (Try(Palm, Frame.GetRotation() * FRotator(Pitch, 0., Side * 90.).Quaternion())) return true;
			}
			return false;
		}

		if (bJug)
		{
			for (double Offset : {13., 18., 23., 28.})
			for (double Tilt : {70., 60., 52.})
				if (Try(Line.Point(Josemity::Jug) + FVector(-4., Side * Offset, -5.), FRotator(Tilt,0.,0.).Quaternion())) return true;
			return false;
		}

		if (bLip)
		{
			const FVector Centre = Line.Crack().Point(Top);
			for (int32 Offset = 12; Offset <= 40; ++Offset)
			for (double Sign : {Side, -Side})
			{
				const FVector P = Centre + FVector(0., Sign * Offset, 0.);
				const FVector Rim = bSummit ? Wall.RimAt(P.Y) : P;
				if (Try(Rim - FVector(4., 0., 5.), FRotator(70., 0., 0.).Quaternion())) return true;
			}
			return false;
		}

		// On Hyllan, leave the seam free for wires throughout the climb.
		if (Line.Level != EClimbLevel::Greggered)
		{
			for (double Up : {173., 178., 168., 182., 165., 187., 160., 192., 155.})
			{
				const double Z = Start.Z + Up;
				const auto& Seam = SideStep(Z) > .5 ? FClimbCrack::All(Line.Level)[Line.Partner] : Line.Crack();
				if (Z > Top - 9. || !Seam.IsOpen(Z)) continue;
				const FVector P = Seam.Point(Z);
				const auto Edges = Seam.Section(P.X + 1.5, Z);
				const bool bThin = Edges.Y - Edges.X < FClimbContact::HandWidthCm;
				const bool bWide = Edges.Y - Edges.X >= FClimbContact::FistWidthCm;
				const FQuat Tilt = FRotationMatrix::MakeFromXZ(FVector::ForwardVector, Seam.Point(Z + 4.) - Seam.Point(Z - 4.)).ToQuat();
				for (const FQuat& Axis : {FQuat::Identity, Tilt})
				{
					const FRotator Pose = bWide ? FRotator(73., 0., 0.) : FRotator(bThin ? 0. : 19., 0., Side * 90.);
					if (Try(P + FVector(bThin ? -6. : 7., 0., 0.), Axis * Pose.Quaternion())) return true;
				}
			}
		}

		// Closed cracks can be passed on nearby ledges, undercuts or
		// slopers. Find the actual front of the mesh before reaching.
		for (double Up = 193.; Up >= 149.; Up -= 2.)
		for (double Offset : {13., 19., 25., 33., 40., 48.})
		for (double Sign : {Side, -Side})
		{
			FClimbContact Patch;
			const FVector Probe = Stance(Start.Z + Up) + FVector(0., Sign * Offset, 0.);
			if (Probe.Z > Top - 8. || !Wall.FindSloper(Probe, Patch, true)) continue;
			const FVector P = Patch.Point - FVector(4., 0., 0.);
			if (Try(P, FRotator(59., 0., 0.).Quaternion()) || Try(P, FRotator(-45., 0., 180.).Quaternion()) ||
				Try(Patch.Point - FVector(1.5, 0., 0.), (-Patch.Normal).Rotation().Quaternion())) return true;
		}
		return false;
	}

	bool Pitch(double Top)
	{
		auto& M = Rig.Motion;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			const bool bRoof = Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Tor &&
				Top == Haller::TorBelay && RoofJams < 5;
			const bool bVisor = Line.Level == EClimbLevel::Josemity && !Jugs;
			const double Left = (bVisor ? Josemity::Heel - 24. : bRoof ? Haller::RoofHeel - 24. : Top - 1.) - M.Origin.Z - Head.Z;
			if (bVisor && Left < .01)
			{
				if (M.Origin.X > -Josemity::Run - 26.)
				{
					if (!Transfer(Top, .44, 22.)) return false;
				}
				else if (!Transfer(Top, Josemity::Jug - 2. - M.Origin.Z - Head.Z)) return false;
				continue;
			}
			if (bRoof && Left < .01)
			{
				if (!Transfer(Top, 2., 22.)) return false;
				continue;
			}
			if (Left < .01) break;
			// Reach past the blank stretches on Dinaret with longer pulls.
			const bool bFin = Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Minaret;
			const double Rise = Left / FMath::CeilToInt(Left / (bFin ? 43. : 36.));
			if (!Transfer(Top, Rise) && !Transfer(Top, Rise * .6)) return false;
		}
		if (!Transfer(Top, 0.)) return false;
		const bool bSummit = Top == Line.Crack().Height;
		M.BeginMantle(bSummit);
		const FClimbInput Open[2] = {{{17., -24., 100.}, 0.f, true}, {{17., 24., 100.}, 0.f, true}};
		for (int32 J = 0; J < 3. / Dt && M.IsMantling(); ++J) M.Step(Wall, Open, Head, Dt);
		if (!M.CanWalk() || M.bOnTop != bSummit || !M.Origin.Equals(M.Landing, .01)) return false;
		if (bSummit) return Attempt.Finish(M.Origin);
		for (int32 J = 0; J < 18. / Dt; ++J)
			if (M.Step(Wall, Open, Head, Dt) != EClimbTransition::None || !M.bOnLedge) return false;
		Rig.Input[0] = Open[0];
		Rig.Input[1] = Open[1];
		return true;
	}
};
}

bool FClimbRouteHoldTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	int32 Ticks = 0;
	for (const auto Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::RavensEdge, EClimbLevel::Haller, EClimbLevel::Greggered, EClimbLevel::Josemity})
	{
		Wall->SetClimbLevel(Level);
		const auto Lines = ClimbRoutes::For(Level);
		if (Level == EClimbLevel::Josemity)
		{
			TestTrue(TEXT("Both shoes fit on the stance under the roof"),
				Wall->FootSupport({-49.,-1.,623.}, false) == EClimbRest::Shelf);
			TestTrue(TEXT("Out past the stance the feet cut loose"),
				Wall->FootSupport({-210.,0.,623.}, true) == EClimbRest::None);
			TestTrue(TEXT("The lip is out above the canyon"),
				Wall->GroundHeight({-Josemity::Run,0.,0.}) == Josemity::River);
		}
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			RouteHolds::FRun Run(*Wall, I);
			// A new career must be able to finish the introductory lines
			// even before the first cam purchase or fingerboard session.
			if (Level == EClimbLevel::BirchSlab && (I == 0 || I == 1)) Run.Rig.Motion.bCareerExposure = true;
			if ((Level == EClimbLevel::RavensEdge && Run.Line.Seam == 4) ||
				(Level == EClimbLevel::Greggered && Run.Line.Height() >= 1450.))
			{
				// Repeat the regular catch-and-shake route below with starter
				// stats. Sustained exposure should defeat that same hand sequence.
				RouteHolds::FRun Solo(*Wall, I);
				Solo.Rig.Motion.bCareerExposure = true;
				TestFalse(FString::Printf(TEXT("Starter cannot solo %s"), Run.Line.Name), Solo.Pitch(Solo.Line.Crack().Height));
				const double Rise = Solo.Rig.Motion.Origin.Z - Solo.Line.Crack().BaseZ;
				AddInfo(FString::Printf(TEXT("Starter solo on %s stopped after %.2f m"), Run.Line.Name, Rise / 100.));
				TestTrue(TEXT("Severe exposure stops the solo after introductory moves"),
					Rise > 550. && Rise < 1100. && Solo.Rig.Motion.Panic > .85f);
			}
			bool bPassed = true;
			if (Level == EClimbLevel::Hallinden && Run.Line.Crack().Y == 0.f)
			{
				for (float Top : ClimbLedges::Heights)
					if (!Run.Pitch(Top)) { bPassed = false; break; }
			}
			else if (Run.Line.HasMiddleBelay())
				bPassed = Run.Pitch(Run.Line.MiddleHeight()) && Run.Attempt.Clip(Run.Line.MiddleStation());
			if (bPassed && Run.Pitch(Run.Line.Crack().Height))
			{
				++Ticks;
				if (Level == EClimbLevel::Josemity)
				{
					AddInfo(FString::Printf(TEXT("Virtual Reality roof: %d hand jams, %d locks and %d jug"), Run.RoofJams, Run.RoofLocks, Run.Jugs));
					TestTrue(TEXT("Traverse the ceiling and catch the exit jug"), Run.RoofJams >= 23 && Run.RoofLocks >= 1 && Run.Jugs == 1);
				}
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Tor)
					TestTrue(TEXT("Jam by hand through the underside of Odin Line"), Run.RoofJams == 5);
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Offline)
					TestTrue(TEXT("Stack through the wide crack on Online"), Run.Stacks >= 3);
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Minaret)
					TestTrue(TEXT("Dinaret relies mostly on shallow crimps"), Run.Crimps * 2 > Run.Moves);
				if (Run.Line.Partner != INDEX_NONE)
				{
					AddInfo(FString::Printf(TEXT("Tvåan used %d fist moves, %d second-crack jams and %d crux edges"),
						Run.Fists, Run.TwinJams, Run.CruxEdges));
					TestTrue(TEXT("Fists make up most jams on Tvåan"), 2 * Run.Fists > Run.Jams);
					TestTrue(TEXT("Use the second crack over the wide bay"), Run.TwinJams >= 3);
					TestTrue(TEXT("Use edges through the blank crux"), Run.CruxEdges >= 3);
				}
				AddInfo(FString::Printf(TEXT("%s: %d catches, %d jams, mantle at %.2f m"),
					Run.Line.Name, Run.Moves, Run.Jams, .01 * Run.Rig.Motion.Origin.Z));
				continue;
			}
			const auto& M = Run.Rig.Motion;
			AddError(FString::Printf(TEXT("%s stalled after %d pulls at %s cm, eyes %.2f m, %d reachable poses, %d catches, arms %.2f/%.2f, next section ends at %.2f m"),
				Run.Line.Name, Run.Moves, *M.Origin.ToString(), .01 * (M.Origin.Z + RouteHolds::Head.Z),
				Run.Tried, Run.Attached, M.Hands[0].GripStrength, M.Hands[1].GripStrength, .01 * Run.Attempt.NextHeight()));
		}
	}
	return TestEqual(TEXT("All 28 local routes finish on their own rims"), Ticks, 28);
}
#endif
