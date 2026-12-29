#include "MenuLaser.h"

#include "CampMesh.h"
#include "Components/WidgetComponent.h"

void FMenuLaser::FRay::Sample(const FTransform& Grip, const FTransform& Point, bool bTracked, float Pull, float Dt, float Squeeze)
{
	// About one frame of inertia at 90 Hz. Apply it only to aim, never to
	// button edges or the tracked climbing hands. Snap on reacquisition,
	// calibration changes or a fast sweep across the panel.
	const FVector Direction = Point.GetUnitAxis(EAxis::X);
	const bool bSmooth = bValid && Dt > 0.f && (Aim | Direction) > .98 &&
		FVector::DistSquared(Origin, Point.GetLocation()) < FMath::Square(14.);
	bValid = bTracked;
	bClicked = bTracked && !bDown && Pull >= .56f;
	bDown = !bTracked || Pull >= (bDown ? .26f : .56f);
	bGrabbed = bTracked && !bGripped && Squeeze >= .56f;
	bGripped = !bTracked || Squeeze >= (bGripped ? .26f : .56f);
	if (!bTracked) return;
	const double Blend = bSmooth ? 1. - FMath::Exp(-Dt / .018) : 1.;
	Base = Grip.GetLocation();
	Origin = FMath::Lerp(Origin, Point.GetLocation(), Blend);
	Aim = FMath::Lerp(Aim, Direction, Blend).GetSafeNormal();
}

void FMenuLaser::Initialize(AActor* Owner, UMaterialInterface* Material)
{
	// Composite over the same depth-independent material as the pause menu.
	Beam.Initialize(Owner, Material);
	Dot.Initialize(Owner, Material);
	Beam.Mesh->SetTranslucentSortPriority(22);
	Dot.Mesh->SetTranslucentSortPriority(23);
	FCampMesh Line, Cursor;
	Line.Rod({0,0,0}, {100,0,0}, .115, Line.Paint(0x56f6ff), 8);
	// A contrasting rim keeps the contact readable on light and dark rows.
	Cursor.Rod({0,0,0}, {.04,0,0}, .97, Cursor.Paint(0x08262c), 24);
	Cursor.Rod({.04,0,0}, {.08,0,0}, .73, Cursor.Paint(0x64fcff), 24);
	Cursor.Rod({.08,0,0}, {.12,0,0}, .42, FLinearColor::White, 20);
	Line.Upload(*Beam.Mesh);
	Cursor.Upload(*Dot.Mesh);
	Hide();
}

void FMenuLaser::Hide()
{
	for (auto* Part : {&Beam, &Dot})
		if (Part->Mesh.IsValid() && Part->Mesh->IsVisible()) Part->Mesh->SetVisibility(false);
}

void FMenuLaser::Reset()
{
	Hide();
	for (auto& Ray : Rays) Ray = {};
}

void FMenuLaser::Draw(const FVector& Grip, const FVector& Tip, const FVector& Normal)
{
	const FVector Line = Tip - Grip;
	const double Length = Line.Size();
	if (!Beam.Mesh.IsValid() || Length < 1.) { Hide(); return; }
	Beam.Mesh->SetWorldTransform(FTransform(Line.Rotation(), Grip, FVector(Length / 100., 1., 1.)));
	Beam.Mesh->SetVisibility(true);
	Dot.Mesh->SetVisibility(!Normal.IsZero());
	if (!Normal.IsZero())
		Dot.Mesh->SetWorldTransform(FTransform(Normal.Rotation(), Tip, FVector(FMath::Clamp(Length / 85., .75, 4.))));
}

bool FMenuLaser::Intersect(const FRay& Ray, const FTransform& Panel, FVector2D Size, FHit& Out)
{
	if (!Ray.bValid) return false;
	const FVector Normal=Panel.GetUnitAxis(EAxis::X);
	const double Incidence=Ray.Aim|Normal;
	if (Incidence>-.04) return false;
	const double Distance=((Panel.GetLocation()-Ray.Origin)|Normal)/Incidence;
	if (Distance<0. || Distance>240.) return false;
	const FVector Contact=Ray.Origin+Ray.Aim*Distance;
	const FVector Local=Panel.InverseTransformPosition(Contact);
	const FVector2D Pixel=Size*.5-FVector2D(Local.Y,Local.Z);
	if (Pixel.X<0. || Pixel.Y<0. || Pixel.X>=Size.X || Pixel.Y>=Size.Y) return false;
	Out.World=Contact;
	Out.Pixel=Pixel;
	return true;
}

FMenuLaser::FHit FMenuLaser::Point(const UWidgetComponent* Panel, bool bAllowGrip)
{
	if (!Panel || !Panel->IsVisible()) { Hide(); return {}; }
	FHit Best;
	// Keep the active hand until it misses or the other hand clicks.
	for (int32 I : {Active, 1-Active})
	{
		const auto& Ray = Rays[I];
		const bool bClick = Ray.bClicked || (bAllowGrip && Ray.bGrabbed);
		if (Best.IsValid() && !bClick) continue;
		FHit Hit;
		if (!Intersect(Ray, Panel->GetComponentTransform(), Panel->GetDrawSize(), Hit)) continue;
		Best = Hit;
		Best.Hand = I;
		Best.bClick = bClick;
		if (Best.bClick) break;
	}
	if (Best.IsValid()) Active = Best.Hand;
	else if (!Rays[Active].bValid) Active = 1-Active;
	const auto& Ray = Rays[Active];
	if (!Ray.bValid) Hide();
	else if (Best.IsValid()) Draw(Ray.Base, Best.World, Panel->GetForwardVector());
	else Draw(Ray.Base, Ray.Origin + Ray.Aim * 150., FVector::ZeroVector);
	return Best;
}

FMenuLaser::FHit FMenuLaser::PointBox(const FTransform& Frame, const FBox& Bounds, const bool (&Free)[2],
	const FVector& Eye, const FVector& Forward, double MinHalfAngle,
	TFunctionRef<bool(const FVector&)> Visible)
{
	FHit Best;
	FVector Normal = FVector::ZeroVector;
	for (int32 I : {Active,1-Active})
	{
		const auto& Ray = Rays[I];
		if (!Ray.bValid || !Free[I]) continue;
		const bool bPress = Ray.bClicked || Ray.bGrabbed;
		if (Best.IsValid() && !bPress) continue;
		const FVector Start = Frame.InverseTransformPosition(Ray.Origin);
		const FVector ToCentre = Bounds.GetCenter() - Start;
		const double Distance = ToCentre.Size();
		const double Length = Distance + Bounds.GetExtent().Size() + 1.;
		const FVector Direction = Frame.InverseTransformVector(Ray.Aim).GetSafeNormal();
		FVector P, N;
		float T;
		if (!FMath::LineExtentBoxIntersection(Bounds,Start,Start + Direction * Length,FVector::ZeroVector,P,N,T))
		{
			// A real-size van subtends less than a degree high on Captain Rock.
			// For a near miss, land the dot on the van itself and still test visibility.
			if (MinHalfAngle <= 0. || (Direction | ToCentre) < Distance * FMath::Cos(FMath::DegreesToRadians(MinHalfAngle)) ||
				!FMath::LineExtentBoxIntersection(Bounds,Start,Bounds.GetCenter(),FVector::ZeroVector,P,N,T)) continue;
		}
		const FVector World = Frame.TransformPosition(P);
		// Allow peripheral pointing, but never activate something behind the head.
		if (((World-Eye) | Forward) <= 0. || !Visible(World)) continue;
		Best.Hand = I;
		Best.World = World;
		Best.bClick = bPress;
		Normal = Frame.TransformVectorNoScale(N);
		if (bPress) break;
	}
	if (Best.IsValid())
	{
		Active = Best.Hand;
		Draw(Rays[Active].Base,Best.World,Normal);
	}
	else Hide();
	return Best;
}

void FMenuLaser::Project(FClimbInput (&Hands)[2], const FHit& Hit, const FVector& Origin)
{
	if (!Hit.IsValid())
	{
		// No hidden click on a nearby item when the laser misses.
		for (auto& Hand : Hands)
		{
			Hand.Trigger=Hand.Squeeze=0.f;
			Hand.Palm=FVector::ZeroVector;
		}
		return;
	}
	// Keep the other tracked controller released and out of reach, so
	// switching hands mid-page is not treated as tracking reacquisition.
	auto& Other=Hands[1-Hit.Hand];
	Other.Palm=FVector::ZeroVector;
	Other.Trigger=Other.Squeeze=0.f;
	auto& Hand=Hands[Hit.Hand];
	Hand.bTracked=true;
	Hand.Palm=Hit.World-Origin;
	Hand.Trigger=Hit.bClick ? 1.f : 0.f;
	Hand.Squeeze=0.f;
}
