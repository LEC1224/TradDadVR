#pragma once

#include "ClimbLedges.h"
#include "ProtectionRack.h"

struct FClimbMesh;

namespace Protection
{
// Shared by belay pairs and the single protection bolts between them.
void BuildHanger(FClimbMesh& Mesh, const FVector& Stud);
FVector HangerEye(const FVector& Stud);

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
	static void RenderFinishes(UProceduralMeshComponent& Mesh, TConstArrayView<FBelayStation> Stations);

private:
	bool bShowingSling = false;
	double MasterClearance = 2.;
	void BuildAnchor(FClimbMesh& Mesh, bool bRigged) const;
};
}
