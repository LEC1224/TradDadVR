#include "RopeMat.h"

#include "ClimbRope.h"
#include "ClimbingCrag.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "VanMesh.h"

namespace
{
// The pin stays put. Turn the tarp about its near edge to clear the
// permanent racking stones and avoid hanging over the lip of a terrace.
FTransform LayOut(const AClimbingCrag& Wall, FVector Pin)
{
	Pin.Z = Wall.GroundHeight(Pin);
	// On narrow starts tuck the near edge beneath the end of the strand.
	for (double Back : {60., 54., 46., 38., 76.})
	for (double Offset : {0., 16., -16., 24., -24., 32., -32., 40., -40.})
	for (int32 I = 0; I < 36; ++I)
	{
		const double Yaw = ((I+1)/2)*10.*(I%2 ? 1. : -1.);
		const FQuat Turn = FRotator(0., Yaw, 0.).Quaternion();
		const FTransform Frame(Turn, Pin - Turn.RotateVector({Offset, -Back, 0.}));
		bool bClear = true;
		for (double Y : {54., -54., 0., -13., 13., -27., 27., -40., 40.})
		{
			for (double X : {-37., 37., 0., -24., 24., -12., 12.})
			{
				const FVector P = Frame.TransformPosition({X, Y, 0.});
				double Z;
				if (!Wall.WalkHeight(P, false, Z) || FMath::Abs(Z - Pin.Z) > 8. ||
					P.X > Wall.FaceDepth(P + FVector(0.,0.,12.)) - 4.)
				{
					bClear = false;
					break;
				}
			}
			if (!bClear) break;
		}
		if (bClear) return Frame;
	}
	return FTransform(Pin + FVector(0.,60.,0.));
}

// Sample the same ground triangles as the climber. Both the fabric and
// the bottom turns of rope follow the resulting small height field.
struct FTarpSurface
{
	double Height[9][7];

	FTarpSurface(const AClimbingCrag& Wall, const FTransform& Frame)
	{
		for (int32 J = 0; J <= 8; ++J)
		for (int32 I = 0; I <= 6; ++I)
		{
			const FVector P = Frame.TransformPosition({12.*I-36., 12.*J-48., 0.});
			Height[J][I] = Wall.GroundHeight(P) - P.Z;
		}
	}

	double Z(double X, double Y) const
	{
		const double U = FMath::Clamp(X/12.+3., 0., 6.), V = FMath::Clamp(Y/12.+4., 0., 8.);
		const int32 I = FMath::Min(5, int32(U)), J = FMath::Min(7, int32(V));
		const double Ground = FMath::BiLerp(Height[J][I], Height[J][I+1], Height[J+1][I], Height[J+1][I+1], U-I, V-J);
		const double Rim = FMath::SmoothStep(26.,36.,FMath::Abs(X)) + FMath::SmoothStep(37.,48.,FMath::Abs(Y));
		return Ground + .6 + .11*FMath::Sin(.37*X + .16*Y) + .09*FMath::Cos(.32*Y - .23*X)
			+ Rim*(.41 + .36*FMath::Sin(.49*X - .34*Y));
	}
};

// Lay one bight at a time onto the preceding ones. This is a local drawing
// aid, discarded after construction. It also supplies contact shading on
// the Frame, where the loose strands don't cast dynamic shadows.
struct FFlakes
{
	const FTarpSurface& Cloth;
	TArray<FVector> Path;
	TArray<float> Top;
	int32 StopperEnd = 0;
	static constexpr int32 Width = 84, Length = 112;
	static constexpr double Radius = FClimbRope::RopeRadius;

	explicit FFlakes(const FTarpSurface& InCloth) : Cloth(InCloth)
	{
		Top.Init(-100.f, Width*Length);
	}

	static int32 Cell(const FVector& P)
	{
		const int32 X = FMath::Clamp(FMath::RoundToInt32(P.X) + Width/2, 1, Width-2);
		const int32 Y = FMath::Clamp(FMath::RoundToInt32(P.Y) + Length/2, 1, Length-2);
		return X + Y*Width;
	}

	void Drape(int32 Start)
	{
		// Limit the slope on both sides of each crossing. A loose rope
		// bridges adjacent high spots instead of kinking between them.
		for (int32 I = Start; I < Path.Num(); ++I)
		{
			auto& P = Path[I];
			P.Z = FMath::Max(Cloth.Z(P.X,P.Y) + Radius, Top[Cell(P)] + 2.*Radius);
			P.Z = FMath::Max(P.Z, Path[I-1].Z - .52*FVector::Dist2D(P, Path[I-1]));
		}
		// Blend back into the previous turn if the new run crosses a high
		// spot immediately after a bend.
		const int32 Blend = FMath::Max(StopperEnd, Start-8);
		for (int32 I = Path.Num()-2; I >= Blend; --I)
			Path[I].Z = FMath::Max(Path[I].Z, Path[I+1].Z - .52*FVector::Dist2D(Path[I], Path[I+1]));
		for (int32 Pass = 0; Pass < 3; ++Pass)
		for (int32 I = Blend; I+1 < Path.Num(); ++I)
			Path[I].Z = .5*Path[I].Z + .25*(Path[I-1].Z + Path[I+1].Z);
		Cover(Blend);
	}

	void Cover(int32 Start)
	{
		for (int32 I = Start; I < Path.Num(); ++I)
		{
			const auto& P = Path[I];
			const int32 K = Cell(P);
			for (int32 Y = -1; Y <= 1; ++Y)
			for (int32 X = -1; X <= 1; ++X)
			{
				float& H = Top[K + X + Y*Width];
				H = FMath::Max(H, float(P.Z - .14*(X*X + Y*Y)));
			}
		}
	}

	void RunTo(FVector End, FVector In, FVector Out)
	{
		const FVector Start = Path.Last();
		const double Run = FVector::Dist2D(Start, End);
		const int32 Steps = FMath::Max(3, FMath::CeilToInt32(Run / 1.4));
		for (int32 J = 1; J <= Steps; ++J)
			Path.Add(FMath::CubicInterp(Start, In*Run, End, Out*Run, double(J)/Steps));
	}

	void LooseEnd()
	{
		// Keep the taped tail and its single eight clear of the folds.
		// Settle the whole knot as one shape to preserve its crossings.
		static const auto Eight = FRopeMat::Stopper();
		FVector Centre(-29., -4., 0.);
		for (const FVector& P : Eight)
			Centre.Z = FMath::Max(Centre.Z, Cloth.Z(Centre.X+P.X,Centre.Y+P.Y) + Radius - P.Z);
		const FVector Tip = Centre + Eight[0];
		for (int32 I = 0; I < 20; ++I)
		{
			const double T = I/20.;
			FVector P = FMath::CubicInterp(FVector(-26.,-34.,0.), FVector(-11.,24.,0.), Tip, FVector(8.,25.,0.), T);
			P.Z = FMath::Lerp(Cloth.Z(P.X,P.Y)+Radius, Tip.Z, FMath::SmoothStep(.70,1.,T));
			Path.Add(P);
		}
		for (const FVector& P : Eight) Path.Add(Centre + P);
		StopperEnd = Path.Num();
		Cover(0);
		const FVector End = Path.Last(), Out = (End - Path.Last(1)).GetSafeNormal()*8.;
		for (int32 I = 1; I <= 7; ++I)
		{
			const double T = I/7.;
			FVector P = FMath::CubicInterp(End, Out, FVector(-22.,7.,0.), FVector(8.,6.,0.), T);
			P.Z = FMath::Max(P.Z, Cloth.Z(P.X,P.Y)+Radius);
			Path.Add(P);
		}
		Cover(StopperEnd);
	}

	void Lay(double Cm, FVector Pin)
	{
		// Work up from the taped end using the same sequence for all
		// lengths. Removing a layer leaves each lower fold where it was.
		FRandomStream Random(473);
		LooseEnd();
		FVector Tangent(.8, .6, 0.);
		double Laid = 0.;
		for (int32 I = 1; I < Path.Num(); ++I) Laid += FVector::Distance(Path[I], Path[I-1]);
		double Side = 1.;
		// Finish on the far side so the top run feeds towards the climber.
		while (Cm > 0. && (Laid < Cm - 110. || Side > 0.))
		{
			const int32 First = Path.Num();
			const double Spread = FMath::Sqrt(Laid / 8000.);
			double Reach = 25. + 12.*Spread + Random.FRandRange(-7.f,5.f);
			if (Side < 0.) Reach = FMath::Min(Reach,-Pin.Y-4.);
			const double X = 4.5 + (12. + 6.*Spread)*Random.FRandRange(-1.f,1.f);
			const double WidthCm = Random.FRandRange(4.f,10.f);
			const double RX = WidthCm * (Random.FRand() < .5f ? -1. : 1.);
			const double RY = Random.FRandRange(5.f,12.f);
			const double Skew = Random.FRandRange(-4.f,4.f);
			const FVector Bend(X, Side*(Reach-RY), 0.);
			const FVector Across(RX, 0., 0.), Along(Skew, Side*RY, 0.);
			RunTo(Bend - Across, Tangent, Along.GetSafeNormal());
			for (int32 I = 1; I <= 12; ++I)
			{
				const double A = I*UE_DOUBLE_PI/12.;
				Path.Add(Bend - Across*FMath::Cos(A) + Along*FMath::Sin(A));
			}
			Tangent = -Along.GetSafeNormal();
			Drape(First);
			for (int32 I = First; I < Path.Num(); ++I) Laid += FVector::Distance(Path[I], Path[I-1]);
			Side = -Side;
		}
		const int32 First = Path.Num();
		RunTo(Pin, Tangent, FVector(.2,-1.,0.));
		Drape(First);
		for (int32 I = First; I < Path.Num(); ++I)
		{
			auto& P = Path[I];
			P.Z = FMath::Lerp(Pin.Z, P.Z, FMath::SmoothStep(Pin.Y, FMath::Max(-49.,Pin.Y+3.), P.Y));
		}
	}

	void DrawRope(UProceduralMeshComponent& Model) const
	{
		// Keep the tighter samples at the turns and over crossings.
		TArray<FVector> Rings;
		Rings.Add(Path[0]);
		for (int32 I = 1; I+1 < Path.Num(); ++I)
		{
			const FVector Mid = FMath::ClosestPointOnSegment(Path[I], Rings.Last(), Path[I+1]);
			if (I < StopperEnd || FVector::DistSquared(Mid, Path[I]) > .075*.075 || FVector::DistSquared(Rings.Last(),Path[I]) > 25.)
				Rings.Add(Path[I]);
		}
		Rings.Add(Path.Last());
		constexpr int32 Sides = 6;
		FClimbMesh Mesh(Rings.Num()*(Sides+1));
		Mesh.Tube(Rings, Radius, FLinearColor::White, Sides, FVector::UpVector, 0., FClimbRope::RepeatCm,
			FClimbMesh::ECaps::Both, true);
		for (int32 I = 0; I < Mesh.P.Num(); ++I)
		{
			const FVector& P = Mesh.P[I];
			const double Depth = FMath::Max(0., Top[Cell(P)] - P.Z);
			const double Light = (.71 + .29*Mesh.N[I].Z) / (1. + .49*Depth);
			const uint8 C = uint8(255.*Light);
			Mesh.Colors[I] = I < 2*(Sides+1) ? FColor(26,34,45) : FColor(C,C,C);
		}
		Mesh.Upload(Model);
	}

	void DrawCloth(UProceduralMeshComponent& Model) const
	{
		FVanMesh Mesh;
		const auto Canvas = Mesh.Fabric(0x356677), Binding = Mesh.Fabric(0x172d39);
		const auto Gold = Mesh.Fabric(0xf1ad52), Mint = Mesh.Fabric(0x7cc6b3);
		auto Point = [&](double U, double V)
		{
			const double X = U*(36. + .44*FMath::Cos(12.*V) - 4.*FMath::Pow(V,18.));
			const double Y = V*(48. + .61*FMath::Sin(9.*U) - 3.*FMath::Pow(U,14.));
			return FVector(X,Y,Cloth.Z(X,Y));
		};
		constexpr int32 NX = 40, NY = 54;
		Mesh.Sheet(NX, NY, Canvas, [&](double U, double V) { return Point(2.*U-1., 2.*V-1.); });
		for (int32 I = 0; I < Mesh.P.Num(); ++I)
		{
			const auto& P = Mesh.P[I];
			const int32 U = I%(NX+1), V = I/(NX+1);
			const int32 X = FMath::Min(U,NX-U), Y = FMath::Min(V,NY-V);
			const bool bTrim = X <= 2 || Y <= 2;
			const int32 K = Cell(P);
			double Shade = .97 + Mesh.N[I].X*.58;
			for (int32 D : {-Width, -1, 0, 1, Width})
				if (Top[K+D] > P.Z-.25) Shade -= .15;
			const auto Dye = bTrim ? Binding : FMath::Lerp(Binding,Canvas,FMath::SmoothStep(6.f,12.f,float(X+Y)));
			Mesh.Colors[I] = Mesh.Shade(Dye, FMath::Max(.16,Shade)).QuantizeRound();
		}
		for (double S : {-1.,1.})
		{
			for (bool bLong : {false,true})
			{
				const int32 Count = bLong ? NY : NX;
				TArray<FVector> Hem, Stitch;
				for (int32 I = 0; I <= Count; ++I)
				{
					const double T = 2.*I/Count - 1.;
					Hem.Add(bLong ? Point(S,T) : Point(T,S));
					Stitch.Add((bLong ? Point(.953*S,T) : Point(T,.965*S)) + FVector(0.,0.,.08));
				}
				Mesh.Tube(Hem,.42,Binding,6);
				Mesh.Tube(Stitch,.115,Mint,5);
			}
			// Pairs of differently coloured webbing loops mark the two ends.
			for (double Sign : {-1.,1.})
			{
				// Sew both ends flat before lifting the handle off the hem.
				auto Foot = [&](double U, double V) { return Point(Sign*U,S*V) + FVector(0.,0.,.19); };
				TArray<FVector> Loop;
				Loop.Add(Foot(.845,.785));
				Loop.Add(Foot(.845,.82));
				for (int32 I = 0; I <= 16; ++I)
				{
					const double T = I*UE_DOUBLE_PI/16., Rise = FMath::Sin(T);
					Loop.Add(Foot(.73+.115*FMath::Cos(T),.85+.15*Rise) + FVector(0.,S*5.*Rise,1.6*Rise));
				}
				Loop.Add(Foot(.615,.82));
				Loop.Add(Foot(.615,.785));
				Mesh.Tube(Loop,.14,S > 0. ? Gold : Mint,6,FVector::ForwardVector,1.08);
				for (double U : {.615,.845})
				for (double V : {.80,.83})
				{
					const FVector P = Foot(U,V) + FVector(0.,0.,.13);
					Mesh.Rod(P-FVector(.94,0.,0.), P+FVector(.94,0.,0.), .083, Binding, 5);
				}
			}
		}
		for (const FVector& P : Mesh.P) Mesh.UV.Emplace(P.X/14., P.Y/14.);
		Mesh.Upload(Model);
	}
};

int32 Stages(int32 Metres)
{
	return 5 + FMath::RoundToInt32((Metres - 20)/12.);
}
}

void FRopeMat::Initialize(AActor* Owner, UMaterialInterface* Canvas, UMaterialInterface* Sheath)
{
	Cloth.Initialize(Owner, Canvas);
	Flakes.Initialize(Owner, Sheath);
	Cloth.Mesh->SetVisibility(false);
	Flakes.Mesh->SetVisibility(false);
}

void FRopeMat::Hide()
{
	if (Stage == INDEX_NONE) return;
	Cloth.Mesh->SetVisibility(false);
	Flakes.Mesh->SetVisibility(false);
	Stage = INDEX_NONE;
}

void FRopeMat::Update(const AClimbingCrag& Wall, const FVector& Pin, double PaidCm)
{
	if (!Cloth.Mesh.IsValid()) return;
	const int32 Count = Stages(Metres);
	const double Step = 100.*Metres / Count;
	const double Left = 100.*Metres - PaidCm;
	const int32 Next = FMath::Clamp(FMath::CeilToInt32(Left / Step), 0, Count);
	const bool bMove = Stage == INDEX_NONE || !Feed.Equals(Pin);
	// Allow a little slack on the way back in. Swaying across a boundary
	// mustn't make a whole layer repeatedly appear and disappear.
	if (!bMove && Metres == LaidMetres && (Next == Stage || (Next > Stage && Left < Stage*Step + 25.))) return;
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_RopeMat);
	if (bMove)
	{
		const auto Frame = LayOut(Wall, Pin);
		Cloth.Mesh->SetWorldTransform(Frame);
		Flakes.Mesh->SetWorldTransform(Frame);
		Feed = Pin;
	}
	const auto Frame = Cloth.Mesh->GetComponentTransform();
	const FTarpSurface Canvas(Wall, Frame);
	FFlakes Pile(Canvas);
	FVector End = Frame.InverseTransformPosition(Pin) + FVector(-.8, 4., .1);
	if (End.Y > -49.) End.Z = Canvas.Z(End.X,End.Y) + FClimbRope::RopeRadius;
	Pile.Lay(Next*Step, End);
	Tip = Frame.TransformPosition(End);
	Pile.DrawRope(*Flakes.Mesh.Get());
	Pile.DrawCloth(*Cloth.Mesh.Get());
	Cloth.Mesh->SetVisibility(true);
	Flakes.Mesh->SetVisibility(true);
	LaidMetres = Metres;
	Stage = Next;
}

void FRopeMat::Join(TArray<FVector>& Strand) const
{
	if (Stage == INDEX_NONE) return;
	// Round the bend into the first flake without moving the simulated
	// end or constraining a hand lifting the last link off the floor.
	const FVector From = Feed + (Strand.Last(1) - Feed).GetClampedToMaxSize(4.);
	const FVector Bend(Feed.X, Feed.Y, Tip.Z);
	Strand.Last() = From;
	for (int32 I = 1; I <= 5; ++I)
	{
		const double T = I / 5.;
		Strand.Add(FMath::Lerp(FMath::Lerp(From, Bend, T), FMath::Lerp(Bend, Tip, T), T));
	}
}
