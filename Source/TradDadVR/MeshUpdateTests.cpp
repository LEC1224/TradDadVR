#include "ProtectionRack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbMesh.h"
#include "RackTestKit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

namespace
{
AActor* SpawnMeshProbe()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		AActor* Probe = Context.World()->SpawnActor<AActor>();
		if (!Probe) return nullptr;
		auto* Root = NewObject<USceneComponent>(Probe);
		Probe->SetRootComponent(Root);
		Root->RegisterComponent();
		return Probe;
	}
	return nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFoldTest, "TradDadVR.Climbing.Mesh.FoldedTube",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFoldTest::RunTest(const FString& Parameters)
{
	const FVector A(3., 1., 5.), B(8., 1., 5.);
	const FVector Points[] = {A, A, B, A, A};
	FClimbMesh Shape(45);
	Shape.Tube(Points, .53, FLinearColor::White, 8, FVector::UpVector, 0., 6.66);
	if (!TestEqual(TEXT("Duplicate guides preserve ring numbering"), Shape.P.Num(), 45)) return false;
	for (int32 J = 0; J < Shape.P.Num(); ++J)
	{
		const FVector Radius = Shape.P[J] - Points[J / 9];
		if (!TestTrue(TEXT("Folded rings keep their radius and outward normals"),
			Shape.N[J].IsNormalized() && Radius.Equals(.53 * Shape.N[J], .0001))) return false;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMeshReuseTest, "TradDadVR.Climbing.Mesh.StrandReuse",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMeshReuseTest::RunTest(const FString& Parameters)
{
	const FVector Points[] = {{0., 0., 0.}, {1., 1., 0.}, {1., 2., 3.}, {3., 1., 4.}};
	FClimbMesh Mesh(0);
	Mesh.Tube(Points, .53, FLinearColor::White, 8, FVector::UpVector, 0., 6.66);
	// A shorter lead uses the same allocations, with no trailing rings from
	// the previous frame. Reusing the knot must not leave the old paint or UVs.
	const auto Allocated = [&]()
	{
		return Mesh.P.GetAllocatedSize() + Mesh.N.GetAllocatedSize() + Mesh.UV.GetAllocatedSize() +
			Mesh.Colors.GetAllocatedSize() + Mesh.Indices.GetAllocatedSize();
	};
	const auto Bytes = Allocated();
	Mesh.Reset();
	TestEqual(TEXT("Clearing the arrays retains storage"), Allocated(), Bytes);
	FClimbMesh Fresh(0);
	for (auto* Shape : {&Mesh, &Fresh})
		Shape->Tube(MakeConstArrayView(Points + 1, 3), .53, FLinearColor::Blue, 8, FVector::RightVector,
			0., 6.66, FClimbMesh::ECaps::EndOnly);
	TestEqual(TEXT("A shorter strand fits the warmed buffers"), Allocated(), Bytes);
	return TestTrue(TEXT("All channels match a fresh build"), Mesh.P == Fresh.P && Mesh.N == Fresh.N &&
		Mesh.UV == Fresh.UV && Mesh.Colors == Fresh.Colors && Mesh.Indices == Fresh.Indices);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMeshTopologyTest, "TradDadVR.Climbing.Mesh.Topology",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMeshTopologyTest::RunTest(const FString& Parameters)
{
	AActor* Probe = SpawnMeshProbe();
	if (!TestNotNull(TEXT("Run in game world"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	auto* Mesh = NewObject<UProceduralMeshComponent>(Probe);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();
	FClimbMesh Shape(4);
	Shape.Face({}, {0., 1., 0.}, {1., 1., 0.}, {1., 0., 0.}, FVector::UpVector, FLinearColor::White);
	Shape.Upload(*Mesh);
	// Flip the diagonal. Counts alone cannot distinguish the two layouts.
	Shape.Indices = {0, 1, 3, 1, 2, 3};
	Shape.Upload(*Mesh);
	const auto* Section = Mesh->GetProcMeshSection(0);
	if (!TestNotNull(TEXT("Updated section"), Section)) return false;
	TestTrue(TEXT("Equal counts can have different triangles"),
		Section->ProcIndexBuffer.Num() == 6 && Section->ProcIndexBuffer[2] == 3 && Section->ProcIndexBuffer[3] == 1);
	Shape.P[0].Z = 1.;
	Shape.Upload(*Mesh);
	TestEqual(TEXT("Same layout updates positions"), Mesh->GetProcMeshSection(0)->ProcVertexBuffer[0].Position.Z, 1.);
	Shape.Rod({0., 0., 1.}, {0., 0., 2.}, .1, FLinearColor::White);
	Shape.Upload(*Mesh);
	TestEqual(TEXT("A longer strand replaces the active section"), Mesh->GetProcMeshSection(0)->ProcVertexBuffer.Num(), Shape.P.Num());
	TestEqual(TEXT("All updates keep one draw section"), Mesh->GetNumSections(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbHandMeshUpdateTest, "TradDadVR.Climbing.Mesh.HeldGrip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbHandMeshUpdateTest::RunTest(const FString& Parameters)
{
	auto* Skin = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Hands.M_Hands"));
	if (!TestNotNull(TEXT("Hand material"), Skin)) return false;
	for (bool bLeft : {false, true})
	{
		AActor* Probe = SpawnMeshProbe();
		if (!TestNotNull(TEXT("Run in game world"), Probe)) return false;
		ON_SCOPE_EXIT { Probe->Destroy(); };
		FClimbingHand Hand;
		Hand.Initialize(Probe, Probe->GetRootComponent(), Skin, bLeft);
		auto* Mesh = Probe->FindComponentByClass<UProceduralMeshComponent>();
		if (!TestNotNull(TEXT("Hand mesh"), Mesh)) return false;
		const auto* Section = Mesh->GetProcMeshSection(0);
		if (!TestNotNull(TEXT("Hand surface"), Section)) return false;
		TestEqual(TEXT("Sleeve, palm and five digits"), Section->ProcVertexBuffer.Num(), 2688);
		TestEqual(TEXT("Six closed strips"), Section->ProcIndexBuffer.Num(), 16056);

		constexpr float Dt = 1.f / 90.f;
		FTransform Palm(FVector(-30., 0., 140.));
		Hand.Update(Palm, {}, EClimbGrip::Free, Dt);
		for (EClimbGrip Grip : {EClimbGrip::Gear, EClimbGrip::Rope})
		{
			TestTrue(TEXT("Closing the hand starts a blend"), Hand.Update(Palm, {}, Grip, Dt));
			TestTrue(TEXT("The last blend frame updates the skin"), Hand.Update(Palm, {}, Grip, .1f));
			int32 Uploads = 0;
			for (int32 I = 1; I <= 30; ++I)
			{
				Palm = FTransform(FRotator(I, I * 2., I * 3.), FVector(-30., I * .5, 140. - I));
				Uploads += Hand.Update(Palm, {}, Grip, Dt);
			}
			TestEqual(TEXT("Carrying a tool or rope reuses the closed hand"), Uploads, 0);
			TestTrue(TEXT("The mesh still follows the controller"), Mesh->GetComponentTransform().Equals(Palm, .001));
			TestTrue(TEXT("The grip marks still update"), Hand.Update(Palm, {}, Grip, Dt, .5f));
			TestTrue(TEXT("The stamina bar still updates"), Hand.Update(Palm, {}, Grip, Dt, .5f, .8f));
			const auto Repainted = Section->ProcVertexBuffer;
			// Showing the hand after a menu forces a complete pose rebuild.
			Hand.SetVisible(false);
			Hand.SetVisible(true);
			Hand.Update(Palm, {}, Grip, Dt, .5f, .8f);
			if (!TestEqual(TEXT("The posed surface has the original size"),
				Section->ProcVertexBuffer.Num(), Repainted.Num())) return false;
			for (int32 I = 0; I < Repainted.Num(); ++I)
			{
				const auto& A = Repainted[I];
				const auto& B = Section->ProcVertexBuffer[I];
				if (A.Position != B.Position || A.Normal != B.Normal || A.Tangent.TangentX != B.Tangent.TangentX ||
					A.Tangent.bFlipTangentY != B.Tangent.bFlipTangentY || A.Color != B.Color || A.UV0 != B.UV0)
					return TestTrue(TEXT("Repainting matches a full hand rebuild"), false);
			}
		}
		FClimbContact Contact;
		Contact.Normal = -FVector::ForwardVector;
		Contact.Point = Palm.GetLocation();
		Hand.Update(Palm, Contact, EClimbGrip::Free, .1f);
		Palm.AddToTranslation(FVector::ForwardVector);
		TestTrue(TEXT("Movement against rock still deforms the skin"), Hand.Update(Palm, Contact, EClimbGrip::Free, Dt));
		// A planted palm can stay on the same patch while the controller
		// pivots. The cuff must follow the new wrist direction.
		const FVector Forearm = Section->ProcVertexBuffer[0].Position;
		Contact.WristAxis = Palm.GetUnitAxis(EAxis::Y);
		TestTrue(TEXT("A wrist turn can change the skin without moving the palm"),
			Hand.Update(Palm, Contact, EClimbGrip::Free, Dt) &&
			!Section->ProcVertexBuffer[0].Position.Equals(Forearm, .01));
		TestFalse(TEXT("Holding the new angle reuses the skin"), Hand.Update(Palm, Contact, EClimbGrip::Free, Dt));

		// Seat a shallow edge in palm space and inspect both mirrored skins.
		FClimbContact Edge;
		Edge.bLoaded = true;
		Edge.Tangent = Palm.TransformVectorNoScale(FVector(.47, 0., -.88));
		Edge.DepthCm = 2.4f;
		for (int32 I : {0, 1, 2, 3})
		{
			Edge.FingerDepth[I] = Edge.DepthCm;
			const FVector Goal = FClimbingHand::FingerBase(I, bLeft) + FVector(3., 0., -4.7);
			Edge.Pads[I] = Palm.TransformPosition(Goal);
		}
		// The last 16 rings belong to the thumb. Measure its joints on
		// the rendered mesh throughout the wrap and on the way back.
		auto Ring = [&](int32 N)
		{
			FVector Sum = FVector::ZeroVector;
			for (int32 J = 0; J < 16; ++J)
				Sum += Section->ProcVertexBuffer[Section->ProcVertexBuffer.Num() - (16 - N) * 16 + J].Position;
			return Sum / 16.;
		};
		auto ThumbPad = [&]()
		{
			const FVector Bones(FVector::Dist(Ring(1), Ring(5)), FVector::Dist(Ring(5), Ring(8)), FVector::Dist(Ring(8), Ring(15)));
			TestTrue(TEXT("Trigger pressure never stretches the thumb"), Bones.Equals({4.25, 3.15, 2.8}, .001));
			return Ring(12);
		};
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f);
		const auto Half = Section->ProcVertexBuffer;
		const FVector Open = ThumbPad();
		Edge.bFullCrimp = true;
		TestTrue(TEXT("Thumb starts moving on a stationary hand"), Hand.Update(Palm, Edge, EClimbGrip::Ledge, .06f));
		const FVector Between = ThumbPad();
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .1f);
		const FVector Wrapped = ThumbPad();
		const FVector Index = FClimbingHand::FingerBase(0, bLeft);
		TestTrue(TEXT("The thumb moves around the side and over the index"),
			FMath::Abs(Open.Y) > 4. && Between.Z > Open.Z && FMath::Abs(Between.Y) > 3.8 &&
			FMath::Abs(Wrapped.Y - Index.Y) < .5 && Wrapped.Z > 1. && Wrapped.X > Index.X);
		for (int32 J = 0; J < Half.Num() - 16 * 16; ++J)
			if (!Section->ProcVertexBuffer[J].Position.Equals(Half[J].Position, .001))
				return TestTrue(TEXT("The wrist and four fingers remain planted"), false);
		TestFalse(TEXT("A settled full crimp reuses the skin"), Hand.Update(Palm, Edge, EClimbGrip::Ledge, Dt));
		Edge.bFullCrimp = false;
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f);
		TestTrue(TEXT("Half crimp returns to the original pose"), ThumbPad().Equals(Open, .001));
		Edge.bMatching = true;
		TestTrue(TEXT("A neighbouring hand makes room for both thumbs"), Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f));
		const FVector Tucked = ThumbPad();
		TestTrue(TEXT("The resting thumb fits under the palm"), FMath::Abs(Tucked.Y) < 3. && Tucked.Z < -1.);
		Edge.bFullCrimp = true;
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f);
		TestTrue(TEXT("A match still allows a full crimp"), ThumbPad().Equals(Wrapped, .001));
		Edge.bFullCrimp = false;
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f);
		TestTrue(TEXT("The thumb returns under the palm while matched"), ThumbPad().Equals(Tucked, .001));
		Edge.bMatching = false;
		Hand.Update(Palm, Edge, EClimbGrip::Ledge, .2f);
		TestTrue(TEXT("Moving the other hand away frees the thumb"), ThumbPad().Equals(Open, .001));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbCuffBenchmark, "TradDadVR.Performance.Cuff",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbCuffBenchmark::RunTest(const FString& Parameters)
{
	AActor* Probe = SpawnMeshProbe();
	if (!TestNotNull(TEXT("Run in game world"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	FClimbingHand Hand;
	Hand.Initialize(Probe, Probe->GetRootComponent(),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Hands.M_Hands")), true);
	const FTransform Palm(FVector(-30., 0., 140.));
	constexpr float Dt = 1.f / 90.f;
	Hand.Update(Palm, {}, EClimbGrip::Rope, Dt);
	const auto* Mesh = Probe->FindComponentByClass<UProceduralMeshComponent>();
	if (!TestNotNull(TEXT("Hand mesh"), Mesh)) return false;
	// A settled rope grip whose two wrist indicators change independently.
	// Include submission to the procedural component in the game thread time.
	constexpr int32 Frames = 32;
	TArray<double, TInlineAllocator<5>> Times;
	for (int32 Pass = 0; Pass < 5; ++Pass)
	{
		const double Start = FPlatformTime::Seconds();
		int32 Uploads = 0;
		for (int32 I = 0; I < Frames; ++I)
			Uploads += Hand.Update(Palm, {}, EClimbGrip::Rope, Dt, (I / 6) * .2f, (Frames - I) / float(Frames));
		Times.Add((FPlatformTime::Seconds() - Start) * 1.e6 / Frames);
		TestEqual(TEXT("Every change reaches the cuff"), Uploads, Frames);
	}
	Times.Sort();
	AddInfo(FString::Printf(TEXT("Benchmark Cuff: median %.3f us/update for one settled hand"), Times[2]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRackMeshUpdateTest, "TradDadVR.Climbing.Mesh.RackedDraw",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRackMeshUpdateTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	AActor* Probe = SpawnMeshProbe();
	if (!TestNotNull(TEXT("Run in game world"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection"));
	if (!TestNotNull(TEXT("Hardware material"), Material)) return false;
	const FRack Rack{TestRackKit()};
	const FVector Eye(-50., 0., 163.);
	FModel Model;
	Model.Initialize(Probe, Material);
	for (int32 Copy : {8, NutCount + 4})
	{
		const auto& Size = Rack.Size(Copy);
		FPiece Piece;
		Piece.Head = Rack.Slot(Copy, Eye);
		TestTrue(TEXT("A new piece builds its hardware"), Model.Draw(Size, Piece, false, true));
		int32 Uploads = 0;
		for (int32 I = 1; I <= 90; ++I)
		{
			Piece.Head = Rack.Slot(Copy, Eye, FRotator(0., I, 0.).Quaternion());
			Uploads += Model.Draw(Size, Piece, I < 20, true);
		}
		TestEqual(TEXT("Turning and highlighting do not rebuild racked gear"), Uploads, 0);
		FTransform Slot = Piece.Head;
		Slot.SetScale3D(FVector(FRack::RackScale(Size)));
		TestTrue(TEXT("Compact piece follows the belt"), Model.Mesh->GetComponentTransform().Equals(Slot, .001));

		// Keep the same head rotation and cam width on pickup. Only the
		// quickdraw needs to turn back toward its world-space clipping gate.
		Piece.Trigger = 1.f;
		for (ELocation Location : {ELocation::InHand, ELocation::Placed})
		{
			Piece.Location = Location;
			if (Location == ELocation::Placed)
				Piece.Head = FTransform(FRotator(-25., 35., 71.), FVector(4., 1., 165.));
			TestTrue(TEXT("The draw reorients on pickup and placement"), Model.Draw(Size, Piece, false, true));
			const FTransform Frame = Model.Mesh->GetComponentTransform();
			TestTrue(TEXT("The tool returns to full size"), Frame.Equals(Piece.Head, .001));
			const FVector Gate = FQuickdraw(Piece.Head).Gate();
			const auto* Section = Model.Mesh->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("Tool surface"), Section)) return false;
			TestTrue(TEXT("The visible lower gate matches the clip test"),
				Section->ProcVertexBuffer.ContainsByPredicate([&](const FProcMeshVertex& V)
				{
					return FVector::DistSquared(Frame.TransformPosition(V.Position), Gate) < .5 * .5;
				}));
		}
		Piece = {};
		Piece.Head = Rack.Slot(Copy, Eye);
		TestTrue(TEXT("Returning a tilted piece restores racked geometry"), Model.Draw(Size, Piece, false, true));
	}
	return true;
}
#endif
