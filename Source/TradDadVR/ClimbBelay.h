#pragma once

#include "ClimbLedges.h"
#include "ProtectionRack.h"

struct FClimbMesh;

namespace Protection
{
// The same hanger eyes locate the metalwork, clip targets and rope guides.
struct FBelayStation
{
	FVector Bolts[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FModel Model;

	bool IsPlaced() const { return !Bolts[0].IsZero(); }
	bool Place(const AClimbingCrag& Wall, int32 Ledge);
	FQuickdraw Draw(int32 Side) const;
	FVector Master() const;
	void Render(bool bVisible, bool bRigged);

private:
	bool bShowingSling = false;
	void BuildAnchor(FClimbMesh& Mesh, bool bRigged) const;
};
}
