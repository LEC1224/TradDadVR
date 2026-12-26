#include "ProtectionRack.h"
#include "CampMesh.h"
#include "CragSurface.h"

// Batch the block into the surrounding scree. Its level top sits directly
// under the mat, with a chipped rim and irregular faces sunk into the soil.
void Crag::RackBoulder(FSurface& Mesh)
{
	const FTransform& Frame = Protection::FGearMat::Approach;
	const FVector2D Outline[] = {
		{-31,-75}, {-19,-85}, {14,-88}, {33,-80}, {39,-42}, {34,13},
		{37,67}, {27,83}, {-7,88}, {-29,80}, {-35,29}, {-32,-21}
	};
	FRandomStream Random(472);
	FVector Points[UE_ARRAY_COUNT(Outline)][4];
	for (int32 I = 0; I < UE_ARRAY_COUNT(Outline); ++I)
	{
		const FVector2D P = Outline[I];
		auto Point = [&](double X, double Y, double Z) { return Frame.TransformPosition({X, Y, Z}); };
		Points[I][0] = Point(P.X, P.Y, -1.);
		Points[I][1] = Point(P.X * Random.FRandRange(1.05f, 1.17f), P.Y * 1.06, Random.FRandRange(-17.f, -5.f));
		Points[I][2] = Point(P.X * 1.18, P.Y * Random.FRandRange(.96f, 1.13f), Random.FRandRange(-58.f, -34.f));
		Points[I][3] = Point(P.X * Random.FRandRange(.91f, 1.26f), P.Y * 1.12, -Frame.GetLocation().Z - 8.);
	}
	for (int32 I = 0; I < UE_ARRAY_COUNT(Outline); ++I)
	{
		const int32 J = (I + 1) % UE_ARRAY_COUNT(Outline);
		const int32 Top = Mesh.Section.ProcVertexBuffer.Num();
		Mesh.Point(Frame.TransformPosition({0., 0., -1.}), Granite * .5f);
		Mesh.Point(Points[I][0], Granite);
		Mesh.Point(Points[J][0], Granite);
		Mesh.Triangle(Top, Top + 2, Top + 1);
		const float Shade[] = {1.f, .9f, .73f, .29f};
		for (int32 K = 0; K < 3; ++K)
		{
			const auto Face = Granite * Random.FRandRange(.76f, 1.15f);
			Mesh.Grid(1, 1, [&](int32 U, int32 V) {
				Mesh.Point(Points[U ? J : I][K + V], Face * Shade[K + V]);
			});
		}
	}
}

namespace Protection
{
void FGearMat::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	Table.Initialize(Owner, Surface);
	Cloth.Initialize(Owner, Surface);
	Label.Initialize(Owner);
	Stock.SetNum(Catalogue().Num());
	for (FModel& Model : Stock) Model.Initialize(Owner, Surface);
	for (FModel& Model : Lifted) Model.Initialize(Owner, Surface);

	FCampMesh Mesh;
	const auto Oak = Mesh.Paint(0xb67543), End = Mesh.Paint(0x865333), Fastener = Mesh.Paint(0x9ca5a5, .42f);
	// Cross braced picnic table. Leave the near side clear for reaching.
	for (int32 J = -2; J <= 2; ++J)
		Mesh.Block({13. * J, 0., -3.}, {12.65, 169., 4.}, Oak * (1.f + .055f * J));
	for (double S : {-1., 1.})
	{
		const double Y = S * 63.;
		Mesh.Block({0., Y, -9.}, {60., 7., 8.}, End);
		Mesh.Block({13., Y, -49.}, {95., 7., 8.}, Oak);
		for (double Dir : {-1., 1.})
		{
			Mesh.Block({Dir * 13., Y + Dir * 4., -48.}, {8., 7., 85.}, End, FRotator(Dir * 19., 0., 0.));
			for (double Z : {-9., -49.})
				Mesh.Rod({Dir * 16., Y, Z}, {Dir * 16., Y + 8. * S, Z}, 1.18, Fastener);
			Mesh.Rod({29., Y + Dir * 2., -2.}, {29., Y + Dir * 2., -0.9}, .65, Fastener);
		}
	}
	Mesh.Block({0., 0., -52.}, {6., 135., 11.}, End);
	for (double X : {45., 56.}) Mesh.Block({X, 0., -43.}, {10.5, 169., 4.}, Oak);
	Mesh.Upload(*Table.Mesh.Get());
	Mesh = FCampMesh();

	// Rope mat with a bound edge, stitched size lanes and tie-out loops.
	const auto Fabric = Mesh.Paint(0x213f42), Welt = Mesh.Paint(0xe38343), Stitch = Mesh.Paint(0x7daca3);
	Mesh.Cushion({0., 0., -.5}, {53., 148., 1.}, .45, Fabric);
	for (double S : {-1., 1.})
	{
		Mesh.Rod({S * 26., -73., 0.}, {S * 26., 73., 0.}, .45, Welt);
		Mesh.Rod({-26., S * 73., 0.}, {26., S * 73., 0.}, .45, Welt);
		for (double X : {-21., 21.})
			Mesh.Sweep({{X - 2., 72. * S, 0.}, {X - 1., 76. * S, 0.}, {X + 1., 76. * S, 0.},
				{X + 2., 72. * S, 0.}}, .42, Welt);
	}
	for (int32 I = -70; I <= 70; I += 2)
		Mesh.Rod({0., double(I), .03}, {0., I + 1.2, .03}, .085, Stitch, 4);
	for (int32 I = -5; I <= 5; ++I)
	{
		Mesh.Rod({-24., 11.6 * I, 0.}, {-2., 11.6 * I, 0.}, .076, Stitch, 4);
		if (I < 5) Mesh.Rod({2., 11.6 * (I + .5), 0.}, {24., 11.6 * (I + .5), 0.}, .076, Stitch, 4);
	}
	Mesh.Upload(*Cloth.Mesh.Get());
	Hide();
}

void FGearMat::Place(const FTransform& Location, bool bUseTable)
{
	Frame = Location;
	bVisible = true;
	bOnTable = bUseTable;
	FullTime = 0.f;
	if (Table.Mesh.IsValid())
	{
		Cloth.Mesh->SetWorldTransform(Frame);
		Cloth.Mesh->SetVisibility(true);
		if (bOnTable) Table.Mesh->SetWorldTransform(Frame);
		Table.Mesh->SetVisibility(bOnTable);
	}
	const auto Sizes = Catalogue();
	Samples.SetNum(Sizes.Num());
	for (int32 J = 0; J < Sizes.Num(); ++J)
	{
		const FSize& Size = Sizes[J];
		double Rank = 0.;
		for (const FSize& Other : Sizes)
			if (Other.bCam == Size.bCam && Other.Width != Size.Width)
				Rank += Other.Width < Size.Width ? .5 : -.5;
		const double Scale = Size.bCam ? .75 : 1.;
		const double Height = Size.bCam ? (Size.HalfAxle() + .2) * Scale : FMath::Max(.37, Size.Width * .5);
		const FVector P(Size.bCam ? -6.5 : 20., 11.6 * Rank, Height);
		Samples[J] = FTransform(FRotator(-90., 0., 0.), P, FVector(Scale)) * Frame;
		if (Stock.IsValidIndex(J)) Stock[J].Preview(J, Samples[J], 1.f);
	}
}

void FGearMat::Hide()
{
	bVisible = false;
	if (Cloth.Mesh.IsValid()) Cloth.Mesh->SetVisibility(false);
	if (Table.Mesh.IsValid()) Table.Mesh->SetVisibility(false);
	for (FModel& Model : Stock) Model.Mesh->SetVisibility(false);
	for (FModel& Model : Lifted) if (Model.Mesh.IsValid()) Model.Mesh->SetVisibility(false);
	Label.Hide();
}

bool FGearMat::Blocks(const FVector& Feet) const
{
	if (!bVisible) return false;
	const FVector P = Frame.InverseTransformPosition(Feet);
	return P.X > -46. && P.X < (bOnTable ? 76. : 53.) && FMath::Abs(P.Y) < (bOnTable ? 98. : 104.) && P.Z < 0.;
}

bool FGearMat::Over(const FVector& Grip) const
{
	const FVector P = Frame.InverseTransformPosition(Grip);
	return FMath::Abs(P.X) < 29. && FMath::Abs(P.Y) < 76. && P.Z > -8. && P.Z < 27.;
}

int32 FGearMat::Nearest(const FVector& Grip) const
{
	if (!Over(Grip)) return INDEX_NONE;
	double Best = 9.;
	int32 Near = INDEX_NONE;
	for (int32 J = 0; J < Samples.Num(); ++J)
	{
		const auto& Pose = Samples[J];
		const double D = FMath::PointDistToSegment(Grip, Pose.GetLocation(), Pose.TransformPosition(FQuickdraw::Eye));
		if (D < Best) { Best = D; Near = J; }
	}
	return Near;
}

void FRack::RackAtMat(const FClimbMotion& Motion, const FVector& Eye, const FClimbInput (&Input)[2], float Dt)
{
	Mat.FullTime = FMath::Max(0.f, Mat.FullTime - Dt);
	const bool bAtTable = Motion.CanWalk() && !Motion.bOnLedge && !Motion.bOnTop &&
		FVector::DistSquared2D(Eye, Mat.Frame.GetLocation()) < FMath::Square(185.);
	const FTransform BeltFrame(Motion.BodyRotation, Eye);
	const FLinearColor Ready(.06f, .43f, .21f, .3f), Full(.64f, .04f, .025f, .5f);
	int32 Hover = INDEX_NONE;
	for (int32 I = 0; I < 2; ++I)
	{
		FHand& Hand = Hands[I];
		FModel& Copy = Mat.Lifted[I];
		const bool bNew = Hand.Supply != INDEX_NONE;
		if (Copy.Mesh.IsValid() && (!bNew || !Input[I].bTracked)) Copy.Mesh->SetVisibility(false);
		if (!Input[I].bTracked) continue;
		if (Hand.NearSupply != INDEX_NONE) Hover = Hand.NearSupply;
		if (!bNew && (Hand.Held == INDEX_NONE || Pieces[Hand.Held].Location != ELocation::InHand ||
			Pieces[Hand.Held].bClipped || !bAtTable)) continue;

		const FTransform& Palm = Motion.Hands[I].PalmWorld;
		const FVector Grip = Palm.TransformPosition(FVector(2.4, 0., -3.1));
		const FVector P = BeltFrame.InverseTransformPosition(Grip);
		const int32 Side = P.Y > 0. ? 1 : 0;
		const bool bAtHip = bAtTable && FMath::Abs(FMath::Abs(P.Y) - 25.) < 13. &&
			P.X > -24. && P.X < 25. && FMath::Abs(P.Z + 55.) < 17.;
		const bool bFull = Loadout.Count(Side) >= FLoadout::Limit && (bNew || Loadout[Hand.Held].Side != Side);
		if (Hand.bGripping)
		{
			if (bNew && Copy.Mesh.IsValid())
			{
				Copy.Preview(Hand.Supply, Tool(Palm, I), 1.f);
				Copy.Highlight(bAtHip ? (bFull ? Full : Ready) : FLinearColor::Transparent);
			}
			if (bAtHip && bFull) { Mat.FullSide = Side; Mat.FullTime = .75f; }
			continue;
		}

		// The sample stays on the mat, so the two hands can take the same
		// size simultaneously. Only a successful drop allocates a copy.
		bool bSuccess = false;
		if (!bNew && Mat.Over(Grip))
		{
			Loadout.Remove(Hand.Held);
			bSuccess = true;
		}
		else if (bAtHip)
		{
			bSuccess = bNew ? Loadout.Add(Hand.Supply, Side) != INDEX_NONE : Loadout.Move(Hand.Held, Side);
			if (!bSuccess) { Mat.FullSide = Side; Mat.FullTime = 1.2f; }
		}
		else if (!bNew) continue; // normal placement or automatic return
		if (!bNew) Pieces[Hand.Held] = {};
		if (Copy.Mesh.IsValid()) Copy.Mesh->SetVisibility(false);
		Hand.Held = Hand.Supply = Hand.Near = INDEX_NONE;
		Hand.bWaitForRelease = Input[I].Trigger >= .26f;
		Hand.Pulse = bSuccess ? .45f : .14f;
		if (bSuccess) Sounds.Add({EGearSound::Clip, Grip});
	}

	for (int32 J = 0; J < Mat.Stock.Num(); ++J)
		Mat.Stock[J].Highlight(Hands[0].NearSupply == J || Hands[1].NearSupply == J
			? FLinearColor(.32f, .21f, .06f, .14f) : FLinearColor::Transparent);
	if (!bAtTable) { Mat.Label.Hide(); return; }
	FString Text;
	if (Mat.FullTime > 0.f)
		Text = Mat.FullSide ? TEXT("Right loop full  10/10") : TEXT("Left loop full  10/10");
	else if (Hover != INDEX_NONE)
	{
		const FSize& Item = Catalogue()[Hover];
		Text = FString::Printf(TEXT("%s   %.1f mm"), Item.bCam ? TEXT("Cam") : TEXT("Nut"), 10. * Item.Width);
	}
	else Text = FString::Printf(TEXT("Left  %d/10      Right  %d/10"), Loadout.Count(0), Loadout.Count(1));
	Mat.Label.Show(Text, Mat.Frame.TransformPosition(FVector(28., 0., 10.)), Eye, 5.);
}
}
