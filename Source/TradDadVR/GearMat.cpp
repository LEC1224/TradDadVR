#include "ProtectionRack.h"
#include "BirchLesson.h"
#include "ClimbRoutes.h"
#include "Hallinden.h"
#include "Haller.h"
#include "VanMesh.h"
#include "CragSurface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
// The stone, the cloth, the stock and the feet of the book stand sample
// one surface. Keep the mat and the climbing gear at their physical size.
struct FRackStone
{
	double Phase, HalfWidth, HalfLength, Tilt, Seam;

	explicit FRackStone(const FTransform& Frame)
	{
		const FVector P = Frame.GetLocation();
		Phase = P.Y * .047 + P.X * .019 + P.Z * .17;
		HalfWidth = 36. + 3.8 * FMath::Sin(1.7 * Phase);
		HalfLength = 91.5 + 3.5 * FMath::Cos(2.4 * Phase);
		Tilt = FMath::Sin(Phase);
		Seam = FMath::Cos(Phase);
	}

	// One end of the back can run out into a broad wedge. Keep the
	// working side narrow enough to reach the far edge of the cloth.
	double Shoulder(double V) const
	{
		return 4. + (13. + 10. * Seam) * FMath::Max(0., 1. - 1.12 * FMath::Abs(V - .48 * Tilt));
	}

	double Crown(double X, double Y) const
	{
		const double Joint = X + .46 * Tilt * Y - 9. * Seam;
		const double U = X / HalfWidth, V = Y / HalfLength;
		return 1.2 * FMath::Sin(Phase + Y * .061) + .85 * FMath::Sin(X * .095 + Y * .027 + Phase)
			- .64 * FMath::Exp(-Joint * Joint / 24.) + 1.8 * Tilt * U + 1.3 * Seam * V
			- 3. * U * U - 3.2 * V * V - .46 * FMath::Max(0., X - HalfWidth)
			- (6. + 2. * Tilt) * FMath::SmoothStep(.61, 1., FMath::Abs(U + .08 * V * Seam))
			- (7. + 2. * Seam) * FMath::SmoothStep(.68, .99, FMath::Abs(V));
	}
};

void Slab(Crag::FSurface& Mesh, const FTransform& Frame)
{
	static constexpr int32 Across = 30, Along = 54;
	const FRackStone Stone(Frame);
	const double Phase = Stone.Phase;
	FRandomStream Random(482 + FMath::RoundToInt(Phase * 71.));
	auto Top = [&](int32 I, int32 J)
	{
		const double U = 2. * I / Across - 1., V = 2. * J / Along - 1.;
		const double Cut = FMath::Max(0., FMath::Abs(V) + .38 * FMath::Abs(U) - 1.);
		const double X = U * (Stone.HalfWidth + 1.5 * FMath::Sin(Phase + V * 5.) - Cut * (18. + V * 8. * Stone.Tilt))
			+ FMath::Square(FMath::Max(0., U)) * Stone.Shoulder(V);
		// Keep both stand feet on the crown even at a cut corner.
		const double Y = V * (Stone.HalfLength + 1.6 * FMath::Cos(Phase + U * 3.) - Cut * (15. + U * 7. * Stone.Seam));
		return FVector(X, Y, Stone.Crown(X,Y));
	};
	Mesh.Grid(Across, Along, [&](int32 I, int32 J)
	{
		const auto P = Top(I, J);
		Mesh.Point(Frame.TransformPosition(P), Crag::Granite * Random.FRandRange(.76f, 1.f));
	}, true);
	// Match each chipped shoulder to the crown, then break the flank
	// into a smaller number of planar facets with independent normals.
	TArray<FVector> Rim;
	for (int32 I = 0; I < Across; ++I) Rim.Add(Top(I, 0));
	for (int32 J = 0; J < Along; ++J) Rim.Add(Top(Across, J));
	for (int32 I = Across; I > 0; --I) Rim.Add(Top(I, Along));
	for (int32 J = Along; J > 0; --J) Rim.Add(Top(0, J));
	TArray<FVector> Rows[4];
	Rows[0] = Rim;
	for (int32 I = 0; I < Rim.Num(); I += 6)
	{
		const auto& P = Rim[I];
		const double U = P.X / Stone.HalfWidth, V = P.Y / Stone.HalfLength;
		const double Flank = FMath::Sin(Phase + 3.7 * V + 1.5 * U);
		const double Lean = Stone.Tilt * V * 7.;
		const double Break = FMath::Max(0., V * Stone.Seam + .48 * U);
		Rows[1].Emplace(P.X * (1.07 + .09 * Flank), P.Y * 1.04, P.Z - Random.FRandRange(7.f,15.f));
		Rows[2].Emplace(P.X * (1.08 + .15 * Flank) + Lean, P.Y * (1.02 + .08 * Flank),
			-53. + 9. * Stone.Tilt * V - 5. * Flank);
		Rows[3].Emplace(P.X * (1.08 - .29 * Break) + 1.5 * Lean,
			P.Y * (.98 - .26 * Break) + 8. * Flank, -115.);
	}
	const float Shade[] = {1.f, .91f, .73f, .24f};
	for (int32 J = 0; J < Rows[1].Num(); ++J)
	for (int32 K = 0; K < 3; ++K)
	{
		const auto Color = Crag::Granite * Random.FRandRange(.72f, 1.18f);
		const int32 Next = (J + 1) % Rows[1].Num();
		const int32 N = K ? 1 : 6;
		Mesh.Grid(N,1,[&](int32 U, int32 V)
		{
			const int32 Row = K + V;
			const FVector P = Row ? FMath::Lerp(Rows[Row][J], Rows[Row][Next], double(U) / N) :
				Rim[(6 * J + U) % Rim.Num()];
			Mesh.Point(Frame.TransformPosition(P), Color * Shade[Row]);
		});
	}
}

FTransform StoneAt(const AClimbingCrag& Wall, const FVector& Feet, const FVector& Feed, const ClimbRoutes::FRoute& Line, bool bStagger)
{
	const int32 Id = Line.Id;
	const double Height = 76. + (Id * 11 + 4) % 27;
	if (Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Minaret)
		return FTransform(FRotator(0., 180., 0.), Feet + FVector(-148., -118., Height));
	if (Line.Level == EClimbLevel::Hallinden)
	{
		// Angle Sideways to Hell's block along the diagonal approach. On the two
		// narrow eastern benches keep the uphill traverse behind Tvåan
		// and put the last block beyond the turn into I Tredje Hand.
		const double Y = Line.Crack().Y;
		if (Y == 0.) return FTransform(FRotator(0., 50., 0.), Feet + FVector(-64., 204., Height));
		if (Y == Hallinden::Ettan) return FTransform(FRotator(0., 180., 0.), Feet + FVector(-111., 124., Height));
		if (Y == Hallinden::Corner) return FTransform(FRotator(0., 180., 0.), Feet + FVector(-134., 153., Height));
	}
	// Leave room for the feed, the reader and the main path from the van.
	// WalkHeight also excludes the approach boulder and earlier stones.
	for (double Back : {bStagger ? 176. : 125., 151., bStagger ? 125. : 176.})
	for (double Side : {-78., 78., -114., 114., 0., -145., 145., -165., 165.})
	{
		const FVector Centre = Feet + FVector(-Back, Side, 0.);
		if (FMath::Abs(Centre.Y) < 112.) continue;
		const double Turn = FMath::Abs(Centre.Y) < 175. ? 0. : (Id % 2 ? -1. : 1.) * (15. + Id % 13);
		const FQuat Orientation = FRotator(0., 180. + Turn, 0.).Quaternion();
		double Floor = Feet.Z;
		bool bClear = true;
		for (double Y : {-92., 0., 92.})
		for (double X : {-62., -53., 0., 60.})
		{
			const FVector P = Centre + Orientation.RotateVector(FVector(X, Y, 0.));
			double Z;
			if (!Wall.WalkHeight(P, false, Z) || FMath::Abs(Z - Feet.Z) > 5. ||
				P.X > Wall.FaceDepth(P + FVector(0., 0., Height)) - 12.)
				bClear = false;
			else Floor = FMath::Min(Floor, Z);
		}
		if (!bClear) continue;
		const FTransform Frame(Orientation, FVector(Centre.X, Centre.Y, Floor + Height));
		if (!Protection::FGearMat::BlocksAt(Frame, Feed)) return Frame;
	}
	return Protection::FGearMat::Approach;
}
}

void Crag::RackBoulder(FSurface& Mesh)
{
	Slab(Mesh, Protection::FGearMat::Approach);
}

void AClimbingCrag::BuildStarts(UMaterialInterface* Material)
{
	// Survey once after the ground and wall exist. Batch all the stones
	// into a single section which stays put across mat moves and wall LODs.
	constexpr int32 Section = 3;
	Crag::FSurface Stones;
	if (ClimbLevel == EClimbLevel::IndianCreek) Stones.Tint = FLinearColor(1.95f, .73f, .43f);
	// Both top ropes share a guide stand. Move it back from the crag to
	// leave a clear walk from the first rappel to the next climb.
	FTransform Guide = Protection::FGearMat::Approach;
	if (ClimbLevel == EClimbLevel::BirchTutorial)
	{
		Guide.AddToTranslation({-213., 0., 0.});
		Slab(Stones, Guide);
	}
	const auto Routes = ClimbRoutes::For(ClimbLevel);
	for (int32 I = 0; I < Routes.Num(); ++I)
	{
		const auto& Line = Routes[I];
		if (Line.Level != ClimbLevel) continue;
		const FVector Start = Line.Point(145.);
		for (double Back = 53.; Back <= 253.; Back += 10.)
		{
			FVector Feet(Start.X - Back, Start.Y, Line.Crack().BaseZ);
			if (!WalkHeight(Feet, false, Feet.Z)) continue;
			if (Feet.X > FaceDepth(Feet + FVector(0., 0., 163.)) - 25. ||
				Feet.X > FaceDepth(Feet + FVector(0., 0., 85.)) - 20.) continue;
			if (ClimbLevel == EClimbLevel::BirchTutorial && I < 2)
			{
				FVector Feed(Feet.X - 57., BirchLesson::MasterY(Line), Feet.Z);
				Feed.Z = GroundHeight(Feed);
				Starts.Add({I, Feet, Guide, Feed});
				break;
			}
			// Stagger tight neighbours in depth. In particular Black Wing
			// and Pinion need room to read without entering the next start.
			const bool bStagger = Routes.IsValidIndex(I + 1) && Routes[I + 1].Level == ClimbLevel &&
				FMath::Abs(Routes[I + 1].Point(145.).Y - Start.Y) < 200.;
			// The shelf ends at Dinaret's right shoulder. Flake the rope to the left.
			const bool bCorner = Line.Level == EClimbLevel::Haller && Line.Seam == Haller::Minaret;
			const FVector Feed = Feet + (bCorner ? FVector(-25., -64., 0.) : FVector(-57., 42., 0.));
			const FTransform Frame = StoneAt(*this, Feet, Feed, Line, bStagger);
			Starts.Add({I, Feet, Frame, Feed});
			if (!Frame.Equals(Protection::FGearMat::Approach)) Slab(Stones, Frame);
			break;
		}
	}
	Stones.Upload(Landscape.Get(), Material, Section);
}

namespace Protection
{
double FGearMat::StoneZ(const FTransform& Stone, double X, double Y)
{
	return FRackStone(Stone).Crown(X, Y);
}

double FGearMat::SurfaceZ(double X, double Y) const
{
	const double Ground = bOnTable ? -1. : StoneZ(Frame, X, Y);
	// Tight ripples along the binding, gentler creases under the gear.
	const double Edge = FMath::SmoothStep(18., 30., FMath::Abs(X)) + FMath::SmoothStep(52., 76., FMath::Abs(Y));
	return Ground + .64 + .14 * FMath::Sin(.39*X + .18*Y) + .09 * FMath::Sin(.51*Y - .15*X)
		+ Edge * (.32 + .3 * FMath::Cos(.49*X + .72*Y));
}

void FGearMat::MakeCloth()
{
	FVanMesh Mesh;
	const auto Canvas = Mesh.Fabric(0x245961), Trim = Mesh.Fabric(0x15353d);
	const auto Binding = Mesh.Fabric(0xe88739), Webbing = Mesh.Fabric(0x263336);
	// Round the corners and let the textile pucker along the bias.
	auto Point = [&](double U, double V)
	{
		const double X = U * (30. + .43 * FMath::Sin(11.*V) - 4. * FMath::Pow(V, 20.));
		const double Y = V * (75. + .81 * FMath::Cos(6.*U) - 3. * FMath::Pow(U, 10.));
		return FVector(X, Y, SurfaceZ(X,Y));
	};
	constexpr int32 NX = 42, NY = 96;
	Mesh.Sheet(NX,NY,Canvas,[&](double U,double V) { return Point(2.*U-1., 2.*V-1.); });
	// Bake contact shading into the cloth only on a change of support.
	// This avoids z-fighting decals and mobile shadow maps for loose gear.
	for (int32 I = 0; I < Mesh.P.Num(); ++I)
	{
		const auto& P = Mesh.P[I];
		const double Edge = FMath::Max(FMath::Abs(P.X) - 26., FMath::Abs(P.Y) - 70.);
		double Shade = .89 + .11 * Mesh.N[I].Z;
		for (int32 Slot : Layers)
		{
			const auto& Piece = Loose[Slot];
			const FVector Delta = Piece.Rest.InverseTransformPosition(P);
			if (FMath::Abs(Delta.X) > 10. || FMath::Abs(Delta.Y) > 10. || Delta.Z < -20. || Delta.Z > 11.) continue;
			const double Width = .41 * Catalogue()[Piece.Size].Width;
			const double Head = Delta.SizeSquared() / FMath::Square(2.9 + Width);
			const double Wire = (Delta - FVector(0.,0.,FMath::Clamp(Delta.Z,-14.,0.))).SizeSquared() / 14.;
			Shade *= 1. - .47 * FMath::Square(FMath::Max(0., 1. - FMath::Min(Head, Wire)));
		}
		const auto Tint = Edge > .0 ? Trim : Canvas;
		Mesh.Colors[I] = Mesh.Shade(Tint, Shade).QuantizeRound();
	}

	for (double S : {-1.,1.})
	{
		// Rolled binding, paired rows of topstitching and contrasting
		// webbing tie-in loops sewn at the four reinforced corners.
		for (bool bLong : {false,true})
		{
			const int32 N = bLong ? NY : NX;
			TArray<FVector> Cord;
			for (int32 I = 0; I <= N; ++I)
			{
				const double T = 2.*I/N - 1.;
				Cord.Add(bLong ? Point(S,T) : Point(T,S));
				if (I % 2 == 0 || I > N - 2) continue;
				auto Stitch = [&](double K) { return (bLong ? Point(.94*S,K) : Point(K,.972*S)) + FVector(0.,0.,.081); };
				Mesh.Rod(Stitch(T), Stitch(T + 1.38/N), .07, Mesh.Fabric(0x94afa6), 4);
			}
			Mesh.Tube(Cord,.42,Binding,7);
		}

		for (double Side : {-1.,1.})
		{
			const auto Strap = Side < 0. ? Binding : Mesh.Fabric(0x6ab7a1);
			auto Tip = [&](double U, double V, double Z) { return Point(Side * U,S * V) + FVector(0.,0.,Z); };
			Mesh.Sweep({Tip(.59,.89,.16), Tip(.59,.955,.32), Tip(.59,1.,.51),
				Tip(.62,1.,.93)+FVector(0.,S*3.,0.), Tip(.71,1.,1.34)+FVector(0.,S*5.,0.),
				Tip(.8,1.,.96)+FVector(0.,S*3.,0.), Tip(.83,1.,.51), Tip(.83,.955,.32), Tip(.83,.89,.16)},
				.16,Strap,8,FVector::ForwardVector,1.07);
		}
		TArray<FVector> Handle;
		for (int32 I = 0; I <= 16; ++I)
		{
			const double U = (I-8.)/8.;
			const double Rise = 1. - U*U;
			Handle.Add(Point(U*.43,S*(.907 + .073*Rise)) + FVector(0.,S*4.8*Rise,.22+3.1*Rise));
		}
		Mesh.Tube(Handle,.19,Webbing,8,FVector::RightVector,1.46);
	}
	for (const FVector& P : Mesh.P) Mesh.UV.Emplace(P.X / 14., P.Y / 14.);
	Mesh.Upload(*Cloth.Mesh.Get());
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
	MakeCloth();
	Hide();
}

void FGearMat::Place(const FTransform& Location, bool bUseTable)
{
	SetSurface(Location, bUseTable);
	Scatter();
}

void FGearMat::MoveTo(const FTransform& Location)
{
	if (Frame.Equals(Location)) return;
	// Keep every loose piece in its place on the cloth, including copies
	// returned by the player. Only the slope under each piece changes.
	SetSurface(Location, false);
	Settle(true);
}

void FGearMat::SetSurface(const FTransform& Location, bool bUseTable)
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
}

void FGearMat::Hide()
{
	bVisible = false;
	Status.Reset();
	if (Cloth.Mesh.IsValid()) Cloth.Mesh->SetVisibility(false);
	if (Table.Mesh.IsValid()) Table.Mesh->SetVisibility(false);
	for (FModel& Model : Stock) Model.Mesh->SetVisibility(false);
	for (FModel& Model : Lifted) if (Model.Mesh.IsValid()) Model.Mesh->SetVisibility(false);
	Label.Hide();
}

bool FGearMat::BoulderBlocks(const FVector& Feet)
{
	return BlocksAt(Approach, Feet);
}

bool FGearMat::Blocks(const FVector& Feet) const
{
	return bVisible && BlocksAt(Frame, Feet, bOnTable);
}

bool FGearMat::BlocksAt(const FTransform& Location, const FVector& Feet, bool bTable)
{
	const FVector P = Location.InverseTransformPosition(Feet);
	if (bTable) return P.X > -46. && P.X < 76. && FMath::Abs(P.Y) < 98. && P.Z < 0.;
	if (P.Z >= 0. || P.X <= -54. || P.X >= 81. || FMath::Abs(P.Y) >= 111.) return false;
	const FRackStone Stone(Location);
	return P.X > -Stone.HalfWidth - 13. && P.X < Stone.HalfWidth + 13. + Stone.Shoulder(P.Y / Stone.HalfLength)
		&& FMath::Abs(P.Y) < Stone.HalfLength + 15.;
}

bool FGearMat::Over(const FVector& Grip) const
{
	const FVector P = Frame.InverseTransformPosition(Grip);
	return FMath::Abs(P.X) < 31. && FMath::Abs(P.Y) < 77. && P.Z > -15. && P.Z < 32.;
}

int32 FGearMat::Nearest(const FVector& Grip) const
{
	if (!Over(Grip)) return INDEX_NONE;
	double Best = 9.;
	int32 Near = INDEX_NONE;
	for (int32 J : Layers)
	{
		const int32 Size = Loose[J].Size;
		if (Available.IsValidIndex(Size) && Available[Size] <= 0) continue;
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
		if (Hand.NearSupply != INDEX_NONE) Hover = Mat.Loose[Hand.NearSupply].Size;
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
				Copy.Preview(Hand.Supply, Tool(Palm, I), 1.f, FMath::Clamp(Input[I].Trigger, 0.f, 1.f));
				Copy.Highlight(bAtHip ? (bFull ? Full : Ready) : FLinearColor::Transparent);
			}
			if (bAtHip && bFull) { Mat.FullSide = Side; Mat.FullTime = .75f; }
			continue;
		}

		// A successful drop transfers a reserved copy to its loop.
		bool bSuccess = false;
		if (!bNew && Mat.Over(Grip))
		{
			Mat.Drop(Loadout[Hand.Held].Size, &Grip);
			Loadout.Remove(Hand.Held);
			bSuccess = true;
		}
		else if (bAtHip)
		{
			bSuccess = bNew ? Loadout.Add(Hand.Supply, Side) != INDEX_NONE : Loadout.Move(Hand.Held, Side);
			if (!bSuccess) { Mat.FullSide = Side; Mat.FullTime = 1.2f; }
		}
		else if (!bNew) continue; // normal placement or automatic return
		if (bNew && (!bSuccess || Mat.Owned.IsEmpty()))
			Mat.Drop(Hand.Supply, Mat.Over(Grip) ? &Grip : nullptr);
		if (!bNew) Pieces[Hand.Held] = {};
		if (Copy.Mesh.IsValid()) Copy.Mesh->SetVisibility(false);
		Hand.Held = Hand.Supply = Hand.Near = INDEX_NONE;
		Hand.bWaitForRelease = Input[I].Trigger >= .26f;
		Hand.Pulse = bSuccess ? .45f : .14f;
		if (bSuccess) Sounds.Add({EGearSound::Clip, Grip});
	}

	Mat.Animate(Dt);
	for (int32 J = 0; J < Mat.Stock.Num(); ++J)
		Mat.Stock[J].Highlight(Hands[0].NearSupply == J || Hands[1].NearSupply == J
			? FLinearColor(.32f, .21f, .06f, .14f) : FLinearColor::Transparent);
	FString& Text = Mat.Status;
	Text.Reset();
	if (!bAtTable) return;
	if (Mat.FullTime > 0.f)
		Text = Mat.FullSide ? TEXT("Right loop full") : TEXT("Left loop full");
	else if (Hover != INDEX_NONE)
	{
		const FSize& Item = Catalogue()[Hover];
		Text = FString::Printf(TEXT("%s   %.1f mm"), Item.bCam ? TEXT("Cam") : TEXT("Nut"), 10. * Item.Width);
		if (Mat.Available.IsValidIndex(Hover)) Text += FString::Printf(TEXT("   x%d"), Mat.Available[Hover]);
	}
	else Text = FString::Printf(TEXT("Left  %d/%d      Right  %d/%d"), Loadout.Count(0), Loadout.LoopLimit, Loadout.Count(1), Loadout.LoopLimit);
}
}
