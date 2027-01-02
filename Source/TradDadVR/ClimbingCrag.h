#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ClimbingHand.h"
#include "CragWalk.h"
#include "ClimbingCrag.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FElCapStream;
struct FCrossJoint;
using FCrossStorage = TSharedPtr<const TArray<FCrossJoint>>;

enum class EClimbRest : uint8 { None, Shelf, Corner, Brace };

struct FClimbContact
{
	static constexpr float HandWidthCm = 3.4f;
	static constexpr float FistWidthCm = 6.f;
	FVector Point = FVector::ZeroVector;
	float Width = 0.f;
	bool bThumbDown = false;
	bool bLoaded = false;
	bool bFullCrimp = false;
	bool bMatching = false;
	bool bFingerPocket = false;
	bool bOffRoute = false;
	bool bTwistOnly = false;
	float FingerTwist = 0.f;
	float FingerLock = 0.f;
	float KnuckleLiftDegrees = 0.f;
	float NeckSupport = 1.f;
	float Quality = 0.f;
	float DepthCm = 0.f;
	float ThenarDepth = 0.f;
	int32 FingerCount = 0;
	float FingerDepth[4] = {};
	FVector Pads[4] = {};
	// On an edge, the exposed lip can differ in slope and depth at each finger.
	FVector3f PadToLip[4] = {};
	FVector Normal = FVector::ZeroVector;
	FVector Tangent = FVector::ZeroVector;
	FVector WristAxis = FVector::ZeroVector;
	// A held jam can outlive a streamed tile during a tracking reset.
	// Retain the immutable joint curves, never the mesh or its component.
	FCrossStorage CrossOwner;
	const FClimbCrack* Cross = nullptr;

	bool IsCrimp(EClimbGrip Grip) const
	{
		// Shallow upward-facing edges, including the lower lip of a horizontal.
		return Grip == EClimbGrip::Ledge && !bFingerPocket && DepthCm > 0.f && DepthCm <= 2.7f;
	}

	void TransformJam(const FTransform& Frame)
	{
		Point = Frame.TransformPosition(Point);
		WristAxis = Frame.TransformVectorNoScale(WristAxis);
		for (int32 I = 0; I < 4; ++I)
			if (FingerDepth[I] > 0.f) Pads[I] = Frame.TransformPosition(Pads[I]);
	}

	float SloperQuality(const FQuat& Orientation) const;
};

struct FPlantedEdge
{
	const FTransform& Palm;
	const FClimbContact& Contact;
};

// Bounds of one vertical strip of quads, subdivided at potential joint heights.
struct FClimbStrip
{
	int32 Column;
	FBox Bounds{ForceInit};
	TArray<FBox> Beds;
};

// Keep face traversal in column order. A wrist-sized query reaches only a
// few neighboring groups, even where an overhang folds across columns.
struct FClimbStripGroup
{
	static constexpr int32 Capacity = 16;
	FBox Bounds{ForceInit};
	TArray<FClimbStrip, TInlineAllocator<Capacity>> Strips;
};

struct FCrossJoint
{
	FBox Bounds{ForceInit};
	TArray<FClimbCrack::FStation> Stations;
	FClimbCrack Crack{};
	// A measured upright pair has its own origin. Keep the transform
	// stable while the array grows or a tile is retained by a hanging hand.
	TSharedPtr<FTransform> LocalFrame;
};

// Independently triangulated pieces of the cliff. A part stores no grip
// type or partner. The same index ranges supply hands, gear and clearance.
struct FStonePart
{
	FBox Bounds{ForceInit};
	int32 First = 0, End = 0;
};

// The same small patch supplies the visible rock, pad contacts and rope
// clearance. Indices always refer to this band's fine vertex buffer.
struct FClimbChip
{
	static constexpr int32 Width = 4;
	static constexpr int32 Rows = 3;
	FBox Bounds{ForceInit};
	int32 Start = 0;
	int32 FirstIndex = 0;
};

// Each band has independent render bounds. Contacts always use section 0
// (fine) even when only the distant section is visible.
struct FClimbBand
{
	UProceduralMeshComponent* Tile = nullptr;
	const FProcMeshSection& Surface() const;
	bool IsNear(double EyeZ) const { return EyeZ >= Bounds.Min.Z - 250. && EyeZ <= Bounds.Max.Z + 250.; }
	FBox Bounds{ForceInit};
	TArray<FClimbStripGroup> Face;
	TArray<FClimbChip> Chips;
	TArray<FStonePart> Parts;
	TSharedRef<TArray<FCrossJoint>> Splits = MakeShared<TArray<FCrossJoint>>();
	int32 Rows = 0;
	int32 LipStride = 0;
	double Bottom = 0., Top = 0.;
};

// Game-thread cache of the outer skin of the fine mesh. Each centimetre
// stores the nearest X touched by the rock within a rope radius of the cell.
struct FRockFrontTile
{
	static constexpr int32 Shift = 4;
	static constexpr int32 Size = 1 << Shift;
	static constexpr int32 Mask = Size - 1;
	FIntPoint Key{MAX_int32, MAX_int32};
	float Front[Size][Size];
	float Nearest;

	void AddTriangle(const FVector& A, const FVector& B, const FVector& C);
};

struct FRouteStart
{
	int32 Index;
	FVector Feet;
	FTransform Mat;
	FVector Feed;
};

/** The climber faces +X and the base is at the origin. Distances are in cm. */
UCLASS()
class TRADDADVR_API AClimbingCrag : public AActor
{
	GENERATED_BODY()

public:
	AClimbingCrag();

	void Build(UMaterialInterface* Material, UMaterialInterface* TerrainMaterial);
	void SetClimbLevel(EClimbLevel NewLevel);
	TConstArrayView<FRouteStart> RouteStarts() const { return Starts; }
	EClimbLevel GetClimbLevel() const { return ClimbLevel; }
	EClimbGrip FindFaceGrip(const FTransform& Palm, bool bLeft, FClimbContact& Out) const;
	EClimbGrip SeatFaceGrip(FTransform& Palm, bool bLeft, FClimbContact& Out,
		const FPlantedEdge* Occupied = nullptr) const;
	bool FindSloper(const FVector& Palm, FClimbContact& Out, bool bTrace = false) const;
	EClimbRest FootSupport(const FVector& Feet, bool bBraced = false) const;
	FVector RimAt(double Y) const;
	static double Skyline(double Y, EClimbLevel Level);
	FVector StandingBase(int32 Index) const;
	TConstArrayView<FVector> FinishClips() const { return SummitGates; }
	double LedgeOverhang(const FVector& Landing, const FVector& Position) const;
	void UpdateDetail(double EyeZ);
	double FaceDepth(const FVector& Position) const;
	bool FlakeGap(const FVector& Position, FVector2D& Gap) const;
	FVector IntoFace(const FVector& Position) const;
	bool IsSteepOverhang(const FClimbContact& Entry) const;
	bool CeilingAt(const FVector& Position, FVector& Into, FPlane& Surface) const;
	double RockFront(const FVector& Point) const;
	// Return how far an unpinned line must move outward, and where it hits.
	double RopeIntrusion(const FVector& A, const FVector& B, double& Along) const;
	double GroundHeight(const FVector& Position) const;
	bool HasSightLine(const FVector& Eye, const FVector& Target) const;
	double EdgeOverhang(const FVector& Feet, bool bSummit) const;
	bool WalkHeight(const FVector& Feet, bool bSummit, double& Z) const;
	FVector CrackPoint(float Z) const;
	const FClimbCrack* CrossCrack(const FVector& Position, FCrossStorage* Owner = nullptr) const;
	const FClimbCrack& CrackAt(const FVector& Position) const;

private:
	EClimbLevel ClimbLevel = EClimbLevel::Hallinden;
	void BuildLevel(bool bKeepLandscape);
	void BuildChalk();
	void BuildStarts(UMaterialInterface* Material);
	TArray<FRouteStart> Starts;
	void BuildFinishes(UMaterialInterface* Material);
	TArray<FVector> SummitGates;
	TArray<FSphere> SummitTrees;
	void VisitStone(const FBox& Box, TFunctionRef<void(const FVector&, const FVector&, const FVector&)> Triangle) const;
	FVector RimAt(double Y, int32 BandIndex) const;
	EClimbGrip ProbeFace(const FTransform& Palm, bool bLeft, FClimbContact& Out, bool bAllowSloper,
		const FPlantedEdge* Occupied = nullptr) const;
	bool FindPalmSupport(const FTransform& Palm, FClimbContact& Out) const;
	TArray<FClimbBand> Bands;
	mutable TArray<FRockFrontTile> RockTiles;
	const FRockFrontTile& FrontTile(int32 Y, int32 Z) const;
	FCragWalk WalkMap;
	TSharedPtr<FElCapStream> Stream;
	void BuildElCap(UMaterialInterface* TerrainMaterial);
	void StreamElCap(double EyeZ);
	TConstArrayView<int32> ElCapApproachTriangles(const FVector& Local) const;
	void AddDistantTriangles(FRockFrontTile& Tile, const FBox& Search) const;
	bool DistantBlocksSight(const FVector& Eye, const FVector& Target) const;
	void SetAtmosphere(bool bYosemite);
	friend class FElCapRockTest;
	friend class FElCapApproachTest;
	friend class FHallerValleyTest;
	friend class FElCapAscentTest;
	friend class FClimbSloperTest;
	friend class FRockSurvey;
	friend class FClimbOffRouteTest;
	friend class FClimbBirchTravel;
	friend class FClimbFormationTest;
	friend class FClimbGeometryBenchmark;
	friend class FRouteStartTest;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Chalk;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> SummitHardware;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> LocalGranite;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Terrain;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> HallindenGranite;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> HallerGranite;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ElCapGranite;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Wingate;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Tiles;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> PitchFaces;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Rock;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Landscape;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Foliage;
};
