#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BirchLesson.h"
#include "ClimbLedges.h"
#include "ClimbRope.h"
#include "ClimbRoutes.h"
#include "Hallinden.h"
#include "Josemity.h"
#include "IndianCreek.h"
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
	double LipReach = 0., LipDepth = 0.;
	int32 LastFingers = 0;
	int32 Fists = 0, TwinJams = 0, CruxEdges = 0, RoofJams = 0, Stacks = 0;
	int32 Crimps = 0;
	int32 ToeJams = 0, ToeJugs = 0, SlabCrimps = 0, SlabSlopers = 0, HighStacks = 0;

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
				bJug ? FVector(-Josemity::Run - 44. - Eye.X, -Eye.Y, Rise) :
				Next - Eye - FVector(44., 0., 0.);
			FClimbInput Reach{Palm - Start, 1.f, true, Pose};
			const FVector Arm = Reach.Wrist() - Shoulder;
			if ((!bJug && Reach.Palm.X < 16.) || Reach.Palm.X > 68. || Arm.Size() > 75. || (Arm - Pull).Size() > 75.)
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
				if (!Hold.IsHolding())
				{
					if (Outward > 0.) return false;
					Hand.Palm.Z -= 4.;
					if (Step() != EClimbTransition::None) return false;
				}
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
			const auto Expected = bSummit ? EClimbTransition::TopOut : EClimbTransition::Stand;
			if (bLip)
			{
				// Repeat each finish without letting go of the preceding hold.
				// The same physical stroke must also work with the lower arm fixed.
				FRig Both = Trial;
				auto Press = EClimbTransition::None;
				for (int32 J = 1; J <= Frames && Press == EClimbTransition::None; ++J)
				{
					Both.Input[I].Palm = Catch - Pull * (double(J) / Frames);
					Press = Both.Motion.Step(Wall, Both.Input, Head, Dt);
				}
				if (Press != Expected) return false;
			}
			auto Result = EClimbTransition::None;
			for (int32 J = 1; J <= Frames && Result == EClimbTransition::None; ++J)
			{
				const double T = double(J) / Frames;
				FVector Travel = Pull * T;
				if (bJug)
				{
					// Sweep out around the projecting tooth before rising.
					Travel.X = Pull.X * FMath::Min(1., T / .72);
					Travel.Z = Pull.Z * FMath::Max(0., (T - .72) / .28);
				}
				Hand.Palm = Catch - Travel;
				Trial.Input[1 - I] = {{17., -24. * Side + 5. * FMath::Sin(8. * UE_DOUBLE_PI * J * Dt), 100.}, 0.f, true};
				Result = Step();
				if (!Hold.IsHolding() || !Hold.Contact.Point.Equals(Contact, .01)) return false;
				// Wall clearance must not push the climber through the roof.
				if (Outward > 0. && !M.Origin.Equals(Start + Pull * (double(J) / Frames), .01)) return false;
			}
			if (Result != (bLip ? Expected : EClimbTransition::None) ||
				(!bLip && !FMath::IsNearlyEqual(M.Origin.Z, Start.Z + Rise, .01))) return false;
			Attempt.Catch(Contact);
			if (Hold.Contact.IsCrimp(Hold.Grip) && !bLip) ++Crimps;
			++Moves;
			if (IsJam(Hold.Grip)) ++Jams;
			if (Outward > 0.)
			{
				if (Hold.Grip == EClimbGrip::FingerJam) ++RoofLocks;
				else ++RoofJams;
			}
			if (bJug)
			{
				const auto& Last = Rig.Motion.Hands[1 - I];
				LastFingers = Last.Grip == EClimbGrip::FingerJam ? Last.Contact.FingerCount : 0;
				LipReach = FVector::Dist(Last.Contact.Point, Contact);
				LipDepth = Hold.Contact.DepthCm;
				++Jugs;
			}
			if (Hold.Grip == EClimbGrip::ThumbFistStack) ++Stacks;
			if (Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Offline && !bLip)
			{
				if (Contact.Z < Haller::OnlineEdge)
				{
					if (IsJam(Hold.Grip)) ++ToeJams;
					if (Hold.Grip == EClimbGrip::Ledge && Hold.Contact.DepthCm > 3.5f) ++ToeJugs;
				}
				else if (Contact.Z < Haller::OnlineFold)
				{
					if (Hold.Contact.IsCrimp(Hold.Grip)) ++SlabCrimps;
					if (Hold.Grip == EClimbGrip::Sloper) ++SlabSlopers;
				}
				else if (Hold.Grip == EClimbGrip::ThumbFistStack) ++HighStacks;
			}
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
			for (double Offset : {-17., -13., -20.})
			for (double Tilt : {70., 60., 52.})
			for (double Reach : {4., 3., 5.})
				if (Try({-Josemity::Run - 11. - Reach, Offset, Josemity::Jug - 5.}, FRotator(Tilt,0.,0.).Quaternion())) return true;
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
				const FVector Into = Seam.InsertionAxis(Z);
				const double Width = (Edges.Y - Edges.X) * Into.X;
				const bool bThin = Width < FClimbContact::HandWidthCm;
				const bool bWide = Width >= FClimbContact::FistWidthCm;
				const FQuat Tilt = FRotationMatrix::MakeFromXZ(Into, Seam.Point(Z + 4.) - Seam.Point(Z - 4.)).ToQuat();
				for (const FQuat& Axis : {Into.ToOrientationQuat(), Tilt})
				{
					const FRotator Pose = bWide ? FRotator(73., 0., 0.) : FRotator(bThin ? 0. : 19., 0., Side * 90.);
					const double Depth = Seam.Profile == FClimbCrack::EProfile::Offwidth && bWide ? 10. : bThin ? -6. : 7.;
					if (Try(P + Depth * Into, Axis * Pose.Quaternion())) return true;
					if (Seam.Profile == FClimbCrack::EProfile::Offwidth && bWide &&
						Try(P + 14. * Into, Axis * Pose.Quaternion())) return true;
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
				const double ToEdge = Josemity::Run + M.Origin.X;
				if (ToEdge > 12.)
				{
					const double Stroke = ToEdge < 55. ? ToEdge - 7. : 22.;
					if (!Transfer(Top, .02 * Stroke, Stroke)) return false;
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
		if (bSummit)
		{
			FClimbMotion Exit = M;
			Exit.Walk(Wall, Head, FVector(4., 0., 0.));
			if (Exit.Origin.X <= M.Origin.X || Exit.Step(Wall, Open, Head, Dt) != EClimbTransition::None ||
				!Exit.bOnTop || !Exit.CanWalk()) return false;
			return Line.Level == EClimbLevel::BirchTutorial ? Line.OnLine(M.Origin) : Attempt.Finish(M.Origin);
		}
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
	for (const auto Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::RavensEdge, EClimbLevel::Haller, EClimbLevel::Greggered, EClimbLevel::Josemity, EClimbLevel::IndianCreek})
	{
		Wall->SetClimbLevel(Level);
		const auto Lines = ClimbRoutes::For(Level);
		if (Level == EClimbLevel::IndianCreek)
		{
			for (const auto& Line : Lines)
			{
				const auto Exit = Line.Point(Line.Height());
				const auto Rim = Wall->RimAt(Exit.Y);
				double Floor = 0.;
				TestTrue(FString::Printf(TEXT("An open landing on %s at %.1f m"), Line.Name, Exit.Z / 100.),
					Rim.Equals(Exit, .1) && Wall->WalkHeight(Exit + FVector(105., 0., 0.), true, Floor) &&
					FMath::Abs(Floor - Exit.Z) < 20. && !Line.Crack().IsOpen(Exit.Z + 2.));
			}
		}
		if (Level == EClimbLevel::Josemity)
		{
			// Looking into the roof there is a side wall a little over
			// a metre away. Test the indexed surface used for head clearance.
			for (double Z : {590., 712., 778.})
			{
				FClimbContact Inside, Outside;
				TestTrue(TEXT("Left wall encloses the roof without blocking the slot"),
					Wall->FindSloper({-296.,-92.,Z}, Inside, true) && Inside.Point.X > -186. &&
					Wall->FindSloper({-296.,-192.,Z}, Outside, true) && Outside.Point.X < -456.);
			}
			FClimbMotion Lean;
			Lean.Origin = {-296., 0., 548.};
			FClimbInput FreeHands[2] = {};
			Lean.Step(*Wall, FreeHands, {0., -181., 163.}, RouteHolds::Dt);
			TestTrue(TEXT("Lean stops against the left wall instead of skidding to the lip"),
				Lean.Origin.Y > 0. && FMath::IsNearlyEqual(Lean.Origin.X, -296., .1));
			FClimbMotion Short;
			Short.Origin = {-550., 0., 634.};
			FreeHands[0] = {{13., -17., Josemity::Jug - 639.}, 1.f, true, FRotator(70.,0.,0.).Quaternion()};
			Short.Step(*Wall, FreeHands, RouteHolds::Head, RouteHolds::Dt);
			TestTrue(TEXT("Reaching straight into granite cannot catch the jug"),
				!Short.Hands[0].IsHolding() && Short.Hands[0].PalmWorld.GetLocation().X > -548.);
			const auto& Slot = Josemity::RoofSlot();
			for (double Along = 549.; Along < Slot.Height; Along += 2.)
			for (bool Left : {false,true})
			{
				FTransform Palm(FRotator(0.,0.,Left ? -90. : 90.), Slot.Point(Along) - FVector(6.,0.,0.));
				Palm *= Slot.Frame();
				FClimbContact Contact;
				TestTrue(TEXT("No intermediate jam in the sealed end of the roof"),
					FClimbingHand::MeasureJam(Palm, Left, EClimbGrip::Free, Contact, Level, &Slot) == EClimbGrip::Free);
			}
			// The scar is a local break on the projecting left block.
			// The other bank must not offer a matching ladder of jugs.
			for (double Y : {13., 19., 25., 31.})
			{
				FClimbContact Surface;
				const double Z = Josemity::Jug - 5.;
				if (!TestTrue(TEXT("Right bank exists"), Wall->FindSloper({-620.,Y,Z}, Surface, true))) continue;
				FTransform Reach(FRotator(70.,0.,0.), Surface.Point - FVector(4.,0.,0.));
				FClimbContact Hit;
				TestTrue(TEXT("No matching jug on right bank"), Wall->SeatFaceGrip(Reach, false, Hit) != EClimbGrip::Ledge);
			}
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
			if (Level == EClimbLevel::BirchSlab && (I == 0 || I == 1)) Run.Rig.Motion.bUseSkills = true;
			if ((Level == EClimbLevel::RavensEdge && Run.Line.Seam == 4) ||
				(Level == EClimbLevel::Greggered && Run.Line.Height() >= 1450.))
			{
				// Repeat the regular catch-and-shake route below with starter
				// stats. Sustained exposure should defeat that same hand sequence.
				RouteHolds::FRun Solo(*Wall, I);
				Solo.Rig.Motion.bUseSkills = true;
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
					TestTrue(TEXT("Traverse the ceiling and catch the exit jug"), Run.RoofJams >= 19 && Run.RoofLocks >= 2 && Run.Jugs == 1);
					AddInfo(FString::Printf(TEXT("Virtual Reality exit: %d fingers, %.1f cm span, %.1f cm purchase"),
						Run.LastFingers, Run.LipReach, Run.LipDepth));
					TestTrue(TEXT("One long reach from a four-finger lock to a shallow lip"),
						Run.LastFingers == 4 && Run.LipReach >= 70. && Run.LipDepth < 3.6);
				}
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Tor)
					TestTrue(TEXT("Jam by hand through the underside of Odin Line"), Run.RoofJams == 5);
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Offline)
				{
					AddInfo(FString::Printf(TEXT("Online: %d low jams, %d jugs, %d crimps and %d slopers on slab, %d high stacks"),
						Run.ToeJams, Run.ToeJugs, Run.SlabCrimps, Run.SlabSlopers, Run.HighStacks));
					TestTrue(TEXT("Alternate cracks and jugs below the outside edge"), Run.ToeJams > 0 && Run.ToeJugs > 0);
					TestTrue(TEXT("Use crimps and slopers on the slab"),
						Run.SlabCrimps > 0 && Run.SlabSlopers > 0 && Run.SlabCrimps + Run.SlabSlopers >= 6);
					TestTrue(TEXT("Stack in the overhang only"), Run.HighStacks >= 8 && Run.HighStacks == Run.Stacks);
				}
				if (Level == EClimbLevel::Haller && Run.Line.Seam == Haller::Minaret)
					TestTrue(TEXT("Dinaret relies mostly on shallow crimps"), Run.Crimps * 2 > Run.Moves);
				if (Level == EClimbLevel::IndianCreek)
				{
					TestTrue(FString::Printf(TEXT("%s climbs predominantly by jamming"), Run.Line.Name), Run.Jams * 2 > Run.Moves);
					if (Run.Line.Seam == IndianCreek::Cradle)
						TestTrue(TEXT("Cradle widens from fists to stacked jams"), Run.Fists >= 5 && Run.Stacks >= 5);
				}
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
	return TestEqual(TEXT("All 35 local routes finish on their own rims"), Ticks, 35);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBirchLessonRouteTest, "TradDadVR.Climbing.Routes.BirchLesson",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FBirchLessonRouteTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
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
	constexpr auto Level = EClimbLevel::BirchTutorial;
	Wall->SetClimbLevel(Level);
	// Beyond the anchors the summit blends into the same low ridge as Birch Slab.
	double RidgeZ = 0.;
	TestTrue(TEXT("Walk on the back of the tutorial summit"), Wall->WalkHeight({640., 0., 0.}, true, RidgeZ));
	TestEqual(TEXT("The tutorial ridge stays level with the Silver Birch rim"), RidgeZ, Wall->RimAt(0.).Z, 50.);
	const auto Routes = ClimbRoutes::For(Level);
	const auto Starts = Wall->RouteStarts();
	const auto Gates = Wall->FinishClips();
	if (!TestTrue(TEXT("One start and summit per lesson"), Routes.Num() == 4 && Starts.Num() == 4 && Gates.Num() == 4))
		return false;
	for (int32 I = 0; I < Routes.Num(); ++I)
	{
		RouteHolds::FRun Run(*Wall, I);
		if (I < 2)
			TestTrue(TEXT("The rope mat is in line with its anchor"), FMath::Abs(Starts[I].Feed.Y - Gates[I].Y) < 1.);
		else
			TestFalse(TEXT("Lead gear has a local racking stone"), Starts[I].Mat.Equals(Starts[0].Mat));
		TestTrue(FString::Printf(TEXT("Climb and mantle %s, without scoring the practice ascent"), Run.Line.Name),
			Run.Pitch(Run.Line.Crack().Height) && Run.Rig.Motion.bOnTop && !Run.Attempt.Line);
	}

	// Walk the full traverse in front of the gear stand with normal head
	// clearance. Make sure a player following the prompt can reach the toe.
	FClimbMotion Walker;
	Walker.Origin = Starts[0].Feet;
	Walker.GroundZ = Walker.Origin.Z;
	for (const auto& Destination : {FVector(-115., Walker.Origin.Y, 0.), FVector(-115., Starts[1].Feet.Y, 0.), Starts[1].Feet})
		Walker.Walk(*Wall, RouteHolds::Head, Destination - Walker.Origin);
	TestTrue(FString::Printf(TEXT("Walk to Silver Birch, reached %s"), *Walker.Origin.ToString()),
		Walker.Origin.Equals(Starts[1].Feet, .1));

	for (int32 J = 0; J < UE_ARRAY_COUNT(BirchLesson::Steps); ++J)
	{
		FTransform Palm(FRotator(59., 0., 0.), BirchLesson::Palm(J));
		FClimbContact Hit;
		const auto Grip = Wall->SeatFaceGrip(Palm, J % 2 == 0, Hit);
		TestTrue(FString::Printf(TEXT("First Step move %d at %s caught %d, depth %.2f, quality %.2f"), J,
			*Palm.GetLocation().ToString(), int32(Grip), Hit.DepthCm, Hit.Quality), Grip == EClimbGrip::Ledge &&
			(BirchLesson::Crimp(J) ? Hit.IsCrimp(Grip) : Hit.Quality >= .68f));
	}

	// Sweep each demonstrated head from outside, then pull the wire down
	// or release the trigger. Require a green fit and room for the bight.
	auto Place = [&](int32 Id, double Z, int32 Entry = 0)
	{
		const FSize& Size = Catalogue()[Id];
		const FClimbCrack& Slot = Size.bCam ? Routes[3].Crack() : BirchLesson::NutSlot(Entry);
		const FTransform Goal(FRotator(-25., 0., 0.), Slot.Point(Z) + FVector(5., 0., 0.));
		FPiece Piece;
		Piece.Head = Goal;
		Piece.Head.AddToTranslation({-25., 0., 0.});
		if (Size.bCam) for (double& Pull : Piece.Fit.Pull) Pull = 1.;
		if (!TestTrue(FString::Printf(TEXT("Insert size %d through the lip at %.0f cm"), Id, Z), MoveHeld(Slot, Size, Piece.Fit, Piece.Head, Goal, false))) return;
		if (Size.bCam) OpenCam(Slot, Size, Piece.Head, 1., 0.);
		else
		{
			FTransform Down = Goal;
			Down.AddToTranslation({0., 0., -15.});
			Slide(Slot, Size, Piece.Fit, Piece.Head, Down);
		}
		Piece.Fit = Evaluate(Slot, Size, Piece.Head, 0.);
		if (!TestTrue(FString::Printf(TEXT("Size %d at %.0f cm seats, score %.2f"), Id, Z, Piece.Fit.Score()),
			Piece.Fit.Grade() >= EGrade::Good)) return;
		Piece.Seat();
		Piece.ResolveDraw(*Wall);
		TestTrue(TEXT("Lower gate has room for a rope"), FClimbRope::Accessible(Piece.Draw(), *Wall));
	};
	for (int32 J = 0; J < UE_ARRAY_COUNT(BirchLesson::NutEntries); ++J)
	{
		const double Z = BirchLesson::NutEntries[J];
		const auto& Slot = BirchLesson::NutSlot(J);
		TestTrue(TEXT("The visible entry selects the intended seam"), &Wall->CrackAt(Slot.Point(Z)) == &Slot);
		const bool bSide = J == BirchLesson::SideEntry;
		for (int32 Id : {BirchLesson::Gold, BirchLesson::Grey, BirchLesson::BigBlue})
		{
			if (!bSide) Place(Id, Z, J);
			else
			{
				const FTransform InSeam(FRotator(-25., 0., 0.), Slot.Point(Z) + FVector(5., 0., 0.));
				TestFalse(TEXT("Large nuts cannot enter the side seam"), FitsInHand(Slot, Catalogue()[Id], InSeam, 0.));
			}
		}
		if (bSide)
		{
			Place(BirchLesson::SmallBlue, Z, J);
			continue;
		}

		// Slip past the same shoulders that seat all three larger sizes.
		// Check both tapers, a diagonal corner catch and a tilted wire.
		const FSize& Small = Catalogue()[BirchLesson::SmallBlue];
		for (double Depth : {2., 5., 12., 22.})
		for (double Twist : {0., 35., 60., 90., 135.})
		for (double Tilt : {0., 25.})
		{
			const FQuat Aim = FRotator(-25., 0., Tilt).Quaternion() *
				FQuat(FVector::UpVector, FMath::DegreesToRadians(Twist));
			const FTransform Inside(Aim, Slot.Point(Z) + FVector(Depth, 0., 0.));
			FPiece SmallNut;
			SmallNut.Location = ELocation::InHand;
			SmallNut.Head = FTransform(Aim, Slot.Point(Z) - FVector(6., 0., 0.));
			const FString Pose = FString::Printf(TEXT("Small blue at %.0f cm, depth %.0f, twist %.0f, tilt %.0f"),
				Z, Depth, Twist, Tilt);
			if (!TestTrue(Pose + TEXT(" enters freely"), MoveHeld(Slot, Small, {}, SmallNut.Head, Inside, false))) return false;
			FTransform Down = Inside;
			Down.AddToTranslation({0., 0., -15.});
			const bool bThrough = Slide(Slot, Small, {}, SmallNut.Head, Down);
			if (Tilt == 0. && (Twist == 0. || Twist == 90.))
				TestTrue(Pose + TEXT(" clears the pinch on either face"), bThrough);
			SmallNut.Fit = Evaluate(Slot, Small, SmallNut.Head, 0.);
			SmallNut.Release(Small, Slot);
			if (!TestTrue(Pose + TEXT(" slides on release"), !SmallNut.Fit.bSeated &&
				SmallNut.Location == ELocation::Sliding)) return false;
			const double ReleaseZ = SmallNut.Head.GetLocation().Z;
			bool bSlipped = false;
			for (int32 Frame = 0; Frame < 90 && SmallNut.Location != ELocation::Rack; ++Frame)
			{
				SmallNut.FlashTime -= 1.f / 90.f;
				SmallNut.Fall(Small, Slot, 1.f / 90.f);
				if (SmallNut.Location == ELocation::Placed) break;
				bSlipped |= SmallNut.Location != ELocation::Rack && SmallNut.Head.GetLocation().Z < ReleaseZ - 6.;
			}
			TestTrue(Pose + TEXT(" falls visibly and returns to the rack"), bSlipped && SmallNut.Location == ELocation::Rack);
		}
	}
	for (double Z : {130., 195., 410., 535.}) Place(15, Z);
	Place(16, 300.);
	return true;
}
#endif
