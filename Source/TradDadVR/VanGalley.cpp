#include "VanMesh.h"

namespace
{
void Pull(FVanMesh& M, double X, double Y, double Z)
{
	M.Sweep({{X-5,Y,Z},{X-5,Y+2,Z},{X-4,Y+3,Z},{X+4,Y+3,Z},{X+5,Y+2,Z},{X+5,Y,Z}},.53,M.Brass);
}

void Plant(FVanMesh& M, FVector Pot)
{
	M.Loft(Pot,M.Paint(0xa84628),{{0,5,5},{1,5,5},{10,7,7},{10,7.5,7.5},{12,7.5,7.5},{12,6,6},{11,6,6}});
	M.Rod(Pot+FVector(0,0,10),Pot+FVector(0,0,11.4),6.,M.Walnut,16);
	FRandomStream Random(311);
	for (int32 I=0; I<10; ++I)
	{
		const double A = I*2.4;
		const FVector Out(FMath::Cos(A),FMath::Sin(A),0.);
		const FVector Side(-Out.Y,Out.X,0.);
		const auto Green = M.Paint(I%2 ? 0x94ac53 : 0x538054);
		FVector Stem = Pot+FVector(0,0,11.3);
		const bool bTrail = I==3 || I==6;
		for (int32 J=0; J<(bTrail ? 4 : 1); ++J)
		{
			const FVector Next = J==0 ? Stem + Out*6. + FVector(0,0,Random.FRandRange(3.f,8.f)) :
				Stem + FVector(J%2 ? 1. : -1.,J<3 ? 5. : 1.,J<3 ? -1. : -6.);
			M.Rod(Stem,Next,.16,Green,5);
			const FVector Dir = J ? FVector(J%2 ? 5. : -5.,3.,-6.) : Out*7.-FVector(0,0,2);
			const FVector Wide = J ? FVector(2,0,J%2 ? 2 : -2) : Side*2.8;
			for (bool Back : {false,true})
				M.Sheet(4,4,Green,[&](double U,double V)
				{
					const double H = FMath::Sin(.03+V*3.08);
					return Next + Dir*V + Wide*(2*U-1.)*FMath::Sqrt(H)*(1.32-.72*V)
						+ FVector(0,0,H*(2.3-2.7*FMath::Abs(U-.5)));
				},Back);
			Stem = Next;
		}
	}
}
}

void FVanMesh::Galley(FVanMesh& Lamps)
{
	// Flush drawer bank and a recessed plinth below the worktop.
	Block({-24,-77,43},{179,46,85},Walnut);
	Block({-24,-69,47},{179,38,78},Slate);
	for (int32 J=0; J<4; ++J)
	{
		const double X = -91.+J*44.6;
		const int32 Count = J==1 ? 3 : 1;
		for (int32 I=0; I<Count; ++I)
		{
			const double H = 78./Count, Z = 8.+H*(I+.5);
			Cushion({X,-49,Z},{43.7,3.8,H-1.},1.6,Sage);
			Block({X,-46.9,Z},{36,.45,H-8.},Paint(0x3c564e));
			for (double S : {-1.,1.})
			{
				Block({X+S*18,-46.3,Z},{.85,.86,H-6.},Paint(0x5d786a));
				Block({X,-46.3,Z+S*(H*.5-3.5)},{36,.86,.92},Paint(0x5d786a));
			}
			Pull(*this,X,-46.5,Z+H*.5-8.);
		}
	}
	// Cut the countertop around the basin so the lip has real depth in stereo.
	Block({-46,-70,88},{138,58,5},Oak);
	Block({62,-70,88},{10,58,5},Oak);
	Block({40,-82,88},{34,34,5},Oak);
	Block({40,-44,88},{34,6,5},Oak);
	Cushion({-24,-41.,88},{182,2,4.9},.95,Oak);
	Block({-24,-40.85,87},{178,.54,.5},Walnut);
	Block({-24,-40.85,88.3},{178,.54,.36},Birch);
	// A contrasting lip around the hob, a little kettle and a folded cloth.
	Cushion({-85,-69,90.7},{43,37,1.4},.6,Rubber);
	Rod({-85,-69,91},{-85,-69,92},14.,Slate,24);
	Ring({-85,-69,92.1},{12,0,0},{0,12,0},.36,Chrome);
	const FVector K(-85,-69,92);
	Loft(K,Paint(0x244248,.12f),{{0,8,8},{1,10,10},{4,11,11},{10,10,10},{14,7,7},{15,6,6}});
	Ring(K+FVector(0,0,14.4),{6.5,0,0},{0,6.5,0},.45,Chrome);
	Rod({-85,-69,107},{-85,-69,109},2.,Walnut,12);
	Sweep({{-94,-69,99},{-97,-69,100},{-99,-69,106},{-102,-69,107}},2.3,Slate,12);
	Sweep({{-85,-77,103},{-85,-79,112},{-85,-76,115},{-85,-62,115},{-85,-59,112},{-85,-61,103}},.74,Chrome);
	Rod({-85,-76,115},{-85,-62,115},1.44,Oak);
	for (int32 I=0; I<2; ++I) Rod({-96.+7*I,-53,91.4},{-96.+7*I,-53,92.8},1.7,Chrome,12);
	Cushion({-83,-41,75},{22,1.7,26},.81,Linen);
	for (double Z : {64.,66.,70.}) Block({-83,-40,Z},{22,.4,.75},Spice);

	// Sink with a high swivel tap below the guides. Leave the tutorial book clear.
	for (double S : {-1.,1.})
	{
		Cushion({40+17.6*S,-56,90.65},{2.5,21.5,.9},.44,Chrome);
		Cushion({40,-56+9.6*S,90.65},{34,2.4,.9},.44,Chrome);
		Block({40+16.65*S,-56,88.6},{.7,18,4.5},Slate);
		Block({40,-56+8.65*S,88.6},{34,.7,4.5},Slate);
	}
	Block({40,-56,86.4},{34,18,.5},Paint(0x465859,.24f));
	Rod({50,-56,86.6},{50,-56,86.9},2.,Chrome,14);
	for (int32 J=-1; J<=1; ++J)
		Block({50.+.7*J,-56,86.96},{.27,2.,.21},Rubber);
	Sweep({{62,-55,90},{62,-55,107},{61,-55,110},{59,-55,111},{54,-55,111},{52,-55,109},{52,-55,107}},.95,Brass);
	Rod({62,-55,90},{62,-55,96},1.85,Brass,14);
	Rod({62,-55,95},{62,-50,95},.5,Brass);
	Loft({5,-54,90.5},Paint(0xe4dab9),{{0,4,4},{.6,4.7,4.7},{9.5,5.3,5.3},{10,5.3,5.3},{10,4.9,4.9},{8,4.9,4.9}});
	Ring({5,-54,100.5},{5.22,0,0},{0,5.22,0},.36,Slate,24);
	Rod({5,-54,99},{5,-54,99.5},4.93,Paint(0x462b1f),20);
	Ring({10.3,-54,95.6},{3.1,0,0},{0,3.3,0},.7,Paint(0xe4dab9),16);
	Ring({5,-54,92.3},{4.8,0,0},{0,4.8,0},.44,Sage);

	// Built-in bookcase. The guide covers are separate movable objects.
	Block({41,-93,132},{79,5,83},Walnut);
	for (double X : {2.,80.}) Cushion({X,-81,133},{3,25,84},1.3,Oak);
	for (double Z : {93.,119.,150.,174.})
	{
		Block({41,-80,Z},{80,28,2.7},Walnut);
		Cushion({41,-65.7,Z},{81,2,2.8},.96,Birch);
	}
	for (double Z : {121.,157.})
	{
		Rod({3,-65,Z},{79,-65,Z},.47,Brass);
		for (double X : {3.,79.}) Rod({X,-70,Z},{X,-64,Z},.74,Brass);
	}
	Lamps.Block({41,-69,148.34},{72,1.35,.55},Linen);
	const FLinearColor Bindings[] = {Spice,Ink,Sage,Oak,Linen,Fabric(0x385b79)};
	FRandomStream Random(1983);
	for (int32 I=0; I<15; ++I)
	{
		const double X=6.+I*3.54, H=Random.FRandRange(16.f,22.f), Front=-69.-Random.FRandRange(0.f,1.8f);
		Cushion({X,Front-9.,94.5+H*.5},{3.32,18,H},.63,Bindings[I%6]);
		for (double Z : {98.,99.4,90.+H}) Block({X,Front+.08,Z},{2.5,.18,.35},Birch);
		Block({X,Front+.1,96.+H*.5},{1.4,.15,4},I%2 ? Linen : Walnut);
	}
	for (int32 I=0; I<3; ++I)
	{
		Cushion({66,-80.,97.5+I*6},{16,15,5.5},1.35,Bindings[3+I]);
		Block({66,-72.4,97.5+I*6},{14,.25,3.9},Linen);
	}
	for (int32 I=0; I<4; ++I)
	{
		Cushion({57,-79,153.+3.4*I},{28,18,3.2},.64,Bindings[5-I]);
		Block({57,-69.8,153.+3.4*I},{25,.45,2.2},Linen);
	}
	Plant(*this,{13,-78,151.5});

	// Overhead lockers and a continuous task light.
	Cushion({-68,-81,195},{294,36,41},4.,Walnut);
	for (int32 J=0; J<4; ++J)
	{
		const double X=-177.+J*72.;
		Cushion({X,-62,195},{71,3.6,36},1.6,Wood(0xc38d5e));
		Pull(*this,X,-60,183);
		for (double S : {-1.,1.}) Block({X+23*S,-59.9,211.},{6,1,1.7},Brass);
	}
	Lamps.Block({-59,-65,174.2},{112,1.8,1.},Linen);
	// Small jars tucked in a rail at the corner of the kitchen window.
	Block({-54,-87,108},{39,14,2},Oak);
	for (int32 J=0; J<3; ++J)
	{
		const double X = -67.+13.*J;
		Rod({X,-86,109},{X,-86,121},4.7,Bindings[J],16);
		Rod({X,-86,121},{X,-86,122.5},4.9,Oak,16);
		Block({X,-81.4,116},{4,.45,3.3},Linen);
	}
	Sweep({{-74,-90,113},{-74,-79,113},{-34,-79,113},{-34,-90,113}},.53,Brass);
}
