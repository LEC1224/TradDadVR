#include "ProtectionRack.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace Protection
{
namespace
{
// Local measurements of a head, stem, trigger and loop in cm. Cams lie
// on an axle end, nuts on a broad face with their cable flat on the cloth.
// Keep this cheap enough to solve a new pile during the teleport fade.
struct FPad
{
	double Along, Width, Height;
	FVector2D Centre;
	double Top = 0.;
};

struct FFootprint
{
	TArray<FPad, TInlineAllocator<10>> Pads;
	double Scale;
	explicit FFootprint(const FGearMat::FLoose& Piece)
	{
		const auto& Size = Catalogue()[Piece.Size];
		Scale = Size.bCam ? .85 : 1.;
		auto Pad = [&](double Along, double Width, double Height)
		{
			Pads.Add({Scale * Along, Scale * Width, Scale * Height, Piece.Head + Piece.Along * (Scale * Along)});
		};
		if (Size.bCam)
		{
			const double Axle = Size.HalfAxle() + .13;
			Pad(-.28 * Size.Width, .34 * Size.Width, Axle);
			Pad(0., .45 * Size.Width, Axle);
			Pad(2.5, .82, 1.65);
			Pad(5., .84, 1.76);
			Pad(7.5, .65, 2.77);
			Pad(10., .55, .55);
			Pad(12.5, .47, 1.57);
			Pad(14.5, .41, 1.38);
		}
		else
		{
			Pad(-.45 * Size.Width, .62 * Size.Width, .5 * Size.Width);
			Pad(.4 * Size.Width, .55 * Size.Width, .45 * Size.Width);
			Pad(3., .52, .16);
			Pad(5., .49, .15);
			Pad(7., .44, .28);
			Pad(9., .36, .34);
			Pad(11., .54, .15);
			Pad(13., .91, .15);
			Pad(14.7, .82, .15);
		}
	}
};
}

void FGearMat::TossPiece(int32 Slot, const FVector* Grip)
{
	auto& Piece = Loose[Slot];
	const auto& Size = Catalogue()[Piece.Size];
	// Sample heading, then a point for the centre of the cable. Prefer
	// exposed heads to repeated collisions but allow wires to cross.
	double Best = -1.;
	for (int32 Trial = 0; Trial < 14; ++Trial)
	{
		const double Angle = Toss.FRandRange(-UE_PI, UE_PI);
		const FVector2D Along(FMath::Cos(Angle), FMath::Sin(Angle));
		const FVector2D Bias = Along * (Size.bCam ? 6. : 7.5);
		FVector2D Centre(Toss.FRandRange(-16.f, 16.f), Toss.FRandRange(-57.f, 57.f));
		// Put the two introductory pieces within reach of the lesson's
		// starting stance, still allowing them to settle in the pile.
		if (Slot == 15 || Slot == 8) Centre = Centre * .42 + FVector2D(-7., Slot == 15 ? 0. : 24.);
		if (Grip) Centre = FVector2D(Frame.InverseTransformPosition(*Grip)) + Bias;
		const double Limit = Size.bCam ? FMath::Max(7., .62 * Size.Width) : 8.;
		Centre.X = FMath::Clamp(Centre.X, Limit - 24., 24. - Limit);
		Centre.Y = FMath::Clamp(Centre.Y, Limit - 66., 66. - Limit);
		const FVector2D Head = Centre - Bias;
		double Score = 100.;
		for (int32 Other : Layers)
		{
			const auto& Lower = Loose[Other];
			const auto& OtherSize = Catalogue()[Lower.Size];
			const double Space = 2.5 + .32 * (Size.Width + OtherSize.Width);
			Score = FMath::Min(Score, (Lower.Head - Head).SizeSquared() / (Space * Space));
			const auto Body = Lower.Head + Lower.Along * (OtherSize.bCam ? 6. : 7.5);
			Score = FMath::Min(Score, (Centre - Body).SizeSquared() / 35.);
		}
		if (Score > Best)
		{
			Best = Score;
			Piece.Head = Head;
			Piece.Along = Along;
		}
		if (Grip || Best >= 1.) break;
	}
	Layers.Add(Slot);
}

void FGearMat::Scatter()
{
	const int32 Count = Catalogue().Num();
	// The same location and kit produce the same dump after a respawn.
	Toss.Initialize(4445 + FMath::RoundToInt(Frame.GetLocation().Y));
	Layers.Reset();
	Loose.Reset();
	Loose.SetNum(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		Loose[I].Size = I;
		for (int32 J = 1; Available.IsValidIndex(I) && J < Available[I]; ++J)
			Loose.AddDefaulted_GetRef().Size = I;
	}
	Samples.Init(FTransform::Identity, Loose.Num());
	for (int32 I = 0; I < Loose.Num(); ++I)
	{
		if (I < Count && Available.IsValidIndex(I) && Available[I] == 0) continue;
		TossPiece(I, nullptr);
	}
	// Vary which heads come to rest underneath the others.
	for (int32 I = Layers.Num() - 1; I > 0; --I) Layers.Swap(I, Toss.RandRange(0, I));
	Settle(true);
}

void FGearMat::Settle(bool bInstant)
{
	// Lower each rigid piece onto the cloth and its supporting neighbours.
	// At a given slope the lowest legal elevation is the highest support
	// constraint. Minimum potential energy is at a slope where two supports
	// on opposite sides of the balance point meet, or at the tilt limit.
	TArray<FFootprint, TInlineAllocator<28>> Footprints;
	for (int32 Slot : Layers)
	{
		auto& Piece = Loose[Slot];
		auto& Shape = Footprints.Emplace_GetRef(Piece);
		for (auto& Pad : Shape.Pads)
		{
			const FVector2D Across(-Piece.Along.Y * Pad.Width, Piece.Along.X * Pad.Width);
			double Floor = SurfaceZ(Pad.Centre.X, Pad.Centre.Y);
			for (double S : {-1., 1.})
			{
				const auto Edge = Pad.Centre + Across * S;
				Floor = FMath::Max(Floor, SurfaceZ(Edge.X, Edge.Y));
			}
			Pad.Top = Floor + Pad.Height;
		}
		for (int32 I = 0; I < Footprints.Num() - 1; ++I)
		{
			if ((Piece.Head - Loose[Layers[I]].Head).SizeSquared() > 36.*36.) continue;
			for (auto& Pad : Shape.Pads)
			for (const auto& Base : Footprints[I].Pads)
				if ((Pad.Centre - Base.Centre).SizeSquared() < FMath::Square(Pad.Width + Base.Width + .38))
					Pad.Top = FMath::Max(Pad.Top, Base.Top + Pad.Height);
		}
		const double Balance = 3.8 * Shape.Scale;
		double Height = UE_DOUBLE_BIG_NUMBER, Slope = 0.;
		auto Try = [&](double Tilt)
		{
			double Z = -UE_DOUBLE_BIG_NUMBER;
			for (const auto& Pad : Shape.Pads)
				Z = FMath::Max(Z, Pad.Top - Tilt * (Pad.Along - Balance));
			if (Z < Height) { Height = Z; Slope = Tilt; }
		};
		Try(-.38);
		Try(.38);
		for (const auto& A : Shape.Pads)
		for (const auto& B : Shape.Pads)
		{
			if (A.Along >= Balance || B.Along < Balance) continue;
			const double Tilt = (B.Top - A.Top) / (B.Along - A.Along);
			if (FMath::Abs(Tilt) < .38) Try(Tilt);
		}
		const double Z = Height - Slope * Balance;
		for (auto& Pad : Shape.Pads) Pad.Top = Z + Pad.Along * Slope + Pad.Height;
		const FVector Axis = FVector(Piece.Along, Slope).GetSafeNormal();
		const auto Orientation = Catalogue()[Piece.Size].bCam ?
			FRotationMatrix::MakeFromZX(-Axis, FVector::UpVector) :
			FRotationMatrix::MakeFromZY(-Axis, FVector::UpVector);
		const FTransform Target(Orientation.ToQuat(), FVector(Piece.Head, Z + .045), FVector(Shape.Scale));
		if (bInstant || !Piece.Rest.Equals(Target, .001))
		{
			Piece.Rest = Target;
			Piece.Duration = 0.;
			if (bInstant) Samples[Slot] = Target * Frame;
			else
			{
				Piece.From = Samples[Slot].GetRelativeTransform(Frame);
				Piece.Elapsed = 0.;
				const double Fall = FMath::Max(0., Piece.From.GetLocation().Z - Z);
				// A short upward impulse as the lower wire pulls free,
				// followed by gravity. The rest orientation pivots with it.
				constexpr double Speed = 43.;
				Piece.Duration = (Speed + FMath::Sqrt(Speed*Speed + 1960.*Fall)) / 980.;
				bMoving = true;
			}
		}
	}
	if (!Cloth.Mesh.IsValid()) return;
	while (Stock.Num() < Loose.Num())
	{
		auto& Model = Stock.AddDefaulted_GetRef();
		Model.Initialize(Cloth.Mesh->GetOwner(), Stock[0].Material->Parent);
	}
	if (bInstant)
	{
		bMoving = false;
		for (auto& Model : Stock) Model.Mesh->SetVisibility(false);
		for (int32 Slot : Layers)
		{
			Stock[Slot].Preview(Loose[Slot].Size, Samples[Slot], 1.f);
			// Scene components round near-vertical axles through a rotator.
			// Grab the rendered cable even at that singularity.
			Samples[Slot] = Stock[Slot].Mesh->GetComponentTransform();
		}
	}
	MakeCloth();
}

void FGearMat::Animate(float Dt)
{
	if (!bMoving) return;
	bMoving = false;
	for (int32 Slot : Layers)
	{
		auto& Piece = Loose[Slot];
		if (Piece.Elapsed >= Piece.Duration) continue;
		Piece.Elapsed = FMath::Min(Piece.Elapsed + Dt, Piece.Duration);
		const double T = Piece.Elapsed / Piece.Duration;
		FTransform Pose;
		Pose.Blend(Piece.From, Piece.Rest, T);
		Pose.AddToTranslation(FVector::UpVector * (490. * Piece.Elapsed * (Piece.Duration - Piece.Elapsed)));
		Samples[Slot] = Pose * Frame;
		if (Stock.IsValidIndex(Slot))
		{
			Stock[Slot].Mesh->SetWorldTransform(Samples[Slot]);
			Samples[Slot] = Stock[Slot].Mesh->GetComponentTransform();
		}
		bMoving |= T < 1.;
	}
}

int32 FGearMat::Take(int32 Slot)
{
	const int32 Size = Loose[Slot].Size;
	if (Layers.RemoveSingle(Slot))
	{
		if (Available.IsValidIndex(Size)) --Available[Size];
		if (Stock.IsValidIndex(Slot)) Stock[Slot].Mesh->SetVisibility(false);
		Settle(false);
	}
	return Size;
}

void FGearMat::Drop(int32 Size, const FVector* Grip)
{
	if (Available.IsValidIndex(Size)) ++Available[Size];
	else if (Layers.Contains(Size))
	{
		// Sandbox supplied two hands from the same head on one frame.
		if (!Grip) return;
		Layers.RemoveSingle(Size);
	}
	int32 Slot = Size;
	while (Slot < Loose.Num() && (Loose[Slot].Size != Size || Layers.Contains(Slot))) ++Slot;
	if (Slot == Loose.Num())
	{
		Loose.AddDefaulted_GetRef().Size = Size;
		Samples.Add(FTransform::Identity);
	}
	auto& Piece = Loose[Slot];
	if (Grip || Piece.Along.IsNearlyZero()) TossPiece(Slot, Grip);
	else Layers.Add(Slot);
	Piece.Rest = FTransform::Identity;
	const FVector P(Piece.Head, SurfaceZ(Piece.Head.X, Piece.Head.Y) + 6.);
	const auto Orientation = FRotationMatrix::MakeFromZX(FVector(-Piece.Along, 0.), FVector::UpVector);
	Samples[Slot] = FTransform(Orientation.ToQuat(), P) * Frame;
	Settle(false);
	if (Stock.IsValidIndex(Slot)) Stock[Slot].Preview(Size, Samples[Slot], 1.f);
}
}
