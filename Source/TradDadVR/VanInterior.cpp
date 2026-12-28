#include "VanMenu.h"
#include "VanMesh.h"

namespace
{
struct FCamper : FVanMesh
{
	const FLinearColor Cedar = Wood(0x98633e), Pine = Wood(0xce9864), Edge = Wood(0x65402c);
	const FLinearColor Cream = Paint(0xf7deab), Moss = Paint(0x34716a), Rust = Paint(0xce5025);
	const FLinearColor Charcoal = Paint(0x202c30), Enamel = Paint(0xd0c3a9, .06f), Metal = Paint(0xa6b6b5, .47f);

	void DoorPanel()
	{
		// Frame, panels and pull bars share one hover tint on the rack screen.
		for (double X : {-53., 71.})
			Cushion({X, 104., 92.}, {4., 7., 208.}, 1.6, Charcoal);
		for (double Z : {-9., 99., 179.})
			Block({9., 105., Z}, {126., 5., 5.}, Charcoal);
		Block({9., 105., 37.}, {120., 4., 85.}, Moss);
		Block({9., 105., 88.}, {120., 4., 12.}, Enamel);
		Block({9., 105., 95.}, {120., 4., 3.5}, Rust);
		for (double Y : {92., 108.})
		{
			const double Out = Y < 100. ? -6. : 6.;
			Cushion({53., Y, 75.}, {13., 3., 26.}, 1.3, Charcoal);
			Sweep({{53., Y, 65.}, {53., Y + Out, 67.}, {53., Y + Out, 83.}, {53., Y, 85.}}, 1.45, Metal);
		}
	}

	void Shell(FVanMesh& Lamps)
	{
		// Insulated van floor, tongue-and-groove lining and roof ribs.
		Cushion({0., 0., -17.}, {475., 211., 30.}, 9., Moss);
		Block({0,0,-1.7},{462,196,2},Walnut);
		Block({0,0,219},{464,200,2.4},Walnut);
		FRandomStream Grain(133);
		for (int32 I=-7; I<=7; ++I)
		{
			for (int32 J=0; J<5; ++J)
				Block({-184.+J*92.,I*13.,-.7},{91.9,12.9,1.35},Shade(Oak,Grain.FRandRange(.71f,.94f)));
		}
		for (int32 I=-10; I<=10; ++I)
		{
			const double Y = I*9.;
			Block({-70.,Y,215.5-Y*Y*.0007},{309.,8.75,4.6},Shade(Pine,Grain.FRandRange(.74f,1.05f)));
		}
		for (double X : {-216.,-112.,-18.,74.})
			Cushion({X,0.,209.},{6.,195.,4.},1.7,Cedar);
		// Framed roof vent with circular fan and protective grille.
		Cushion({19,0,211},{46,46,5.},2.,Enamel);
		Rod({19,0,209},{19,0,208},18.,Slate,32);
		for (int32 J=0; J<8; ++J)
		{
			const FRotator R(0,45.*J,0);
			Cushion(FVector(19,0,207.6)+R.RotateVector({9,2,0}),{14,6,1},.49,Chrome,R);
		}
		for (double GrilleRadius : {5.,9.,13.,17.})
			Ring({19,0,206.8},{GrilleRadius,0,0},{0,GrilleRadius,0},.22,Rubber,24);
		Rod({19,0,207},{19,0,206},4.,Slate,16);
		for (double X : {-153., -55., 44.})
		for (double S : {-1.,1.})
		{
			Rod({X,S*39.,212.5},{X,S*39.,211.},4.75,Brass,20);
			Lamps.Rod({X,S*39.,211.},{X,S*39.,210.6},3.9,Cream,20);
		}

		for (double S : {-1., 1.})
		{
			const double Y = S * 100.;
			Block({0., Y, 43.}, {465., 7., 95.}, Moss);
			Block({0., Y, 93.}, {463., 7.5, 9.}, Enamel);
			Block({0., Y, 99.}, {463., 7.5, 3.}, Rust);
			Block({0., Y, 198.}, {464., 7., 43.}, Enamel);
			Block({0., S * 95., 100.}, {462., 5., 5.}, Edge);
			Block({0., S * 95., 178.}, {462., 5., 6.}, Charcoal);
			for (double X : {-227., -109., -56., 76., 170., 228.})
				Cushion({X, Y, 139.}, {9., 7., 83.}, 2.5, Enamel);
			for (int32 I = 0; I < 8; ++I)
				Block({-12., S * 95., 6. + I * 11.6}, {432., 3., 11.45}, Shade(Oak,.75 + (I % 3) * .065));
			for (double X : {-147., 153.})
			{
				Rod({X, 86. * S, -15.}, {X, 108. * S, -15.}, 29., Charcoal, 28);
				Rod({X, 107. * S, -15.}, {X, 109. * S, -15.}, 17., Metal, 22);
				Rod({X, 109. * S, -15.}, {X, 110. * S, -15.}, 10., Charcoal, 16);
				for (int32 J = 0; J < 6; ++J)
				{
					const double T = J * UE_DOUBLE_PI / 3.;
					const FVector P0(X + 7. * FMath::Cos(T), 110. * S, -15. + 7. * FMath::Sin(T));
					Rod(P0, P0 + FVector(0., S, 0.), 1.2, Metal);
				}
			}
			Block({S * 231., 0., 51.}, {8., 200., 103.}, Moss);
			Cushion({S * 231., 0., 200.}, {9., 204., 44.}, 3., Enamel);
			Block({S * 226., 0., 177.}, {6., 198., 6.}, Charcoal);
			Cushion({S * 238., 0., -22.}, {9., 202., 12.}, 3., Charcoal);
			Block({-236., S * 90., 38.}, {5., 9., 34.}, Rust);
		}
		Block({-130., 106., 80.}, {151., 4., 3.}, Charcoal);
		Cushion({9., 112., -30.}, {130., 23., 5.}, 2., Charcoal);
		// Built-in sliding door with a recessed window rather than a full
		// length opening. The solid quarter panel takes the rope hook.
		for (double S : {-1.,1.})
		{
			Block({-160,S*97,139},{139,7,78},Sage);
			Block({-81,S*97,139},{54,7,78},S==1. ? Sage : Rubber);
			Block({-70,S*92,183},{297,8,15},Cedar);
			for (double X : {-111., -53., 72.})
				Cushion({X,S*92,135},{7,8,84},3.,Walnut);
			Cushion({-62,S*89,101},{283,12,4},1.8,Oak);
		}
		Block({-82,91,136},{51,5,80},Walnut);
		for (int32 I=-3; I<=3; ++I)
			Block({-82+7.*I,88,137},{6.8,2,78},Shade(Sage,.86+.034*I));
		for (double X : {-48.,65.}) Block({X,94,137},{9,7,75},Sage);
		for (double Z : {107.,168.}) Block({9,94,Z},{115,8,14},Sage);
		for (double X : {-43.,60.}) Cushion({X,90,138},{3,5,56},1.3,Slate);
		for (double Z : {112.,162.}) Cushion({8.,90,Z},{105,5,4},1.8,Slate);
		Cushion({8.,88,110.},{109,11,3.8},1.6,Oak);
		Block({12.,88.8,137},{2.,3.,48.},Slate);
		Cushion({12.,86.7,134.},{3.8,2.,9.},.9,Rubber);
		for (double X : {-49.,68.}) Block({X,90.,51.},{4.,6.,99.},Walnut);
		// Entry step and brushed steel threshold.
		Cushion({9,88,2},{112,14,4},1.8,Rubber);
		for (double Y : {83.,86.,89.,92.}) Block({9,Y,4.1},{110,.7,.25},Chrome);
		// Concealed cupboard lighting and reading spots.
		Cab(Lamps);
	}

	void Fingerboard()
	{
		Cushion({9., 91., 190.}, {77., 12., 20.}, 4., Cedar);
		Cushion({9., 85., 191.}, {74., 6., 14.}, 2.8, Pine);
		for (double S : {-1., 1.})
		{
			Cushion({9. + S * 26., 86., 198.}, {22., 9., 7.}, 3., Pine, FRotator(8. * S, 0., 0.));
			for (int32 J = 0; J < 3; ++J)
			{
				const double X = 9. + S * (6. + J * 11.);
				Cushion({X, 81.85, 193.}, {9.3, 1.2, 3.6}, .57, Edge);
				Cushion({X, 81.85, 187.}, {J == 2 ? 7. : 9., 1.2, 2.55}, .55, Edge);
				Block({X, 81.2, 191.5}, {8.6, .5, .8}, Cedar);
			}
			Rod({9. + S * 34., 82.5, 190.}, {9. + S * 34., 81.5, 190.}, .48, Metal);
		}
	}
};
}

void FVanMenu::BuildVan(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Trim, UMaterialInterface* Sheath)
{
	Van.Initialize(Owner, Trim);
	Van.Mesh->SetCastShadow(true);
	Harness.Initialize(Owner, Trim);
	Harness.Mesh->SetCastShadow(true);
	Bulbs.Initialize(Owner, Surface);
	FCamper Room;
	FVanMesh Lights;
	Room.Shell(Lights);
	SlidingDoor.Initialize(Owner, Trim);
	SlidingDoor.Mesh->SetCastShadow(true);
	FCamper Panel;
	Panel.DoorPanel();
	Panel.Finish();
	Panel.Upload(*SlidingDoor.Mesh.Get());
	SlidingDoor.Mesh->SetWorldTransform(Site);
	Room.Chair({127., -48., 0.}, 0., false);
	const FVector Swivel(Seat.X+9.,Seat.Y+4.,0.);
	constexpr double Yaw = -152.;
	Room.Chair(Swivel, Yaw, true);
	Room.Galley(Lights);
	Room.Bunk(Lights);
	// The bedding glows independently of the cabinetry when selected.
	Bed.Initialize(Owner, Trim);
	Bed.Mesh->SetCastShadow(true);
	FVanMesh Linens;
	Linens.Bedding();
	Linens.Finish();
	Linens.Upload(*Bed.Mesh.Get());
	Bed.Mesh->SetWorldTransform(Site);
	Room.Fingerboard();

	FVanMesh Kit;
	Kit.RestingHarness();
	const FTransform ChairFrame(FRotator(0.,Yaw,0.), Swivel);
	Kit.Finish(&ChairFrame);
	Kit.Upload(*Harness.Mesh.Get());
	Harness.Mesh->SetWorldTransform(ChairFrame * Site);
	FBox Bounds(ForceInit);
	for (const FVector& Point : Kit.P) Bounds += ChairFrame.TransformPosition(Point);
	HarnessReach = Bounds.ExpandBy(7.);
	FClimbMesh Coil;
	Room.HangRope(Coil);

	// Festoon runs between actual mounts on the cab header and rear trim.
	for (double X : {-211.,71.})
	{
		FVector Last = FVector::ZeroVector;
		for (int32 I=0; I<=40; ++I)
		{
			const double T = (I%20)/20.;
			const FVector Point(X,-82.+I*4.1,187.-40.*T*(1.-T));
			if (I) Room.Rod(Last,Point,.19,Room.Charcoal,5);
			if (I%4==2)
			{
				Room.Rod(Point,Point-FVector(0,0,1.7),.76,Room.Brass);
				Lights.Loft(Point,Room.Cream,{{-4.1,.55,.55},{-3,1.31,1.31},{-2,1.16,1.16},{-1.6,.7,.7}},1.,0.,10);
			}
			if (I%20==0) Room.Rod(Point,Point+FVector(X<0 ? -12 : 5,0,0),.74,Room.Brass);
			Last = Point;
		}
	}
	Lights.Upload(*Bulbs.Mesh.Get());
	Bulbs.Highlight(FLinearColor(1.f, .63f, .27f, 1.f));
	Bulbs.Mesh->SetWorldTransform(Site);
	Room.Finish();
	Room.Upload(*Van.Mesh.Get());
	Van.Mesh->CreateMeshSection(1, Coil.P, Coil.Indices, Coil.N, Coil.UV, Coil.Colors, {}, false);
	Van.Mesh->SetMaterial(1, Sheath);
	Van.Mesh->SetWorldTransform(Site);
}
