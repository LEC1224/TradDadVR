#include "ProtectionRack.h"

#include "ProceduralMeshComponent.h"

namespace Protection
{
int32 FSizePicker::Step(float Axis, float Dt)
{
	VisibleTime = FMath::Max(0.f, VisibleTime - Dt);
	Scroll = FMath::FInterpConstantTo(Scroll, 0.f, Dt, 6.5f);
	const float Amount = FMath::Abs(Axis);
	if (Amount < .22f)
	{
		Direction = 0;
		return 0;
	}

	// A light nudge shows the alternatives. Cross the detent for one
	// change, then hold for repeat. Reversing takes effect immediately.
	VisibleTime = .85f;
	const int32 Sign = Axis > 0.f ? 1 : -1;
	if (Amount < .55f) return 0;
	if (Sign != Direction)
	{
		Direction = Sign;
		Repeat = .42f;
		return Direction;
	}
	Repeat -= Dt;
	if (Repeat > 0.f) return 0;
	Repeat = FMath::Lerp(.32f, .17f, FMath::Clamp((Amount - .55f) / .45f, 0.f, 1.f));
	return Direction;
}

int32 FRack::Neighbour(int32 Index, int32 Direction) const
{
	if (!Pieces.IsValidIndex(Index) || Loadout[Index].Size == INDEX_NONE || !Direction) return INDEX_NONE;
	int32 Best = INDEX_NONE;
	double Distance = UE_DOUBLE_BIG_NUMBER;
	for (int32 J = 0; J < Pieces.Num(); ++J)
	{
		if (Loadout[J].Size == INDEX_NONE || Pieces[J].Location != ELocation::Rack ||
			Size(J).bCam != Size(Index).bCam) continue;
		const double Gap = Direction * (Size(J).Width - Size(Index).Width);
		if (Gap > 0. && Gap < Distance) { Distance = Gap; Best = J; }
	}
	return Best;
}

void FRack::Browse(int32 I, const FClimbInput& Sample, const AClimbingCrag& Wall, float Dt)
{
	FHand& Hand = Hands[I];
	if (!Sample.bTracked || !Hand.bGripping || Hand.Held == INDEX_NONE ||
		Pieces[Hand.Held].Location != ELocation::InHand || Pieces[Hand.Held].bClipped)
	{
		Hand.Picker = {};
		return;
	}
	const int32 Direction = Hand.Picker.Step(Sample.SizeAxis, Dt);
	const int32 Next = Neighbour(Hand.Held, Direction);
	if (Next == INDEX_NONE) return;

	// Exchange only the piece. Preserve the wrist, retrieval offset and
	// actual trigger travel, and never grow a new head through solid rock.
	FPiece& Old = Pieces[Hand.Held];
	const FClimbCrack& Crack = Wall.CrackAt(Old.Head.GetLocation());
	const float Trigger = Size(Next).bCam ? FMath::Clamp(Sample.Trigger, 0.f, 1.f) : 0.f;
	if (NearOpening(Crack, Crack.Frame().InverseTransformPosition(Old.Head.GetLocation())))
	{
		if (!FitsInHand(Crack, Size(Next), Old.Head, Trigger)) return;
	}
	else if (!FaceCorrection(Wall, Size(Next), Old.Head, Trigger).IsNearlyZero()) return;
	FPiece& NewPiece = Pieces[Next];
	NewPiece.Location = ELocation::InHand;
	NewPiece.Head = Old.Head;
	NewPiece.Hand = I;
	NewPiece.Trigger = Trigger;
	NewPiece.bTriggerDown = Old.bTriggerDown;
	Old = {};
	Hand.Held = Next;
	Hand.Near = INDEX_NONE;
	Hand.Picker.Scroll = float(Direction);
	Hand.Pulse = .2f;
}

void FRack::DrawPicker(int32 I, const FVector& Eye)
{
	if (!Previews[I][0].Mesh.IsValid()) return;
	const FHand& Hand = Hands[I];
	const FSizePicker& Picker = Hand.Picker;
	if (Hand.Held == INDEX_NONE || Picker.VisibleTime <= 0.f || Pieces[Hand.Held].Location != ELocation::InHand)
	{
		for (FModel& Ghost : Previews[I])
			if (Ghost.Mesh->IsVisible()) Ghost.Mesh->SetVisibility(false);
		return;
	}

	// The arc lies across the player's view, even with a rolled wrist.
	// Its ends curve up and toward the eye to clear the wall. Only the
	// neighbours scroll, so the real piece stays firmly in the hand.
	const FVector Center = Pieces[Hand.Held].Head.GetLocation();
	const FVector Look = (Center - Eye).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = (FVector::UpVector ^ Look).GetSafeNormal(.0001, FVector::RightVector);
	const FVector Up = Look ^ Right;
	const double Width = Size(Hand.Held).Width;
	// Keep the outer sizes in view, including when inspecting large cams.
	const double Radius = FMath::Clamp(12. + Width * 1.1, 17., 25.);
	const float Fade = FMath::SmoothStep(0.f, .28f, Picker.VisibleTime);
	const float Phase = FMath::SmoothStep(0.f, 1.f, FMath::Abs(Picker.Scroll)) * FMath::Sign(Picker.Scroll);
	int32 SlotIndex = 0;
	for (int32 Side : {-1, 1})
	{
		int32 Index = Hand.Held;
		for (int32 Rank = 1; Rank <= 2; ++Rank)
		{
			FModel& Ghost = Previews[I][SlotIndex++];
			Index = Neighbour(Index, Side);
			const double Position = Side * Rank + Phase;
			const double Distance = FMath::Abs(Position);
			if (Index == INDEX_NONE || Distance > 2.65 || Distance < .15)
			{
				Ghost.Mesh->SetVisibility(false);
				continue;
			}
			// Foreshorten the second interval along with the smaller image.
			const double Angle = Position * .44 - FMath::Sign(Position) * .15 * FMath::Max(0., Distance - 1.);
			const double Curve = 1. - FMath::Cos(Angle);
			const FVector P = Center + Radius * (FMath::Sin(Angle) * Right + Curve * (.68 * Up - Look));
			const FQuat R = FRotationMatrix::MakeFromXZ(P - Eye, Up).ToQuat() * FRotator(-12., -34., 0.).Quaternion();
			const double Scale = FMath::Clamp(.98 - .21 * Distance, .44, .9) * FMath::Min(1., 9. / Width);
			const double Opacity = .70 * Fade * FMath::SmoothStep(.38, .9, Distance)
				* (1. - FMath::SmoothStep(1., 2.74, Distance));
			Ghost.Preview(Loadout[Index].Size, FTransform(R, P, FVector(Scale)), float(Opacity));
		}
	}
}
}
