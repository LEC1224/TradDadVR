#include "Haller.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CragWall.h"
#include "GearTestPlacement.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHallerCornerTest, "TradDadVR.Climbing.Haller.Corners",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHallerCornerTest::RunTest(const FString& Parameters)
{
	constexpr auto Level = EClimbLevel::Haller;
	const Crag::FSurface Mesh;
	for (const int32 Index : {Haller::Tor, Haller::Mallorol})
	{
		const auto& Seam = Haller::Survey()[Index];
		const int32 Side = Index == Haller::Tor ? -1 : 1;
		const float Start = Index == Haller::Tor ? 2600.f : 370.f;
		int32 Rows = 0, Aligned = 0, Jams = 0, Cams = 0;
		for (float Z = Start; Z < Start + 890.f; Z += 10.f)
		{
			if (Seam.Exposure(Z) < 1.f) continue;
			// Read both banks and the floor from the wall builder. A slot
			// pointing down the bisector of the corner fails this test.
			auto Vertex = [&, Z](int32 Offset)
			{
				const auto Column = Crag::ColumnAt(Crag::HallerSeams[Index] + Offset, Level);
				FProcMeshVertex V;
				Haller::SetPoint(Mesh, V, Column, Z, 0.f, 0.f);
				return V.Position;
			};
			const FVector Mouth = Seam.Point(Z);
			const FVector Floor = Vertex(0);
			const FVector Into = (Floor - Mouth).GetSafeNormal();
			const FVector Lip = Vertex(Side * Crag::MouthColumn);
			const FVector Face = (Lip - Vertex(Side * Crag::FirstColumn)).GetSafeNormal();
			const FVector Bank = (Vertex(Side) - Lip).GetSafeNormal();
			if (!TestTrue(TEXT("Recess continues past the lip under one face"),
				Into.Y * Side < -.4 && Floor.Y > Vertex(-1).Y && Floor.Y < Vertex(1).Y &&
				(Into | Bank) > .99)) return false;
			++Rows;
			if ((Face | Bank) > .96) ++Aligned;

			// A straight insertion at the former world-X depth now meets
			// solid rock. Neither a hand nor a closed cam can occupy it.
			const FVector Wrong = Mouth + FVector(10., 0., 0.);
			FTransform Palm(FRotator(0., 0., 90.), Wrong);
			FClimbContact Hit;
			if (!TestTrue(TEXT("No through-rock hand or cam"),
				FClimbingHand::MeasureJam(Palm, false, EClimbGrip::Free, Hit, Level) == EClimbGrip::Free &&
				!Protection::FitsInHand(Seam, Protection::Catalogue()[15], FTransform(Wrong), 1.))) return false;

			Palm = FTransform(Into.ToOrientationQuat() * FRotator(19., 0., 90.).Quaternion(), Mouth + Into * 7.);
			const auto Grip = FClimbingHand::MeasureJam(Palm, false, EClimbGrip::Free, Hit, Level);
			if (Grip == EClimbGrip::HandJam && Hit.Quality > 0.f &&
				FClimbingHand::HasOpposition(Palm, false, Grip, Hit, Level))
			{
				const FVector2D Edges = Seam.Section(Mouth.X + 1.5, Z);
				if (!TestTrue(TEXT("Jam measures perpendicular width"),
					FMath::Abs(Hit.Width - (Edges.Y - Edges.X) * Into.X) < .02)) return false;
				++Jams;
			}
			for (int32 Id : {14, 15, 16})
			{
				Protection::FPiece Piece;
				if (!GearTestPlacement::Place(Seam, Protection::Catalogue()[Id], Z, false, Piece)) continue;
				++Cams;
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("Corner %d: %d/%d aligned sections, %d hand jams, %d cam seats"),
			Index, Aligned, Rows, Jams, Cams));
		TestTrue(TEXT("A continuous bank leads into the joint"), Rows > 40 && Aligned > Rows * .8);
		TestTrue(TEXT("Hands and cams load both inner faces"), Jams > 5 && Cams > 5);
	}
	return true;
}
#endif
