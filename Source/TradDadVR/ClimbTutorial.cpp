#include "ClimbTutorial.h"

#include "BirchLesson.h"
#include "CampMesh.h"
#include "RouteBook.h"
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
constexpr int32 JugRim = UE_ARRAY_COUNT(BirchLesson::Steps);
constexpr int32 Rim = UE_ARRAY_COUNT(Route) - 1;

// Looking along the inserted fingers, roll the thumb edge toward the
// palm. Both the demonstration controller and arrow use this same turn.
FQuat FingerTurn(int32 Side, float Phase)
{
	const double Degrees = (Side ? 25. : -25.) * FMath::SmoothStep(1.4f, 2.55f, Phase);
	return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Degrees));
}

FClimbInput Reach(const AClimbingCrag& Wall, int32 Move, int32 Side, bool bFirst = false)
{
	if (bFirst)
	{
		const auto& First = ClimbRoutes::For(EClimbLevel::BirchTutorial)[0];
		const bool bRim = Move == JugRim;
		const FVector Point = bRim ? Wall.RimAt(First.Point(First.Height()).Y + (Side ? 18. : -18.)) -
			FVector(4., 0., 5.) : BirchLesson::Palm(Move);
		return {Point, 1.f, true, FRotator(bRim ? 70. : 59., 0., 0.).Quaternion()};
	}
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
	return FTransform(FRotator(-25., 0., 0.), ClimbRoutes::For(Wall.GetClimbLevel())[bCam ? 3 : 2].Point(bCam ? 130. : BirchLesson::NutEntries[0]) + FVector(5., 0., 0.));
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

void FClimbTutorial::Initialize(AActor* Owner, UMaterialInterface* Preview)
{
	if (!Target.Mesh.IsValid())
	{
		Prompt.Initialize(Owner);
		auto* Overlay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ClimbMenu"));
		Prompt.SetMaterial(Overlay);
		for (auto* Model : {&SampleCopy, &Tool, &Strand, &Target, &OtherWrist, &Twist, &Confetti})
		{
			Model->Initialize(Owner, Preview);
			Model->Material->SetScalarParameterValue(TEXT("Opacity"), .86f);
		}
		FCampMesh Ring;
		Ring.Ring({}, FVector::RightVector, FVector::UpVector, .052, FLinearColor(.045f, .52f, 1.f), 32);
		Ring.Upload(*Target.Mesh.Get());
		Ring.Upload(*OtherWrist.Mesh.Get());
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
}

void FClimbTutorial::Choose(int32 RouteIndex, const AClimbingCrag& Wall, FRouteBook& Guide, bool bVR)
{
	Line = RouteIndex;
	Enter(EStep::Choose);
	Guide.Show(Wall.GetClimbLevel(), Line, (1u << Line) - 1, bVR, INDEX_NONE, INDEX_NONE,
		nullptr, Wall.RouteStarts()[Line == Cams ? Nuts : First].Mat);
}

void FClimbTutorial::Arrive(AActor* Owner, UMaterialInterface* Preview, FClimbMotion& Motion,
	Protection::FRack& Gear, FClimbRope& Rope, const AClimbingCrag& Wall, const FVanMenu& Camp,
	FRouteBook& Guide, int32 Choice, int32 Finish, bool bVR)
{
	using namespace Protection;
	Initialize(Owner, Preview);
	Move = Piece = Wanted = CamSide = CamPiece = INDEX_NONE;
	Time = ClosedTime = NutReminder = 0.f;
	bTriggerLearned = bBelowCam = false;
	Motion.bWalked = true;
	Gear.Mat.Hide();
	for (auto& Hand : Gear.Hands) Hand.bWaitForRelease = true;
	const auto Starts = Wall.RouteStarts();
	if (!ensure(Starts.Num() == 4 && Wall.FinishClips().Num() == 4)) return;
	if (Step == EStep::Off || (Choice == INDEX_NONE && Choosing() && Line == First))
	{
		Gear.Loadout = {};
		Gear.Loadout.LoopLimit = 4; // Five wires span both hips.
		Motion.Origin = Camp.Parking.TransformPosition({0., 177., 0.});
		Motion.GroundZ = Motion.Origin.Z = Wall.GroundHeight(Motion.Origin);
		Rope.Untie();
		Choose(First, Wall, Guide, bVR);
		return;
	}
	if (Finish == Cams || Returning())
	{
		// After the normal summit fade, teach the actual crag exit from
		// a clear spot on the approach. A restart stays in this lesson.
		VanCentre = Camp.Parking.TransformPosition(FVanMenu::Exterior.GetCenter());
		Motion.Origin = VanCentre + FVector(475., 0., 0.);
		Motion.GroundZ = Motion.Origin.Z = Wall.GroundHeight(Motion.Origin);
		Motion.BodyRotation = FRotator(0., 180., 0.).Quaternion();
		Gear.Loadout = {};
		Rope.Untie();
		Enter(EStep::ReturnToVan);
		return;
	}
	// The first lead ends with the normal summit fade back to its own
	// base. Rack off the recovered nuts at the next mat.
	if (Finish == Nuts || (Choice == INDEX_NONE && Choosing()))
	{
		const bool bLast = Finish == Nuts || Line == Cams;
		Motion.Origin = Starts[bLast ? Nuts : Jams].Feet;
		Motion.GroundZ = Motion.Origin.Z;
		Rope.Untie();
		Choose(bLast ? Cams : Nuts, Wall, Guide, bVR);
		return;
	}
	if (Choice != INDEX_NONE) Line = Choice;
	const FRouteStart& Start = Starts[Line];
	Motion.Origin = Start.Feet;
	Motion.GroundZ = Start.Feet.Z;
	if (Line <= Jams)
	{
		Motion.bUnlimitedEndurance = Line == First;
		if (Step == EStep::Walk)
		{
			Rope.Untie();
			return;
		}
		Rope.StartTopRope(Wall, Line);
		Enter(Line == First ? EStep::Climb : EStep::Cuffs);
		return;
	}

	// Supply real copies, so both hands can pick up the same size, and
	// taking an item back off a full loop returns it to this mat only.
	Rope.GroundFeed = Start.Feed;
	Rope.RequiredFinish = Line;
	Gear.Mat.Owned.Init(0, Catalogue().Num());
	Gear.Mat.Owned[BirchLesson::Gold] = 2;
	Gear.Mat.Owned[BirchLesson::Grey] = 2;
	Gear.Mat.Owned[BirchLesson::BigBlue] = 1;
	Gear.Mat.Owned[BirchLesson::SmallBlue] = 1;
	if (Line == Cams)
	{
		Gear.Mat.Owned[RedCam] = 3;
		Gear.Mat.Owned[GoldCam] = 1;
	}
	Gear.Mat.Available = Gear.Mat.Owned;
	for (int32 J = 0; J < FLoadout::Capacity; ++J)
		if (Gear.Loadout[J].Size != INDEX_NONE) --Gear.Mat.Available[Gear.Loadout[J].Size];
	// Bell Mouth supplies cams. Nuts reach its mat only when the player
	// takes them off the harness they brought from Double Take.
	if (Line == Cams)
		for (int32 Id = 0; Id < Catalogue().Num(); ++Id)
			if (!Catalogue()[Id].bCam) Gear.Mat.Available[Id] = 0;
	Gear.Mat.Place(Start.Mat);
	CheckGear(Gear, Wall);
	if (AtMat())
	{
		Motion.Origin = Start.Mat.TransformPosition({-54., 0., 0.});
		Motion.GroundZ = Motion.Origin.Z = Wall.GroundHeight(Motion.Origin);
		Motion.BodyRotation = Start.Mat.GetRotation();
	}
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
	HideHint();
	if (Confetti.Mesh.IsValid()) Confetti.Mesh->SetVisibility(false);
	if (Target.Mesh.IsValid()) Target.Mesh->SetVisibility(false);
	if (OtherWrist.Mesh.IsValid()) OtherWrist.Mesh->SetVisibility(false);
	Prompt.Hide();
}

void FClimbTutorial::Stop()
{
	Hide();
	Step = EStep::Off;
	Line = INDEX_NONE;
}

void FClimbTutorial::Enter(EStep Next)
{
	if (Step == Next) return;
	Step = Next;
	Time = NutReminder = 0.f;
	bReleased = false;
	Hide();
}

void FClimbTutorial::Filter(FClimbInput (&Input)[2], const FClimbMotion& Motion,
	Protection::FRack& Gear, const FVector& Head)
{
	for (int32 I : {0, 1}) bTracked[I] = Input[I].bTracked;
	if (Step == EStep::Cuffs)
	{
		// Read until ready. A grip already down on arrival cannot dismiss
		// the explanation or turn into the first catch on the next frame.
		bool bDown = false, bPressed = false;
		for (const auto& Hand : Input)
		{
			bDown |= Hand.bTracked && Hand.Squeeze >= .26f;
			bPressed |= Hand.bTracked && Hand.Squeeze >= .56f;
		}
		if ((bTracked[0] || bTracked[1]) && !bDown) bReleased = true;
		if (bReleased && bPressed)
		{
			for (auto& Hand : Gear.Hands) Hand.bWaitForRelease = true;
			Enter(EStep::Climb);
		}
	}
	else if (Step == EStep::Climb || Step == EStep::Lead || Step == EStep::Anchor ||
		(Line == Cams && (Step == EStep::Place || Step == EStep::Clip)))
	{
		// The top rope is tied to this route. Do not start up another
		// crack after wandering away from the takeoff.
		if (!Motion.CanWalk() || Motion.bOnTop ||
			FMath::Abs((Motion.Origin + Head).Y - ClimbRoutes::For(EClimbLevel::BirchTutorial)[Line].Point(145.).Y) < 92.)
			return;
	}
	for (auto& Hand : Input) Hand.bUsingGear = true;
}

void FClimbTutorial::CheckGear(const Protection::FRack& Gear, const AClimbingCrag& Wall)
{
	using namespace Protection;
	const bool bCam = Line == Cams;
	int32 Red = 0, GoldCams = 0, Best = 0;
	int32 Wires[BirchLesson::Grey + 1] = {};
	Piece = INDEX_NONE;
	for (int32 J = 0; J < Gear.Pieces.Num(); ++J)
	{
		const int32 Size = Gear.Loadout[J].Size;
		if (Size == INDEX_NONE) continue;
		Red += Size == RedCam;
		GoldCams += Size == GoldCam;
		if (Size <= BirchLesson::Grey) ++Wires[Size];
		if (Gear.Size(J).bCam != bCam) continue;
		const auto& P = Gear.Pieces[J];
		// A loose or removed piece must never unlock the lead. The first
		// nut needs to be in the demonstrated taper on this very crack.
		const bool bPlaced = P.Location == ELocation::Placed && P.Fit.bSeated &&
			(bCam || FVector::Dist(P.Head.GetLocation(), Climbing101::Placement(Wall, false).GetLocation()) < 28.);
		const int32 Rank = bPlaced ? (P.bClipped ? 6 : 5) : P.Hand != INDEX_NONE ? 4 :
			P.Location == ELocation::Placed ? 3 : Size == GoldCam || Size == BirchLesson::SmallBlue ? 1 : 2;
		if (Rank > Best) { Best = Rank; Piece = J; }
	}
	if (bCam) Wanted = Red < 2 ? RedCam : GoldCams < 1 ? GoldCam : INDEX_NONE;
	else
	{
		// Either large gold or grey can be doubled. Leave a small blue for the side seam.
		using namespace BirchLesson;
		Wanted = !Wires[Gold] ? Gold : !Wires[Grey] ? Grey :
			!Wires[BigBlue] ? BigBlue : !Wires[SmallBlue] ? SmallBlue :
			Wires[Gold] + Wires[Grey] < 3 ? Gold : INDEX_NONE;
	}
	Enter(Wanted != INDEX_NONE ? EStep::Rack : Best == 6 ? EStep::Lead : Best == 5 ? EStep::Clip : EStep::Place);
}

void FClimbTutorial::ShowTarget(const FVector& Point, const FVector& Eye, double Radius)
{
	const double Pulse = 1. + .085 * FMath::Sin(4. * Time);
	Target.Mesh->SetWorldTransform(FTransform((Eye - Point).Rotation(), Point, FVector(Radius * Pulse)));
	Target.Mesh->SetVisibility(true);
}

void FClimbTutorial::Update(FClimbMotion& Motion, const Protection::FRack& Gear, FClimbRope& Rope,
	const AClimbingCrag& Wall, FRouteBook& Guide, const FVector& Head, const FQuat& Sight,
	float Dt, bool bVR, bool bLanded)
{
	using namespace Climbing101;
	if (Step == EStep::Off || Graduating()) return;
	Time += Dt;
	const FVector Eye = Motion.Origin + Head;
	View = FTransform(Sight, Eye);
	bInVR = bVR;
	const FQuat Look = FRotator(0., Sight.Rotator().Yaw, 0.).Quaternion();
	if (Motion.IsFalling() || Motion.IsMantling()) { Hide(); return; }
	if (Returning())
	{
		const FVector ToVan = Look.UnrotateVector(VanCentre - Eye);
		const bool bFacing = ToVan.X > FMath::Abs(ToVan.Y);
		const TCHAR* Text = !bFacing ? (ToVan.Y < 0. ? TEXT("Turn left toward the van.") : TEXT("Turn right toward the van.")) :
			bVR ? TEXT("Point at the van. When it turns green,\nsqueeze the trigger to go inside.") :
			TEXT("Hold T to point at the van.\nClick when it turns green.");
		ShowHint(bFacing ? EHint::RightTrigger : EHint::Message, Text);
		Ghosts[1].SetVisible(bFacing);
		if (bFacing)
		{
			const double ReachOut = FMath::SmoothStep(.1f, 1.f, FMath::Fmod(Time, 2.8f));
			const FVector Palm = Eye + Look.RotateVector({32. + 19. * ReachOut, 19., -30. + 16. * ReachOut});
			const FQuat Aim = (VanCentre - Palm).Rotation().Quaternion();
			Ghosts[1].Update(FTransform(Aim, Palm), {}, EClimbGrip::Point, Dt);
		}
		return;
	}
	if (bLanded && Step == EStep::Rappel)
	{
		if (Line == First) Enter(EStep::Walk);
		else Choose(Nuts, Wall, Guide, bVR);
	}
	if (Choosing())
	{
		ShowHint(Line == First ? EHint::FirstTopo : Line == Nuts ? EHint::NutTopo : EHint::CamTopo);
		return;
	}
	if (Step == EStep::Walk)
	{
		const auto& Start = Wall.RouteStarts()[Jams];
		const FVector Point = Wall.CrackPoint(145.f);
		if (Motion.CanWalk() && FVector::Dist2D(Eye, Start.Feet) < 43. && Rope.StartTopRope(Wall, Jams))
		{
			Line = Jams;
			Move = INDEX_NONE;
			Motion.bUnlimitedEndurance = false;
			Enter(EStep::Cuffs);
		}
		else
		{
			ShowTarget(Point - FVector(8., 0., 0.), Eye, 14.);
			const FVector Delta = Look.UnrotateVector(Point - Eye);
			ShowHint(EHint::Walk, Delta.X > FMath::Abs(Delta.Y) ? TEXT("Walk to Silver Birch") :
				Delta.Y < 0. ? TEXT("<   Silver Birch") : TEXT("Silver Birch   >"));
			return;
		}
	}
	if (Step == EStep::Cuffs)
	{
		ShowHint(EHint::Cuffs);
		for (int32 I : {0, 1})
		{
			auto& Ring = I ? OtherWrist : Target;
			const FVector Wrist = Motion.Hands[I].PalmWorld.TransformPosition({-11.5, 0., 0.});
			const bool bVisible = bTracked[I] && FVector::DistSquared(Eye, Wrist) > FMath::Square(14.);
			Ring.Mesh->SetVisibility(bVisible);
			if (bVisible)
			{
				const double Radius = 5.8 + .7 * FMath::Sin(5. * Time);
				Ring.Mesh->SetWorldTransform(FTransform((Eye - Wrist).Rotation(), Wrist, FVector(Radius)));
			}
		}
		return;
	}
	if (Line <= Jams)
	{
		if (Motion.bOnTop || Step == EStep::Mount || Step == EStep::Rappel)
		{
			Enter(Rope.Device.bMounted ? EStep::Rappel : EStep::Mount);
			if (Step == EStep::Rappel) ShowHint(EHint::Lower);
			else
			{
				const bool bTaken = Rope.Device.Hand != INDEX_NONE;
				const FTransform Belt(Motion.BodyRotation, Eye);
				ShowTarget(Belt.TransformPosition(bTaken ? FRappelDevice::Loop : FRappelDevice::Hip), Eye, 8.);
				ShowHint(EHint::Message, bTaken ? TEXT("Move it to the front belay loop.\nRelease when it glows green.") :
					TEXT("Grip the teal rappel device\non your right hip."));
			}
			return;
		}
		if (Rope.bHanging)
		{
			HideAnimatedParts();
			Target.Mesh->SetVisibility(false);
			ShowHint(EHint::Message, TEXT("The rope caught you.\nRelease your grip and grab a hold."));
		}
		else ShowClimb(Motion, Wall, Eye, Dt, bVR);
		return;
	}

	if (Motion.bOnTop)
	{
		Enter(EStep::Anchor);
		const FVector Seat = Wall.FinishClips()[Line];
		ShowTarget(Seat, Eye, 8.);
		const bool bNear = FVector::Dist2D(Eye, Seat) < 78.;
		ShowHint(EHint::Message, !bNear ? TEXT("Walk up to the marked anchor.") :
			Rope.Hands[0].IsHolding() || Rope.Hands[1].IsHolding() ? TEXT("Bring the rope to the ring.") :
			TEXT("Grip the rope at your knot.\nClip the top anchor."));
		if (Rope.FinishIndex == Line && Line == Cams) Enter(EStep::Graduate);
		return;
	}
	if (Motion.HasFooting()) CheckGear(Gear, Wall);
	else Enter(EStep::Lead);
	if (Line == Nuts && !Rope.bHanging && (Step == EStep::Place || Step == EStep::Lead) &&
		TeachNutFit(Gear, Eye, Dt)) return;
	if (Line == Cams && !Rope.bHanging && TeachTrigger(Gear, Dt)) return;
	if (Step != EStep::Lead)
	{
		ShowGear(Motion, Gear, Rope, Wall, Eye, Dt, bVR);
		return;
	}
	if (Rope.bHanging)
		ShowHint(EHint::Message, TEXT("Grip the rope and pull down.\nReach up and repeat."));
	else if (Line == Nuts && !Motion.CanWalk())
	{
		GuideNuts(Gear, Eye);
		return;
	}
	else if (Time < 6.f || Motion.HasFooting())
		ShowHint(EHint::Message, Line == Nuts ? TEXT("Lead up Double Take.\nPlace and clip nuts as you go.") :
			TEXT("Lead up Bell Mouth.\nPlace and clip cams as you go."));
	else HideHint();
	Target.Mesh->SetVisibility(false);
}

bool FClimbTutorial::TeachTrigger(const Protection::FRack& Gear, float Dt)
{
	// A mat copy and a racked cam both respond to the trigger. Keep the
	// same hand for a complete squeeze and release, even with two cams.
	if (bTriggerLearned) return false;
	const int32 FirstSide = CamSide == INDEX_NONE ? 0 : CamSide;
	for (int32 I : {FirstSide, 1 - FirstSide})
	{
		const auto& Hand = Gear.Hands[I];
		if (!bTracked[I] || !Hand.bGripping || !Hand.IsCarrying()) continue;
		const bool bMat = Hand.Supply != INDEX_NONE;
		const auto& Lifted = Gear.Mat.Lifted[I];
		if (bMat ? !Protection::Catalogue()[Hand.Supply].bCam || !Lifted.Mesh.IsValid() :
			!Gear.Size(Hand.Held).bCam || Gear.Pieces[Hand.Held].Location != Protection::ELocation::InHand) continue;
		const int32 Copy = bMat ? Protection::FLoadout::Capacity + Hand.Supply : Hand.Held;
		if (CamSide != I || Copy != CamPiece) ClosedTime = 0.f;
		CamSide = I;
		CamPiece = Copy;
		const FVector Tip = bMat ? Lifted.Mesh->GetComponentLocation() : Gear.Pieces[Hand.Held].Head.GetLocation();
		const double Pull = bMat ? Lifted.Pull[0] : Gear.Pieces[Hand.Held].Trigger;
		const FVector Ray = View.InverseTransformPosition(Tip).GetSafeNormal();
		const bool bInView = Ray.X > .82;
		// Keep the card opposite the lobes. A dead zone avoids flips as
		// the player holds the cam in the middle of the view.
		if (FMath::Abs(Ray.Z) > .085) bBelowCam = Ray.Z > 0.;
		// Looking toward the lobes is a proxy for attention, without eye tracking.
		if (!bInView) ClosedTime = 0.f;
		else if (Pull >= .65) ClosedTime += Dt;
		else if (ClosedTime < .2f) ClosedTime = 0.f;
		else if (Pull <= .2)
		{
			bTriggerLearned = true;
			return false;
		}
		HideAnimatedParts();
		Target.Mesh->SetVisibility(false);
		const TCHAR* Text = !bInView ? (bInVR ? TEXT("Look at the cam in your hand.\nKeep gripping to try the trigger.") :
			TEXT("Look at the cam in your hand.\nKeep holding the mouse button.")) :
			ClosedTime >= .2f ? (bInVR ? TEXT("The lobes are closed.\nRelease the trigger, keep gripping.\nWatch the lobes open.") :
				TEXT("The lobes are closed.\nRelease Ctrl, keep holding the mouse.\nWatch the lobes open.")) :
			bInVR ? TEXT("Watch the cam lobes\nKeep holding the grip.\nSqueeze the trigger to close them.") :
				TEXT("Watch the cam lobes\nKeep holding the mouse button.\nHold Ctrl on that side to close them.");
		ShowHint(I ? EHint::RightTrigger : EHint::LeftTrigger, Text);
		return true;
	}
	CamSide = CamPiece = INDEX_NONE;
	ClosedTime = 0.f;
	return false;
}

bool FClimbTutorial::TeachNutFit(const Protection::FRack& Gear, const FVector& Eye, float Dt)
{
	using namespace BirchLesson;
	using namespace Protection;
	const FPiece* Small = nullptr;
	const FPiece* Large = nullptr;
	for (int32 J = 0; J < Gear.Pieces.Num(); ++J)
	{
		const int32 Size = Gear.Loadout[J].Size;
		if (Size == INDEX_NONE) continue;
		const auto& P = Gear.Pieces[J];
		if (Size == SmallBlue) Small = &P;
		if (Size != Gold && Size != Grey && Size != BigBlue) continue;
		if (P.Location == ELocation::InHand)
		{
			// A pickup or a size change should restore the placement cue immediately.
			NutReminder = 0.f;
			return false;
		}
		if (!Large && P.Location == ELocation::Rack) Large = &P;
	}
	if (!Small) return false;

	// React to insertion, never to the grab. Check the release position
	// before gravity carries a miss in the side seam below its opening.
	const bool bHeld = Small->Location == ELocation::InHand;
	if (bHeld || (Small->Location == ELocation::Sliding && Small->Drop == 0.))
	{
		NutReminder = 0.f;
		const FVector P = Small->Head.GetLocation();
		const auto& Main = NutSlot(0);
		if (!NearOpening(Main, P) || Main.Inset(P) <= 0. ||
			P.Z >= NutEntries[SideEntry] || NutSlot(SideEntry).IsOpen(P.Z)) return false;
		if (!bHeld) NutReminder = 4.f;
	}
	else
	{
		NutReminder = FMath::Max(0.f, NutReminder - Dt);
		if (NutReminder == 0.f) return false;
	}

	HideAnimatedParts();
	if (!bHeld && Large) ShowTarget(Large->Head.GetLocation(), Eye, 2.9);
	else Target.Mesh->SetVisibility(false);
	ShowHint(EHint::Message, bHeld ? TEXT("Too small for this crack.\nRelease your grip to let it slide.") :
		Large ? TEXT("Too small for this crack.\nSave it for the thin seam higher up.\nTry the marked nut at your hip.") :
		TEXT("Too small for this crack.\nSave it for the thin seam higher up."));
	return true;
}

void FClimbTutorial::GuideNuts(const Protection::FRack& Gear, const FVector& Eye)
{
	using namespace BirchLesson;
	// Follow real placements, including a bumped or unclipped piece. Skip
	// a missed target once it is below reach, so hints never demand a fall.
	for (int32 J = 1; J < UE_ARRAY_COUNT(NutEntries); ++J)
	{
		const FVector Entry = NutSlot(J).Point(NutEntries[J]);
		if (Eye.Z > Entry.Z + 38. || (J != 1 && Eye.Z < Entry.Z - 100.)) continue;
		const Protection::FPiece* Seated = nullptr;
		for (const auto& P : Gear.Pieces)
			if (P.Location == Protection::ELocation::Placed && P.Fit.bSeated &&
				FVector::DistSquared(P.Head.GetLocation(), Entry) < FMath::Square(23.))
			{
				Seated = &P;
				break;
			}
		if (Seated && Seated->bClipped) continue;
		const bool bSide = J == SideEntry;
		const FVector Mark = Seated ? Seated->Draw().Gate() : NutSlot(J).Point(Entry.Z - 8.);
		// Looking up or across, the far edge of the billboard can enter
		// the rock. Keep its projection on the pinch as we bring it clear.
		const double Lift = Seated ? 0. : FMath::Min(.24, 8. / FMath::Max(1., Mark.X - Eye.X));
		ShowTarget(FMath::Lerp(Mark, Eye, Lift), Eye, Seated ? 5. : 7. * (1. - Lift));
		const TCHAR* Text = Seated ? TEXT("Clip the lower carabiner.") :
			J == 1 ? TEXT("Place and clip the next nut soon.\nToo far above the last clip, you could hit the ground.") :
			bSide ? TEXT("The main crack is parallel here.\nUse the small blue nut in the seam on the right.") :
			TEXT("Place and clip a large nut here.");
		ShowHint(EHint::Message, Text);
		return;
	}
	Target.Mesh->SetVisibility(false);
	HideHint();
}

bool FClimbTutorial::Celebrate(const FVector& Eye, const FQuat& Look, float Dt)
{
	// A single short-lived mesh of tumbling paper strips. Keep the burst
	// in world space so turning the head does not drag the paper with it.
	Time += Dt;
	if (Time >= 2.8f) return true;
	if (!Confetti.Mesh->IsVisible())
		Confetti.Mesh->SetWorldTransform(FTransform(Look, Eye + Look.RotateVector({34., 0., -22.}), FVector(.56)));
	Climbing101::Label(Prompt, TEXT("Now you're ready!"), Eye + Look.RotateVector({58., 0., 1.}), Eye);
	FClimbMesh Strips(800);
	FRandomStream Random(101);
	constexpr uint32 Colors[] = {0xffae33, 0x00c5b9, 0xfa493e, 0xf8ecbc, 0x5298ff};
	for (int32 J = 0; J < 100; ++J)
	{
		const double T = FMath::Max(0., Time - Random.FRandRange(0.f, .32f));
		const double Angle = Random.FRandRange(-1.f, 1.f);
		const double Spin = (10. + J % 7) * T + J;
		const double Travel = 1. - FMath::Exp(-2.8 * T);
		const FVector Centre(Random.FRandRange(-15.f, 18.f) * Travel, Angle * (22. + 59. * Travel),
			Random.FRandRange(101.f, 170.f) * Travel - 55. * T);
		const FVector U = FVector(0., FMath::Cos(Spin), FMath::Sin(Spin)) * 1.55;
		const FVector V = FVector(FMath::Sin(Spin * .7), -U.Z, U.Y).GetSafeNormal() * .72;
		const auto Hue = FCampMesh::Paint(Colors[J % UE_ARRAY_COUNT(Colors)]);
		for (double S : {-1., 1.})
			Strips.Face(Centre-U-V, Centre+U-V, Centre+U+V, Centre-U+V, (U ^ V) * S, Hue);
	}
	Strips.Upload(*Confetti.Mesh.Get());
	Confetti.Mesh->SetVisibility(true);
	return false;
}

void FClimbTutorial::ShowGear(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
	const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR)
{
	using namespace Climbing101;
	const bool bCam = Line == Cams;
	const int32 Size = AtMat() ? Wanted : Gear.Loadout[Piece].Size;
	const float T = FMath::Fmod(Time, 4.f);
	const FTransform& Mat = Gear.Mat.Frame;
	const FTransform Belt(Motion.BodyRotation, Eye);
	if (AtMat())
	{
		const int32 Limit = Gear.Loadout.LoopLimit;
		const int32 Left = Gear.Loadout.Count(0), Right = Gear.Loadout.Count(1);
		int32 Side = Left <= Right ? 0 : 1;
		bool bTaken = false, bReturningNut = false;
		for (int32 I : {0, 1})
		{
			const auto& Hand = Gear.Hands[I];
			if (Hand.Supply != INDEX_NONE)
			{
				if (!bTaken) Side = I;
				bTaken = true;
				bReturningNut |= !Catalogue()[Hand.Supply].bCam;
			}
			if (Hand.Held != INDEX_NONE) bReturningNut |= !Gear.Size(Hand.Held).bCam;
		}
		if (Gear.Loadout.Count(Side) == Limit) Side = 1 - Side;
		const bool bFull = Left == Limit && Right == Limit;
		// Five recovered nuts leave exactly three spaces, so waiting until
		// both loops fill would skip the rack-off lesson. Suggest freeing
		// a couple of slots, but follow a cam pickup immediately.
		const bool bMakeRoom = bCam && Piece == INDEX_NONE && Left + Right >= 4 && !bTaken;
		if (bFull || bMakeRoom || (bCam && bReturningNut))
		{
			HideAnimatedParts();
			const bool bToMat = bTaken || Gear.Hands[0].Held != INDEX_NONE || Gear.Hands[1].Held != INDEX_NONE;
			int32 Remove = INDEX_NONE;
			for (int32 J = 0; !bToMat && J < Gear.Pieces.Num(); ++J)
			{
				if (Gear.Loadout[J].Size == INDEX_NONE || Gear.Size(J).bCam ||
					Gear.Pieces[J].Location != ELocation::Rack) continue;
				if (Remove == INDEX_NONE) Remove = J;
				if (Gear.Loadout[J].Side == (Left >= Right ? 0 : 1)) { Remove = J; break; }
			}
			ShowHint(EHint::Message, bReturningNut ? TEXT("Release the nut over the mat.") :
				bToMat ? TEXT("Both loops are full.\nReturn this piece to the mat.") :
				bFull ? TEXT("Both loops are full.\nGrip a nut at your hip to rack it off.") :
				Left + Right == 4 ? TEXT("Rack off one more nut for the cams.\nGrip the marked nut at your hip.") :
				TEXT("Rack off a few nuts to fit the cams.\nGrip the marked nut at your hip."), *Gear.Mat.Status);
			ShowTarget(Remove == INDEX_NONE ? Mat.GetLocation() :
				Gear.Slot(Remove, Eye, Motion.BodyRotation).GetLocation(), Eye, 8.);
			return;
		}
		const FVector Hip = Belt.TransformPosition(FRack::LoopPoint(Side, 4, .5));
		int32 Slot = INDEX_NONE;
		for (int32 J : Gear.Mat.Layers)
			if (Gear.Mat.Loose[J].Size == Size && (Slot == INDEX_NONE ||
				FVector::DistSquared(Eye, Gear.Mat.Samples[J].GetLocation()) <
				FVector::DistSquared(Eye, Gear.Mat.Samples[Slot].GetLocation()))) Slot = J;
		const FVector Pickup = Slot == INDEX_NONE ? Hip : Gear.Mat.Samples[Slot].TransformPosition({0., 0., -5.});
		const TCHAR* Text = bTaken ? (Side ? TEXT("Release at your right hip\nwhen the piece glows green.") :
			TEXT("Release at your left hip\nwhen the piece glows green.")) :
			Size == RedCam ? TEXT("Rack two red cams for hand cracks.\nGrip a cam and move it to a hip.") :
			Size == GoldCam ? TEXT("Rack a gold cam for the wider slot.") :
			Size == BirchLesson::Grey ? TEXT("Rack a large grey nut.\nUse both gear loops.") :
			Size == BirchLesson::BigBlue ? TEXT("Rack a large blue nut.\nUse both gear loops.") :
			Size == BirchLesson::SmallBlue ? TEXT("Rack the small blue nut\nfor the narrow side seam.") :
			Left + Right >= 4 ? TEXT("Take a second large gold or grey nut.") :
			TEXT("Rack five nuts across both hips.\nStart with a large gold nut.");
		ShowHint(EHint::Message, Text, *Gear.Mat.Status);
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
	const FVector Mouth = Goal.GetLocation() - FVector(5., 0., 0.);
	if (FVector::Dist2D(Eye, Mouth) > 76.)
	{
		HideAnimatedParts();
		ShowHint(EHint::Walk, bCam ? TEXT("Walk to Bell Mouth") : TEXT("Walk to Double Take"));
		ShowTarget(Mouth - FVector(4., 0., 0.), Eye, 9.);
		return;
	}
	const FPiece& Actual = Gear.Pieces[Piece];
	const bool bClip = Step == EStep::Clip;
	if (!bClip)
	{
		const int32 Side = Actual.Hand != INDEX_NONE ? Actual.Hand : Gear.Loadout[Piece].Side;
		const bool bInHand = Actual.Hand != INDEX_NONE;
		const FVector Slot = Gear.Slot(Piece, Eye, Motion.BodyRotation).TransformPosition({0., 0., -4.});
		const bool bInside = Actual.Head.GetLocation().X > Mouth.X + 2.;
		const TCHAR* Text;
		if (Actual.Location == ELocation::Dropped || Actual.Location == ELocation::Sliding)
			Text = Actual.Location == ELocation::Dropped ? TEXT("Missed. Try again from your hip.") : TEXT("Let the nut settle.");
		else if (!bInHand && Actual.Location == ELocation::Placed)
			Text = TEXT("Grip the nut again. Move it\nto the marked pinch above you.");
		else if (!bInHand)
			Text = bCam ? TEXT("Grip the red cam at your hip.\nPoint your thumb up.") :
				TEXT("Grip a large nut at your hip.\nAim above your head.");
		else if (Size == BirchLesson::SmallBlue)
			Text = TEXT("Save small blue for the side seam.\nUse a large nut here.");
		else if (Size == GoldCam)
			Text = TEXT("Save gold for the wide crack.\nUse a red cam here.");
		else if (bCam)
			Text = bInside ? TEXT("Keep gripping. Ease off\nthe trigger to open the cam.") :
				bVR ? TEXT("Squeeze the trigger.\nPush the cam into the crack.") :
				TEXT("Hold Ctrl on this side.\nPush the cam into the crack.");
		else Text = bInside ? TEXT("Pull down until it wedges.\nRelease your grip.") :
			TEXT("Slide the nut above the pinch.\nAim for a green or white flash.");
		ShowHint(bInHand && bCam && Size != GoldCam ? (Side ? EHint::RightTrigger : EHint::LeftTrigger) :
			EHint::Message, Text);
		ShowTarget(Actual.Location == ELocation::Placed && !bInHand ? Actual.Head.GetLocation() :
			bInHand ? Mouth - FVector(2., 0., 0.) : Slot, Eye, bInHand ? 5. : 6.);
		const bool bShow = Size != GoldCam && Size != BirchLesson::SmallBlue && T < 3.45f;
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
	ShowHint(EHint::Message, Text);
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
	const bool bFirst = Line == First;
	const int32 Limit = bFirst ? JugRim : Rim;
	int32 Next = 0;
	while (Next < Limit && (bFirst ? BirchLesson::Palm(Next).Z : Route[Next].Z) < Z + (Higher < 0 ? 10. : 18.)) ++Next;
	if (Next != Move)
	{
		Move = Next;
		Time = 0.f;
	}
	const bool bJugs = Move == 0;
	const int32 Free = Higher == INDEX_NONE ? Move % 2 : 1 - Higher;
	const int32 Side = bFirst || Move < 2 ? Move % 2 : Free;
	const EClimbGrip Goal = bFirst ? EClimbGrip::Ledge : Route[Move].Grip;
	const FVector Catch = Reach(Wall, Move, Side, bFirst).Palm;
	const bool bPulledPast = Eye.Z > Catch.Z + 63.;
	const bool bHigh = Higher != INDEX_NONE && Catch.Z > Eye.Z + 33.;
	const TCHAR* Text;
	if (Motion.CanWalk() && FVector::Dist2D(Eye, Catch) > 68.)
		Text = TEXT("Walk closer to the blue hands.");
	else if (bPulledPast) Text = TEXT("Lower yourself to the blue hand\nto keep climbing.");
	else if (bJugs) Text = bVR ? TEXT("Jugs   •   Reach over a lip.\nHold the grip button and pull down.") :
		TEXT("Jugs   •   Reach over a lip.\nHold the mouse button and pull down.");
	else if (Move == Limit) Text = TEXT("Grip the rim. Pull it down\nbelow your chest.");
	else if (bHigh) Text = Motion.Hands[0].IsHolding() && Motion.Hands[1].IsHolding() ?
		TEXT("Release the lower hold.\nPull the higher hand down.") :
		TEXT("Pull down to rise.\nReach up with your free hand.");
	else if (bFirst && BirchLesson::Crimp(Move))
		Text = bVR ? TEXT("Grip the edge for a half crimp.\nAdd the trigger for a full crimp.\nHold longer, spend more stamina.") :
			TEXT("Click and hold for a half crimp.\nAdd Ctrl on that side for a full crimp.\nHold longer, spend more stamina.");
	else if (Goal == EClimbGrip::Ledge) Text = TEXT("Grab the higher jug.\nLet go with the lower hand.");
	else if (Goal == EClimbGrip::HandJam)
		Text = bVR ? TEXT("Hand jam   •   Thumb up.\nSlide your palm in and squeeze.") :
			TEXT("Hand jam   •   Q or E to turn\nthumb up. Push in and grip.");
	else if (Goal == EClimbGrip::FistJam)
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
			Text = TEXT("Keep your fingers in.\nTwist 25° toward your palm\nuntil the second tick.");
		else Text = TEXT("Finger jam   •   Slide fingers in.\nTwist 25° toward your palm.\nLower your wrist and squeeze.");
	}
	ShowHint(EHint::Message, Text);
	const float Phase = FMath::Fmod(Time, 5.f);
	const bool bTwist = Goal == EClimbGrip::FingerJam && Phase > 1.1f && Phase < 2.95f;
	Twist.Mesh->SetVisibility(bTwist);
	if (bTwist)
	{
		const FQuat Mirror(FVector::UpVector, Side ? 0. : UE_DOUBLE_PI);
		Twist.Mesh->SetWorldLocationAndRotation(Catch - FVector(8., 0., 0.), FingerTurn(Side, Phase) * Mirror);
	}
	if (bJugs || bHigh || bTwist) Target.Mesh->SetVisibility(false);
	else ShowTarget(Catch - FVector(8., 0., 0.), Eye, 7.);
	for (int32 I : {0, 1})
	{
		const int32 J = bJugs ? I : Move;
		const bool bFinger = !bFirst && Route[J].Grip == EClimbGrip::FingerJam;
		const float T = bFinger ? Phase : FMath::Fmod(Time, 3.9f) - (bJugs ? .82f * I : 0.f);
		const bool bDraw = (bJugs || I == Side) && T >= 0.f && T < (bFinger ? 4.45f : bJugs ? 3.f : 3.35f);
		Ghosts[I].SetVisible(bDraw);
		if (!bDraw) continue;
		const FClimbInput Aim = Reach(Wall, J, I, bFirst);
		const double Enter = FMath::SmoothStep(.1f, 1.25f, T);
		const FVector Start(-24., I ? 6. : -6., (bFirst || Route[J].Grip == EClimbGrip::Ledge) ? 2. : -5.);
		FTransform Palm(Aim.Rotation, Aim.Palm + Start * (1. - Enter));
		FClimbContact Contact;
		EClimbGrip Grip = EClimbGrip::Free;
		if ((bFirst || Route[J].Grip == EClimbGrip::Ledge))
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
				Turn.Rotation *= FingerTurn(I, T);
				Turn.Palm.Z -= 3.2 * FMath::SmoothStep(2.7f, 3.5f, T);
				if (Lock.UpdateFingerLock(Turn, Turn.Palm, I == 0, Wall.GetClimbLevel()))
				{
					Palm = Lock.PalmWorld;
					Contact = Lock.Contact;
				}
			}
		}
		Contact.bLoaded = T >= (bFinger ? 3.5f : 1.25f);
		Contact.bFullCrimp = bFirst && BirchLesson::Crimp(J) && Contact.IsCrimp(Grip) && T >= 1.85f && T < 2.85f;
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
			if (!TestTrue(TEXT("Yes starts Climbing 101"), Next && *Next == EPlayScene::Crag &&
				Van.Destination == EClimbLevel::BirchTutorial)) return false;
			Player->PendingScene = Next;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
		}
	}
	if (!TestTrue(TEXT("Start untied beside the parked camper with empty loops"), Lesson.Choosing() &&
		Rope.IsUntied() && !Gear.Mat.bVisible && !Guide.Pages.Mesh->IsVisible() &&
		Gear.Loadout.Count(0) + Gear.Loadout.Count(1) == 0 && !Van.BlocksWalk(Motion.Origin) &&
		FVector::Dist2D(Motion.Origin, Van.Parking.GetLocation()) < 200.)) return false;
	constexpr float Dt = 1.f / 72.f;
	FClimbInput Hands[2] = {};
	float Stick = 0.f;
	auto Tick = [&]()
	{
		FClimbInput Samples[] = {Hands[0], Hands[1]};
		Gear.Read(Motion, Head, Samples);
		Rope.Read(Motion, Gear, Head, Samples, Stick);
		Lesson.Filter(Samples, Motion, Gear, Head);
		const auto Next = Motion.Step(Wall, Samples, Head, Dt, &Rope);
		Gear.Update(Motion, Head, Samples, Wall, Dt);
		const bool bLanded = Rope.bRappelLanded;
		Rope.Update(Motion, Gear, Wall, Head, Samples, Dt);
		Lesson.Update(Motion, Gear, Rope, Wall, Player->Guide, Head, Motion.BodyRotation, Dt, true, bLanded);
		return Next;
	};
	auto Grip = [&](int32 I, FVector Point, float Pressure)
	{
		Hands[I] = {Point - Motion.Origin - FVector(2.4, 0., -3.1), Pressure, true};
		Tick();
	};
	auto Feed = [&](FVector Point, float Pressure)
	{
		const auto Palm = RopeHand(Point);
		Hands[1] = {Palm.GetLocation() - Motion.Origin, Pressure, true, Palm.GetRotation()};
		Tick();
	};
	auto Travel = [&](int32 Index)
	{
		TestTrue(TEXT("Only the expected topo selection is available"), Lesson.Choosing() && Lesson.Line == Index);
		Hands[0] = Hands[1] = {{24., 0., 106.}, 0.f, true};
		Player->PendingRoute = Index;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Tick();
	};
	Tick();
	TestTrue(TEXT("Show the highlighted B button"), Lesson.Panel.IsValid() && Lesson.Panel->IsVisible() &&
		Lesson.Hint == FClimbTutorial::EHint::FirstTopo);
	Lesson.Hide();
	TestFalse(TEXT("Pause hides the controller"), Lesson.Panel->IsVisible());
	Travel(0);
	if (!TestTrue(TEXT("First Step is already rigged and untiring"), Rope.IsTopRope() && !Gear.Mat.bVisible &&
		Motion.bUnlimitedEndurance && !Player->Attempt.Line && Lesson.Step == EStep::Climb)) return false;

	for (int32 Line : {0, 1})
	{
		const bool bFirst = Line == 0;
		const int32 EndMove = bFirst ? JugRim : Rim;
		auto Aim = [&](int32 J) { return Reach(Wall, J, J % 2, bFirst); };
		for (int32 J = 0; J <= EndMove; ++J)
		{
			const int32 I = J % 2;
			const auto& Anchor = Motion.Hands[I];
			auto& Hand = Hands[I];
			Hand = Aim(J);
			Hand.Palm -= Motion.Origin;
			TestTrue(FString::Printf(TEXT("Line %d handoff %d in range at %s"), Line, J, *Hand.Palm.ToString()),
				Hand.Palm.Size2D() <= 75. && Hand.Palm.Z <= 211.);
			Tick();
			const EClimbGrip Expected = bFirst ? EClimbGrip::Ledge : Route[J].Grip;
			if (Expected == EClimbGrip::FingerJam)
			{
				TestTrue(TEXT("Insertion without a twist is a preview"), Anchor.Preview == EClimbGrip::FingerJam);
				Lesson.Time = 1.8f;
				Tick();
				TestTrue(TEXT("The rotation arrow follows the fingers"), Lesson.Twist.Mesh->IsVisible());
				for (int32 Side : {0, 1})
				{
					const FVector TowardPalm = -Reach(Wall, J, Side).Rotation.GetAxisZ();
					TestTrue(TEXT("The thumb edge rolls 25 degrees toward either palm"),
						FMath::IsNearlyEqual(FingerTurn(Side, 2.6f).GetAxisZ() | TowardPalm, FMath::Sin(FMath::DegreesToRadians(25.)), .001));
				}
				TestTrue(TEXT("The arrow follows the same turn"),
					Lesson.Twist.Mesh->GetUpVector().Equals(FingerTurn(I, Lesson.Time).GetAxisZ(), .001));
				Hand.Rotation *= FingerTurn(I, 2.6f);
				Tick();
				TestTrue(TEXT("Twist alone cannot lock"), !Anchor.IsHolding() && Anchor.Contact.FingerTwist >= .95f);
				Hand.Palm.Z -= 3.2;
				Tick();
			}
			if (!TestTrue(FString::Printf(TEXT("Line %d move %d expected %d, caught %d, quality %.2f"), Line, J,
				int32(Expected), int32(Anchor.Grip), Anchor.Contact.Quality), Anchor.Grip == Expected)) return false;
			Hands[1 - I].Squeeze = 0.f;
			const double Rise = J == EndMove ? 55. : FMath::Clamp(Aim(J + 1).Palm.Z - Motion.Origin.Z - 175., 0., 52.);
			const FVector End(bFirst || J < 2 ? 43. : 48., bFirst || J < 2 ? Hand.Palm.Y : 0., Hand.Palm.Z - Rise);
			const FVector Delta = (Hand.Palm - End) / 36.;
			for (int32 N = 0; N < 36; ++N)
			{
				Hand.Palm -= Delta;
				if (Tick() == EClimbTransition::TopOut) { Motion.BeginMantle(true); break; }
			}
		}
		for (int32 N = 0; N < 200 && Motion.IsMantling(); ++N) Tick();
		if (!TestTrue(TEXT("Both top ropes end with a device prompt and no fear"),
			Lesson.Step == EStep::Mount && Motion.bOnTop && Motion.Fear == 0.f && Motion.Panic == 0.f)) return false;
		TestTrue(TEXT("Only First Step protects stamina and grip"), bFirst ?
			Motion.StaminaFraction() == 1.f && Motion.Hands[0].GripStrength == 1.f &&
			Motion.Hands[1].GripStrength == 1.f : Motion.StaminaFraction() < 1.f);
		Hands[0] = Hands[1] = {};
		const FVector Eye = Motion.Origin + Head;
		Feed(Eye + FRappelDevice::Hip, 0.f);
		Feed(Eye + FRappelDevice::Hip, 1.f);
		Feed(Eye + FRappelDevice::Loop, 0.f);
		if (!TestTrue(TEXT("Moving the tube to the belay loop unlocks the rappel"),
			Lesson.Step == EStep::Rappel && Rope.Device.bMounted && Lesson.Panel->IsVisible())) return false;
		Tick();
		Stick = -1.f;
		for (int32 J = 0; J < 500 && Rope.IsTopRope(); ++J) Tick();
		Stick = 0.f;
		if (!TestTrue(TEXT("Return to ground without a restart"), Rope.IsUntied() && Motion.CanWalk())) return false;
		if (bFirst)
		{
			if (!TestTrue(TEXT("Walk between the two lines"), Lesson.Step == EStep::Walk)) return false;
			const FVector Start = Wall.RouteStarts()[1].Feet;
			Motion.Walk(Wall, Head, FVector(-115., Motion.Origin.Y, 0.) - Motion.Origin);
			Motion.Walk(Wall, Head, FVector(-115., Start.Y, 0.) - Motion.Origin);
			Motion.Walk(Wall, Head, Start - Motion.Origin);
			Tick();
			if (!TestTrue(TEXT("Tie in and explain both cuff indicators"), Rope.IsTopRope() &&
				!Motion.bUnlimitedEndurance && Lesson.Step == EStep::Cuffs)) return false;
			TestFalse(TEXT("No cue on an untracked hand"), Lesson.Target.Mesh->IsVisible());
			Hands[0] = Reach(Wall, 0, 0);
			Hands[0].Palm -= Motion.Origin;
			Tick();
			TestTrue(TEXT("Both tracked cuffs pulse until acknowledgement"),
				Lesson.Target.Mesh->IsVisible() && Lesson.OtherWrist.Mesh->IsVisible());
			TestFalse(TEXT("A held grip cannot skip the stamina lesson"), Motion.Hands[0].IsHolding());
			Hands[0].Squeeze = 0.f;
			Tick();
			Hands[0].Squeeze = 1.f;
			Tick();
			TestFalse(TEXT("Acknowledgement clears the wrist rings"), Lesson.OtherWrist.Mesh->IsVisible());
			TestTrue(TEXT("Acknowledge, release and climb"), Lesson.Step == EStep::Climb && !Motion.Hands[0].IsHolding());
			Hands[0].Squeeze = 0.f;
			Tick();
		}
	}

	for (int32 Line : {2, 3})
	{
		const bool bCam = Line == 3;
		Travel(Line);
		if (!TestTrue(TEXT("Start at a usable local mat"), Lesson.AtMat() && !Gear.Mat.Blocks(Motion.Origin) &&
			Gear.Mat.bVisible && Motion.CanWalk() && !Rope.IsTopRope() && !Rope.IsUntied())) return false;
		TestTrue(TEXT("Mat status shares the rack card"), !Lesson.Status.IsEmpty() && Lesson.Status == Gear.Mat.Status);
		if (bCam)
		{
			TestEqual(TEXT("Nuts come back after the first lead"), Gear.Loadout.Count(0) + Gear.Loadout.Count(1), 5);
			for (int32 J : Gear.Mat.Layers)
				TestTrue(TEXT("Bell Mouth supplies only cams"), Catalogue()[Gear.Mat.Loose[J].Size].bCam);
			const auto Before = Gear.Loadout;
			auto Restart = [&]()
			{
				Player->PendingRoute = Line;
				Player->PlacePlayer(EClimbTransition::ReturnToBase);
				Tick();
			};
			auto RackOff = [&](int32 J)
			{
				const int32 Side = Gear.Loadout[J].Side, Size = Gear.Loadout[J].Size;
				const FVector Slot = Gear.Slot(J, Motion.Origin + Head, Motion.BodyRotation).GetLocation();
				if (!TestTrue(TEXT("Mark a nut at the hip"), Lesson.AtMat() && Lesson.Target.Mesh->IsVisible() &&
					Lesson.Target.Mesh->GetComponentLocation().Equals(Slot, .1))) return false;
				Grip(Side, Slot, 0.f);
				Grip(Side, Slot, 1.f);
				if (!TestTrue(TEXT("Holding the nut moves the marker to the mat"), Gear.Hands[Side].Held == J &&
					Lesson.Target.Mesh->GetComponentLocation().Equals(Gear.Mat.Frame.GetLocation(), .1))) return false;
				Grip(Side, Gear.Mat.Frame.GetLocation(), 0.f);
				return TestTrue(TEXT("The nut leaves the loop and lands on the mat"),
					Gear.Loadout[J].Size == INDEX_NONE && Gear.Mat.Available[Size] == 1);
			};
			TestTrue(TEXT("Teach racking off before the loops fill"), Lesson.Message.Contains(TEXT("Rack off a few nuts")));
			if (!RackOff(0) || !RackOff(2)) return false;
			TestTrue(TEXT("Follow the rack-off with a red cam pickup"),
				Lesson.Wanted == Lesson.RedCam && Lesson.Message.Contains(TEXT("Rack two red cams")));
			Gear.Loadout = {};
			Gear.Loadout.LoopLimit = Before.LoopLimit;
			Restart();
			TestTrue(TEXT("An empty harness starts with cams"), Lesson.AtMat() && Lesson.Wanted == Lesson.RedCam &&
				Lesson.Message.Contains(TEXT("Rack two red cams")));
			Gear.Loadout.Add(Lesson.RedCam, 0);
			Gear.Loadout.Add(Lesson.RedCam, 1);
			Gear.Loadout.Add(Lesson.GoldCam, 0);
			Restart();
			TestTrue(TEXT("Cams alone unlock Bell Mouth"), Lesson.Step == EStep::Place);
			Gear.Loadout = Before;
			Gear.Loadout.Add(BirchLesson::Grey, 1);
			Gear.Loadout.Add(Lesson.RedCam, 0);
			Gear.Loadout.Add(Lesson.RedCam, 1);
			Restart();
			Tick();
			if (!RackOff(0)) return false;
			TestTrue(TEXT("Freeing the last slot reveals the missing gold cam"), Lesson.Wanted == Lesson.GoldCam &&
				Lesson.Message.Contains(TEXT("Rack a gold cam")));
			// Players who go straight for a cam can still use the three free slots.
			Gear.Loadout = Before;
			Restart();
		}
		else
			for (int32 J : Gear.Mat.Layers)
				TestFalse(TEXT("Only nuts on this mat"), Catalogue()[Gear.Mat.Loose[J].Size].bCam);
		const int32 FirstPiece = bCam ? 5 : 0;
		constexpr int32 Nuts[] = {8, 9, 7, 4, 8};
		for (int32 J = 0; J < (bCam ? 3 : 5); ++J)
		{
			const int32 Side = bCam ? 1 - J % 2 : J % 2, Size = bCam ? (J < 2 ? 15 : 16) : Nuts[J];
			TestEqual(TEXT("Highlight the missing size"), Lesson.Wanted, Size);
			int32 Index = INDEX_NONE;
			for (int32 K : Gear.Mat.Layers)
				if (Gear.Mat.Loose[K].Size == Size) Index = K;
			if (!TestTrue(TEXT("A loose copy exists"), Index != INDEX_NONE)) return false;
			const FVector Supply = Gear.Mat.Samples[Index].TransformPosition({0., 0., -5.});
			Grip(Side, Supply, 0.f);
			Grip(Side, Supply, 1.f);
			if (!TestTrue(TEXT("Lifting a piece alone cannot unlock the lesson"), Lesson.AtMat() &&
				Gear.Hands[Side].Supply == Size)) return false;
			if (bCam && J == 0)
			{
				TestTrue(TEXT("First cam on the mat shows its trigger"),
					Lesson.CamSide == Side && Lesson.Panel->IsVisible() && Lesson.Status.IsEmpty());
				Hands[Side].Trigger = 1.f;
				for (int32 Frame = 0; Frame < 20; ++Frame) Tick();
				TestTrue(TEXT("A lifted sample visibly retracts"),
					Gear.Mat.Lifted[Side].Pull[0] > .95);
				Hands[Side].Trigger = 0.f;
				Tick();
				TestTrue(TEXT("Unseen trigger use at the mat does not dismiss the lesson"),
					!Lesson.bTriggerLearned && Gear.Mat.Lifted[Side].Pull[0] < .05);
			}
			Grip(Side, Motion.Origin + Head + Motion.BodyRotation.RotateVector(FRack::LoopPoint(Side, 4, .5)), 0.f);
			TestEqual(TEXT("Sample reaches the loop"), Gear.Loadout[FirstPiece + J].Size, Size);
		}
		if (!TestTrue(TEXT("Rack unlocks placement"), Lesson.Step == EStep::Place)) return false;
		Motion.Walk(Wall, Head, Wall.RouteStarts()[Line].Feet - Motion.Origin);
		Motion.BodyRotation = FQuat::Identity;
		Tick();
		TestTrue(FString::Printf(TEXT("Reach route %d from mat, feet %s"), Line, *Motion.Origin.ToString()),
			FVector::Dist2D(Motion.Origin, Wall.RouteStarts()[Line].Feet) < 12.);
		const int32 I = bCam ? FirstPiece + 1 : FirstPiece;
		const FTransform Goal = Placement(Wall, bCam);
		const FVector Slot = Gear.Slot(I, Motion.Origin + Head).TransformPosition({0., 0., -4.});
		auto Place = [&](double X, double Z, float Pressure, float Trigger)
		{
			FTransform Aim = Goal;
			Aim.AddToTranslation({X, 0., Z});
			const auto Palm = ToolHand(Aim, 0);
			Hands[0] = {Palm.GetLocation() - Motion.Origin, Pressure, true, Palm.GetRotation()};
			Hands[0].Trigger = Trigger;
			Tick();
		};
		constexpr int32 BlueSlot = 3;
		auto RingOnRack = [&](int32 Index)
		{
			const FVector Mark = Gear.Pieces[Index].Head.GetLocation();
			return Lesson.Target.Mesh->IsVisible() && Lesson.Target.Mesh->GetComponentLocation().Equals(Mark, .1) &&
				Lesson.Target.Mesh->GetComponentTransform().GetScale3D().X < 3.45;
		};
		if (!bCam)
		{
			const auto& Blue = Gear.Pieces[BlueSlot];
			const FVector Pickup = Blue.Head.TransformPosition({0., 0., -4.});
			Grip(0, Pickup, 0.f);
			Grip(0, Pickup, 1.f);
			if (!TestTrue(TEXT("Small blue can be picked up normally"), Gear.Hands[0].Held == BlueSlot &&
				Blue.Location == ELocation::InHand && !Lesson.Message.Contains(TEXT("Too small")))) return false;
			Place(-25., 0., 1.f, 0.f);
			Place(0., 0., 1.f, 0.f);
			TestTrue(TEXT("Explain the fit only once the nut enters the crack"),
				Lesson.Message.Contains(TEXT("Too small")) && !Lesson.Target.Mesh->IsVisible());
			Place(0., -15., 1.f, 0.f);
			Place(0., -15., 0.f, 0.f);
			TestTrue(TEXT("The miss cannot unlock clipping and highlights a larger nut"),
				Blue.Location == ELocation::Sliding && Lesson.Step == EStep::Place && RingOnRack(I));
			for (int32 Frame = 0; Frame < 72; ++Frame) Tick();
			TestTrue(TEXT("The hint outlasts the slip and follows the belt after automatic return"),
				Blue.Location == ELocation::Rack && !Blue.bClipped && RingOnRack(I) &&
				Lesson.Message.Contains(TEXT("thin seam")));
		}
		Grip(0, Slot, 0.f);
		Grip(0, Slot, 1.f);
		if (bCam) TestTrue(TEXT("First cam in hand shows the trigger"), Lesson.CamSide == 0 && Lesson.Panel->IsVisible());
		else TestTrue(TEXT("Picking up a large nut resumes the placement lesson"),
			Lesson.NutReminder == 0.f && Lesson.Message.Contains(TEXT("Slide the nut")));
		if (bCam)
		{
			const FVector Front = Motion.Origin + Head + FVector(50., -7., -13.);
			Grip(0, Front, 1.f);
			for (int32 Frame = 0; Frame < 390; ++Frame) Tick();
			TestTrue(TEXT("No timeout while waiting for the trigger"),
				Lesson.Hint == FClimbTutorial::EHint::LeftTrigger && Lesson.Panel->IsVisible());
			Hands[0].Trigger = 1.f;
			for (int32 Frame = 0; Frame < 20; ++Frame) Tick();
			TestTrue(TEXT("Demonstration waits for release"), !Lesson.bTriggerLearned && Lesson.ClosedTime >= .2f);
			Hands[0].Trigger = 0.f;
			Tick();
			TestTrue(TEXT("Watching the close and release completes the trigger lesson"), Lesson.bTriggerLearned);
		}
		Place(-25., 0., 1.f, bCam);
		Place(0., 0., 1.f, bCam);
		TestTrue(TEXT("Insertion is not a placement"), Lesson.Step == EStep::Place);
		Place(0., bCam ? 0. : -15., 1.f, 0.f);
		Place(0., bCam ? 0. : -15., 0.f, 0.f);
		const FPiece& Set = Gear.Pieces[I];
		if (!TestTrue(FString::Printf(TEXT("Piece %d seats at %s"), I, *Set.Head.GetLocation().ToString()),
			Set.Location == ELocation::Placed && Set.Fit.bSeated && Lesson.Step == EStep::Clip)) return false;
		const FQuickdraw Draw = Set.Draw();
		TestTrue(TEXT("The example draw has a reachable gate"), FClimbRope::Accessible(Draw, Wall));
		FClimbInput Empty[2];
		Lesson.Filter(Empty, Motion, Gear, Head);
		if (!bCam) TestTrue(TEXT("Both hands blocked from climbing before the first clip"), Empty[0].bUsingGear && Empty[1].bUsingGear);
		auto Clip = [&](FVector Gate)
		{
			const FVector Knot = FClimbRope::Tie(Motion.Origin + Head);
			Feed(Knot, 0.f);
			Feed(Knot, 1.f);
			Feed(Gate, 1.f);
		};
		Clip(Draw.Gate());
		if (!TestTrue(TEXT("Actual clip unlocks the lead"), Set.bClipped && Rope.Clips.Contains(I) &&
			Lesson.Step == EStep::Lead)) return false;
		Feed(Draw.Gate(), 0.f);
		if (!bCam)
		{
			auto CheckRing = [&](const FVector& Eye, const FVector& Pinch)
			{
				Lesson.GuideNuts(Gear, Eye);
				const auto& Ring = Lesson.Target.Mesh->GetComponentTransform();
				const FVector Centre = Ring.GetLocation();
				TestTrue(TEXT("The ring stays centred on the pinch"), Lesson.Target.Mesh->IsVisible() &&
					(Centre - Eye).GetSafeNormal().Equals((Pinch - Eye).GetSafeNormal(), .001));
				TestTrue(TEXT("The entire ring clears the rock face"),
					Centre.X + Ring.GetScale3D().X * 1.06 < Pinch.X);
			};
			CheckRing(Motion.Origin + Head, BirchLesson::NutSlot(1).Point(239.));
			CheckRing({0., 228., 350.}, BirchLesson::NutSlot(BirchLesson::SideEntry).Point(359.));
			// A second miss during the lead must never point to a clipped
			// piece. Trying the correct seam clears the reminder immediately.
			auto& Blue = Gear.Pieces[BlueSlot];
			const auto& Main = BirchLesson::NutSlot(1);
			Blue.Location = ELocation::InHand;
			Blue.Head = FTransform(FRotator(-25., 0., 0.), Main.Point(BirchLesson::NutEntries[1]) + FVector(5., 0., 0.));
			Blue.Release(Gear.Size(BlueSlot), Main);
			Lesson.Update(Motion, Gear, Rope, Wall, Player->Guide, Head, Motion.BodyRotation, Dt, true, false);
			TestTrue(TEXT("During the lead only a still-racked large nut is marked"),
				Lesson.Step == EStep::Lead && RingOnRack(1) && Set.bClipped);
			const auto& Seam = BirchLesson::NutSlot(BirchLesson::SideEntry);
			Blue.Head.SetLocation(Seam.Point(BirchLesson::NutEntries[BirchLesson::SideEntry]) + FVector(5., 0., 0.));
			Blue.Location = ELocation::InHand;
			TestFalse(TEXT("No wrong-size warning at the side seam"),
				Lesson.TeachNutFit(Gear, Motion.Origin + Head, Dt));
			Blue = {};
		}
		// Routes.BirchLesson drives the intervening moves on both leads.
		const FVector Gate = Wall.FinishClips()[Line];
		Motion.Landing = Gate - FVector(45., 0., 145.);
		Motion.Place(true);
		Tick();
		TestTrue(TEXT("Reaching the summit alone never graduates"), Lesson.Step == EStep::Anchor);
		Clip(Wall.FinishClips()[1]);
		TestTrue(TEXT("The neighbouring locker cannot complete the lesson"), Rope.FinishIndex == INDEX_NONE);
		Feed(Wall.FinishClips()[1], 0.f);
		Clip(Gate);
		if (!TestEqual(TEXT("Correct master clipped"), Rope.FinishIndex, Line)) return false;
		if (!bCam) Player->PlacePlayer(EClimbTransition::ReturnToBase);
	}
	if (!TestTrue(TEXT("Cam anchor starts graduation"), Lesson.Graduating())) return false;
	bool bSawConfetti = false, bSawFade = false;
	for (int32 J = 0; J < 340; ++J)
	{
		Player->Tick(Dt);
		bSawConfetti |= Lesson.Confetti.Mesh->IsVisible();
		bSawFade |= Player->bSummitFade;
	}
	TestTrue(TEXT("Confetti followed by a summit fade"), bSawConfetti && bSawFade);
	if (!TestTrue(TEXT("Wait outside facing the camper until the player points and clicks"),
		Van.Scene == EPlayScene::Crag && Lesson.Returning() && Rope.IsUntied() &&
		!Lesson.Confetti.Mesh->IsVisible() && !Player->bSummitFade && !Van.BlocksWalk(Motion.Origin))) return false;
	const FVector Facing = Motion.BodyRotation.GetAxisX();
	const FTransform Aim(Motion.BodyRotation, Motion.Origin + Head);
	auto& Ray = Player->Laser.Rays[1];
	Ray.Sample(Aim, Aim, true, 0.f, Dt);
	TestTrue(TEXT("Aiming lights up the van without returning"), !Player->PointAtVan(Hands, Facing) &&
		Van.ParkedVan.Glow.G > .3f);
	Ray.Sample(Aim, Aim, true, 1.f, Dt);
	if (!TestTrue(TEXT("A fresh trigger pull selects the camper"), Player->PointAtVan(Hands, Facing))) return false;
	Player->PendingScene = EPlayScene::Cabin;
	Player->PlacePlayer(EClimbTransition::ReturnToBase);
	TestTrue(TEXT("Return to van clears the demonstration"), Van.Scene == EPlayScene::Cabin &&
		Lesson.Step == EStep::Off && !Lesson.Target.Mesh->IsVisible() && !Player->bSummitFade);
	for (int32 J = 0; J < FLoadout::Capacity; ++J)
		TestTrue(TEXT("Practice leaves the saved kit untouched"),
			Gear.Loadout[J].Side == Original[J].Side && Gear.Loadout[J].Size == Original[J].Size);
	return true;
}
#endif
