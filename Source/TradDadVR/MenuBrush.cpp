#include "MenuBrush.h"

#include "CampMesh.h"
#include "Components/WidgetComponent.h"

void FMenuBrush::FRay::Sample(const FTransform& Grip, const FTransform& Point, bool bTracked, float Pull)
{
	bValid = bTracked;
	bClicked = bTracked && !bDown && Pull >= .56f;
	bDown = !bTracked || Pull >= (bDown ? .26f : .56f);
	if (!bTracked) return;
	Base = Grip.GetLocation();
	Origin = Point.GetLocation();
	Aim = Point.GetUnitAxis(EAxis::X);
}

void FMenuBrush::Initialize(AActor* Owner, UMaterialInterface* Material)
{
	const auto Rubber = FCampMesh::Paint(0x142629), Chalk = FCampMesh::Paint(0xfff4db);
	const auto Lacquer = FCampMesh::Paint(0xe95920), Teal = FCampMesh::Paint(0x167874);
	const auto Alloy = FCampMesh::Paint(0xafc2c1), Cane = FCampMesh::Paint(0xd88740);
	// The panel can be in front of rock even with the player against
	// the wall. Composite the brush in front of the same overlay.
	auto Mount = [&](Protection::FModel& Model, FCampMesh& Shape, int32 Order)
	{
		Model.Initialize(Owner,Material);
		Model.Mesh->SetVisibility(false);
		Model.Mesh->SetTranslucentSortPriority(Order);
		Shape.Upload(*Model.Mesh);
	};
	FCampMesh End;
	// Forward-facing boar-hair tufts, a striped beech spine and a bolt
	// through the angled socket. The top tuft ends at local (0,0,0).
	FRandomStream Random(345);
	for (int32 Row=0; Row<12; ++Row)
	for (int32 J=-2; J<=2; ++J)
	{
		const double Z=-Row*.39-.12;
		const double X=Row==0 ? 0. : Random.FRandRange(-.36f,-.08f);
		const FVector A(-2.18,J*.34,Z);
		const FVector B(X,J*.42,Z+Random.FRandRange(-.04f,.04f));
		End.Rod(A,B,.19,Row%4==0 ? Chalk : End.Paint(J%2 ? 0xd5a56d : 0xf3cb8f),6);
		End.Rod(FMath::Lerp(A,B,.74),B,.21,Chalk,6);
	}
	End.Cushion({-2.52,0,-2.36},{1.15,2.1,5.55},.43,Cane);
	End.Cushion({-3.1,0,-1.8},{.13,.34,3.55},.05,Lacquer);
	End.Rod({-3.,0.,-5.7},{-2.5,0.,-4.},.81,Rubber,12);
	End.Rod({-2.8,-1.1,-4.6},{-2.8,1.1,-4.6},.37,Alloy);
	End.Rod({-4.65,0.,-5.5},{-2.9,0.,-5.5},.84,Lacquer,12);
	End.Rod({-4.8,0.,-5.5},{-4.35,0.,-5.5},.87,Rubber,12);
	Mount(Head,End,21);

	// Only the telescoping section stretches. Keep the handle wrap,
	// locking collars and brush head at a fixed scale for each reach.
	FCampMesh Pole;
	Pole.Rod({48,0,0},{100,0,0},.49,Alloy,12);
	Pole.Rod({45,0,0},{49,0,0},.75,Rubber,12);
	Pole.Rod({46,0,0},{47,0,0},.78,Lacquer,12);
	Pole.Rod({0,0,0},{45,0,0},.66,Teal,12);
	Pole.Rod({0,0,.62},{45,0,.62},.067,Chalk,5);
	Mount(Shaft,Pole,22);

	FCampMesh Grip;
	Grip.Rod({5,0,0},{9,0,0},.96,Lacquer,14);
	Grip.Rod({7.8,0,0},{8.5,0,0},1.04,Rubber,14);
	Grip.Rod({-8,0,0},{6,0,0},1.36,Rubber,16);
	for (int32 I=0; I<10; ++I)
	{
		const double A=4.9-I*1.27;
		Grip.Rod({A,0,0},{A+.96,0,0},1.42,I==0 || I==9 ? Lacquer : Teal,14);
	}
	for (int32 I=0; I<9; ++I)
	{
		const double A=4.76-I*1.27;
		Grip.Rod({A,0,0},{A+.2,0,0},1.44,Rubber,14);
	}
	Grip.Rod({-9,0,0},{-7.5,0,0},1.58,Rubber,14);
	Mount(Handle,Grip,23);
}

void FMenuBrush::Hide()
{
	for (auto* Part : {&Head,&Shaft,&Handle})
		if (Part->Mesh.IsValid() && Part->Mesh->IsVisible()) Part->Mesh->SetVisibility(false);
}

void FMenuBrush::Reset()
{
	Hide();
	for (auto& Ray : Rays) Ray = {};
}

void FMenuBrush::Draw(const FVector& Grip, const FVector& Tip)
{
	if (!Head.Mesh.IsValid()) return;
	const FVector Line=Tip-Grip;
	const double Length=Line.Size();
	if (Length<3.) { Hide(); return; }
	// Place the pole below the text, with the bristles angled back up
	// to the aim point. Shorten it for pages close to the player's hand.
	const double Size=FMath::Clamp(Length/87.,.34,1.);
	// Cant the head so the tufts remain visible when looking straight
	// down the pole. Rotate about the contact, not the socket.
	const auto Facing=FRotationMatrix::MakeFromXZ(Line,FVector::UpVector).ToQuat() *
		FRotator(0.,Active ? -38. : 38.,0.).Quaternion();
	const double HeadScale=Size*1.18;
	const FVector Socket=Tip + Facing.RotateVector(FVector(-4.52,0.,-5.5)*HeadScale);
	const FVector Span=Socket-Grip;
	const auto Axis=FRotationMatrix::MakeFromXZ(Span,FVector::UpVector).ToQuat();
	const double HandleScale=FMath::Min(Size,Span.Size()/10.);
	Handle.Mesh->SetWorldTransform(FTransform(Axis,Grip,FVector(HandleScale)));
	Shaft.Mesh->SetWorldTransform(FTransform(Axis,Grip,FVector(Span.Size()/100.,Size,Size)));
	Head.Mesh->SetWorldTransform(FTransform(Facing,Tip,FVector(HeadScale)));
	for (auto* Part : {&Head,&Shaft,&Handle}) Part->Mesh->SetVisibility(true);
}


bool FMenuBrush::Intersect(const FRay& Ray, const FTransform& Panel, FVector2D Size, FHit& Out)
{
	if (!Ray.bValid) return false;
	const FVector Normal=Panel.GetUnitAxis(EAxis::X);
	const double Incidence=Ray.Aim|Normal;
	if (Incidence>-.04) return false;
	const double Distance=((Panel.GetLocation()-Ray.Origin)|Normal)/Incidence;
	if (Distance<0. || Distance>240.) return false;
	const FVector Contact=Ray.Origin+Ray.Aim*Distance;
	const FVector Local=Panel.InverseTransformPosition(Contact);
	const FVector2D Pixel=Size*.5-FVector2D(Local.Y,Local.Z);
	if (Pixel.X<0. || Pixel.Y<0. || Pixel.X>=Size.X || Pixel.Y>=Size.Y) return false;
	Out.World=Contact;
	Out.Pixel=Pixel;
	return true;
}

FMenuBrush::FHit FMenuBrush::Point(TConstArrayView<UWidgetComponent*> Pages)
{
	FHit Best;
	// Keep the pointing hand while it is on the page. A fresh trigger
	// pull over a target always takes precedence, including on the left.
	for (int32 I : {Active,1-Active})
	{
		const auto& Ray=Rays[I];
		if (!Ray.bValid || (Best.IsValid() && !Ray.bClicked)) continue;
		double Nearest=DBL_MAX;
		for (const auto* Page : Pages)
		{
			if (!Page || !Page->IsVisible()) continue;
			FHit Hit;
			if (!Intersect(Ray,Page->GetComponentTransform(),Page->GetDrawSize(),Hit)) continue;
			const double D=FVector::DistSquared(Hit.World,Ray.Origin);
			if (D>=Nearest) continue;
			Nearest=D;
			Best=Hit;
			Best.Hand=I;
			Best.bClick=Ray.bClicked;
		}
		if (Best.bClick) break;
	}
	if (Best.IsValid()) Active=Best.Hand;
	else if (!Rays[Active].bValid) Active=1-Active;
	const auto& Ray=Rays[Active];
	if (!Ray.bValid) Hide();
	else
	{
		// When crossing gaps between books, stay extended instead of
		// snapping back to the controller on each edge.
		if (Best.IsValid()) Reach[Active]=FVector::Distance(Ray.Origin,Best.World);
		Draw(Ray.Base,Ray.Origin+Ray.Aim*Reach[Active]);
	}
	return Best;
}

void FMenuBrush::Project(FClimbInput (&Hands)[2], const FHit& Hit, const FVector& Origin)
{
	if (!Hit.IsValid())
	{
		// No hidden click on a nearby item when the brush misses.
		for (auto& Hand : Hands)
		{
			Hand.Trigger=Hand.Squeeze=0.f;
			Hand.Palm=FVector::ZeroVector;
		}
		return;
	}
	// Keep the other tracked controller released and out of reach, so
	// switching hands mid-page is not treated as tracking reacquisition.
	auto& Other=Hands[1-Hit.Hand];
	Other.Palm=FVector::ZeroVector;
	Other.Trigger=Other.Squeeze=0.f;
	auto& Hand=Hands[Hit.Hand];
	Hand.bTracked=true;
	Hand.Palm=Hit.World-Origin;
	Hand.Trigger=Hit.bClick ? 1.f : 0.f;
	Hand.Squeeze=0.f;
}
