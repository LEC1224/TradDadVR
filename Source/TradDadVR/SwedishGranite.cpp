#include "SwedishGranite.h"

#include "CragScatter.h"
#include "ClimbRoutes.h"
#include "Hallinden.h"
#include "Haller.h"

namespace SwedishGranite
{
using namespace Crag;

// Taper individual beds into different facets along strike. Leave a
// nearly planar rock lip rather than rolling every edge the same way.
void Bevel(const FColumn& C, const FJoint& Lower, const FJoint& Upper,
	int32 Step, float& Z, float& Projection, float& Recess)
{
	if (Step < 1 || Step > 3 || Lower.Shelf <= .25f || Lower.Shelf > 18.f ||
		FMath::Abs(C.Offset) <= MouthColumn || Upper.Z - Lower.Z < 6.f) return;
	const float Y = C.Y;
	const float Grain = Noise(.023f * Y, .018f * Lower.Z);
	const float Break = Noise(.009f * Y + .031f * Lower.Z, .057f * Y);
	const float Amount = FMath::SmoothStep(.25f, 2.7f, Lower.Shelf);
	const float Ease = Amount * (1.f - Lower.Split);
	const float Fraction = Step == 1 ? .13f + .06f * Grain : Step == 2 ? .54f + .15f * Break : 1.f;
	const float Back = Step == 1 ? .2f : Step == 2 ? .62f : 1.f;
	const float Dip = C.Crack->Profile == FClimbCrack::EProfile::Mixed && Lower.Z > 1000.f ?
		-.081f + .093f * Grain + .09f * Break : .38f * Grain + .23f * Break;
	const float Ramp = FMath::Clamp(Lower.Shelf * Dip, -1.35f, 2.2f);
	const float Rise = (Step == 1 ? .29f : .41f) + .25f * Break + Ramp * Fraction;
	Z = FMath::Lerp(Z, Lower.Z + Rise, Ease);
	Projection += Ease * (Back - Fraction) * Lower.Shelf;
	Recess += Ease * Fraction * .15f;
}

// New facets inherit the mineral mask under them. Each perimeter dives
// into the original sheet, and broad faces share their interior vertices.
struct FPatch
{
	FSurface& Mesh;
	FClimbBand& Band;
	FStonePart Part;

	FPatch(FSurface& InMesh, FClimbBand& InBand) : Mesh(InMesh), Band(InBand)
	{
		Part.First = Mesh.Section.ProcIndexBuffer.Num();
	}
	void Vertex(FVector P, FLinearColor Color)
	{
		auto& V = Mesh.Section.ProcVertexBuffer.AddDefaulted_GetRef();
		V.Position = P;
		V.Normal = FVector::ZeroVector;
		V.Color = Color.QuantizeRound();
		Part.Bounds += P;
	}
	void Finish()
	{
		Part.End = Mesh.Section.ProcIndexBuffer.Num();
		Mesh.Section.SectionLocalBox += Part.Bounds;
		Band.Bounds += Part.Bounds;
		Band.Parts.Add(Part);
	}
};

// Two separate angular blocks, one exposed corner passing behind its
// neighbour. Nothing here creates a slot for either the hand or the rack.
static bool Pair(FSurface& Mesh, FClimbBand& Band, FVector2D Site, float Lean, float Extent, float Stand,
	float Gap, bool bAcross)
{
	const FVector2D Run = bAcross ? FVector2D(1., Lean) : FVector2D(Lean, 1.);
	const FVector2D Across = bAcross ? FVector2D(0., -1.) : FVector2D(1., 0.);
	constexpr int32 Rows = 10, Cols = 6;
	constexpr double V[] = {-1., -.81, -.56, -.34, -.21, 0., .21, .35, .63, .82, 1.};
	struct FEdge { FVector2D At; double Inner, Front, Half; };
	FEdge Edge[Rows+1];
	const bool bSmall = Extent < 22.f;
	double Lowest = UE_DOUBLE_BIG_NUMBER;
	for (int32 J = 0; J <= Rows; ++J)
	{
		const double T = V[J];
		const double Corner = bSmall ? .3 * T : FMath::Max(0., T - .33) * 17. - FMath::Max(0., -.32 - T) * 9.;
		const FVector2D At = Site + Run * (T * Extent) + Across * Corner;
		const double Aperture = bSmall ? .06 + Gap * (1. - FMath::SmoothStep(.21, .34, FMath::Abs(T))) :
			Gap * (1. + .085 * T + .34 * FMath::Max(0., -T - .41)) * (1. - .94 * FMath::SmoothStep(.63, .98, FMath::Abs(T)));
		double X = UE_DOUBLE_BIG_NUMBER;
		for (double Side : {-1., 0., 1.})
		{
			FBedHit Bed;
			if (!ProjectBed(Mesh, Band, At + Across * (.5 * Side * Aperture), Bed)) return false;
			X = FMath::Min(X, Bed.X);
		}
		Edge[J] = {At, X, X, .5 * Aperture};
		if (FMath::Abs(T) <= .35) Lowest = FMath::Min(Lowest, X);
	}
	for (int32 J = 0; J <= Rows; ++J)
	{
		const double T = FMath::Abs(V[J]);
		const double Fade = FMath::SmoothStep(.35, .82, T);
		FEdge& E = Edge[J];
		E.Front = FMath::Lerp(Lowest, E.Inner, Fade) - Stand * (1. - FMath::SmoothStep(.44, 1., T)) + 2. * Fade;
	}
	FVector P[2][Rows+1][Cols+1];
	FLinearColor Color[2][Rows+1][Cols+1];
	for (int32 I : {0, 1})
	for (int32 J = 0; J <= Rows; ++J)
	{
		const float Side = I ? 1.f : -1.f;
		const FEdge& E = Edge[J];
		const double T = V[J];
		const double SpanCm = (bSmall ? 14. : .78 * Extent) * (I ? .87 : 1.15) *
			FMath::Clamp(1.04 - FMath::Abs(.69 * T + .19 * Side), .29, 1.);
		const double Beak = E.Front + Side * (.055 * Stand + .98 * T);
		const double Ridge = bAcross ? .39 : (I ? .38 + .29 * T : .54 - .19 * T);
		const double Distances[] = {.077, 0., 0., .052, Ridge, .82, 1.};
		for (int32 K = 0; K <= Cols; ++K)
		{
			const double L = Distances[K];
			const FVector2D At = E.At + Across * (Side * (E.Half + L * SpanCm))
				+ Run * (.28 * L * SpanCm * Side * (1. - FMath::Abs(T)));
			FBedHit Bed;
			if (!ProjectBed(Mesh, Band, At, Bed) || FMath::Abs(Bed.X - E.Inner) > Stand * 2.2 + 5.) return false;
			// Turn each bank back into the sheet. Ending a straight face
			// behind the sheet would put the bed across the insertion path.
			const double Back = FMath::Lerp(Lowest, E.Inner, FMath::SmoothStep(.35, .82, FMath::Abs(T)));
			const double Dip = bAcross ? .09 : .06 + .24 * Side * T;
			const double Exposed = K == 0 ? Bed.X + 2. : K == 1 ? Back - (bSmall ? 1.6 : 3.) :
				K == 2 ? Beak : K == 3 ? Beak - .84 : K == 4 ? Beak + Dip * Stand :
				K == 5 ? .58 * Bed.X + .42 * Beak : Bed.X + 3.;
			const double X = J == 0 || J == Rows ? Bed.X + 2. : Exposed;
			P[I][J][K] = FVector(X, At.X, At.Y);
			Color[I][J][K] = Bed.Color * (K <= 1 ? .23f : K == 2 ? .68f : K == 3 ? 1.09f : K == 6 ? .68f : .97f);
		}
	}
	for (int32 I : {0, 1})
	{
		FPatch Patch(Mesh, Band);
		// Share the edge in space but let the broken outer facets catch
		// light independently of the shadowed bank, even on a short plate.
		for (int32 Start : {0, 2, 4})
			Mesh.Grid(2, Rows, [&](int32 K, int32 J)
			{
				Patch.Vertex(P[I][J][Start+K], Color[I][J][Start+K]);
			}, I == 0);
		Patch.Finish();
	}
	return true;
}

// Sloping pieces weather down at a different rate along each bank.
// Keep the intersection of planes sharp. The crown can taper to a
// few millimetres on one side while admitting a whole hand on the other.
static bool Spall(FSurface& Mesh, FClimbBand& Band, FVector2D Site, float Half,
	float Rise, float Proud, float Dip, float Rake, FRandomStream& Random)
{
	const float Skew = Random.FRandRange(-.45f, .45f);
	const float Lean = Random.FRandRange(-.54f, .54f);
	const float Tip = Random.FRandRange(-.9f, .9f);
	const float Cant = Random.FRandRange(-.26f, .26f);
	const FVector2D Along(FMath::Cos(Dip), FMath::Sin(Dip));
	const FVector2D Away(-Along.Y, Along.X);
	constexpr int32 Rows = 5, Cols = 6;
	const float U[] = {-1.f,-.72f,-.41f,-.07f,.32f,.67f,1.f};
	FVector P[Rows+1][Cols+1];
	FLinearColor Color[Rows+1][Cols+1];
	FBedHit Root;
	if (!ProjectBed(Mesh, Band, Site, Root)) return false;
	for (int32 I = 0; I <= Cols; ++I)
	{
		const float T = U[I];
		const float D = FMath::Abs(T);
		const float Weight = FMath::Clamp(1.f + Skew * T - .4f * FMath::Max(0.f, D - .4f), .37f, 1.3f);
		const float Width = Proud * Weight;
		const float Break = (FMath::Max(0.f, D - .54f) * (-.26f + .27f * T * Tip) +
			.24f * Cant * T + .025f * Random.FRandRange(-1.f,1.f)) * Half;
		const float Drop = Rise * (.91f + .17f * T * Tip - .28f * D);
		const float Slope = (Rake + Cant * T) * Width;
		const float Tail = FMath::Max(2.f, .26f * Drop);
		const float V[] = {-Drop, -.62f * Drop, -.21f * Drop, 0.f, .34f + Slope, .34f + Slope + Tail};
		const float Depth[] = {-2.4f, .34f * Width, (.76f + .21f * T) * Width, Width, .08f * Width, -1.8f};
		FBedHit Lip;
		if (!ProjectBed(Mesh, Band, Site + Along * (T * Half) + Away * Break, Lip)
			|| FMath::Abs(Lip.X - Root.X) > .67 * Half + 3.) return false;
		for (int32 J = 0; J <= Rows; ++J)
		{
			const bool Rim = !I || I == Cols || !J || J == Rows;
			const float AlongCm = T * Half + V[J] * Lean * (1.f - .39f * D);
			const FVector2D At = Site + Along * AlongCm + Away * (V[J] + Break);
			FBedHit Bed;
			if (!ProjectBed(Mesh, Band, At, Bed) || FMath::Abs(Bed.X - Lip.X) > 4. + Width + .6 * FMath::Abs(V[J])) return false;
			const float DepthHere = Rim ? -1.9f : Depth[J];
			const double Base = Rim || J < 2 ? Bed.X : J == 2 ? .64 * Lip.X + .36 * Bed.X : Lip.X;
			const double X = Base - DepthHere;
			P[J][I] = FVector(X, At.X, At.Y);
			Color[J][I] = Bed.Color * (Rim ? .87f : J == 3 ? 1.06f : J == 4 ? .8f : .97f);
		}
	}
	// A facet that doubled back across the preceding cut would be a
	// razor instead of a solid. Drop this site before emitting vertices.
	FVector Above[Cols];
	for (int32 J = 0; J < Rows; ++J)
	{
		FVector Left = FVector::ZeroVector;
		for (int32 I = 0; I < Cols; ++I)
		{
			const FVector A = P[J][I], AC = P[J+1][I+1] - A;
			const FVector Low = (AC ^ (P[J][I+1] - A)).GetSafeNormal();
			const FVector High = ((P[J+1][I] - A) ^ AC).GetSafeNormal();
			if ((Low | High) < -.78 || (High | Left) < -.78 || (J && (Low | Above[I]) < -.78)) return false;
			Above[I] = High;
			Left = Low;
		}
	}
	FPatch Patch(Mesh, Band);
	Mesh.Grid(Cols, Rows, [&](int32 I, int32 J) { Patch.Vertex(P[J][I], Color[J][I]); });
	Patch.Finish();
	return true;
}

void Outcrops(FSurface& Mesh, FClimbBand& Band, EClimbLevel Level)
{
	using L = EClimbLevel;
	const bool bBirch = CragOf(Level) == L::BirchSlab;
	const bool bGothenburg = Level == L::Greggered;
	if (!bBirch && !bGothenburg && Level != L::Hallinden && Level != L::Haller && Level != L::RavensEdge) return;
	if (bBirch)
	{
		// Irregular detached plates on either side of the practice lines.
		Pair(Mesh, Band, {-417., 184.}, .24f, 68.f, 24.f, 4.18f, false);
		Pair(Mesh, Band, {144., 212.}, -.11f, 16.f, 8.f, 3.55f, true);
	}
	if (Level == L::Hallinden && Band.Bounds.Min.Z < 110.)
	{
		// In the low shoulder a displaced corner catches on the oblique
		// edge of the next plate. Keep a narrow opening at the overlap.
		Pair(Mesh, Band, {288., 119.}, .18f, 43.f, 14.f, 3.12f, true);
	}
	if (bGothenburg)
	{
		// The upright nut seams step sideways where they run under a
		// slab. Continue those scars out across the panel with separate
		// pieces. Their interior planes can be reached from the side.
		Pair(Mesh, Band, {-1034., 362.}, .23f, 49.f, 22.f, 3.67f, true);
		Pair(Mesh, Band, {-481., 672.}, -.35f, 54.f, 27.f, 4.15f, true);
		Pair(Mesh, Band, {-148., 375.}, .22f, 62.f, 25.f, 2.92f, false);
		Pair(Mesh, Band, {116., 643.}, .32f, 66.f, 28.f, 4.52f, true);
		Pair(Mesh, Band, {21., 1012.}, -.48f, 45.f, 17.f, 2.43f, true);
		Pair(Mesh, Band, {497., 546.}, -.24f, 48.f, 24.f, 3.92f, false);
		Pair(Mesh, Band, {1136., 719.}, .15f, 69.f, 29.f, 4.28f, true);
	}
	for (const auto& Line : ClimbRoutes::For(Level))
	{
		if (Line.Level != Level) continue;
		// Online builds the lower flakes in its folded sheet. Keep
		// scattered knobs off the slab and the upper offwidth.
		if (Level == L::Haller && Line.Seam == Haller::Offline) continue;
		const auto& Seam = Line.Crack();
		// Group weathering in staggered runs. Seed each line locally,
		// avoiding any dependence on band loading or selected route.
		FRandomStream Random(718 * int32(Line.Id) + 61429);
		const bool bTeaching = Level == L::BirchTutorial;
		const bool bHardFin = Level == L::Haller && (Line.Seam == Haller::Minaret || Line.Seam == Haller::Ratt);
		float Side = Line.Id & 1 ? 1.f : -1.f;
		for (float H = 104.f; H < Line.Height() - 42.f;)
		{
			const float Z = Seam.BaseZ + H;
			const float Step = bGothenburg ? 32.f : bBirch ? 39.f : Level == L::RavensEdge ? 65.f : 83.f;
			H += Step * Random.FRandRange(.59f, 1.44f);
			if (Random.FRand() < .72f) Side *= -1.f;
			const float Offset = Random.FRandRange(bTeaching ? 61.f : 37.f, bHardFin ? 88.f : 97.f);
			FRandomStream Cut(Random.GetUnsignedInt());
			if (Z < Band.Bounds.Min.Z + 30. || Z > Band.Bounds.Max.Z - 23.) continue;
			if (Level == L::Haller && Line.Seam == Haller::Tor && Span(Z, 1330, 1660, 50)) continue;
			if (Level == L::Hallinden && (Line.Seam == 5 || Line.Seam == 6) &&
				Span(Z - Seam.BaseZ, Hallinden::CruxBottom, Hallinden::CruxTop, 60.f)) continue;
			if (Line.HasMiddleBelay() && FMath::Abs(Line.MiddleHeight() - Z) < 112.) continue;
			if (bBirch && Line.Seam == 2 && Z > 229.f && Z < 353.f && Offset < 75.f) continue;
			if (bBirch && Z < 372.f && Line.Seam == 4 && Side > 0.f) continue;
			if (bBirch && Z < 202.f && Offset < 70.f) continue;
			if (!bBirch && Z < 213.f && Offset < 75.f) continue;
			const float Angle = Cut.FRandRange(-.52f, .52f) + (Cut.FRand() > .83 ? .92f * Side : 0.f);
			const float Half = Cut.FRandRange(bGothenburg ? 11.f : 15.f, bGothenburg ? 20.f : 31.f);
			const float Tail = Cut.FRandRange(.55f, 1.45f) * Half;
			const float Lift = Cut.FRand();
			const float Stand = Lift < .28f ? Cut.FRandRange(2.4f, 4.1f) : Cut.FRandRange(5.4f, bHardFin ? 6.2f : 11.f);
			const float Rake = Lift > .72f ? Cut.FRandRange(1.05f, 1.85f) : Cut.FRandRange(-.1f, .33f);
			const float Y = Seam.Point(Z).Y + Side * Offset;
			if (bBirch && ((FMath::Abs(Y + 417.f) < 93.f && Z < 277.) ||
				(FMath::Abs(Y - 144.f) < 50.f && Z < 256.))) continue;
			auto NearLip = [&](double At, float Radius)
			{
				for (const auto& Slot : FClimbCrack::All(Level))
					if (Slot.IsOpen(At) && FMath::Abs(Slot.Point(At).Y - Y) < Radius + 15.) return true;
				return false;
			};
			if (!NearLip(Z, Half) && !NearLip(Z + .45 * Tail, Half) && !NearLip(Z - Tail, Half)
				&& Spall(Mesh, Band, FVector2D(Y,Z), Half, Tail, Stand, Angle, Rake, Cut)) continue;
			// A broad plate won't span a steep corner. Try the shorter
			// remnant of its leading edge, keeping all the open banks clear.
			if (Level != L::BirchSlab && !bGothenburg) continue;
			const float Tip = FMath::Clamp(.57f * Half, 10.f, 16.f);
			if (NearLip(Z, Tip) || NearLip(Z + Tip, Tip) || NearLip(Z - Tip, Tip)) continue;
			Spall(Mesh, Band, FVector2D(Y,Z), Tip, .78f * Tip, FMath::Min(Stand, .51f * Tip), Angle, Rake, Cut);
		}
	}
}
}
