#include "VanMesh.h"

// The rope uses the same tiled braid and diameter as the live lead. Arc
// length drives the repeat, so the weave follows the turns around the peg.
void FVanMesh::HangRope(FClimbMesh& Rope)
{
	const FVector Centre(-82.,77.,150.);
	Cushion({-82,86,158},{32,5,15},2.1,Walnut);
	for (double S : {-1.,1.}) Rod({-82.+S*12,84,158},{-82.+S*12,82.8,158},.86,Brass);
	Rod({-82,84,158},{-82,69,159},2.32,Birch,18);
	Rod({-82,70,159},{-82,68,159},3.48,Walnut,18);
	Rod({-82,68,159},{-82,67.5,159},1.,Brass);
	FRandomStream Jitter(771);
	// A hank over a turned peg. Successive turns pack in layers at
	// the top, then fan out below the binding as the bights settle.
	for (int32 J=0; J<32; ++J)
	{
		const double Row = J/8, Lane = J%8 - 3.5;
		const double Depth = Lane*1.14, Top = 3.1+1.12*Row;
		const double R = 7.6+1.74*Row+Jitter.FRandRange(-1.6f,1.6f);
		const double Length = 61.-Row*3.1+Jitter.FRandRange(-6.f,6.f);
		const double Lean = Jitter.FRandRange(-3.5f,3.5f);
		const double Twist = Jitter.FRandRange(-2.4f,2.4f);
		const auto Colour = Shade(FLinearColor::White,.66+.10*Row-.077*Lane);
		TArray<FVector,TInlineAllocator<52>> Path;
		for (int32 K=0; K<=12; ++K)
		{
			const double A = K*UE_DOUBLE_PI/12.;
			Path.Add(Centre+FVector(-Top*FMath::Cos(A),Depth,9.3+Top*FMath::Sin(A)));
		}
		auto Side = [&](double T, double S)
		{
			const double Spread = FMath::SmoothStep(.18,.92,T);
			return Centre + FVector(S*FMath::Lerp(Top,R,Spread)+Lean*T*T,Depth+Twist*Spread,
				FMath::Lerp(9.3,-Length+R,T));
		};
		for (int32 K=1; K<=10; ++K) Path.Add(Side(K/10.,1.));
		for (int32 K=1; K<=16; ++K)
		{
			const double A = K*UE_DOUBLE_PI/16.;
			Path.Add(Centre+FVector(Lean+R*FMath::Cos(A),Depth+Twist+.75*FMath::Sin(A),-Length+R-R*FMath::Sin(A)));
		}
		for (int32 K=9; K>=0; --K) Path.Add(Side(K/10.,-1.));
		Rope.Tube(Path,.536,Colour,8,FVector::RightVector,0.,6.66,ECaps::None);
	}
	// The seven turns of binding are a single pitched helix. The two
	// taped ends tuck through it and hang down against the bundle.
	TArray<FVector> Wrap;
	for (int32 K=0; K<=7*24; ++K)
	{
		const double A = K*UE_DOUBLE_PI/12.;
		Wrap.Add(Centre+FVector(7.7*FMath::Cos(A),5.37*FMath::Sin(A),2.-K*1.08/24.));
	}
	Rope.Tube(Wrap,.55,FLinearColor::White,8,FVector::UpVector,0.,6.66);
	for (double S : {-1.,1.})
	{
		const FVector Tip = Centre+FVector(S*6.,-6.,S>0 ? -29. : -36.);
		const FVector Tail[] = {Centre+FVector(0,0,3),Centre+FVector(S*3,-4,-4),
			Centre+FVector(S*4,-6,-8),Centre+FVector(S*6.6,-7,-13),Tip+FVector(0,0,4),Tip};
		Rope.Tube(Tail,.54,FLinearColor::White,8,FVector::RightVector,0.,6.66);
		Rod(Tip,Tip+FVector(0,0,2.5),.57,Ink);
		Rod(Tip+FVector(0,0,1.6),Tip+FVector(0,0,2.35),.59,Linen);
	}
}

// Local to the swivel. Its padded back rests against the seat, the tie-in
// points roll forward and the two leg cuffs fall over the edge of the pad.
void FVanMesh::RestingHarness()
{
	const auto Binding = Fabric(0x152b36), Pad = Fabric(0x187577), Tape = Fabric(0x4ab3aa);
	const auto Loop = Fabric(0xf66b26), Stitch = Fabric(0xe4cc85);
	const FVector Side(0,1,0);
	// A tapered foam sandwich with a dark inner lining, bound edges,
	// load-bearing webbing and narrow woven selvedges.
	auto Band = [&](FVector Centre, double RX, double RY, double Tilt, double Height, bool Waist)
	{
		const FVector Along(FMath::Cos(Tilt),0,-FMath::Sin(Tilt));
		const FVector High = Along ^ Side;
		auto Point = [&](double U, double V, double Depth)
		{
			const double A = U*2.*UE_DOUBLE_PI, X = FMath::Cos(A), Y = FMath::Sin(A);
			const double H = Height*(1.-.44*X);
			const FVector Out = (Along*(X/ RX)+Side*(Y/RY)).GetSafeNormal();
			return Centre + Along*(RX*X) + Side*(RY*Y)
				+ High*(V*H+.54*FMath::Sin(2.*A)) + Depth*Out;
		};
		const int32 Steps = Waist ? 52 : 32;
		Sheet(Steps,4,Pad,[&](double U,double V){return Point(U,2*V-1,.76-.9*FMath::Square(V-.5));});
		Sheet(Steps,3,Fabric(0x35535b),[&](double U,double V){return Point(U,2*V-1,-.62);},true);
		for (double E : {-1.,1.})
		{
			Sheet(Steps,1,Binding,[&](double U,double V){return Point(U,E,V*1.22-.63);}, E>0);
			TArray<FVector,TInlineAllocator<56>> Trim;
			for (int32 I=0; I<=Steps; ++I) Trim.Add(Point(double(I)/Steps,E,.49));
			Tube(Trim,Waist ? .34 : .24,Tape,6);
			for (int32 I=0; I<Steps; ++I)
				Rod(Point(double(I)/Steps,E*.76,.76),Point((I+.55)/Steps,E*.76,.76),.066,Stitch,4);
		}
		Sheet(Steps,1,Binding,[&](double U,double V){return Point(U,(V-.5)*.8,.89);});
		if (Waist)
			Sheet(Steps,1,Tape,[&](double U,double V){return Point(U,(V-.5)*.22,.96);});
	};
	Band({1,0,74.5},15.6,20.2,.51,4.95,true);

	for (double S : {-1.,1.})
	{
		Band({20.+S*1.5,10.8*S,59.7+.5*S},12.,8.88,.21+.08*S,2.52,false);
		// Rear elastic risers, padded gear loops, and their reinforced roots.
		Sweep({{-11,10*S,79},{-9,11*S,71},{-3,13*S,64},{10,13*S,62}},.25,Binding,7,Side,1.3);
		Sweep({{-7,17*S,79},{-7,20.5*S,76},{-4,23.5*S,70},{2,24.5*S,66},
			{9,23*S,66},{12,19*S,68},{12,15*S,69}},.54,Binding);
		Sweep({{-4,23.5*S,70},{2,24.5*S,66},{9,23*S,66}},.63,Tape);
		for (const FVector& A : {FVector(-7,17.4*S,79),FVector(12,15.2*S,69)})
			Cushion(A,{2.8,2.7,4.3},.72,Binding,FRotator(-30,0,0));
		// Aluminium double-back adjusters over the two free ends.
		const FVector B(14.9,8.2*S,68.3);
		const FVector T(-.36*S,.92,.16*S), H(.45,0,.89);
		Sweep({B-T*1.8-H*1.9,B+T*1.8-H*1.9,B+T*2.-H*1.6,B+T*2.+H*1.6,
			B+T*1.8+H*1.9,B-T*1.8+H*1.9,B-T*2.+H*1.6,B-T*2.-H*1.6,B-T*1.8-H*1.9},
			.38,Chrome);
		Rod(B-H*1.7,B+H*1.7,.4,Chrome);
		Sweep({B,B+FVector(1,2*S,0),{15,13*S,67},{17,15*S,64},{20,16*S,63}},
			.23,Binding,8,H,1.42);
		for (int32 I=0; I<3; ++I)
		{
			const FVector Bar(18.+I*.53,15.6*S,64.);
			Rod(Bar-H,Bar+H,.1,Stitch,5);
		}
		// Leg bridges from the padded thigh loops to the lower tie-in.
		Sweep({{24,2.5*S,59},{23,4*S,61},{21,2.5*S,62},{20,0,62}},
			.38,Pad,8,Side,1.38);
		Cushion({27,17.8*S,58},{3.2,2,3},.63,Chrome,FRotator(0,-S*25,0));
		Cushion({27,18.3*S,58},{1.6,1.5,3.25},.38,Binding);
	}

	// Contrasting belay loop links the reinforced waist and leg bridges.
	Sweep({{15,0,69},{17,0,71},{18,0,70},{18,0,65},{16,0,64},{14,0,66},{15,0,69}},
		.36,Binding,8,Side,1.68);
	Sweep({{15,0,67},{16,0,68},{19,0,67},{22,0,64},{23,0,62},{22,0,60},
		{20,0,59},{18,0,60},{18,0,63},{15,0,67}},.34,Loop,8,Side,1.16);
	for (int32 I=0; I<3; ++I)
		Rod({20.16+I*.44,-.92,66.4-I*.45},{20.16+I*.44,.92,66.4-I*.45},.11,Binding,5);

	// Pear-shaped screwgate on the near gear loop, with a knurled sleeve.
	const FVector A(5,24.4,66);
	auto Hook = [A](double X, double Z) { return A + FVector(X-Z*.47, -.68*X-Z*.18, Z); };
	Sweep({Hook(3,-2),Hook(2.5,.4),Hook(1,1.2),Hook(-1.6,1.2),Hook(-3,.5),Hook(-3.3,-1),
		Hook(-1.3,-8),Hook(-.6,-9),Hook(1,-9),Hook(1.7,-8),Hook(2,-7)},.58,Chrome,10);
	Rod(Hook(2,-7),Hook(3,-2),.49,Chrome);
	Rod(Hook(2.5,-4.5),Hook(3,-2),.79,Brass);
	for (int32 I=0; I<4; ++I)
		Rod(Hook(2.55+I*.1,-4.25+.5*I),Hook(2.58+I*.1,-4.1+.5*I),.82,Binding);

	// Relax the open cuffs over the front seam and tip the back of the
	// waist into the upholstery. Bend the trim and the webbing together.
	for (FVector& Q : P)
	{
		const double Left = FMath::SmoothStep(-6.,7.,Q.Y);
		Q.Z -= (5.5+3.*Left)*FMath::SmoothStep(24.,34.,Q.X);
		Q.Z -= (.75+2.6*Left)*FMath::SmoothStep(63.,78.,Q.Z);
		Q.X -= 2.5*FMath::SmoothStep(69.,82.,Q.Z);
		Q.Y += 1.65*FMath::Sin((Q.X-10.)*.18);
	}
}
