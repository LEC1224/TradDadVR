#pragma once

#include "ClimbBelay.h"
#include "ClimbBolts.h"
#include "RappelDevice.h"
#include "RopeMat.h"
#include "Templates/PimplPtr.h"

// A span runs from the tie-in or one basket to the next basket or belayer.
// Each sliding contact guides one straight link across the gripping hand.
struct FRopeSpan
{
	struct FParticle
	{
		FVector P;
		FVector Velocity;
	};
	TArray<FParticle> Nodes;
	TArray<int32, TInlineAllocator<2>> PalmLinks;
	double Rest = 0.;
	int32 EndClip = INDEX_NONE; // endpoint of an outgoing span, or the belayer
	double SettledTime = 0.; // A draped span with both ends stationary.

	void Simulate(TConstArrayView<FVector> Guides, double Length, const AClimbingCrag& Wall, double Dt,
		TConstArrayView<int32> Palms = {});
	double Nearest(const FVector& Point, double& Distance) const;
};

struct FClimbRope
{
	struct FHand
	{
		int32 Span = INDEX_NONE;
		double Along = 0.;
		FVector Grip = FVector::ZeroVector;
		double PullFrom = 0.;
		bool bLiftFromGround = false;
		bool bReverse = false;
		bool bNear = false;
		bool IsHolding() const { return Span != INDEX_NONE; }
	};

	FHand Hands[2];
	// Keep the ground end beside the selected start throughout the pitch.
	inline static const FVector BaseFeed{-110., 42., 0.};
	FVector GroundFeed = BaseFeed;
	Protection::FBelayStation Stations[ClimbLedges::MaxStations];
	ClimbBolts::FLine FixedGear;
	int32 Belay = INDEX_NONE; // current pitch's lower station, or the ground
	int32 FinishIndex = INDEX_NONE; // summit locker, separate from resumable pitch clips
	int32 RequiredFinish = INDEX_NONE; // a guided lead ends at its own station
	TArray<int32> Clips; // guides in rope order, including bumps but excluding free-sliding draws
	int32 AnchorClip = INDEX_NONE; // first seated draw along the rope from the knot
	float Confidence = 0.f; // how reassuring the lead and its immediate backup are
	TArray<FRopeSpan> Spans; // Lead clips feed J + 1. On top rope the master feeds span 1.
	double LeadLength = 0.;
	FVector Anchor = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	double SwingTime = 0.;
	bool bLoaded = false;
	bool bHanging = false;
	bool bRappelLanded = false;
	Protection::FModel Line, Knot, Tube;
	FRopeMat Mat;
	FRappelDevice Device;

	// Match the 10.6 mm strand and the repeat of the woven sheath on the mat.
	static constexpr double RopeRadius = .53;
	static constexpr double RepeatCm = 6.66;

	static FVector Tie(const FVector& Eye, const FQuat& Body = FQuat::Identity)
	{
		return Eye + Body.RotateVector(FVector(19., 0., -55.));
	}
	FVector LeadStart(const FVector& Eye, const FQuat& Body) const
	{
		return Device.bMounted ? Eye + Body.RotateVector(FRappelDevice::Mount().TransformPosition(FRappelDevice::Outlet))
			: Tie(Eye, Body);
	}
	static bool Accessible(const Protection::FQuickdraw& Draw, const AClimbingCrag& Wall);
	// Keep rack pieces, paired belays and running protection in separate
	// ranges. Recycling a visible bolt mesh must never renumber its clip.
	static int32 FixedDraw(int32 Ledge, int32 Side) { return Protection::FLoadout::Capacity + 2 * Ledge + Side; }
	static int32 BoltDraw(int32 Index) { return FixedDraw(ClimbLedges::MaxStations, 0) + Index; }
	bool OnBelayDraw() const { return Belay != INDEX_NONE && AnchorClip == FixedDraw(Belay, 0); }
	bool IsLifting() const { return bHanging && (Hands[0].bLiftFromGround || Hands[1].bLiftFromGround); }

	void Initialize(AActor* Owner, UMaterialInterface* Hardware, UMaterialInterface* Sheath, UMaterialInterface* BelaySurface);
	void Reset(bool bKeepPlaced);
	void Untie();
	bool StartTopRope(const AClimbingCrag& Wall, int32 Finish);
	bool IsTopRope() const { return Mode == EMode::TopRope; }
	bool IsUntied() const { return Mode == EMode::Untied; }
	// Invalidate anchors as soon as the crag changes, even without tracking.
	void UseStations(EClimbLevel Level);
	// Resume or complete a station. The ledge's detailed face must be loaded.
	bool StartPitch(const AClimbingCrag& Wall, int32 Ledge);
	void Unload();
	EClimbTransition Advance(FClimbMotion& Motion, const AClimbingCrag& Wall,
		const FClimbInput (&Input)[2], const FVector& Head, double Dt);
	void Read(const FClimbMotion& Motion, Protection::FRack& Rack, const FVector& Head, FClimbInput (&Input)[2],
		float RightStickY = 0.f);
	void Update(FClimbMotion& Motion, Protection::FRack& Rack, const AClimbingCrag& Wall,
		const FVector& Head, const FClimbInput (&Input)[2], float Dt);

private:
	enum class EMode { Lead, Untied, TopRope };
	EMode Mode = EMode::Lead;
	bool bReachedSummit = false;
	double SupportedZ = 0.; // Unstretched suspension height, in rig space.
	void AdvanceTopRope(FClimbMotion& Motion, const AClimbingCrag& Wall, const FVector& Head, double Dt);
	void RouteTopRope(const FVector& Lead, const AClimbingCrag& Wall, double Dt);
	// Advance runs before the rack update. Snapshot seated clips only,
	// and deliver any detachments to the rack before drawing this frame.
	struct FLoadPoint
	{
		int32 Clip;
		FVector Pin;
		double Chance;
	};
	TArray<FLoadPoint, TInlineAllocator<4>> LoadChain;
	TArray<int32, TInlineAllocator<2>> Ripped;
	bool bTested = false;
	bool TakeLoad();
	TOptional<FVector> RappelBend; // First support above the ATC, shared with the visible strand.
	TOptional<double> RappelReach; // Length beyond the vertical drop during assisted descent.
	TOptional<EClimbLevel> StationLevel;
	TWeakObjectPtr<AActor> StationOwner;
	TWeakObjectPtr<UMaterialInterface> StationMaterial;
	int32 Find(const FVector& Grip, double& Along) const;
	static TOptional<FVector> BelayBend(const FVector& From, const FVector& Basket, const FVector& Shelf);
	void Draw(const FTransform& Belt, const AClimbingCrag& Wall, Protection::FRack& Rack, float Dt);
	struct FDrawBuffers;
	TPimplPtr<FDrawBuffers> DrawBuffers;
};
