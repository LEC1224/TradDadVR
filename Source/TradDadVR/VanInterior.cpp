#include "VanMenu.h"
#include "CampMesh.h"

#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FCamper : FCampMesh
{
	const FLinearColor Cedar = Paint(0xbc7340), Pine = Paint(0xe4ac70), Edge = Paint(0x77412c);
	const FLinearColor Cream = Paint(0xffedcb), Moss = Paint(0x34716a), Rust = Paint(0xce5025);
	const FLinearColor Charcoal = Paint(0x202c30), Enamel = Paint(0xebe4ca, .06f), Metal = Paint(0xa6b6b5, .47f);

	void Shell()
	{
		// Insulated van floor, tongue-and-groove lining and roof ribs.
		Cushion({0., 0., -17.}, {475., 211., 30.}, 9., Moss);
		for (int32 I = -7; I <= 7; ++I)
		{
			Block({0., I * 13., -1.}, {461., 12.8, 2.}, Cedar * (.84f + .06f * (I % 3)));
			Block({0., I * 13., 219.}, {463., 12.86, 2.}, Pine * (.96f + .036f * (I % 4)));
		}
		Cushion({0., 0., 224.}, {474., 212., 10.}, 4.5, Enamel);
		for (double X : {-216., -111., -8., 95., 205.})
			Cushion({X, 0., 216.}, {6., 196., 4.}, 1.8, Cedar);
		// Skylight with a vent and two sliding latches.
		Block({18., 0., 215.}, {57., 62., 2.}, Cream);
		Block({18., 0., 213.}, {49., 54., 2.}, Charcoal);
		for (int32 J = -5; J <= 5; ++J)
			Block({18. + J * 4.2, 0., 211.}, {3.5, 50., 1.5}, Enamel, FRotator(19., 0., 0.));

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
				Block({-12., S * 95., 6. + I * 11.6}, {432., 3., 11.25}, Pine * (.92f + (I % 3) * .04f));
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
		// A framed sliding window, pull bar and horizontal exterior track.
		for (double X : {-53., 71.})
			Cushion({X, 104., 92.}, {4., 7., 208.}, 1.6, Charcoal);
		for (double Z : {-9., 99., 179.})
			Block({9., 105., Z}, {126., 5., 5.}, Charcoal);
		Block({9., 105., 37.}, {120., 4., 85.}, Moss);
		Block({9., 105., 88.}, {120., 4., 12.}, Enamel);
		Block({9., 105., 95.}, {120., 4., 3.5}, Rust);
		Block({-130., 106., 80.}, {151., 4., 3.}, Charcoal);
		Cushion({9., 112., -30.}, {130., 23., 5.}, 2., Charcoal);
		for (double Y : {92., 108.})
		{
			const double Out = Y < 100. ? -6. : 6.;
			Cushion({53., Y, 75.}, {13., 3., 26.}, 1.3, Charcoal);
			Sweep({{53., Y, 65.}, {53., Y + Out, 67.}, {53., Y + Out, 83.}, {53., Y, 85.}}, 1.45, Metal);
		}
		// Dashboard, steering column, mirror, visors and windscreen seals.
		Cushion({203., 0., 94.}, {53., 191., 25.}, 8., Charcoal);
		for (int32 J = -3; J <= 3; ++J) Block({176., J * 3., 95.}, {1., 1.2, 12.}, Metal);
		Rod({193., -49., 91.}, {165., -49., 103.}, 5., Charcoal);
		const FVector Hub(165., -49., 103.);
		const FVector Tilt(8., 0., 17.);
		Ring(Hub, Tilt, {0., 19., 0.}, 1.8, Charcoal);
		Cushion(Hub, {6., 13., 9.}, 2., Charcoal);
		Rod(Hub, Hub - Tilt, 2., Metal);
		Rod(Hub - FVector(0., 18., 0.), Hub + FVector(0., 18., 0.), 2., Metal);
		for (double S : {-1., 1.})
		{
			Rod({225., S * 92., 103.}, {225., S * 92., 177.}, 5., Charcoal);
			Cushion({218., S * 49., 172.}, {3., 66., 16.}, 1.45, Cream);
		}
		Rod({210., 0., 180.}, {202., 0., 161.}, 1., Charcoal);
		Cushion({202., 0., 160.}, {4., 29., 11.}, 1.8, Charcoal);
		Block({199.9, 0., 160.}, {.5, 26., 8.}, Paint(0x78949a, .38f));
	}

	void Chair(FVector C, double Yaw, FLinearColor Fabric)
	{
		const FRotator R(0., Yaw, 0.);
		auto P0 = [&](double X, double Y, double Z) { return C + R.RotateVector({X, Y, Z}); };
		Rod(C, P0(0., 0., 39.), 17., Charcoal, 16);
		Rod(P0(0., 0., 37.), P0(0., 0., 42.), 23., Metal, 18);
		Cushion(P0(0., 0., 51.), {60., 55., 19.}, 8., Fabric, R);
		Cushion(P0(-28., 0., 92.), {15., 55., 77.}, 6., Fabric, FRotator(9., Yaw, 0.));
		Cushion(P0(-19., 0., 94.), {6., 39., 54.}, 2.8, Fabric * 1.4f, FRotator(9., Yaw, 0.));
		for (double S : {-1., 1.})
		{
			Cushion(P0(-21., 24. * S, 88.), {20., 10., 67.}, 4., Fabric, R);
			Cushion(P0(1., 24. * S, 59.), {52., 8., 9.}, 3.7, Fabric, R);
			Rod(P0(-33., 9. * S, 125.), P0(-33., 9. * S, 144.), 1.5, Metal);
			for (int32 I = 0; I < 6; ++I)
				Rod(P0(-16.5, 16. * S, 75. + I * 6.), P0(-16.5, 16. * S, 78. + I * 6.), .16, Pine);
		}
		Cushion(P0(-33., 0., 147.), {17., 37., 26.}, 6., Fabric, R);
	}

	void Kitchen()
	{
		Block({-26., -75., 43.}, {172., 46., 86.}, Moss);
		for (int32 J = 0; J < 4; ++J)
		{
			const double X = -89. + J * 42.;
			Cushion({X, -51., 44.}, {40., 3., 73.}, 1.4, Paint(0x48867b));
			Sweep({{X - 6., -49., 70.}, {X - 6., -46., 70.}, {X + 6., -46., 70.}, {X + 6., -49., 70.}},
				.65, Metal);
		}
		Cushion({-24., -70., 88.}, {182., 58., 5.}, 2., Pine);
		Block({-24., -41., 87.}, {178., 1., 1.}, Edge);
		// Recessed sink, gooseneck tap, chopping board and striped towel.
		Cushion({-82., -72., 90.5}, {41., 34., 2.}, .95, Metal);
		Cushion({-82., -72., 91.}, {34., 28., 2.}, .95, Charcoal);
		Sweep({{-82., -91., 91.}, {-82., -91., 112.}, {-82., -88., 117.},
			{-82., -80., 118.}, {-82., -76., 115.}, {-82., -76., 111.}}, 1.25, Metal);
		Cushion({-25., -62., 91.5}, {46., 35., 2.}, .95, Cedar, FRotator(0., -8., 0.));
		Block({-63., -40., 76.}, {17., 1., 30.}, Cream);
		for (double Z : {64., 66., 71.}) Block({-63., -39.4, Z}, {17., .3, 1.}, Rust);

		// Enamel bowl with a flared rim, tomato stew, herbs and a spoon.
		const FVector Bowl(-25., -61., 92.5);
		for (int32 J = 0; J < 12; ++J)
		{
			const double Z = J * .68;
			Rod(Bowl + FVector(0., 0., Z), Bowl + FVector(0., 0., Z + .71),
				6.5 + 6. * FMath::Sqrt(J / 11.), J == 11 ? Moss : Cream, 32);
		}
		Rod(Bowl + FVector(0., 0., 8.), Bowl + FVector(0., 0., 8.3), 11.6, Paint(0xb6451c), 32);
		FRandomStream Random(1983);
		for (int32 J = 0; J < 32; ++J)
		{
			const double R = Random.FRandRange(1.f, 9.f);
			Cushion(Bowl + FVector(R * FMath::Cos(2.4 * J), R * FMath::Sin(2.4 * J), 8.37),
				{1.8, 1.2, .8}, .38, J % 4 == 0 ? Paint(0x4c883a) : J % 2 ? Paint(0xff9928) : Paint(0xf6d573),
				FRotator(0., 33. * J, 0.));
		}
		Rod(Bowl + FVector(4., 3., 8.), Bowl + FVector(16., 9., 20.), .59, Metal);
		Rod({5., -58., 90.5}, {5., -58., 102.}, 5., Rust, 18);
		Rod({5., -58., 101.8}, {5., -58., 102.2}, 4.45, Edge, 18);
		Ring({10., -58., 96.}, {3.7, 0., 0.}, {0., 0., 4.}, .84, Rust, 16);

		// A face-out display shelf above a row of journals and field guides.
		Block({41., -94., 133.}, {79., 4., 81.}, Edge);
		for (double X : {2., 80.}) Block({X, -80., 133.}, {3., 27., 81.}, Cedar);
		for (double Z : {94., 119., 150., 172.})
			Block({41., -80., Z}, {80., 28., 3.}, Pine);
		for (double Z : {96., 121., 152.}) Block({41., -65., Z}, {80., 2., 2.6}, Edge);
		const FLinearColor Bindings[] = {Rust, Moss, Charcoal, Pine, Cream, Paint(0x417399)};
		for (int32 J = 0; J < 15; ++J)
		{
			const double X = 7. + J * 3.68, H = Random.FRandRange(15., 21.);
			Cushion({X, -79., 95.5 + H * .5}, {3.35, 18., H}, .47, Bindings[J % 6]);
			for (double Z : {99., 100.5, 91. + H}) Block({X, -69.9, Z}, {2.7, .27, .38}, Cream);
		}
		for (int32 J = 0; J < 4; ++J)
			Block({27., -79., 153. + 3. * J}, {32., 19., 2.9}, Bindings[5 - J]);
		Rod({63., -80., 151.}, {63., -80., 161.}, 7., Rust, 16);
		for (int32 J = 0; J < 11; ++J)
		{
			const FVector V(9. * FMath::Cos(J * 2.4), 9. * FMath::Sin(J * 2.4), 1. + J % 5);
			Sweep({{63., -80., 161.}, FVector(63., -80., 164.) + V * .55, FVector(63., -80., 162.) + V},
				.52, Paint(J % 2 ? 0x658442 : 0x80a552), 6, FVector::RightVector, 2.35);
		}
	}

	void Bunk()
	{
		Block({-171., 0., 30.}, {110., 191., 60.}, Cedar);
		Cushion({-171., 0., 67.}, {113., 190., 15.}, 6., Cream);
		Cushion({-173., -22., 76.}, {110., 132., 11.}, 4., Moss);
		for (double Y : {-73., -68., 14., 18., 33.}) Block({-173., Y, 81.6}, {101., 2., .45}, Pine);
		for (double X : {-196., -148.}) Cushion({X, 65., 82.}, {46., 48., 17.}, 8., Cream, FRotator(0., X, 0.));
		// Woven runner and a coiled lead hanging at the foot of the bunk.
		Block({-16., 14., .35}, {185., 75., .62}, Rust);
		for (int32 J = -4; J <= 4; ++J)
		{
			const double X = -16. + J * 20.;
			for (double S : {-1., 1.})
				Sweep({{X - 4., 14. + S * 34., .73}, {X + 3., 14. + S * 17., .73}, {X - 4., 14., .73}},
					.09, J % 2 ? Cream : Pine, 4, FVector::ForwardVector, 1.6);
		}
		for (int32 J = 0; J < 11; ++J)
			Ring({-80. + .55 * J, 88. - J * .67, 117.}, {17. - .38 * J, 0., 0.}, {0., 0., 38. - .76 * J},
				.56, J % 2 ? Rust : Pine, 34);
		Cushion({-78., 92., 178.}, {8., 4., 7.}, 1.5, Edge);
		Sweep({{-78., 91., 179.}, {-78., 85., 179.}, {-78., 85., 147.}, {-78., 79., 146.},
			{-78., 78., 155.}}, .9, Metal);
		for (int32 I = 0; I < 5; ++I)
			Rod({-90., 80., 136. + I}, {-65., 80., 136. + I}, .55, Rust);
		// Gathered curtains on the rear doors.
		Rod({-220., -92., 171.}, {-220., 92., 171.}, 1.3, Metal);
		for (double S : {-1., 1.})
		for (int32 I = 0; I < 10; ++I)
			Cushion({-218. + 3. * (I % 2), S * (91. - 4. * I), 133.}, {5., 7., 78. - I % 3},
				2., I % 2 ? Moss : Paint(0x468d83));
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

void FVanMenu::BuildVan(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Mist)
{
	Van.Initialize(Owner, Surface);
	Harness.Initialize(Owner, Surface);
	Steam.Initialize(Owner, Mist);
	Bulbs.Initialize(Owner, Surface);
	FCamper Room;
	Room.Shell();
	Room.Chair({127., -48., 0.}, 0., Room.Paint(0x43615f));
	Room.Chair({Seat.X + 9., Seat.Y + 4., 0.}, -152., Room.Paint(0xb86841));
	Room.Kitchen();
	Room.Bunk();
	Room.Fingerboard();

	// Leg loops and belay webbing rest on the swivelling seat under the
	// same waist belt and stitched hip loops worn by the player.
	Harness.BuildBelt(4, 4);
	Harness.Mesh->SetWorldTransform(FTransform(FRotator(0., -151., 0.), Seat + FVector(0., 0., 52.)) * Site);
	for (double S : {-1., 1.})
	{
		const FVector C = Seat + FVector(-17., S * 11. - 5., -8.);
		Room.Ring(C, {13., 1., -2.}, {1., 9., 0.}, 1.35, Room.Charcoal);
		Room.Ring(C + FVector(0., 0., 1.), {13., 1., -2.}, {1., 9., 0.}, .56, Room.Moss);
		Room.Sweep({C + FVector(0., S * 9., 0.), C + FVector(9., S * 6., 0.), Seat - FVector(8., 4., 2.)},
			.42, Room.Moss, 8, FVector::RightVector, 1.5);
	}

	FCampMesh Lights;
	for (double S : {-1., 1.})
	{
		FVector Last = FVector::ZeroVector;
		for (int32 I = 0; I <= 32; ++I)
		{
			const double T = (I % 8) / 8.;
			const FVector Point(-219. + I * 13., S * 80., 213. - 42. * T * (1. - T));
			if (I) Room.Rod(Last, Point, .27, Room.Charcoal, 5);
			if (I % 2)
			{
				Room.Rod(Point, Point + FVector(0., 0., -2.), 1.05, Room.Charcoal);
				Lights.Cushion(Point + FVector(0., 0., -3.2), {2.85, 2.85, 3.4}, 1.38, Room.Cream);
			}
			Last = Point;
		}
	}
	Lights.Upload(*Bulbs.Mesh.Get());
	Bulbs.Highlight(FLinearColor(1.f, .61f, .22f, 1.f));
	Bulbs.Mesh->SetWorldTransform(Site);
	Room.Upload(*Van.Mesh.Get());
	Van.Mesh->SetWorldTransform(Site);
	Steam.Material->SetScalarParameterValue(TEXT("Opacity"), .33f);
}
