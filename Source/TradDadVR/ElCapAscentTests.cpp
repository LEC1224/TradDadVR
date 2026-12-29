#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbRoutes.h"
#include "CragWall.h"
#include "ElCapTestRoutes.h"
#include "ClimbingPawn.h"
#include "ElCapRoute.h"
#include "RackTestKit.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

// Explicit opt-in via Automation RunTests TradDadVR.Endurance.ElCapitan.
// Optional launch arguments -ElCapPitch=16 and -ElCapRate=90.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapAscentTest, "TradDadVR.Endurance.ElCapitan",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace ElCapEndurance
{
const FVector Head(0., 0., 163.);

FClimbInput Rest(int32 I)
{
	return {{17., I ? 24. : -24., 100.}, 0.f, true};
}

// Both the fast run and the live replay take a bight from the tie-in,
// feed it through a real gate and release, once with each hand.
void ClipInput(FClimbInput (&Input)[2], const FClimbMotion& Motion, const FClimbRope& Rope, int32 Pitch, int32 Step)
{
	const int32 Side = Step / 4;
	const int32 Action = Step % 4;
	const FVector Target = Action == 2 ? Rope.Stations[Pitch].Draw(Side).Gate() : Rope.Tie(Motion.Origin + Head);
	Input[Side] = {Target - Motion.Origin - FClimbingHand::RopeCentre, Action == 1 || Action == 2 ? 1.f : 0.f, true};
}

EClimbTransition PlayInput(FClimbInput (&Input)[2], FClimbMotion& Motion, FClimbRope& Rope,
	Protection::FRack& Rack, const AClimbingCrag& Wall, float Dt)
{
	Rack.Read(Motion, Head, Input);
	Rope.Read(Motion, Rack, Head, Input);
	const auto Next = Motion.Step(Wall, Input, Head, Dt, &Rope);
	if (Next == EClimbTransition::Stand || Next == EClimbTransition::TopOut)
		Motion.BeginMantle(Next == EClimbTransition::TopOut);
	Rack.Update(Motion, Head, Input, Wall, Dt);
	Rope.Update(Motion, Rack, Wall, Head, Input, Dt);
	return Next;
}

struct FSample
{
	FClimbInput Input[2];
	FVector Origin;
	EClimbTransition Next;
};

struct FRig
{
	FClimbMotion Motion;
	FClimbInput Input[2] = {Rest(0), Rest(1)};
	int32 Frames = 0;
	TArray<FSample> Trail;
};

struct FAscent
{
	AClimbingCrag& Wall;
	const FClimbCrack& Seam;
	const TConstArrayView<FClimbBand> Bands;
	const float Dt;
	FRig Rig;
	FClimbRope Rope;
	Protection::FRack Rack{TestRackKit()};
	ClimbRoutes::FAttempt Attempt, MissedLastBelay;
	int32 Moves = 0, Hands = 0, Fists = 0, Locks = 0, Face = 0, Crossings = 0, Crimps = 0;
	int32 Edges[3]{};
	double NextBand = 0.;
	double Traverse = 0., ExtraRest = 0.;
	FString Failure;
	const bool bReplay = FParse::Param(FCommandLine::Get(), TEXT("ElCapReplay"));
	TArray<FSample> Capture;

	FAscent(AClimbingCrag& InWall, TConstArrayView<FClimbBand> InBands, int32 Rate)
		: Wall(InWall), Seam(ElCap::Survey(InWall.GetClimbLevel())[ElCap::Main]), Bands(InBands), Dt(1.f / Rate) {}

	// Count options, not just the holds the climber used. Sample each
	// streamed slice once. A bed can offer a left edge and a right one
	// within reach, each at least 8 cm wide and 2 cm deep.
	void CountEdges(double EyeZ)
	{
		if (EyeZ < NextBand) return;
		for (const auto& Band : Bands)
		{
			if (EyeZ < Band.Bottom || EyeZ >= Band.Top) continue;
			NextBand = Band.Top;
			const auto& V = Band.Surface().ProcVertexBuffer;
			for (int32 Row = Crag::RowsPerBed; Row < Band.Rows; Row += Crag::RowsPerBed)
			for (int32 Side : {-1, 1})
			{
				TOptional<double> Start;
				for (int32 U = Crag::FirstColumn; U <= Crag::FirstColumn + 15; ++U)
				{
					const int32 I = Row * Crag::Stride + Crag::HalfColumns + Side * U;
					const FVector& Lip = V[I].Position;
					const FVector& Back = V[I + 3 * Crag::Stride].Position;
					if (Back.X - Lip.X < 2. || FMath::Abs(Lip.Z - Back.Z) > 1.) { Start.Reset(); continue; }
					if (!Start) Start = Lip.Y;
					if (FMath::Abs(Lip.Y - *Start) < 8.) continue;
					++Edges[FMath::Clamp(int32(3. * Lip.Z / ElCap::Height), 0, 2)];
					break;
				}
			}
			return;
		}
	}

	EClimbTransition Tick(FRig& State)
	{
		++State.Frames;
		const auto Next = State.Motion.Step(Wall, State.Input, Head, Dt);
		if (bReplay) State.Trail.Add({{State.Input[0], State.Input[1]}, State.Motion.Origin, Next});
		return Next;
	}

	// Only select a starting stance for a single-pitch run, or resume
	// above a reported gap. Otherwise the previous mantle supplies it.
	void StartAt(int32 Pitch)
	{
		Rig = {};
		Rope.Reset(false);
		Rack.Reset(false);
		Wall.UpdateDetail(ElCap::Bottom(Pitch) + Head.Z);
		if (Pitch > 0 && Rope.StartPitch(Wall, Pitch - 1))
		{
			Rig.Motion.Landing = Wall.StandingBase(Pitch - 1);
			Rig.Motion.Stand();
		}
		const auto Level = Wall.GetClimbLevel();
		Attempt.Start(Level, Level == EClimbLevel::Freerider ? 1 : 0, Rope.Belay);
		MissedLastBelay = {};
	}

	bool ChangeBelay(int32 Index)
	{
		for (int32 Step = 0; Step < 8; ++Step)
		{
			FClimbInput Clip[2];
			ClipInput(Clip, Rig.Motion, Rope, Index, Step);
			++Rig.Frames;
			if (PlayInput(Clip, Rig.Motion, Rope, Rack, Wall, Dt) != EClimbTransition::None ||
				!Rig.Motion.bOnLedge || !Rig.Motion.Origin.Equals(Wall.StandingBase(Index), .01))
			{
				Failure = TEXT("lost the stance while clipping");
				return false;
			}
			if (Step == 3 && (Rope.Belay != Index - 1 || Rope.AnchorClip != Rope.FixedDraw(Index, 0)))
			{
				Failure = TEXT("first draw did not hold independently of the belay change");
				return false;
			}
			// Compare the same summit landing with and without the last double clip.
			if (Step == 3 && Index == ElCap::PitchCount - 2) MissedLastBelay = Attempt;
		}
		if (Rope.Belay != Index || !Rope.OnBelayDraw() || !Attempt.Clip(Rope.Belay) ||
			Attempt.Belay != Index || Attempt.NextHeight() != ElCap::Top(Index + 1) || Attempt.bFinished || Attempt.bComplete)
		{
			Failure = TEXT("double clip did not advance the route to the next pitch");
			return false;
		}
		return true;
	}

	bool RestAtStance()
	{
		for (int32 I : {0, 1}) Rig.Input[I] = Rest(I);
		for (int32 J = 0; J < 20. / Dt; ++J)
		{
			if (Tick(Rig) != EClimbTransition::None || !Rig.Motion.HasFooting()) break;
			if (Rig.Motion.StaminaFraction() >= .999f && Rig.Motion.Hands[0].GripStrength >= .999f &&
				Rig.Motion.Hands[1].GripStrength >= .999f) return true;
		}
		Failure = TEXT("could not rest hands-free at the lower stance");
		return false;
	}

	bool Squeeze(FRig& State, int32 I, const FClimbInput& Reach, double Turn)
	{
		auto& Sample = State.Input[I];
		Sample = Reach;
		const auto& Arm = State.Motion.Hands[I];
		if (Tick(State) != EClimbTransition::None) return false;
		if (Arm.Preview == EClimbGrip::FingerJam && Turn != 0.)
		{
			// A thin entry needs a wrist roll followed by a downward set.
			const int32 Steps = FMath::Max(1, FMath::RoundToInt(.09 / Dt));
			for (int32 J = 1; J <= 2 * Steps && !Arm.IsHolding(); ++J)
			{
				const double T = FMath::Min(1., double(J) / Steps);
				Sample.Rotation = Reach.Rotation * FRotator(0., 0., Turn * T).Quaternion();
				if (J > Steps) Sample.Palm.Z -= 4. / Steps;
				if (Tick(State) != EClimbTransition::None) return false;
			}
		}
		return Arm.IsHolding();
	}

	bool ReachFor(int32 I, double Top, const FVector& Pull, bool bLip, const ElCap::FTraverse* Rail)
	{
		const double Side = I ? 1. : -1.;
		const FVector Start = Rig.Motion.Origin;
		const FVector Shoulder(0., Side * 18., 143.);
		int32 Outside = 0, Missed = 0, Short = 0, Lost = 0;
		// When an arm is tired, look past a marginal placement for a
		// better rest. Retain the strongest actual catch as a fallback.
		const bool bTired = !bLip && FMath::Min(Rig.Motion.Hands[0].GripStrength, Rig.Motion.Hands[1].GripStrength) < .7f;
		TOptional<FRig> Best;
		// First screen the target with the actual grip solver on a copy.
		// Commit only after playing the open-handed reach and the squeeze
		// with the previous hand still bearing weight.
		auto Try = [&](const FVector& Target, const FQuat& Pose, double Turn = 0.)
		{
			const FClimbInput Reach{Target - Start, 1.f, true, Pose};
			const FVector Arm = Reach.Wrist() - Shoulder;
			if (Reach.Palm.X < 16. || Reach.Palm.X > 68. || Arm.Size() > 75. || (Arm - Pull).Size() > 75.)
			{
				++Outside;
				return false;
			}
			FRig Trial = Rig;
			if (!Squeeze(Trial, I, Reach, Turn)) { ++Missed; return false; }
			auto Fits = [&]()
			{
				const auto& Hand = Trial.Motion.Hands[I];
				if (Rail)
				{
					const float Along = float(Hand.Contact.Point.Y) - Rail->FromY;
					const auto Lip = ElCap::Joint(Wall.GetClimbLevel(), Along, Rail->Z, 1.f, Rail->Z - 40.f, Rail->Z + 40.f);
					return Hand.Grip == (Rail->RoofDepth ? EClimbGrip::Undercling : EClimbGrip::Ledge) &&
						FMath::Abs(Hand.Contact.Point.Z - Lip.Z) < 6.;
				}
				return Hand.MaxOriginZ >= Start.Z + Pull.Z && (!bLip ||
					(Hand.Grip == EClimbGrip::Ledge && Hand.Contact.Point.Z >= Top - 2.));
			};
			if (!Fits()) { ++Short; return false; }
			if (Best && Trial.Motion.Hands[I].Contact.Quality <= Best->Motion.Hands[I].Contact.Quality) return false;

			Trial = Rig;
			const int32 Frames = FMath::Max(1, FMath::CeilToInt(FVector::Dist(Reach.Palm, Rig.Input[I].Palm) / (320. * Dt)));
			for (int32 J = 1; J < Frames; ++J)
			{
				auto& Free = Trial.Input[I];
				const double T = double(J) / Frames;
				Free.Palm = FMath::Lerp(Rig.Input[I].Palm, Reach.Palm, T);
				Free.Rotation = FQuat::Slerp(Rig.Input[I].Rotation, Reach.Rotation, T);
				Free.Squeeze = 0.f;
				if (Tick(Trial) != EClimbTransition::None ||
					(!Trial.Motion.HasFooting() && !Trial.Motion.Hands[1 - I].IsHolding()))
				{
					++Lost;
					return false;
				}
			}
			if (!Squeeze(Trial, I, Reach, Turn) || !Fits() ||
				(!Trial.Motion.HasFooting() && !Trial.Motion.Hands[1 - I].IsHolding()))
			{
				++Lost;
				return false;
			}
			if (bTired && Trial.Motion.Hands[I].Contact.Quality < .58f)
			{
				Best = Trial;
				return false;
			}
			Rig = Trial;
			return true;
		};

		if (Rail)
		{
			// Shift the body sideways while the hand stays planted on the
			// lip. Under the overhang the fingers curl against its underside.
			const bool bUnder = Rail->RoofDepth > 0.f;
			const FQuat Pose = (bUnder ? FRotator(-45., 0., 180.) : FRotator(62., 0., 0.)).Quaternion();
			for (double Across : {16., 21., 10., 27., 4., 34., 39., 1.})
			{
				const double Y = Start.Y + Across * FMath::Sign(Pull.Y);
				const auto Lip = ElCap::Joint(Wall.GetClimbLevel(), Y - Rail->FromY, Rail->Z, 1.f, Rail->Z - 40.f, Rail->Z + 40.f);
				const double Tip = .44 * Lip.Shelf + .58 * Lip.Roof;
				for (double Height : {5., 3., 7., 1., 9.})
				for (double Depth : {3., 4.5, 2., 6., 1.})
				{
					const FVector Palm(Rail->X - Tip - Depth, Y, Lip.Z + (bUnder ? Height - 4. : -Height));
					if (Try(Palm, Pose)) return true;
				}
			}
		}
		else if (bLip)
		{
			const FVector Centre = Seam.Point(Top);
			for (double Sign : {Side, -Side})
			for (int32 Offset = 14; Offset <= 38; ++Offset)
			{
				const double Y = Centre.Y + Sign * Offset;
				const FVector Lip = Top == ElCap::Height ? Wall.RimAt(Y) : FVector(Centre.X, Y, Top);
				if (Try(Lip - FVector(4., 0., 5.), FRotator(70., 0., 0.).Quaternion())) return true;
			}
		}
		else
		{
			// Follow the local bearing through corners and traverses. Width
			// selects a candidate posture, never the resulting grip type.
			for (double Up : {173., 178., 168., 182., 165., 187., 160., 192., 155., 150.})
			{
				const double Z = Start.Z + Up;
				if (Z > Top - 10. || !Seam.IsOpen(Z)) continue;
				const FVector P = Seam.Point(Z);
				const FVector2D Gap = Seam.Section(P.X + 1.5, Z);
				const double Width = Gap.Y - Gap.X;
				const bool bThin = Width < FClimbContact::HandWidthCm;
				const bool bWide = Width >= FClimbContact::FistWidthCm;
				const FVector Along = Seam.Point(Z + 4.) - Seam.Point(Z - 4.);
				const FQuat Tilt = FRotationMatrix::MakeFromXZ(FVector::ForwardVector, Along).ToQuat();
				for (const FQuat& Axis : {FQuat::Identity, Tilt})
				for (double Sign : {Side, -Side})
				{
					const FRotator Pose = bWide ? FRotator(73., 0., Sign == Side ? 0. : 180.) :
						FRotator(bThin ? 0. : 19., 0., 90. * Sign);
					const double Depth = bThin ? -6. : 7.;
					if (Try(P + FVector(Depth, 0., 0.), Axis * Pose.Quaternion(), 30. * Side)) return true;
				}
			}
			// A joint with no opposed purchase can still have a shelf,
			// undercut or palm patch on either bank.
			for (double Up = 195.; Up >= 143.; Up -= 2.)
			for (double Offset : {22., 32., 15., 41.})
			for (double Sign : {Side, -Side})
			{
				const FVector P(Start.X + 43., Start.Y + Sign * Offset, Start.Z + Up);
				FClimbContact Surface;
				if (!Wall.FindSloper(P, Surface, true)) continue;
				const FVector Palm = Surface.Point - FVector(4., 0., 0.);
				if (Try(Palm, FRotator(59., 0., 0.).Quaternion()) ||
					Try(Palm, FRotator(-45., 0., 180.).Quaternion()) ||
					Try(Surface.Point - FVector(1.5, 0., 0.), FRotator(27., 0., 0.).Quaternion())) return true;
			}
		}
		if (Best)
		{
			Rig = *Best;
			return true;
		}
		Failure = FString::Printf(TEXT("no %s handoff to %s for a %.1f cm pull (%d beyond reach, %d failed grips, %d short, %d lost on approach)"),
			Rail ? TEXT("sideways") : bLip ? TEXT("lip") : TEXT("supported"), I ? TEXT("right") : TEXT("left"), Pull.Size(), Outside, Missed, Short, Lost);
		return false;
	}

	bool Stroke(int32 I, const FVector& Pull, bool bLip, bool bSummit)
	{
		const auto& Hand = Rig.Motion.Hands[I];
		const FVector Start = Rig.Motion.Origin;
		const FVector Contact = Hand.Contact.Point;
		const FVector Palm = Rig.Input[I].Palm;
		const FVector Release = Rig.Input[1 - I].Palm;
		const int32 Frames = FMath::Max(1, FMath::CeilToInt(Pull.Size() / (46. * Dt)));
		EClimbTransition Result = EClimbTransition::None;
		for (int32 J = 1; J <= Frames + .8 / Dt && Result == EClimbTransition::None; ++J)
		{
			// Pause on good holds until the free arm has recovered or
			// the supporting arm needs a handoff. Keep the palm planted.
			if (J > Frames)
			{
				if (bLip || Hand.GripStrength < .55f || Hand.Contact.Quality < .32f ||
					Rig.Motion.Hands[1 - I].GripStrength >= .94f) break;
				ExtraRest += Dt;
			}
			else Rig.Input[I].Palm = Palm - Pull * (double(J) / Frames);
			// Lower and shake out the other hand during the stroke. Both
			// forearms and the shared stamina stay live for the whole pitch.
			auto& Free = Rig.Input[1 - I];
			Free = Rest(1 - I);
			Free.Palm.Y += 5. * FMath::Sin(8. * UE_DOUBLE_PI * J * Dt);
			Free.Palm = FMath::Lerp(Release, Free.Palm, FMath::Min(1., J * Dt / .18));
			Result = Tick(Rig);
			Wall.UpdateDetail(Rig.Motion.Origin.Z + Head.Z);
			if (!Hand.IsHolding() || !Hand.Contact.Point.Equals(Contact, .01))
			{
				Failure = FString::Printf(TEXT("lost the %s grip at %.1f cm during pull, quality %.2f"),
					I ? TEXT("right") : TEXT("left"), Contact.Z, Hand.Contact.Quality);
				return false;
			}
		}
		const auto Expected = bSummit ? EClimbTransition::TopOut : EClimbTransition::Stand;
		if (Result != (bLip ? Expected : EClimbTransition::None) ||
			(!bLip && !FMath::IsNearlyEqual(Rig.Motion.Origin.Z, Start.Z + Pull.Z, .01)))
		{
			Failure = FString::Printf(TEXT("gained %.2f of %.2f cm, transition %d, expected %d"),
				Rig.Motion.Origin.Z - Start.Z, Pull.Z, int32(Result), int32(bLip ? Expected : EClimbTransition::None));
			return false;
		}
		Attempt.Catch(Contact);
		if (Pull.Z == 0.) ++Crossings;
		if (Hand.Grip == EClimbGrip::Ledge && Hand.Contact.DepthCm < 4. &&
			ElCap::MoveAt(Wall.GetClimbLevel(), float(Contact.Z)) == ElCap::EMove::Slab) ++Crimps;
		++Moves;
		Traverse += FMath::Abs(Rig.Motion.Origin.Y - Start.Y);
		if (Hand.Grip == EClimbGrip::FingerJam) ++Locks;
		else if (IsFist(Hand.Grip)) ++Fists;
		else if (Hand.Grip == EClimbGrip::HandJam) ++Hands;
		else ++Face;
		return true;
	}

	bool Pitch(int32 Index)
	{
		Moves = Hands = Fists = Locks = Face = Crossings = Crimps = 0;
		Traverse = ExtraRest = 0.;
		Rig.Frames = 0;
		const bool bSummit = Index == ElCap::PitchCount - 1;
		const double Top = ElCap::Top(Index);
		if (!Attempt.Line || Attempt.Line->Level != Wall.GetClimbLevel() || &Attempt.Line->Crack() != &Seam ||
			Attempt.Belay != Index - 1 || Rope.Belay != Attempt.Belay || Attempt.NextHeight() != Top)
		{
			Failure = TEXT("route or starting belay does not match the pitch");
			return false;
		}
		if (!RestAtStance()) return false;
		if (bReplay) Capture.Append(MoveTemp(Rig.Trail));
		const ElCap::FTraverse* Rail = nullptr;
		for (const auto& Cross : ElCap::Traverses(Wall.GetClimbLevel()))
			if (ElCap::PitchAt(Cross.Z) == Index) Rail = &Cross;
		while (Moves < 300)
		{
			const int32 I = Moves % 2;
			// Leave the eyes just below the tread for the last stroke.
			const FVector Eye = Rig.Motion.Origin + Head;
			CountEdges(Eye.Z);
			const bool bBelow = Rail && Eye.Z < Rail->Z - 15.01;
			const bool bAcross = Rail && !bBelow && Eye.Z < Rail->Z && FMath::Abs(Rail->ToY - Eye.Y) > .01;
			const double Left = (bBelow ? Rail->Z - 15. : Top - 1.) - Eye.Z;
			const bool bLip = !bBelow && Left <= .01;
			const double Rise = bLip ? 36. : Left / FMath::Max(1, FMath::CeilToInt((Left - .001) / 38.));
			auto Aim = [&](double Up)
			{
				FVector Next = Seam.Point(bLip ? Top : Eye.Z + Up);
				if (bAcross)
				{
					const double LeftY = Rail->ToY - Eye.Y;
					Next = {Rail->X, Eye.Y + LeftY / FMath::CeilToInt(FMath::Abs(LeftY) / 33.), Eye.Z};
				}
				else if (Rail && !bBelow && Next.Z < Rail->Z + 80.) Next.Y = Rail->ToY;
				return FVector(Next.X - 43. - Eye.X, Next.Y - Eye.Y, bAcross ? 0. : Up);
			};
			FVector Pull = Aim(Rise);
			if (!ReachFor(I, Top, Pull, bLip, bAcross ? Rail : nullptr))
			{
				if (bLip || bAcross) return false;
				Pull = Aim(Rise * .57);
				if (!ReachFor(I, Top, Pull, false, nullptr)) return false;
			}
			if (!Stroke(I, Pull, bLip, bSummit)) return false;
			if (bReplay) Capture.Append(MoveTemp(Rig.Trail));
			if (!bLip) continue;

			Rig.Motion.BeginMantle(bSummit);
			for (int32 J = 0; Rig.Motion.IsMantling() && J < 3. / Dt; ++J)
			{
				Tick(Rig);
				Wall.UpdateDetail(Rig.Motion.Origin.Z + Head.Z);
			}
			if (bReplay) Capture.Append(MoveTemp(Rig.Trail));
			const bool bLanded = bSummit ? Rig.Motion.bOnTop && FMath::Abs(Rig.Motion.Origin.Z - Top) < 1. :
				Rig.Motion.bOnLedge && Rig.Motion.Origin.Equals(Wall.StandingBase(Index), .01);
			if (!Rig.Motion.CanWalk() || !bLanded)
			{
				Failure = TEXT("mantle did not reach the intended stance");
				return false;
			}
			if (Rail && Crossings * 33. + .1 < FMath::Abs(Rail->ToY - Rail->FromY))
			{
				Failure = TEXT("did not traverse the full horizontal rail");
				return false;
			}
			if (Wall.GetClimbLevel() == EClimbLevel::Freerider && (Index == 1 || Index == 2) && Crimps < 30)
			{
				Failure = TEXT("Freeblast slab bypassed the crystal edges");
				return false;
			}
			if (!bSummit) return ChangeBelay(Index);
			if (MissedLastBelay.Line && MissedLastBelay.Finish(Rig.Motion.Landing))
			{
				Failure = TEXT("summit counted despite missing the last belay");
				return false;
			}
			if (Attempt.Finish(Rig.Motion.Landing) && Attempt.bFinished && Attempt.bComplete) return true;
			Failure = TEXT("summit mantle did not earn completion of the selected route");
			return false;
		}
		Failure = TEXT("exceeded 300 strokes on one pitch");
		return false;
	}
};

// Replay only accepted controller movements in a live world. This lets
// the async rock jobs, render thread and garbage collector run between
// grips. No locomotion shortcuts or writes to the player's save slot.
class FPlayback final : public IAutomationLatentCommand
{
	FAutomationTestBase& Test;
	TWeakObjectPtr<AClimbingCrag> Wall;
	TWeakObjectPtr<AClimbingPawn> Player;
	const EClimbLevel Original;
	const EClimbLevel Route;
	const float Dt;
	TArray<FSample> Samples;
	int32 Frame = 0;
	int32 Pitch;
	int32 ClipStep = INDEX_NONE;
	double Start = 0.;
	bool bWasTicking = false;
	FClimbMotion& Motion;
	FClimbRope& Rope;
	Protection::FRack& Rack;
	double SlowestMs = 0., StepMs = 0.;
	int32 SamplesTimed = 0;

	bool Finish(const TCHAR* Error = nullptr)
	{
		if (Error) Test.AddError(FString::Printf(TEXT("Captain Rock playback P%d frame %d at %s. %s"),
			Pitch + 1, Frame, *Motion.Origin.ToString(), Error));
		Player->PendingScene = EPlayScene::Cabin;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Wall->SetClimbLevel(Original);
		Player->SetActorTickEnabled(bWasTicking);
		return true;
	}

	EClimbTransition Step(FClimbInput (&Input)[2])
	{
		const double Begin = FPlatformTime::Seconds();
		const auto Next = PlayInput(Input, Motion, Rope, Rack, *Wall, Dt);
		Player->MoveRig(Input);
		for (int32 I : {0, 1})
		{
			const bool bVisible = Input[I].bTracked || Motion.Hands[I].IsHolding();
			Player->Hands[I].SetVisible(bVisible);
			if (bVisible) Player->PoseHand(I, Input[I], Dt);
		}
		const double Cost = (FPlatformTime::Seconds() - Begin) * 1000.;
		SlowestMs = FMath::Max(SlowestMs, Cost);
		StepMs += Cost;
		++SamplesTimed;
		return Next;
	}

public:
	FPlayback(FAutomationTestBase& InTest, AClimbingPawn& Pawn, EClimbLevel Level, FAscent& Run, int32 First)
		: Test(InTest), Wall(&Run.Wall), Player(&Pawn), Original(Level), Route(Run.Wall.GetClimbLevel()),
		  Dt(Run.Dt), Samples(MoveTemp(Run.Capture)), Pitch(First), Motion(Pawn.Motion), Rope(Pawn.Rope), Rack(Pawn.Gear) {}

	virtual bool Update() override
	{
		if (!Wall.IsValid() || !Player.IsValid())
		{
			Test.AddError(TEXT("Game world closed during playback"));
			return true;
		}
		if (Frame == 0)
		{
			// PlacePlayer flushes outstanding saves before changing scenes.
			if (Player->Logbook.Pending() || Player->bBelaySavePending[0] || Player->bBelaySavePending[1])
			{
				Test.AddError(TEXT("Cannot start replay with unsaved route progress"));
				return true;
			}
			// Use the pawn and all its meshes. Disable physical controller
			// polling and save writes while the recorded samples drive it.
			bWasTicking = Player->IsActorTickEnabled();
			Player->SetActorTickEnabled(false);
			Player->Camp.Destination = Route;
			Player->Camp.ResumeBelay = Pitch - 1;
			Player->PendingScene = EPlayScene::Crag;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
			Player->Eyes->SetRelativeRotation(FRotator::ZeroRotator);
			if (!Player->Attempt.Line || Player->Attempt.Line->Level != Route || Player->Attempt.Belay != Pitch - 1)
				return Finish(TEXT("Incorrect route or starting belay"));
			if (Pitch == 0) Motion.Place(false); // approach to first hand position
			else if (Rope.Belay != Pitch - 1) return Finish(TEXT("Cannot restore station"));
			Start = FPlatformTime::Seconds();
			UE_LOG(LogTemp, Display, TEXT("Captain Rock playback starting P%d with %d samples"), Pitch + 1, Samples.Num());
		}
		if (ClipStep != INDEX_NONE)
		{
			FClimbInput Clip[2];
			ClipInput(Clip, Motion, Rope, Pitch, ClipStep);
			if (Step(Clip) != EClimbTransition::None) return Finish(TEXT("Unexpected motion while clipping"));
			if (++ClipStep < 8) return false;
			if (Rope.Belay != Pitch || !Rope.OnBelayDraw() || !Player->Attempt.Clip(Rope.Belay))
				return Finish(TEXT("Failed belay change"));
			ClipStep = INDEX_NONE;
			++Pitch;
			return Frame == Samples.Num() ? Finish() : false;
		}

		auto& Sample = Samples[Frame++];
		const auto Next = Step(Sample.Input);
		if (Next != Sample.Next || !Motion.Origin.Equals(Sample.Origin, .05))
			return Finish(*FString::Printf(TEXT("Expected %s with transition %d, got %d"),
				*Sample.Origin.ToString(), int32(Sample.Next), int32(Next)));
		if (!FMath::IsFinite(Rope.LeadLength) || Rope.bHanging) return Finish(TEXT("Unexpected rope load"));
		if (Motion.CanWalk() && Motion.Origin.Z >= ElCap::Top(Pitch) - 1.)
		{
			UE_LOG(LogTemp, Display, TEXT("Captain Rock playback P%02d reached %.0f m at frame %d, %.1f s elapsed, %.1f MiB resident, step %.3f ms mean / %.3f ms max"),
				Pitch + 1, Motion.Origin.Z / 100., Frame, FPlatformTime::Seconds() - Start,
				double(FPlatformMemory::GetStats().UsedPhysical) / 1048576., StepMs / SamplesTimed, SlowestMs);
			SamplesTimed = 0;
			StepMs = SlowestMs = 0.;
			if (Motion.bOnTop)
			{
				if (Frame != Samples.Num() || Pitch != ElCap::PitchCount - 1) return Finish(TEXT("Unexpected summit"));
				return Finish(Player->Attempt.Finish(Motion.Landing) ? nullptr : TEXT("Summit did not earn route completion"));
			}
			if (!Motion.bOnLedge || Pitch == ElCap::PitchCount - 1) return Finish(TEXT("Missing landing"));
			ClipStep = 0;
			return false;
		}
		return Frame == Samples.Num() ? Finish(TEXT("No final stance")) : false;
	}
};
}

void FElCapAscentTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapAscentTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Route = ElCap::TestRoute(Parameters);
	int32 Rate = 45, Selected = 0;
	FParse::Value(FCommandLine::Get(), TEXT("ElCapRate="), Rate);
	const bool bOne = FParse::Value(FCommandLine::Get(), TEXT("ElCapPitch="), Selected);
	if (!TestTrue(TEXT("Use a positive ElCapRate and a pitch from 1 to 20"),
		Rate > 0 && (!bOne || (Selected >= 1 && Selected <= ElCap::PitchCount)))) return false;
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	Wall->SetClimbLevel(Route);

	ElCapEndurance::FAscent Run(*Wall, Wall->Bands, Rate);
	const int32 First = bOne ? Selected - 1 : 0;
	const int32 End = bOne ? Selected : ElCap::PitchCount;
	int32 Completed = 0;
	double Seconds = 0.;
	bool bResume = true;
	for (int32 P = First; P < End; ++P)
	{
		if (bResume) Run.StartAt(P);
		const bool bPassed = Run.Pitch(P);
		bResume = !bPassed;
		const auto& Rig = Run.Rig;
		const double Time = double(Rig.Frames) / Rate;
		Seconds += Time;
		const FString Report = FString::Printf(TEXT("P%02d %s (%.0f-%.0f m) %.2f s including %.1f s shake-out pauses, %d pulls, %d hand, %d fist, %d finger, %d face, %d slab crimps, %d horizontal, %.1f m lateral"),
			P + 1, ElCap::PitchName(P, Route), ElCap::Bottom(P) * .01, ElCap::Top(P) * .01, Time, Run.ExtraRest, Run.Moves,
			Run.Hands, Run.Fists, Run.Locks, Run.Face, Run.Crimps, Run.Crossings, Run.Traverse * .01);
		if (bPassed)
		{
			++Completed;
			AddInfo(Report);
		}
		else
		{
			const auto& M = Rig.Motion;
			AddError(FString::Printf(TEXT("%s. First gap at %s cm, eye Z %.2f cm, stamina %.1f, arms %.2f and %.2f. %s"),
				*Report, *M.Origin.ToString(), M.Origin.Z + ElCapEndurance::Head.Z, M.Stamina,
				M.Hands[0].GripStrength, M.Hands[1].GripStrength, *Run.Failure));
		}
	}
	AddInfo(FString::Printf(TEXT("%d/%d pitches completed at %d Hz in %.2f simulated seconds"), Completed, End - First, Rate, Seconds));
	if (!bOne && Completed == ElCap::PitchCount)
	{
		AddInfo(FString::Printf(TEXT("Face edges within reach on the lower, middle and upper 300 m: %d / %d / %d"),
			Run.Edges[0], Run.Edges[1], Run.Edges[2]));
		TestTrue(TEXT("Fewer face edges within reach in each successive third"),
			Run.Edges[0] > Run.Edges[1] && Run.Edges[1] > Run.Edges[2]);
	}
	if (Run.bReplay && Completed == End - First)
	{
		TActorIterator<AClimbingPawn> Player(Wall->GetWorld());
		if (!TestTrue(TEXT("In game pawn"), bool(Player))) return false;
		ADD_LATENT_AUTOMATION_COMMAND(ElCapEndurance::FPlayback(*this, **Player, Original, Run, First));
	}
	return Completed == End - First;
}
#endif
