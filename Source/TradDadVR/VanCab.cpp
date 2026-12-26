#include "VanMesh.h"

void FVanMesh::Chair(FVector C, double Yaw, bool bPassenger)
{
	const FRotator R(0., Yaw, 0.);
	auto At = [&](double X, double Y, double Z) { return C + R.RotateVector({X,Y,Z}); };
	const auto Hide = Fabric(0x935438), Insert = Fabric(0xbe8056), Piping = Fabric(0x592f24);

	// Fixed boxed plinth, electrical access grille, swivel plate and sliding rails.
	Cushion(C+FVector(0,0,15), {48,46,30}, 2.5, Slate);
	Cushion(C+FVector(-24,0,15), {2,37,19}, .9, Rubber);
	for (int32 J=-3; J<=3; ++J)
		Block(C+FVector(-25.1,0,15.+J*2.), {.65,31,.7}, Paint(0x44474a));
	Rod(At(0,0,29),At(0,0,34),19.,Rubber,24);
	Cushion(At(0,0,37),{54,51,6},2.4,Slate,R);
	for (double S : {-1.,1.})
	{
		Block(At(0,S*18,34),{55,3,3},Chrome,R);
		Rod(At(-20,S*25,48), At(-20,S*29,48),5.5,Rubber,16);
		Rod(At(-20,S*29,48), At(-20,S*29.4,48),2.3,Chrome,12);
		Cushion(At(9,S*26,39),{17,2,3},.8,Rubber,R);
	}

	Loft(C,Hide,{{39,22,22},{41,27,26},{48,29,27},{54,28,26},{56,25,24},{56.4,21,19}},.42,Yaw);
	Loft(C,Hide,{{48,5,21,-22},{56,9,26,-22},{75,9.4,27,-23},{98,8,25,-27},
		{113,7.6,22,-29},{120,6,20,-30},{123,4,16,-30},{124,2,12,-30}},.48,Yaw);
	for (double S : {-1.,1.})
	{
		Loft(At(0,S*21,0),Hide,{{55,4,3,-16},{61,7,5,-15},{76,7.5,5.6,-17},
			{95,6,5,-21},{108,4,4,-24,-S*2},{116,2,2,-26,-S*4}},.71,Yaw,16);
		Loft(At(0,S*22,0),Hide,{{49,21,4,2},{55,25,5,1},{58,22,4,1},{60,16,2,0}},.65,Yaw,16);
		Sweep({At(26,S*19,54),At(20,S*18,56.5),At(-9,S*16,57),At(-12,S*16,63),
			At(-14,S*16,77),At(-17,S*16,95),At(-19,S*15,108),At(-23,S*14,115)}, .27,Piping,6);
		Rod(At(-30,S*7,122),At(-30,S*7,132),.93,Chrome);
		Rod(At(-30,S*7,123),At(-30,S*7,125),1.66,Slate);
	}
	// The horizontal tuck seams compress the central pad near each stitch.
	for (int32 J=0; J<8; ++J)
	{
		Sheet(10,6,Insert,[&](double U,double V)
		{
			const double Z = 58. + 7.25*(J+V), Y = (2.*U-1.)*(16.8-FMath::Max(0.,Z-95.)*.125);
			const double Bulge = FMath::Sin(UE_DOUBLE_PI*V)*.96;
			return At(-11.1-.156*(Z-58.)+Bulge+.005*Y*Y, Y, Z);
		});
	}
	Cushion(At(6,0,55),{40,36,3.8},1.85,Insert,R);
	Loft(C,Hide,{{128,4,12,-30},{130,7,16,-30},{135,8,16.5,-30},{144,7,15,-31},
		{148,5,13,-31},{149,2,10,-31}},.47,Yaw);
	for (double S : {-1.,1.})
		Sweep({At(-30,S*15.3,130),At(-30,S*16.6,135),At(-31,S*15.2,144),At(-31,S*13.2,148)},.23,Piping);

	// The swivel reverses the local transverse axis on the passenger side.
	Rod(At(-21,23,82),At(-21,29,82),3.7,Slate,14);
	Cushion(At(-3,28,82),{41,7,6.6},3.1,Hide,R);
	Cushion(At(-3,28,80),{40,7,2},.9,Piping,R);
	if (bPassenger) return;

	// Stitched map pocket. The upper fold of the paper projects above its lip.
	Cushion(At(-33,0,80),{4,41,34},1.8,Ink,R);
	Cushion(At(-35,0,77),{4,39,24},1.9,Fabric(0x526557),R);
	Sweep({At(-36,-18,88),At(-37,0,87),At(-36,18,88)},.65,Piping);
	for (double S : {-1.,1.})
	{
		Block(At(-37.1,16*S,76),{.55,3,21},Piping);
		Rod(At(-37.5,16*S,84),At(-38,16*S,84),.55,Brass);
	}
	// Keep the river and the marked trail continuous across the two creases.
	for (int32 J=0; J<3; ++J)
	{
		auto Fold = [&](double U, double Z, double Lift)
		{
			const double Y = 7.*(J+U)-12.;
			return At(-35.3-(J==1 ? 1.-U : U)-Lift,Y,89.+.11*Y+Z);
		};
		Sheet(1,1,Paint(J==1 ? 0xdec89e : 0xf7ecc9),[&](double U,double V)
			{ return Fold(U,17.*V-3.,0.); },true);
		Sheet(1,1,Sage,[&](double U,double V){ return Fold(U,11.9+V*1.6,.04); },true);
		for (int32 Line=0; Line<5; ++Line)
			Sheet(12,1,Line==4 ? Spice : Line==3 ? Paint(0x5494a7) : Paint(0xb7af83),
				[&](double U,double V)
				{
					const double T = J+U;
					const double Z = Line==4 ? 1.+2.9*T+1.15*FMath::Cos(6.*T) :
						Line==3 ? 9.-2.4*T+.66*FMath::Sin(9.*T) :
						4.+Line*2.1+1.3*FMath::Sin(3.*T+Line)+.44*FMath::Sin(7.*T);
					return Fold(U,Z+V*(Line==3 ? .58 : Line==4 ? .35 : .14),.07+.03*Line);
				},true);
	}
}

void FVanMesh::Cab(FVanMesh& Lamps)
{
	// Lower cab headliner and raked windscreen inside the high roof.
	Cushion({159,0,189},{145,193,35},7.,Fabric(0x494849));
	Cushion({202,0,84},{54,193,35},9.,Slate);
	Cushion({197,0,100},{56,192,9},4.,Paint(0x47494b));
	Cushion({175,0,86},{19,52,36},6.,Rubber);
	Cushion({165,0,92},{4,32,15},1.8,Chrome);
	Block({162.8,0,92},{.5,30,13},Paint(0x152832,.23f));
	for (int32 J=-1; J<=1; ++J)
	{
		Rod({164,J*10.,76},{162,J*10.,76},3.5,Chrome,14);
		Rod({162,J*10.,76},{161,J*10.,76},2.7,Rubber,14);
		Block({160.8,J*10.,78},{.4,.4,1},Linen);
	}
	Cushion({184,0,41},{25,32,57},6.,Slate);
	Cushion({150,0,2},{140,191,4},1.8,Rubber);
	for (double S : {-1.,1.})
	{
		Rod({225,S*91,98},{187,S*83,175},6.,Slate,14);
		Cushion({184,S*47,164},{4,60,15},1.96,Fabric(0x65625b));
		Cushion({188,S*95,133},{9,9,72},4.,Slate);
		Cushion({160,S*93,66},{131,10,75},4.9,Slate);
		Cushion({140,S*87,76},{54,7,7},3.,Rubber);
		Cushion({166,20*S,92},{3,6,16},1.4,Paint(0x495358,.14f));
		for (int32 J=-3; J<=3; ++J)
			Block({164.4,20*S,92+J*1.95},{1,5,1.1},Rubber);
		Block({163.7,20*S,92},{1,3.8,.54},Chrome);
		for (int32 J=0; J<4; ++J)
			Cushion({164,S*(3.+J*5.),83},{3,4,2.4},.74,Slate);
		Block({176.3,S*62,88},{1.4,65,2.3},Chrome);
		Rod({95,S*93,99},{95,S*93,172},5.,Rubber);
		Cushion({95,S*88,143},{7,3,12},1.,Chrome);
		Block({95,S*86,108},{5,1,71},Ink);
	}
	Cushion({167.,0.,61.},{16.,45.,17.},4.,Slate);
	Cushion({158.7,0.,61.},{2.,30.,10.},.96,Rubber);
	Sweep({{160.,-18.,67.},{153.,-20.,74.},{150.,-20.,78.}},1.4,Chrome);
	Rod({150.,-20.,77.},{149.,-20.,82.},3.,Slate,12);
	Block({161.95,0.,84.},{.5,3.4,1.2},Paint(0xb24e32));
	const FVector Hub(165.,-49.,103.), Tilt(8.,0.,17.);
	Rod({193,-49,91},Hub,5.,Rubber);
	Ring(Hub,Tilt,{0,19,0},1.9,Rubber);
	Cushion(Hub,{6,13,9},2.,Slate);
	Rod(Hub,Hub-Tilt,1.8,Chrome);
	Rod(Hub-FVector(0,18,0),Hub+FVector(0,18,0),1.5,Chrome);
	Rod({191,0,171},{184,0,158},1.,Rubber);
	Cushion({182,0,158},{4,26,10},1.9,Rubber);
	Block({179.9,0,158},{.4,23.5,7.5},Paint(0x78949a,.36f));

	// Cord and a little carved fir below the rear-view mirror.
	Sweep({{181,-2,154},{181,0,143},{181,2,154}},.14,Walnut,5);
	Block({181,0,139},{.8,1,9},Oak);
	for (int32 I=0; I<3; ++I)
		Sheet(1,1,Sage,[I](double U,double V)
		{
			return FVector(180., (U-.5)*(7.-1.4*I)*(1.-.94*V),135.+2.1*I+V*4.6);
		},true);

	// A shallow over-cab cupboard follows the change in roof height.
	Cushion({98,0,195},{40,191,44},5.,Walnut);
	for (double S : {-1.,1.})
	{
		const double Y = 42.*S;
		Cushion({77,Y,196},{4,82,34},1.7,Sage);
		Block({74.8,Y,196},{.8,73,25},Walnut);
		Block({74.3,Y,196},{.3,71,23},Cane(0xd2995d));
		for (double T : {-1.,1.})
		{
			Block({74.,Y+T*36,196},{1,1.5,25},Oak);
			Block({74.,Y,196+T*12},{1,73,1.4},Oak);
		}
		Cushion({73.,Y,183},{2,11,6},.9,Walnut);
		Rod({72,Y,183},{70,Y,183},1.4,Brass,12);
		Rod({99,S*46,172},{99,S*46,170.8},5.,Rubber,16);
		Lamps.Rod({99,S*46,170.6},{99,S*46,170.1},4.,Linen,18);
	}
	Cushion({78,0,175},{10,190,5},2.3,Oak);
	Lamps.Block({81,0,172.3},{2,157,.6},Linen);
}
