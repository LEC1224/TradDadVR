#include "ClimbTutorial.h"

#include "CampMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Climbing101
{
using namespace Protection;

struct FMove
{
	float Z;
	EClimbGrip Grip;
};

// A left and right jug, then handoffs about a forearm apart all the way
// to the rim. Heights refer to the unweighted palm, in centimetres.
constexpr FMove Route[] = {
	{132, EClimbGrip::Ledge}, {158, EClimbGrip::Ledge},
	{204, EClimbGrip::HandJam}, {246, EClimbGrip::HandJam},
	{294, EClimbGrip::FistJam}, {337, EClimbGrip::FistJam},
	{376, EClimbGrip::HandJam}, {399, EClimbGrip::HandJam},
	{438, EClimbGrip::FingerJam}, {479, EClimbGrip::HandJam},
	{521, EClimbGrip::HandJam}, {562, EClimbGrip::HandJam},
	{603, EClimbGrip::HandJam}, {646, EClimbGrip::HandJam},
	{695, EClimbGrip::Ledge}
};
constexpr int32 Rim = UE_ARRAY_COUNT(Route) - 1;

FClimbInput Reach(const AClimbingCrag& Wall, int32 Move, int32 Side)
{
	const FMove& Goal = Route[Move];
	const double Sign = Side ? 1. : -1.;
	FVector Palm = Wall.CrackPoint(Goal.Z);
	FRotator Angle(19., 0., Sign * 90.);
	if (Move < 2)
	{
		Palm = FVector(-6., Move ? 33. : -31., Goal.Z);
		Angle = FRotator(59., 0., 0.);
	}
	else if (Move == Rim)
	{
		Palm = Wall.RimAt(Palm.Y + Sign * 18.) - FVector(4., 0., 5.);
		Angle = FRotator(70., 0., 0.);
	}
	else if (Goal.Grip == EClimbGrip::FingerJam)
	{
		Palm.X -= 5.;
		Angle.Pitch = 0.;
	}
	else
	{
		Palm.X += 5.;
		if (IsFist(Goal.Grip)) Angle = FRotator(70., 0., 0.);
	}
	return {Palm, 1.f, true, Angle.Quaternion()};
}

FTransform Placement(const AClimbingCrag& Wall, bool bCam)
{
	return FTransform(FRotator(-25., 0., 0.), Wall.CrackPoint(bCam ? 130.f : 187.f) + FVector(5., 0., 0.));
}

FTransform ToolHand(const FTransform& Head, int32 Side)
{
	const FQuat Q = Head.GetRotation() * FRotator(25., 0., Side ? 90. : -90.).Quaternion();
	return FTransform(Q, Head.GetLocation() - FRack::Tool(FTransform(Q), Side).GetLocation());
}

FTransform RopeHand(const FVector& Point)
{
	const FQuat Q = FRotator(0., 0., 90.).Quaternion();
	return FTransform(Q, Point - Q.RotateVector(FClimbingHand::RopeCentre));
}

// Keep the sign at a similar angular size as the player comes closer.
void Label(FCampLabel& Sign, const TCHAR* Text, const FVector& Position, const FVector& Eye)
{
	Sign.Show(Text, Position, Eye, FMath::Clamp(.056 * FVector::Dist(Eye, Position), 1.7, 9.));
}
}

void FClimbTutorial::Start(AActor* Owner, UMaterialInterface* Preview, FClimbMotion& Motion, Protection::FRack& Gear)
{
	if (!Target.Mesh.IsValid())
	{
		Prompt.Initialize(Owner);
		Direction.Initialize(Owner);
		for (auto* Model : {&SampleCopy, &Tool, &Strand, &Target, &Twist})
		{
			Model->Initialize(Owner, Preview);
			Model->Material->SetScalarParameterValue(TEXT("Opacity"), .86f);
		}
		FCampMesh Ring;
		Ring.Ring({}, FVector::RightVector, FVector::UpVector, .052, FLinearColor(.07f, .97f, .91f), 32);
		Ring.Upload(*Target.Mesh.Get());
		// Looking along the inserted fingers, the sleeve can hide the roll.
		// Rotate this arrow about the same axis as the demonstration.
		FClimbMesh Arrow(160);
		TArray<FVector, TInlineAllocator<13>> Arc;
		for (int32 N = 0; N <= 12; ++N)
			Arc.Add(FQuat(FVector::ForwardVector, (N - 12) * .075).RotateVector({0., 0., 8.}));
		const FLinearColor Amber(1.f, .46f, .04f);
		Arrow.Tube(Arc, .42, Amber);
		Arrow.Sweep({{0., 1.1, 9.65}, {0., -1., 8.}, {0., 1.1, 6.35}}, .45, Amber);
		Arrow.Upload(*Twist.Mesh.Get());
		auto* Blue = UMaterialInstanceDynamic::Create(Preview, Owner);
		Blue->SetScalarParameterValue(TEXT("Opacity"), .82f);
		for (int32 I : {0, 1})
			Ghosts[I].Initialize(Owner, Owner->GetRootComponent(), Blue, I == 0, true);
	}
	Hide();
	// Start at the open edge of the mat, between the two sample lanes.
	Gear.Loadout = {};
	Motion.Origin = Gear.Mat.Frame.TransformPosition({-50., 17., -Gear.Mat.Frame.GetLocation().Z});
	Motion.GroundZ = Motion.Origin.Z;
	Motion.BodyRotation = Gear.Mat.Frame.GetRotation();
	Motion.bWalked = true;
	Step = EStep::RackCam;
	Move = Piece = INDEX_NONE;
	Time = 0.f;
}

void FClimbTutorial::HideAnimatedParts()
{
	for (auto& Hand : Ghosts) Hand.SetVisible(false);
	for (auto* Model : {&SampleCopy, &Tool, &Strand, &Twist})
		if (Model->Mesh.IsValid()) Model->Mesh->SetVisibility(false);
}

void FClimbTutorial::Hide()
{
	HideAnimatedParts();
	if (Target.Mesh.IsValid()) Target.Mesh->SetVisibility(false);
	Prompt.Hide();
	Direction.Hide();
}

void FClimbTutorial::Stop()
{
	Hide();
	Step = EStep::Off;
}

void FClimbTutorial::Advance(const FClimbMotion& Motion, const Protection::FRack& Gear)
{
	using namespace Protection;
	if (Step < EStep::Jugs)
	{
		// Prefer a finished placement over a second copy still on the rack.
		// Re-evaluate after a miss, removal, size change or return to the mat.
		auto Find = [&](int32 Size)
		{
			int32 Best = INDEX_NONE, Score = 0;
			for (int32 J = 0; J < Gear.Pieces.Num(); ++J)
			{
				if (Gear.Loadout[J].Size != Size) continue;
				const auto& P = Gear.Pieces[J];
				const int32 Rank = P.Location == ELocation::Placed ? (P.bClipped ? 4 : 3) : P.Hand != INDEX_NONE ? 2 : 1;
				if (Rank > Score) { Best = J; Score = Rank; }
			}
			return Best;
		};
		const int32 Cam = Find(RedCam), Nut = Find(GoldNut);
		if (Cam == INDEX_NONE) Step = EStep::RackCam;
		else if (Nut == INDEX_NONE) Step = EStep::RackNut;
		else if (Gear.Pieces[Cam].Location != ELocation::Placed) { Step = EStep::PlaceCam; Piece = Cam; }
		else if (!Gear.Pieces[Cam].bClipped) { Step = EStep::ClipCam; Piece = Cam; }
		else if (Gear.Pieces[Nut].Location != ELocation::Placed) { Step = EStep::PlaceNut; Piece = Nut; }
		else if (!Gear.Pieces[Nut].bClipped) { Step = EStep::ClipNut; Piece = Nut; }
		else Step = EStep::Jugs;
		return;
	}

	// A preview, an early squeeze or passing the right altitude never
	// completes a technique. Either hand can take the demonstrated hold.
	for (const auto& Hand : Motion.Hands)
	{
		if (!Hand.IsHolding() || !Hand.Contact.bLoaded) continue;
		if (Step == EStep::Jugs && Hand.Grip == EClimbGrip::Ledge && Hand.Contact.Quality >= .68f)
			Step = EStep::Hands;
		else if (Step == EStep::Hands && Hand.Grip == EClimbGrip::HandJam && Hand.Contact.Point.Z >= 190.)
			Step = EStep::Fists;
		else if (Step == EStep::Fists && Hand.Grip == EClimbGrip::FistJam)
			Step = EStep::Fingers;
		else if (Step == EStep::Fingers && Hand.Grip == EClimbGrip::FingerJam && Hand.Contact.FingerLock >= .95f)
			Step = EStep::Summit;
	}
	if (Motion.bOnTop && Step == EStep::Summit) Step = EStep::Complete;
}

void FClimbTutorial::ShowTarget(const FVector& Point, const FVector& Eye, double Radius)
{
	const double Pulse = 1. + .085 * FMath::Sin(4. * Time);
	Target.Mesh->SetWorldTransform(FTransform((Eye - Point).Rotation(), Point, FVector(Radius * Pulse)));
	Target.Mesh->SetVisibility(true);
}

void FClimbTutorial::Update(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
	const AClimbingCrag& Wall, const FVector& Head, float Dt, bool bVR)
{
	using namespace Climbing101;
	if (Step == EStep::Off) return;
	const EStep Before = Step;
	Advance(Motion, Gear);
	if (Step != Before)
	{
		Time = 0.f;
		// The next prompt and target can update in place. Hiding them before
		// showing them again would recreate their scene proxies.
		HideAnimatedParts();
		Direction.Hide();
	}
	Time += Dt;
	const FVector Eye = Motion.Origin + Head;
	if (Motion.IsFalling() || Motion.IsMantling()) { Hide(); return; }
	if (Motion.bOnTop || Rope.bHanging)
	{
		HideAnimatedParts();
		Target.Mesh->SetVisibility(false);
		Direction.Hide();
		const TCHAR* Text = Rope.bHanging ? TEXT("Grip the rope and pull down.\nReach up and repeat.") :
			Step != EStep::Complete ? TEXT("Missed a step. Clip the anchor\nto try again.") :
			TEXT("Tutorial complete\nClip the anchor to return to the mat.");
		const FVector Point = Rope.bHanging ? Eye + FVector(32., 0., 8.) : Motion.Landing + FVector(95., 0., Head.Z - 10.);
		Label(Prompt, Text, Point, Eye);
		return;
	}
	if (Step < EStep::Jugs) ShowGear(Motion, Gear, Rope, Wall, Eye, Dt, bVR);
	else ShowClimb(Motion, Wall, Eye, Dt, bVR);
}

void FClimbTutorial::ShowGear(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
	const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR)
{
	using namespace Climbing101;
	const bool bCam = Step == EStep::RackCam || Step == EStep::PlaceCam || Step == EStep::ClipCam;
	const int32 Size = bCam ? RedCam : GoldNut;
	const float T = FMath::Fmod(Time, 4.f);
	const FTransform& Mat = Gear.Mat.Frame;
	const FVector Sign = Mat.TransformPosition({25., 14., 49.});
	const FTransform Belt(Motion.BodyRotation, Eye);
	if (AtMat())
	{
		const FTransform& Sample = Gear.Mat.Samples[Size];
		const FVector Pickup = Sample.TransformPosition({0., 0., -5.});
		int32 Side = bCam ? 0 : 1;
		bool bTaken = false;
		for (int32 I : {0, 1})
			if (Gear.Hands[I].Supply == Size) { Side = I; bTaken = true; }
		const FVector Hip = Belt.TransformPosition(FRack::LoopPoint(Side, 4, .5));
		const bool bFull = Gear.Loadout.Count(0) == FLoadout::Limit && Gear.Loadout.Count(1) == FLoadout::Limit;
		const TCHAR* Text = bFull ? TEXT("Both hips full\nReturn gear to the mat.") :
			bTaken ? TEXT("Move it to either hip.\nRelease the grip when it glows green.") :
			bCam ? TEXT("Rack the red cam  •  56.2 mm\nHold the grip and move it to a hip.") :
			TEXT("Rack the gold nut  •  24.5 mm\nHold the grip and move it to a hip.");
		Label(Prompt, Text, Sign, Eye);
		ShowTarget(bTaken ? Hip : Pickup + FVector(0., 0., 3.), Eye, bTaken ? 8. : 5.);
		const bool bShow = !bTaken && T < 3.1f && FVector::Dist2D(Eye, Pickup) < 110.;
		for (int32 I : {0, 1}) Ghosts[I].SetVisible(bShow && I == Side);
		if (!bShow)
		{
			SampleCopy.Mesh->SetVisibility(false);
			return;
		}
		const double Carry = FMath::SmoothStep(.85f, 2.5f, T);
		const FQuat Q = Mat.GetRotation() * FRotator(-25., 0., Side ? 90. : -90.).Quaternion();
		const FVector Grip = FMath::Lerp(Pickup, Hip, Carry) + FVector::UpVector *
			(22. * FMath::Sin(Carry * UE_DOUBLE_PI) + 15. * (1. - FMath::SmoothStep(0.f, .75f, T)));
		const FTransform Palm(Q, Grip - Q.RotateVector({2.4, 0., -3.1}));
		const bool bCarry = T > .74f && T < 2.7f;
		Ghosts[Side].Update(Palm, {}, bCarry ? EClimbGrip::Gear : EClimbGrip::Free, Dt);
		if (bCarry) SampleCopy.Preview(Size, FRack::Tool(Palm, Side), .82f);
		else SampleCopy.Mesh->SetVisibility(false);
		return;
	}

	const FTransform Goal = Placement(Wall, bCam);
	const FVector Mouth = Wall.CrackPoint(Goal.GetLocation().Z);
	if (FVector::Dist2D(Eye, Mouth) > 76.)
	{
		HideAnimatedParts();
		if (FVector::Dist2D(Eye, Mat.GetLocation()) < 112.)
			Label(Direction, bVR ? TEXT("Flick the right stick to face the wall.\nWalk with the left stick.") :
				TEXT("Tap Num 9 to turn right.\nWalk with Num 8."), Sign, Eye);
		else Direction.Hide();
		Label(Prompt, TEXT("Walk up to the crack"), Mouth + FVector(-12., 0., 43.), Eye);
		ShowTarget(Mouth - FVector(4., 0., 0.), Eye, 9.);
		return;
	}
	Direction.Hide();
	const FPiece& Actual = Gear.Pieces[Piece];
	const bool bClip = Step == EStep::ClipCam || Step == EStep::ClipNut;
	if (!bClip)
	{
		const int32 Side = Actual.Hand != INDEX_NONE ? Actual.Hand : Gear.Loadout[Piece].Side;
		const bool bInHand = Actual.Hand != INDEX_NONE;
		const FVector Slot = Gear.Slot(Piece, Eye, Motion.BodyRotation).TransformPosition({0., 0., -4.});
		const bool bInside = Actual.Head.GetLocation().X > Mouth.X + 2.;
		const TCHAR* Text;
		if (Actual.Location == ELocation::Dropped || Actual.Location == ELocation::Sliding)
			Text = Actual.Location == ELocation::Dropped ? TEXT("Missed. Try again from your hip.") : TEXT("Let the nut settle.");
		else if (!bInHand)
			Text = bCam ? TEXT("Grip the red cam at your hip.\nPoint your thumb up.") :
				TEXT("Grip the gold nut at your hip.\nPoint your thumb up.");
		else if (bCam)
			Text = bInside ? TEXT("Keep gripping. Ease off\nthe trigger to open the cam.") :
				bVR ? TEXT("Squeeze the trigger.\nPush the cam into the crack.") :
				TEXT("Hold Ctrl on this side.\nPush the cam into the crack.");
		else Text = bInside ? TEXT("Pull down until it wedges.\nRelease your grip.") :
			TEXT("Slide the nut into the wider\nopening above the pinch.");
		Label(Prompt, Text, Mouth + FVector(-9., 0., bCam ? 17. : 13.), Eye);
		ShowTarget(bInHand ? Mouth - FVector(2., 0., 0.) : Slot, Eye, bInHand ? 5. : 6.);
		const bool bShow = T < 3.45f;
		for (int32 I : {0, 1}) Ghosts[I].SetVisible(bShow && I == Side);
		if (!bShow)
		{
			Tool.Mesh->SetVisibility(false);
			return;
		}

		// Animated hardware has no rack ID or collisions. Retract before the
		// lip, open against this slot's faces, or slide to the real nut stop.
		FPiece Demo;
		Demo.Location = ELocation::InHand;
		Demo.Head = Goal;
		const double Insert = FMath::SmoothStep(1.f, 2.f, T);
		const FVector Start = Mouth - FVector(20., 0., 6.);
		const double Lift = bInHand ? 1. : FMath::SmoothStep(.04f, .95f, T);
		Demo.Head.SetLocation(FMath::Lerp(FMath::Lerp(Slot, Start, Lift), Goal.GetLocation(), Insert));
		if (bCam)
		{
			Demo.Trigger = FMath::SmoothStep(.57f, 1.f, T) * (1.f - FMath::SmoothStep(2.1f, 2.8f, T));
			if (T > 2.1f) Demo.Fit = Evaluate(Wall.CrackAt(Mouth), Gear.Size(Piece), Goal, Demo.Trigger);
		}
		else if (T > 2.f)
		{
			FTransform Down = Goal;
			Down.AddToTranslation(FVector::DownVector * (15. * FMath::SmoothStep(2.f, 2.9f, T)));
			Slide(Wall.CrackAt(Mouth), Gear.Size(Piece), {}, Demo.Head, Down);
		}
		Tool.Draw(Gear.Size(Piece), Demo, false, true);
		Ghosts[Side].Update(ToolHand(Demo.Head, Side), {},
			T < 3.f ? EClimbGrip::Gear : EClimbGrip::Free, Dt);
		return;
	}

	const FQuickdraw Draw = Actual.Draw();
	const FVector Gate = Draw.Gate();
	const bool bBlocked = !FClimbRope::Accessible(Draw, Wall);
	const bool bHolding = Rope.Hands[0].IsHolding() || Rope.Hands[1].IsHolding();
	const FVector Knot = FClimbRope::Tie(Eye, Motion.BodyRotation);
	const TCHAR* Text = Actual.Hand != INDEX_NONE ? TEXT("Seated. Release your grip.") :
		bBlocked ? TEXT("Gate blocked. Move the piece\ncloser to the lip.") :
		bHolding ? TEXT("Guide the loop into the\nlower carabiner until it clicks.") :
		TEXT("Grip the rope at your knot.\nBring it to the lower carabiner.");
	Label(Prompt, Text, Gate + FVector(-6., 0., bCam ? 29. : 21.), Eye);
	ShowTarget(bBlocked ? Actual.Head.GetLocation() : Gate - FVector(3., 0., 0.), Eye, 5.);
	if (bBlocked || Actual.Hand != INDEX_NONE || T >= 3.3f)
	{
		Strand.Mesh->SetVisibility(false);
		Ghosts[1].SetVisible(false);
		return;
	}
	const double Feed = FMath::SmoothStep(.68f, 2.6f, T);
	const FVector Point = FMath::Lerp(Knot, Gate, Feed) + FVector(-6., 6., 5.) * FMath::Sin(Feed * UE_DOUBLE_PI);
	const FTransform Palm = RopeHand(Point);
	Ghosts[1].SetVisible(true);
	Ghosts[1].Update(Palm, {}, T < .44f || T > 2.8f ? EClimbGrip::Free : EClimbGrip::Rope, Dt);
	Strand.Mesh->SetVisibility(T > .44f);
	if (T > .44f)
	{
		FClimbMesh Loop(48);
		const FVector Across = Palm.GetUnitAxis(EAxis::Y) * FClimbingHand::RopeHalfGrip;
		Loop.Sweep({Knot, Point + Across, Point - Across, Knot + FVector(-5., 0., -16.)},
			.58, FLinearColor(1.f, .31f, .05f));
		Loop.Upload(*Strand.Mesh.Get());
	}
}

void FClimbTutorial::ShowClimb(const FClimbMotion& Motion, const AClimbingCrag& Wall, const FVector& Eye,
	float Dt, bool bVR)
{
	using namespace Climbing101;
	// Follow the highest real catch. If the climber is between techniques,
	// demonstrate the intermediate handoffs instead of pointing out of reach.
	int32 Higher = INDEX_NONE;
	double Z = Motion.Origin.Z + 114.;
	for (int32 I : {0, 1})
	{
		const auto& Hand = Motion.Hands[I];
		if (Hand.IsHolding() && Hand.Contact.Point.Z > Z)
		{
			Higher = I;
			Z = Hand.Contact.Point.Z;
		}
	}
	const int32 Limit = Step == EStep::Jugs ? 0 : Step == EStep::Hands ? 3 :
		Step == EStep::Fists ? 5 : Step == EStep::Fingers ? 8 : Rim;
	int32 Next = 0;
	while (Next < Limit && Route[Next].Z < Z + 18.) ++Next;
	if (Next != Move)
	{
		Move = Next;
		Time = 0.f;
	}
	const bool bJugs = Step == EStep::Jugs;
	const int32 Free = Higher == INDEX_NONE ? Move % 2 : 1 - Higher;
	const int32 Side = Move < 2 ? Move : Free;
	const FMove& Goal = Route[Move];
	const FVector Catch = Reach(Wall, Move, Side).Palm;
	const bool bPulledPast = Eye.Z > Catch.Z + 63.;
	const bool bHigh = Higher != INDEX_NONE && Catch.Z > Eye.Z + 33.;
	const TCHAR* Text;
	if (bPulledPast) Text = TEXT("Lower yourself to the blue hand\nto keep climbing.");
	else if (bJugs) Text = TEXT("Jugs   •   Reach over a lip.\nSqueeze and pull down.");
	else if (Move == Rim) Text = TEXT("Grip the rim. Pull it down\nbelow your chest.");
	else if (bHigh) Text = Motion.Hands[0].IsHolding() && Motion.Hands[1].IsHolding() ?
		TEXT("Release the lower hold.\nPull the higher hand down.") :
		TEXT("Pull down to rise.\nReach up with your free hand.");
	else if (Goal.Grip == EClimbGrip::Ledge) Text = TEXT("Grab the higher jug.\nLet go with the lower hand.");
	else if (Goal.Grip == EClimbGrip::HandJam)
		Text = bVR ? TEXT("Hand jam   •   Thumb up.\nSlide your palm in and squeeze.") :
			TEXT("Hand jam   •   Q or E to turn\nthumb up. Push in and grip.");
	else if (Goal.Grip == EClimbGrip::FistJam)
		Text = TEXT("Fist jam   •   Palm to the wall.\nPush into the wide slot and squeeze.");
	else
	{
		const FClimbAnchor* Entry = nullptr;
		for (const auto& Hand : Motion.Hands)
			if (Hand.Preview == EClimbGrip::FingerJam) Entry = &Hand;
		if (Entry && Entry->Contact.FingerTwist >= .95f)
			Text = TEXT("Keep the twist. Lower your\nwrist 3 cm and squeeze to lock.");
		else if (!bVR)
			Text = TEXT("Finger jam   •   Turn sideways.\nHold the mouse button to twist.\nLower your wrist 3 cm.");
		else if (Entry)
			Text = TEXT("Keep your fingers in.\nTwist your forearm 25° either\nway until the second tick.");
		else Text = TEXT("Finger jam   •   Slide fingers in.\nTwist your forearm 25° either way.\nLower your wrist and squeeze.");
	}
	const FVector Mark = bJugs ? FVector(-8., 0., 164.) :
		FVector(FMath::Min(Catch.X, Wall.FaceDepth(Catch)) - 10., Catch.Y,
			bHigh ? Eye.Z + 7. : FMath::Max(Eye.Z - 12., Catch.Z + 16.));
	Label(Prompt, Text, Mark, Eye);
	const float Phase = FMath::Fmod(Time, 5.f);
	const bool bTwist = Goal.Grip == EClimbGrip::FingerJam && Phase > 1.1f && Phase < 2.95f;
	Twist.Mesh->SetVisibility(bTwist);
	if (bTwist)
	{
		const double Roll = FMath::DegreesToRadians(26. * FMath::SmoothStep(1.4f, 2.55f, Phase));
		const FQuat Mirror(FVector::UpVector, Side ? UE_DOUBLE_PI : 0.);
		Twist.Mesh->SetWorldLocationAndRotation(Catch - FVector(8., 0., 0.), Mirror * FQuat(FVector::ForwardVector, Roll));
	}
	if (bJugs || bHigh || bTwist) Target.Mesh->SetVisibility(false);
	else ShowTarget(Catch - FVector(8., 0., 0.), Eye, 7.);
	for (int32 I : {0, 1})
	{
		const int32 J = bJugs ? I : Move;
		const bool bFinger = Route[J].Grip == EClimbGrip::FingerJam;
		const float T = bFinger ? Phase : FMath::Fmod(Time, 3.9f) - (bJugs ? .82f * I : 0.f);
		const bool bDraw = (bJugs || I == Side) && T >= 0.f && T < (bFinger ? 4.45f : bJugs ? 3.f : 3.35f);
		Ghosts[I].SetVisible(bDraw);
		if (!bDraw) continue;
		const FClimbInput Aim = Reach(Wall, J, I);
		const double Enter = FMath::SmoothStep(.1f, 1.25f, T);
		const FVector Start(-24., I ? 6. : -6., Route[J].Grip == EClimbGrip::Ledge ? 2. : -5.);
		FTransform Palm(Aim.Rotation, Aim.Palm + Start * (1. - Enter));
		FClimbContact Contact;
		EClimbGrip Grip = EClimbGrip::Free;
		if (Route[J].Grip == EClimbGrip::Ledge)
		{
			if (Enter > .9) Grip = Wall.SeatFaceGrip(Palm, I == 0, Contact);
		}
		else
		{
			Grip = FClimbingHand::MeasureJam(Palm, I == 0, Grip, Contact, Wall.GetClimbLevel());
			if (Grip == EClimbGrip::FingerJam && T > 1.4f)
			{
				// Pivot around the actual inserted pads. Use the same signed
				// controller roll, skin compression and wrist drop as the player.
				FClimbAnchor Lock;
				Lock.FingerEntry = Palm;
				Lock.EntryPads = Contact;
				Lock.EntryGrip = Aim.Palm;
				Lock.EntryWristZ = Aim.Wrist().Z;
				Lock.EntryController = Aim.Rotation;
				FClimbInput Turn = Aim;
				Turn.Rotation *= FQuat(FVector::ForwardVector,
					FMath::DegreesToRadians((I ? -26. : 26.) * FMath::SmoothStep(1.4f, 2.55f, T)));
				Turn.Palm.Z -= 3.2 * FMath::SmoothStep(2.7f, 3.5f, T);
				if (Lock.UpdateFingerLock(Turn, Turn.Palm, I == 0, Wall.GetClimbLevel()))
				{
					Palm = Lock.PalmWorld;
					Contact = Lock.Contact;
				}
			}
		}
		Contact.bLoaded = T >= (bFinger ? 3.5f : 1.25f);
		if (bFinger) Contact.WristAxis = FRotator(26., I ? -14. : 14., 0.).Vector();
		Ghosts[I].Update(Palm, Contact, Grip, Dt, 1.f, 1.f, Wall.GetClimbLevel());
	}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbingPawn.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTutorialTest, "TradDadVR.Climbing.Tutorial",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTutorialTest::RunTest(const FString& Parameters)
{
	using namespace Climbing101;
	using EStep = FClimbTutorial::EStep;
	AClimbingPawn* Player = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game) continue;
		TActorIterator<AClimbingPawn> It(Context.World());
		if (It) Player = *It;
	}
	if (!TestNotNull(TEXT("Run in the game world"), Player)) return false;
	auto& Van = Player->Camp;
	auto& Guide = Van.Guide;
	auto& Lesson = Player->Tutorial;
	auto& Motion = Player->Motion;
	auto& Gear = Player->Gear;
	auto& Rope = Player->Rope;
	auto& Wall = *Player->Wall;
	const auto Original = Van.Standard;
	const auto OldLevel = Wall.GetClimbLevel();
	const auto OldDestination = Van.Destination;
	ON_SCOPE_EXIT
	{
		Van.Destination = OldDestination;
		Player->PendingScene = EPlayScene::Cabin;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Wall.SetClimbLevel(OldLevel);
	};
	const FVector Head(0., 0., 163.);
	const FQuat Look = FVanMenu::Site.GetRotation() * FRotator(0., -90., 0.).Quaternion();
	Motion.Origin = FVanMenu::Site.TransformPosition({FVanMenu::Kitchen.X, -5., 0.});
	auto Select = [&](const FVector& Palm, float Pressure, bool bBack = false)
	{
		FClimbInput Hands[2] = {};
		Hands[1] = {Palm - Motion.Origin, 0.f, true, Look};
		Hands[1].Trigger = Pressure;
		return Van.Update(Motion.Origin + Head, Look, Motion, Hands, Gear, false, bBack, .65f);
	};
	const FVector Book = Guide.Home.GetLocation();
	TestTrue(TEXT("Cover lies face up on the kitchen counter"), Guide.Title->IsVisible() &&
		(-Guide.Home.GetUnitAxis(EAxis::X)).Equals(FVector::UpVector) &&
		Book.Equals(FVanMenu::Site.TransformPosition(FVanMenu::Kitchen)));
	for (int32 Choice : {0, 1, 2})
	{
		Select(Book, 0.f);
		Select(Book, 1.f);
		TestTrue(TEXT("Trigger opens both pages and leaves the shelf alone"), Guide.IsReady() &&
			!Van.Books[0].IsOut() && Guide.Notes->IsVisible() && Guide.Topo->IsVisible() && Guide.CloseButton->IsVisible());
		const FVector Button = Guide.Pose.TransformPosition({-2., 0., Choice == 0 ? -4.4 : 4.4})
			- Look.RotateVector(FClimbingHand::PointingTip(false));
		TestTrue(TEXT("Opening trigger pull cannot choose"), !Select(Button, 1.f) && Guide.bReading);
		Select(Button, 0.f);
		TestTrue(TEXT("Fingertip highlights the intended answer"), Van.IsPointing(1) &&
			Guide.Highlighted == (Choice == 0 ? FTopoBook::EChoice::No : FTopoBook::EChoice::Yes));
		const auto Next = Select(Button, 1.f, Choice == 1);
		if (Choice < 2)
			TestTrue(TEXT("No and Back only close the guide"), !Next && !Guide.IsOut() &&
				Guide.Pose.Equals(Guide.Home) && Guide.Title->IsVisible() && !Guide.CloseButton->IsVisible());
		else
		{
			if (!TestTrue(TEXT("Yes starts the practice line"), Next && *Next == EPlayScene::Crag &&
				Van.Destination == EClimbLevel::BirchTutorial)) return false;
			Player->PendingScene = Next;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
		}
	}
	TestTrue(TEXT("Fresh practice loops at the mat"), Lesson.AtMat() && !Guide.Pages.Mesh->IsVisible() &&
		Gear.Loadout.Count(0) + Gear.Loadout.Count(1) == 0 && !Gear.Mat.Blocks(Motion.Origin));
	constexpr float Dt = 1.f / 90.f;
	FClimbInput Hands[2] = {};
	auto Tick = [&]()
	{
		FClimbInput Samples[] = {Hands[0], Hands[1]};
		Gear.Read(Motion, Head, Samples);
		Rope.Read(Motion, Gear, Head, Samples);
		const auto Next = Motion.Step(Wall, Samples, Head, Dt, &Rope);
		Gear.Update(Motion, Head, Samples, Wall, Dt);
		Rope.Update(Motion, Gear, Wall, Head, Samples, Dt);
		Lesson.Update(Motion, Gear, Rope, Wall, Head, Dt, true);
		return Next;
	};
	auto Grip = [&](int32 I, FVector Point, float Pressure)
	{
		Hands[I] = {Point - Motion.Origin - FVector(2.4, 0., -3.1), Pressure, true};
		Tick();
	};
	for (int32 I : {0, 1})
	{
		const int32 Size = I ? FClimbTutorial::GoldNut : FClimbTutorial::RedCam;
		const FVector Supply = Gear.Mat.Samples[Size].TransformPosition({0., 0., -5.});
		Grip(I, Supply, 0.f);
		Grip(I, Supply, 1.f);
		TestTrue(TEXT("A lifted sample still needs to reach a hip"), Lesson.AtMat() && Gear.Hands[I].Supply == Size);
		Grip(I, Motion.Origin + Head + Motion.BodyRotation.RotateVector(FRack::LoopPoint(I, 4, .5)), 0.f);
		TestEqual(TEXT("Sample reaches the loop"), Gear.Loadout[I].Size, Size);
	}
	if (!TestTrue(TEXT("Both pieces racked"), Lesson.Step == EStep::PlaceCam)) return false;
	// Isolate the two approach signs from the mat's loadout counter.
	TInlineComponentArray<UWidgetComponent*> Signs(Player);
	Signs.RemoveAll([](UWidgetComponent* Sign) { return !Sign->IsVisible(); });
	Lesson.Hide();
	Signs.RemoveAll([](UWidgetComponent* Sign) { return Sign->IsVisible(); });
	if (!TestEqual(TEXT("Pause hides both approach signs"), Signs.Num(), 2)) return false;
	TestTrue(TEXT("Paused signs stop ticking and the target disappears"),
		!Signs[0]->IsComponentTickEnabled() && !Signs[1]->IsComponentTickEnabled() && !Lesson.Target.Mesh->IsVisible());
	Lesson.Update(Motion, Gear, Rope, Wall, Head, Dt, true);
	TestTrue(TEXT("Resume requests a redraw for both signs and restores the target"),
		Signs[0]->IsVisible() && Signs[1]->IsVisible() && Signs[0]->IsComponentTickEnabled()
		&& Signs[1]->IsComponentTickEnabled() && Lesson.Target.Mesh->IsVisible());
	const FVector Mat = Gear.Mat.Frame.GetLocation();
	const int32 NearMat = FVector::DistSquared2D(Signs[0]->GetComponentLocation(), Mat) <
		FVector::DistSquared2D(Signs[1]->GetComponentLocation(), Mat) ? 0 : 1;
	auto* Directions = Signs[NearMat];
	auto* Prompt = Signs[1 - NearMat];
	const auto WalkSign = Prompt->GetSlateWidget();
	// Simulate the end of the widget's one render tick, including in NullRHI.
	Prompt->SetComponentTickEnabled(false);
	FClimbMotion Walking = Motion;
	Walking.Origin = FVector(-130., 0., 0.);
	Lesson.Update(Walking, Gear, Rope, Wall, Head, Dt, true);
	TestTrue(TEXT("Leaving the mat hides directions without redrawing the walk prompt"),
		!Directions->IsVisible() && Prompt->IsVisible() && WalkSign.IsValid()
		&& Prompt->GetSlateWidget() == WalkSign && !Prompt->IsComponentTickEnabled());
	FClimbRope Hanging;
	Hanging.bHanging = true;
	Lesson.Update(Walking, Gear, Hanging, Wall, Head, Dt, true);
	TestTrue(TEXT("Hanging redraws the new prompt and hides the target"),
		Prompt->IsVisible() && Prompt->IsComponentTickEnabled() && Prompt->GetSlateWidget() != WalkSign
		&& !Lesson.Target.Mesh->IsVisible());
	Motion.Walk(Wall, Head, FClimbMotion::Base - Motion.Origin);
	TestTrue(TEXT("A direct approach from the mat is clear"), Motion.Origin.Equals(FClimbMotion::Base, 1.));
	Motion.BodyRotation = FQuat::Identity;
	Lesson.Time = 3.6f;
	Lesson.Update(Motion, Gear, Rope, Wall, Head, Dt, true);
	TestTrue(TEXT("The pause between demonstrations keeps the prompt and target"),
		Prompt->IsVisible() && Lesson.Target.Mesh->IsVisible() && !Lesson.Tool.Mesh->IsVisible());
	Lesson.Time = 0.f;
	Lesson.Update(Motion, Gear, Rope, Wall, Head, Dt, true);
	TestTrue(TEXT("The next demonstration shows the tool again"), Lesson.Tool.Mesh->IsVisible());
	for (int32 I : {0, 1})
	{
		const bool bCam = I == 0;
		const FTransform Goal = Placement(Wall, bCam);
		const FVector Slot = Gear.Slot(I, Motion.Origin + Head).TransformPosition({0., 0., -4.});
		Grip(I, Slot, 0.f);
		Grip(I, Slot, 1.f);
		auto Place = [&](double X, double Z, float Pressure, float Trigger)
		{
			FTransform Aim = Goal;
			Aim.AddToTranslation({X, 0., Z});
			const auto Palm = ToolHand(Aim, I);
			Hands[I] = {Palm.GetLocation() - Motion.Origin, Pressure, true, Palm.GetRotation()};
			Hands[I].Trigger = Trigger;
			Tick();
		};
		Place(-25., 0., 1.f, bCam);
		Place(0., 0., 1.f, bCam);
		TestTrue(TEXT("Insertion is not a placement"), Lesson.Step == (bCam ? EStep::PlaceCam : EStep::PlaceNut));
		Place(0., bCam ? 0. : -15., 1.f, 0.f);
		Place(0., bCam ? 0. : -15., 0.f, 0.f);
		const FPiece& Set = Gear.Pieces[I];
		if (!TestTrue(FString::Printf(TEXT("Piece %d seats at %s"), I, *Set.Head.GetLocation().ToString()),
			Set.Location == ELocation::Placed && Set.Fit.bSeated &&
			Lesson.Step == (bCam ? EStep::ClipCam : EStep::ClipNut))) return false;
		const FQuickdraw Draw = Set.Draw();
		TestTrue(TEXT("The example draw has a reachable gate"), FClimbRope::Accessible(Draw, Wall));
		auto Feed = [&](FVector Point, float Pressure)
		{
			const auto Palm = RopeHand(Point);
			Hands[1] = {Palm.GetLocation() - Motion.Origin, Pressure, true, Palm.GetRotation()};
			Tick();
		};
		const FVector Knot = FClimbRope::Tie(Motion.Origin + Head);
		Feed(Knot, 0.f);
		Feed(Knot, 1.f);
		Feed(Draw.Gate(), 1.f);
		if (!TestTrue(TEXT("Lower carabiner receives real rope"), Set.bClipped && Rope.Clips.Contains(I))) return false;
		Feed(Draw.Gate(), 0.f);
	}
	TestTrue(TEXT("Both clipped pieces unlock the jugs"), Lesson.Step == EStep::Jugs);
	for (int32 J = 0; J <= Rim; ++J)
	{
		TestEqual(FString::Printf(TEXT("Demonstrate the next reachable hold %d"), J), Lesson.Move, J);
		const int32 I = J % 2;
		const auto& Anchor = Motion.Hands[I];
		auto& Hand = Hands[I];
		Hand = Reach(Wall, J, I);
		Hand.Palm -= Motion.Origin;
		TestTrue(FString::Printf(TEXT("Handoff %d in range at %s"), J, *Hand.Palm.ToString()),
			Hand.Palm.Size2D() <= 74. && Hand.Palm.Z <= 211.);
		Tick();
		if (Route[J].Grip == EClimbGrip::FingerJam)
		{
			TestTrue(TEXT("Insertion prompts a twist"), Anchor.Preview == EClimbGrip::FingerJam && Lesson.Step == EStep::Fingers);
			Lesson.Time = 1.8f;
			Tick();
			TestTrue(TEXT("Show the rotation above the finger slot"), Lesson.Twist.Mesh->IsVisible());
			Lesson.Hide();
			TestFalse(TEXT("Pause hides the rotation"), Lesson.Twist.Mesh->IsVisible());
			Hand.Rotation *= FQuat(FVector::ForwardVector, FMath::DegreesToRadians(26.));
			Tick();
			TestTrue(TEXT("A twist without a drop is not a lock"), !Anchor.IsHolding() &&
				Anchor.Contact.FingerTwist >= .95f && Lesson.Step == EStep::Fingers);
			Hand.Palm.Z -= 3.2;
			Tick();
		}
		if (!TestTrue(FString::Printf(TEXT("Move %d expected %d, caught %d, quality %.2f"), J,
			int32(Route[J].Grip), int32(Anchor.Grip), Anchor.Contact.Quality),
			Anchor.Grip == Route[J].Grip && (J >= 2 || Anchor.Contact.Quality >= .68f))) return false;
		if (J == 2) TestTrue(TEXT("Hand jam unlocks fists"), Lesson.Step == EStep::Fists);
		if (J == 4) TestTrue(TEXT("Fist unlocks fingers"), Lesson.Step == EStep::Fingers);
		if (J == 8) TestTrue(TEXT("Finger lock unlocks the finish"), Lesson.Step == EStep::Summit);
		Hands[1 - I].Squeeze = 0.f;
		const double Rise = J == Rim ? 55. : FMath::Clamp(Route[J + 1].Z - Motion.Origin.Z - 175., 0., 48.);
		const FVector End(J < 2 ? 43. : 48., J < 2 ? Hand.Palm.Y : 0., Hand.Palm.Z - Rise);
		const FVector Delta = (Hand.Palm - End) / 42.;
		for (int32 N = 0; N < 42; ++N)
		{
			Hand.Palm -= Delta;
			if (Tick() == EClimbTransition::TopOut) { Motion.BeginMantle(true); break; }
		}
	}
	for (int32 N = 0; N < 300 && Motion.IsMantling(); ++N) Tick();
	TestTrue(FString::Printf(TEXT("Finish on the seven metre summit without a belay, floor %.2f step %d"),
		Motion.Origin.Z, int32(Lesson.Step)), Lesson.Step == EStep::Complete && Motion.bOnTop && Rope.Belay == INDEX_NONE);
	TestTrue(TEXT("The summit shows only the final prompt"),
		Prompt->IsVisible() && !Directions->IsVisible() && !Lesson.Target.Mesh->IsVisible());
	Player->PlacePlayer(EClimbTransition::ReturnToBase);
	TestTrue(TEXT("Restart clears clips and returns to the practice mat"), Lesson.AtMat() && Rope.Clips.IsEmpty());
	Player->PendingScene = EPlayScene::Cabin;
	Player->PlacePlayer(EClimbTransition::ReturnToBase);
	TestTrue(TEXT("Return to van clears the demonstration"), Lesson.Step == EStep::Off && !Lesson.Target.Mesh->IsVisible());
	for (int32 J = 0; J < FLoadout::Capacity; ++J)
		TestTrue(TEXT("Practice leaves the saved kit untouched"),
			Gear.Loadout[J].Side == Original[J].Side && Gear.Loadout[J].Size == Original[J].Size);
	return true;
}
#endif
