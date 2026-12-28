#include "VanMesh.h"

void FVanMesh::Drapes(FVector Centre, double Width, double Height, double Yaw, FLinearColor Dye)
{
	const FQuat R = FRotator(0,Yaw,0).Quaternion();
	for (double S : {-1.,1.})
	{
		auto Fold = [&](double U, double V)
		{
			const double T = U*UE_DOUBLE_PI*10 + .66*V;
			const double Gather = FMath::Abs(V-.38);
			const double Span = Width*(.067 + .3*Gather*Gather);
			const double X = (1.3+2.4*Gather)*FMath::Sin(T)+2.*FMath::Cos(6.*V);
			return Centre + R.RotateVector({X,S*(Width*.5-U*Span),Height*(V-.5)+.72*FMath::Cos(T*1.6)*(1.-V)});
		};
		for (bool Back : {false,true}) Sheet(35,12,Dye,Fold,Back);
		for (double V : {.04,.065,.37,.41})
		{
			TArray<FVector,TInlineAllocator<36>> Line;
			for (int32 I=0; I<=35; ++I) Line.Add(Fold(I/35.,V)+R.RotateVector({.25,0,0}));
			Tube(Line,V<.1 ? .24 : .74,V<.1 ? Linen : Walnut,5);
		}
	}
}

void FVanMesh::Bedding()
{
	Cushion({-171,0,77},{114,186,14},6.9,Linen);
	// A quilt pulled back from the pillows. Each channel is pinched at
	// the seams, with the loose edge falling over the lip of the bunk.
	auto Quilt = [](double U, double V)
	{
		const double Fall = FMath::SmoothStep(.88,1.,U);
		const double Waves = 1.65*FMath::Sin(17.*U+V*3.)+.66*FMath::Cos(33.*V-5.*U);
		return FVector(-218.+118.*U - 11.*Fall,-92.+126.*V+2.*FMath::Cos(U*16.),
			88.+Waves+1.5*FMath::Abs(FMath::Sin(V*10.*UE_DOUBLE_PI))-13.*Fall);
	};
	for (int32 J=0; J<10; ++J)
		Sheet(35,6,J%2 ? Fabric(0x39675f) : Fabric(0x45736b),[&](double U,double V){return Quilt(U,(J+V)*.1);});
	for (double V : {.18,.22,.29,.88,.92,.97})
		Sheet(35,1,V==.22 || V==.92 ? Spice : Linen,[&](double U,double T)
			{ return Quilt(U,V+.018*T)+FVector(.12,0,.24); });
	Sheet(35,4,Spice,[&](double U,double V)
	{
		return Quilt(U,.9+.1*V)+FVector(0,0,1.3+1.7*FMath::Sin(UE_DOUBLE_PI*V));
	});
	for (double X : {-190.,-140.})
		Loft({X,61,83},Linen,{{0,18,19},{3,23,23},{9,23,22},{14,19,19},{17,9,10},{18,2,2}},.51,X*.32);
	Loft({-151,39,86},Spice,{{0,12,10},{5,19,14},{14,18,12,0,3},{23,14,7,0,8},{25,6,3,0,10}},.52,-9.);
}

void FVanMesh::Bunk(FVanMesh& Lamps)
{
	// Rear platform with a pull-out drawer and a vented locker below.
	Block({-171,0,34},{109,186,68},Walnut);
	for (double S : {-1.,1.})
	{
		Cushion({-115,45*S,35},{4,88,58},1.95,Sage);
		Block({-112.8,45*S,36},{.55,77,47},Cane(0xbe905c));
		Cushion({-112.,45*S,57},{1.6,12,5},.7,Walnut);
		Rod({-111.,45*S,57},{-110.,45*S,57},1.5,Brass);
	}
	Cushion({-170,0,68},{115,189,6},2.8,Oak);
	Drapes({-216,0,136},184.,80.,0.,Fabric(0xc38854));
	Drapes({89,0,119},179.,110.,180.,Fabric(0x677669));
	Rod({-216,-94,177},{-216,94,177},1.,Brass);
	// Split rear doors, recessed seals and a pair of roll-up shades.
	Block({-224,0,140},{5,3,118},Rubber);
	for (double S : {-1.,1.})
	{
		const double Mid = 47.*S;
		for (double Z : {99.,171.})
			Block({-224,Mid,Z},{6,90,25},Sage);
		for (double Y : {9.,84.})
		{
			Block({-224,Y*S,133},{6,15,53},Sage);
			Cushion({-220,Y*S+S*(Y==9 ? 7 : -7),135},{4,4,50},1.95,Rubber);
		}
		for (double Z : {111.,159.}) Cushion({-220,Mid,Z},{4,64,5},1.95,Rubber);
		Rod({-216,Mid-32,163},{-216,Mid+32,163},4.,Linen,18);
		for (double D : {-20.,20.}) Rod({-216,Mid+D-1.6,163},{-216,Mid+D+1.6,163},4.18,Walnut,18);
		Cushion({-219,Mid,106},{10,87,3.8},1.8,Oak);
	}
	Sweep({{-222,6,131},{-216,6,131},{-216,6,145},{-222,6,145}},1.,Chrome);
	Block({-224,0,196},{6,186,34},Walnut);
	for (int32 J=0; J<4; ++J)
		Block({-220,0,182.+8*J},{3.,185.,7.8},Shade(Oak,.82+.04*J));
	// Small instant prints clipped to the cord above the bed.
	for (int32 I=-2; I<=2; ++I)
	{
		const double Y = I*25.+6., T = FMath::Abs(Y)/82.;
		const double H = 187.-40.*T*(1.-T);
		const FRotator Turn(0,0,I%2 ? 6. : -4.);
		const FVector Centre(-210,Y,H-6.);
		auto Photo = [&](double X, double Across, double Z)
		{
			return Centre + Turn.RotateVector({X,Across,Z});
		};
		Block(Centre,{.3,11.4,13.8},Paint(0xffedcd),Turn);
		constexpr uint32 Sky[] = {0xda835c,0x64879a,0xeeb27a,0x47617f,0x89b1ad};
		Block(Photo(.2,0,.8),{.17,10.,10.},Paint(Sky[I+2]),Turn);
		if (I!=2)
		{
			const double SunRadius = I==0 ? 1.65 : I==1 ? .63 : 1.;
			Disc(Photo(.37,I%2 ? -2.6 : 1.7,I==1 ? 4.3 : 3.2),{0,SunRadius,0},{0,0,SunRadius},Paint(0xffdfa0),12);
		}
		for (int32 Layer=0; Layer<2; ++Layer)
			Sheet(14,1,Layer ? Ink : Sage,[&](double U,double V)
			{
				const double Peak = 1.-FMath::Abs(2.*U-1.+.22*I);
				const double Ridge = Layer ? 1.6+1.15*FMath::Sin(5.*U+I) :
					(I%2 ? 2.+6.*Peak : 3.+(3.+I)*FMath::Abs(FMath::Cos((6.+I)*U+I)));
				return Photo(.44+Layer*.1,10.*U-5.,-4.1+V*Ridge);
			});
		Block({-209.6,Y,H},{1.,1.4,3.8},Birch,Turn);
	}
	for (double S : {-1.,1.})
	{
		Cushion({-169,S*90,137},{103,7,72},3.,Wood(0x976444));
		for (int32 J=0; J<6; ++J)
			Block({-169,S*86,108.+J*11.6},{102,2,11.3},Shade(Oak,.93+.05*(J%3)));
	}
	// A reading light on a jointed brass arm.
	Rod({-165,86,143},{-165,83,143},5.,Brass,16);
	Sweep({{-165,83,143},{-165,76,144},{-165,66,156},{-165,58,156},{-165,58,151}},.94,Brass);
	Loft({-165,58,140},Sage,{{0,8,8},{1,8,8},{9,4,4},{11,2,2}});
	Lamps.Rod({-165,58,140},{-165,58,139.5},7.5,Linen,16);

	// Wool runner with nested, stepped lozenges and a fringed hem.
	Block({-16,9,.42},{176,68,.75},Fabric(0x994a34));
	for (double S : {-1.,1.})
	{
		for (double W : {27.,29.,32.}) Block({-16,9+W*S,.88},{175,W==29. ? 2.4 : 1.,.12},W==29. ? Ink : Linen);
		for (int32 J=-18; J<=18; ++J)
			Rod({-16.+87*S,9+J*1.78,.6},{-16.+(91.+J%3)*S,9+J*1.78+.65,.32},.3,Linen,4);
	}
	for (int32 J=-2; J<=2; ++J)
	for (int32 K=-5; K<=5; ++K)
	{
		const double X = J*34.-16.+K*2.9;
		const double W = (6-FMath::Abs(K))*3.8;
		Block({X,9,.92},{2.92,2*W,.13},Linen);
		Block({X,9,1.02},{2.92,2*W-5.,.11},Ink);
		if (W>9.) Block({X,9,1.12},{2.92,2*W-17.,.11},Spice);
	}
}
