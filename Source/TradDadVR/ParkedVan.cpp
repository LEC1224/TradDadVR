#include "VanMenu.h"
#include "CampMesh.h"
#include "ClimbingCrag.h"

// Match the camper's paint, sliding door, roof vent and wheelbase without
// submitting the cabin furniture, live book surfaces or gear from the wall.
void FVanMenu::BuildParkedVan(AActor* Owner, UMaterialInterface* Surface)
{
	ParkedVan.Initialize(Owner, Surface);
	ParkedVan.Mesh->SetCastShadow(true);
	ParkedVan.Mesh->SetVisibility(false);
	FCampMesh M;
	const auto Moss = M.Paint(0x34716a), Enamel = M.Paint(0xe6d7b8), Rust = M.Paint(0xd75928);
	const auto Rubber = M.Paint(0x162128), Chrome = M.Paint(0xbdc7bc,.38f), Glass = M.Paint(0x274448);
	const auto Sky = M.Paint(0x557578), Lamp = M.Paint(0xffedb9), Amber = M.Paint(0xf19b35);
	M.Cushion({0,0,66},{469,204,101},10.,Moss);
	M.Cushion({0,0,147},{466,201,87},8.,Enamel);
	M.Cushion({-2,0,219},{462,199,76},16.,Enamel);
	M.Cushion({0,0,209},{470,206,8},3.,Moss);
	M.Cushion({0,0,140},{469,204,5},2.,Rust);
	M.Cushion({0,0,131},{469,204,10},3.,Enamel);
	M.Cushion({0,0,111},{470,205,20},4.,Moss);
	M.Cushion({19,0,259},{50,50,8},3.,Chrome);
	M.Block({19,0,263},{40,40,1},Glass);
	// Roof ribs and two luggage rails remain legible looking down from a belay.
	for (double X : {-177.,-137.,-97.,-57.,91.,131.,171.})
		M.Cushion({X,0,257},{7,152,3},1.,Enamel);
	for (double S : {-1.,1.})
	{
		for (double X : {-160.,160.}) M.Block({X,S*78,261},{13,6,9},Rubber);
		M.Rod({-174,S*78,266},{174,S*78,266},2.4,Chrome);
		M.Cushion({0,S*101,29},{449,6,9},2.,Rubber);
		for (double X : {-147.,153.})
		{
			auto Hub = [&](double D) { return FVector(X,S*D,30.); };
			M.Rod(Hub(101.),Hub(104.),37.,Rubber,24);
			M.Rod(Hub(86.),Hub(109.),31.,Rubber,24);
			M.Rod(Hub(109.),Hub(110.),18.,Chrome,20);
			M.Rod(Hub(110.),Hub(111.),11.,Moss,16);
			M.Rod(Hub(111.),Hub(112.),6.,Chrome,12);
			for (int32 J=0; J<6; ++J)
			{
				const double T = J * UE_DOUBLE_PI / 3.;
				const FVector P = Hub(110.) + FVector(14.*FMath::Cos(T),0,14.*FMath::Sin(T));
				M.Rod(P,P+FVector(0,S,0),1.85,Rubber,6);
			}
		}
		// Dark seals, reflected sky, window divider and a gathered rear shade.
		auto Window = [&](double X, double Width)
		{
			M.Cushion({X,S*101,175},{Width,5,57},2.,Rubber);
			M.Block({X,S*104,175},{Width-6,2,51},Glass);
			M.Block({X,S*105,193},{Width-6,1,15},Sky);
		};
		Window(-151.,116.);
		Window(9.,112.);
		Window(151.,126.);
		for (int32 J=0; J<6; ++J)
			M.Block({-201.+J*4,S*106,175},{4,1,50},J%2 ? Rust : Amber);
		M.Block({9,S*106,175},{4,2,52},Rubber);
		M.Block({77,S*102,119},{2,2,174},Rubber);
		M.Block({86,S*105,116},{19,3,4},Chrome);
		M.Rod({201,S*102,149},{209,S*119,162},2.,Rubber);
		M.Cushion({209,S*121,171},{8,14,24},3.,Rubber);
		M.Cushion({236*S,0,31},{12,206,14},5.,Rubber);
		M.Block({242*S,0,32},{1,194,3},Chrome);
		M.Cushion({-234,S*49,175},{6,82,57},2.,Glass);
		M.Block({-235,S*90,80},{3,11,34},M.Paint(0xbc2a1c));
		M.Block({-236,S*90,93},{3,11,9},Amber);
		M.Rod({233,S*78,94},{238,S*78,94},14.,Chrome,20);
		M.Rod({238,S*78,94},{240,S*78,94},11.,Lamp,20);
		M.Block({235,S*80,65},{3,22,8},Amber);
	}
	M.Cushion({233,0,174},{6,183,59},2.,Rubber);
	M.Block({237,0,174},{2,176,52},Glass);
	M.Block({238,0,193},{1,176,14},Sky);
	M.Block({236,0,91},{5,109,32},Rubber);
	for (double Z : {81.,91.,101.}) M.Block({239,0,Z},{2,106,2},Chrome);
	M.Cushion({9,109,19},{127,19,6},2.,Rubber);
	M.Block({-134,104,121},{146,3,3},Chrome);
	M.Block({-55,102,114},{2,2,180},Rubber);
	M.Cushion({55,106,115},{5,5,21},2.,Chrome);
	M.Upload(*ParkedVan.Mesh);
}

void FVanMenu::Park(const AClimbingCrag& Wall)
{
	// On the level apron behind the rack, clear of the route starts.
	// Fit the chassis to the actual valley triangles under the four tyres.
	// Leave the open drop directly below the roof free of the camper.
	const FVector Centre = Wall.GetClimbLevel() == EClimbLevel::Josemity ?
		FVector(-658., 1060., 0.) : FVector(-895.,25.,0.);
	const FQuat Turn = FRotator(0.,-76.,0.).Quaternion();
	auto Ground = [&](double X, double Y)
	{
		FVector P = Centre + Turn.RotateVector({X,Y,0.});
		P.Z = Wall.GroundHeight(P);
		return P;
	};
	const FVector A = Ground(-147.,-97.), B = Ground(-147.,97.);
	const FVector C = Ground(153.,-97.), D = Ground(153.,97.);
	const FQuat Slope = FRotationMatrix::MakeFromXY(C+D-A-B, B+D-A-C).ToQuat();
	Parking = FTransform(Slope,(A+B+C+D)*.25 - Slope.GetAxisX()*3.);
	ParkedVan.Mesh->SetWorldTransform(Parking);
}

bool FVanMenu::BlocksWalk(const FVector& Feet) const
{
	if (Scene != EPlayScene::Crag) return false;
	const FVector Local = Parking.InverseTransformPosition(Feet);
	return FMath::Abs(Local.X) < 263. && FMath::Abs(Local.Y) < 130. && FMath::Abs(Local.Z) < 260.;
}
