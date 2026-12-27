#include "ProtectionRack.h"
#include "VanMesh.h"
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
static constexpr double SampleSpacing = 11.6;

// The cloth uses even spacing. Place scatters the samples and their grab targets together.
static FTransform SamplePose(const FSize& Size)
{
	double Rank = 0.;
	for (const FSize& Other : Catalogue())
		if (Other.bCam == Size.bCam && Other.Width != Size.Width)
			Rank += Other.Width < Size.Width ? .5 : -.5;
	const double Scale = Size.bCam ? .75 : 1.;
	const double Height = Size.bCam ? (Size.HalfAxle() + .2) * Scale : FMath::Max(.37, Size.Width * .5);
	return FTransform(FRotator(-90., 0., 0.), FVector(Size.bCam ? -6.5 : 20., SampleSpacing * Rank, Height), FVector(Scale));
}

static void MatSurface(FCampMesh& Mesh, FLinearColor Fabric)
{
	// A strip per piece puts vertices under the head and the stem.
	// Shade the cloth itself to avoid extra translucent decals or z-fighting.
	for (const FSize& Size : Catalogue())
	{
		const FVector P = SamplePose(Size).GetLocation();
		const double Left = P.Y - 1.5 * SampleSpacing < -74. ? -74. : P.Y - SampleSpacing * .5;
		const double Right = P.Y + 1.5 * SampleSpacing > 74. ? 74. : P.Y + SampleSpacing * .5;
		const double Points[] = {Size.bCam ? -26.5 : 0., P.X-14., P.X-10., P.X-4., P.X, P.X+3., Size.bCam ? 0. : 26.5};
		for (int32 I = 0; I < UE_ARRAY_COUNT(Points); ++I)
		{
			const bool bHead = I == 4;
			const double Width = bHead ? FMath::Min(4.6, .59 + Size.Width * .35) : 1.3;
			const double Across[] = {Left, P.Y-Width, P.Y, P.Y+Width, Right};
			const float Shade = bHead ? .64f : I >= 1 && I <= 3 ? .32f : 0.f;
			for (int32 J = 0; J < UE_ARRAY_COUNT(Across); ++J)
			{
				const float Amount = .08f * Shade;
				const int32 End = Mesh.P.Num();
				Mesh.Vertex({Points[I], Across[J], 0.}, FVector::UpVector, FVanMesh::Shade(Fabric, 1.f - Amount));
				if (I && J) Mesh.Indices.Append({End-6, End-5, End, End-6, End, End-1});
			}
		}
	}
	// The underside always sits on the block or the table.
	for (double S : {-1., 1.})
	{
		const FVector Top(26.5*S, 74.*S, 0.), Bottom(26.5*S, 74.*S, -1.);
		const FVector X(53.*S, 0., 0.), Y(0., 148.*S, 0.);
		Mesh.Face(Top, Top-X, Bottom-X, Bottom, Y, Fabric);
		Mesh.Face(Top, Top-Y, Bottom-Y, Bottom, X, Fabric);
	}
}

void FGearMat::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Camper)
{
	Table.Initialize(Owner, Camper);
	Cloth.Initialize(Owner, Camper);
	Label.Initialize(Owner);
	Stock.SetNum(Catalogue().Num());
	for (FModel& Model : Stock) Model.Initialize(Owner, Surface);
	for (FModel& Model : Lifted) Model.Initialize(Owner, Surface);

	FCampMesh Mesh;
	const auto Oak = FVanMesh::Wood(0xb0784c), End = FVanMesh::Wood(0x754932), Fastener = Mesh.Paint(0x9ca5a5, .42f);
	// Project each plank along its own longest axis, before it is rotated
	// into place. The faces of the folding legs share grain around the edge.
	auto Board = [&](FVector Centre, FVector Size, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator, double Bevel = 0.)
	{
		const int32 Start = Mesh.P.Num();
		if (Bevel > 0.) Mesh.Cushion(Centre, Size, Bevel, Color, Rotation);
		else Mesh.Block(Centre, Size, Color, Rotation);
		const int32 Axis = Size.X == Size.GetMax() ? 0 : Size.Y > Size.Z ? 1 : 2;
		const FQuat Orientation = Rotation.Quaternion();
		for (int32 I = Start; I < Mesh.P.Num(); ++I)
		{
			const FVector P = Orientation.UnrotateVector(Mesh.P[I] - Centre);
			const double Across = P[(Axis + 1) % 3] + P[(Axis + 2) % 3] * .71;
			Mesh.UV.Emplace(P[Axis] / 117. + Centre.X * .037, Across / 32. + Centre.Y * .019);
		}
	};
	// Cross braced picnic table. Leave the near side clear for reaching.
	for (int32 J = -2; J <= 2; ++J)
		Board({13. * J, 0., -3.}, {12.65, 169., 4.}, FVanMesh::Shade(Oak, 1. + .055 * J), FRotator::ZeroRotator, .26);
	for (double S : {-1., 1.})
	{
		const double Y = S * 63.;
		Board({0., Y, -9.}, {60., 7., 8.}, End);
		Board({13., Y, -49.}, {95., 7., 8.}, Oak);
		for (double Dir : {-1., 1.})
			Board({Dir * 13., Y + Dir * 4., -48.}, {8., 7., 85.}, End, FRotator(Dir * 19., 0., 0.));
	}
	Board({0., 0., -52.}, {6., 135., 11.}, End);
	for (double X : {45., 56.}) Board({X, 0., -43.}, {10.5, 169., 4.}, Oak);
	for (double S : {-1., 1.})
	{
		const double Y = S * 63.;
		for (double Dir : {-1., 1.})
		for (double Z : {-9., -49.})
			Mesh.Rod({Dir * 16., Y, Z}, {Dir * 16., Y + 8. * S, Z}, 1.18, Fastener);
		for (double Offset : {-2., 2.}) Mesh.Rod({29., Y + Offset, -2.}, {29., Y + Offset, -0.9}, .65, Fastener);
	}
	Mesh.UV.SetNumZeroed(Mesh.P.Num());
	Mesh.Upload(*Table.Mesh.Get());
	Mesh = FCampMesh();

	// Rope mat with a bound edge, stitched size lanes and tie-out loops.
	const auto Fabric = FVanMesh::Fabric(0x21484a), Welt = FVanMesh::Fabric(0xe38343), Stitch = Mesh.Paint(0x7daca3);
	MatSurface(Mesh, Fabric);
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
		Mesh.Rod({-24., SampleSpacing * I, 0.}, {-2., SampleSpacing * I, 0.}, .076, Stitch, 4);
		if (I < 5) Mesh.Rod({2., SampleSpacing * (I + .5), 0.}, {24., SampleSpacing * (I + .5), 0.}, .076, Stitch, 4);
	}
	Mesh.UV.Reserve(Mesh.P.Num());
	for (const FVector& P : Mesh.P) Mesh.UV.Emplace(P.X / 14., P.Y / 14.);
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
		FTransform Pose = SamplePose(Size);
		FRandomStream Random(742 + 37 * J);
		FVector P = Pose.GetLocation();
		P.X += Random.FRandRange(-3.f, 2.f);
		// Mix the sizes while keeping each stem individually reachable.
		const int32 Count = Size.bCam ? Sizes.Num() - NutCount : NutCount;
		const int32 Slot = (J * 7 + 3) % Count;
		P.Y = SampleSpacing * (Slot - .5 * (Count - 1)) + Random.FRandRange(-1.6f, 1.6f);
		Pose.SetLocation(P);
		Pose.SetRotation(FRotator(-90., Random.FRandRange(-20.f, 20.f), 0.).Quaternion());
		Samples[J] = Pose * Frame;
		if (Stock.IsValidIndex(J))
		{
			Stock[J].Preview(J, Samples[J], 1.f);
			if (Available.IsValidIndex(J) && Available[J] <= 0) Stock[J].Mesh->SetVisibility(false);
		}
	}
}

void FGearMat::PlaceAtStart(const AClimbingCrag& Wall, const FVector& Feet)
{
	// Face the open edge of the folding table towards the climber. Leave
	// the rope feed and a walking lane clear between the table and wall.
	for (double Back : {122., 150.})
	for (double Side : {78., -78., 0.})
	{
		const FVector Centre = Feet + FVector(-Back, Side, 0.);
		double Floor = Feet.Z;
		bool bClear = true;
		for (double Y : {-84., 0., 84.})
		for (double X : {-60., 0., 32., 56.})
		{
			// Include the bench at the back and the stance at the front.
			const FVector P = Centre + FVector(X, Y, 0.);
			double Z;
			if (!Wall.WalkHeight(P, false, Z) || FMath::Abs(Z - Feet.Z) > 5. ||
				P.X > Wall.FaceDepth(P + FVector(0., 0., 89.)) - 12.)
				bClear = false;
			else Floor = FMath::Min(Floor, Z);
		}
		if (!bClear) continue;
		Place(FTransform(FRotator(0., 180., 0.), FVector(Centre.X, Centre.Y, Floor + 89.)), true);
		return;
	}
	Place(Approach);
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

bool FGearMat::BoulderBlocks(const FVector& Feet)
{
	const FVector P = Approach.InverseTransformPosition(Feet);
	return P.X > -46. && P.X < 53. && FMath::Abs(P.Y) < 104. && P.Z < 0.;
}

bool FGearMat::Blocks(const FVector& Feet) const
{
	if (!bVisible) return false;
	if (!bOnTable) return BoulderBlocks(Feet);
	const FVector P = Frame.InverseTransformPosition(Feet);
	return P.X > -46. && P.X < 76. && FMath::Abs(P.Y) < 98. && P.Z < 0.;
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
		if (Available.IsValidIndex(J) && Available[J] <= 0) continue;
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
		const bool bFull = Loadout.Count(Side) >= Loadout.LoopLimit && (bNew || Loadout[Hand.Held].Side != Side);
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

		// A successful drop transfers a reserved copy to its loop.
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

	Mat.Available = Mat.Owned;
	if (!Mat.Available.IsEmpty())
	{
		for (int32 J = 0; J < FLoadout::Capacity; ++J)
			if (Loadout[J].Size != INDEX_NONE) --Mat.Available[Loadout[J].Size];
		for (const auto& Hand : Hands)
			if (Hand.Supply != INDEX_NONE) --Mat.Available[Hand.Supply];
		for (int32 J = 0; J < Mat.Stock.Num(); ++J)
			Mat.Stock[J].Mesh->SetVisibility(Mat.Available[J] > 0);
	}
	for (int32 J = 0; J < Mat.Stock.Num(); ++J)
		Mat.Stock[J].Highlight(Hands[0].NearSupply == J || Hands[1].NearSupply == J
			? FLinearColor(.32f, .21f, .06f, .14f) : FLinearColor::Transparent);
	if (!bAtTable) { Mat.Label.Hide(); return; }
	FString Text;
	if (Mat.FullTime > 0.f)
		Text = Mat.FullSide ? TEXT("Right loop full") : TEXT("Left loop full");
	else if (Hover != INDEX_NONE)
	{
		const FSize& Item = Catalogue()[Hover];
		Text = FString::Printf(TEXT("%s   %.1f mm"), Item.bCam ? TEXT("Cam") : TEXT("Nut"), 10. * Item.Width);
		if (Mat.Available.IsValidIndex(Hover)) Text += FString::Printf(TEXT("   x%d"), Mat.Available[Hover]);
	}
	else Text = FString::Printf(TEXT("Left  %d/%d      Right  %d/%d"), Loadout.Count(0), Loadout.LoopLimit, Loadout.Count(1), Loadout.LoopLimit);
	Mat.Label.Show(Text, Mat.Frame.TransformPosition(FVector(28., 0., 10.)), Eye, 5.);
}
}
