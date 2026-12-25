#pragma once

#include "ProtectionRack.h"
#include "RappelDevice.h"

// A span runs from the tie-in or one basket to the next basket or belayer.
// Sliding contacts divide it into as many as three independently fed lengths.
struct FRopeSpan
{
	struct FParticle
	{
		FVector P;
		FVector Velocity;
	};
	TArray<FParticle> Nodes;
	double Rest = 0.;
	double Start = 0.;

	void Simulate(TConstArrayView<FVector> Guides, double Length, const AClimbingCrag& Wall, double Dt);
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
		bool bNear = false;
		bool IsHolding() const { return Span != INDEX_NONE; }
	};

	FHand Hands[2];
	TArray<int32> Clips; // highest first, independent of placement grades
	TArray<FRopeSpan> Spans; // 0 is the lead. Piece J feeds span J + 1.
	double LeadLength = 0.;
	FVector Anchor = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	bool bLoaded = false;
	bool bHanging = false;
	Protection::FModel Line, Knot, Tube;
	FRappelDevice Device;
	bool HasGrip(int32 I) const { return Hands[I].IsHolding() || Device.Hand == I; }

	static FVector Tie(const FVector& Eye, const FQuat& Body = FQuat::Identity)
	{
		return Eye + Body.RotateVector(FVector(19., 0., -55.));
	}
	static bool Accessible(const Protection::FQuickdraw& Draw, const AClimbingCrag& Wall);

	void Initialize(AActor* Owner, UMaterialInterface* Surface);
	void Reset(bool bKeepPlaced);
	void Unload();
	EClimbTransition Advance(FClimbMotion& Motion, const AClimbingCrag& Wall,
		const FClimbInput (&Input)[2], const FVector& Head, double Dt);
	void Read(const FClimbMotion& Motion, Protection::FRack& Rack, const FVector& Head, FClimbInput (&Input)[2]);
	void Update(const FClimbMotion& Motion, Protection::FRack& Rack, const AClimbingCrag& Wall,
		const FVector& Head, const FClimbInput (&Input)[2], float Dt);

private:
	int32 Find(const FVector& Grip, double& Along) const;
	void Draw(const FTransform& Belt);
};
