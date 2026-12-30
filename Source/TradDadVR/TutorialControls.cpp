#include "ClimbTutorial.h"

#include "BookArt.h"
#include "CampMesh.h"
#include "ClimbMenu.h"
#include "Components/WidgetComponent.h"
#include "Materials/MaterialInterface.h"
#include "Widgets/SLeafWidget.h"

namespace Climbing101
{
const auto Paper = FCampMesh::Paint(0xffefd2, 1.f);
const auto Amber = FCampMesh::Paint(0xffb640, 1.f);
const auto Ink = FCampMesh::Paint(0x0b3033, 1.f);
const auto Trim = FCampMesh::Paint(0xb5cecd, 1.f);
const auto Shell = FCampMesh::Paint(0x3f5159, 1.f);
const auto Face = FCampMesh::Paint(0x222d35, 1.f);
const auto Rubber = FCampMesh::Paint(0x10191e, 1.f);
const auto Edge = FCampMesh::Paint(0x80969b, 1.f);
const auto Blue = FCampMesh::Paint(0x50c5ff, 1.f);
enum class EControl { None, B, Stick, Pad, Walk, Down, Left, Right, Cuffs };

struct FDiagram : FBookPrint
{
	using FBookPrint::FBookPrint;

	void Arrow(FBookArt& Art, FVector2f Start, FVector2f D)
	{
		const FVector2f Side(-D.Y, D.X);
		for (float Rim : {3.f, 0.f})
		{
			const float R = 3.f + Rim;
			auto P = [&](float X, float Y) { return Start + D * X + Side * Y; };
			Art.Shape(Rim ? Rubber : Amber, {P(-Rim,-R), P(10-Rim,-R), P(10-Rim,-10-Rim),
				P(22+Rim,0), P(10-Rim,10+Rim), P(10-Rim,R), P(-Rim,R)});
		}
	}

	void Pad(float X, bool bLeft, EControl Key)
	{
		// Looking squarely at the Frame faceplate, with the handle
		// foreshortened. Button centres follow the SteamVR Frame models
		// at 2.25 pixels/mm. Only the right hand has the ABXY diamond.
		FBookArt Art(*this);
		Art.Place({X, 92});
		const float S = bLeft ? -1.f : 1.f;
		Art.Brush(Trim, {{S*8,43,42},{S*7,74,40},{-S*3,98,35}});
		Art.Brush(Rubber, {{S*8,43,39},{S*7,74,37},{-S*3,98,32}});
		Art.Brush(Shell, {{S*9,55,34},{S*8,77,32},{-S*2,98,27}});
		Art.Brush(Face, {{S*14,81,24},{S*4,99,23}});
		Art.Brush(Edge, {{-S*29,44,11},{-S*26,76,10}});
		Art.Brush(Rubber, {{-S*29,45,8},{-S*26,75,7}});
		Art.Oval(Trim, {0,2}, 85, 84);
		Art.Oval(Shell, {0,2}, 82, 81);
		Art.Oval(Rubber, {0,-2}, 81, 78);
		Art.Oval(Face, {0,-3}, 78, 75);
		if (Key == EControl::Pad)
		{
			Art.Oval(Amber, {0,0}, 59,59);
			Art.Oval(Shell, {0,0}, 51,51);
		}
		else
		{
			Art.Oval(Rubber, {0,-36}, 14,10);
			Art.Oval(Shell, {0,-37}, 12,8);
			if (bLeft)
			{
				Art.Shape(Trim, {{-6,-41},{3,-41},{3,-34},{-6,-34}});
				Art.Shape(Edge, {{-2,-38},{7,-38},{7,-31},{-2,-31}});
			}
			else for (float Y : {-41.f,-37.f,-33.f}) Art.Brush(Trim, {{-5,Y,1},{5,Y,1}});
			Art.Oval(Rubber, {S*9,38}, 12,12);
			Art.Brush(Trim, {{S*3,38,1.8f},{S*8,41,2.4f},{S*13,35,3.8f}});
			Art.Oval(Rubber, {S*13,35}, 1.8f,1.8f);
			const FVector2f Stick(-S*29,7);
			const bool bStick = Key != EControl::B;
			Art.Oval(Rubber, Stick, 28,28);
			Art.Oval(bStick ? Amber : Edge, Stick, 24,24);
			Art.Oval(Rubber, Stick, 19,19);
			Art.Oval(Shell, Stick, 15,15);
			Art.Oval(Face, Stick, 11,11);
			if (bLeft)
			{
				Art.Oval(Rubber, {-35,-9}, 31,31);
				Art.Brush(Edge, {{-35,-30,10},{-35,12,10}});
				Art.Brush(Edge, {{-56,-9,10},{-14,-9,10}});
				Art.Brush(Shell, {{-35,-30,8},{-35,12,8}});
				Art.Brush(Shell, {{-56,-9,8},{-14,-9,8}});
			}
			else
			{
				for (FVector2f Centre : {FVector2f(35,11), FVector2f(55,-9), FVector2f(15,-9), FVector2f(35,-29)})
				{
					const bool bB = Key == EControl::B && Centre.X == 55;
					Art.Oval(Rubber, Centre, 14,14);
					Art.Oval(bB ? Amber : Edge, Centre, bB ? 14 : 11, bB ? 14 : 11);
					if (!bB) Art.Oval(Face, Centre, 9.5f,9.5f);
				}
			}
			if (Key == EControl::Walk)
			{
				Arrow(Art, Stick + FVector2f(-25,0), {-1,0});
				Arrow(Art, Stick + FVector2f(25,0), {1,0});
				if (bLeft) Arrow(Art, Stick + FVector2f(0,-25), {0,-1});
			}
			if (Key == EControl::Down || (bLeft && Key == EControl::Walk))
				Arrow(Art, Stick + FVector2f(0,25), {0,1});
		}
		Art.Print();
		if (!bLeft && Key != EControl::Pad)
		{
			Text(X+35,103,TEXT("A"),12,Paper,18,.5f);
			Text(X+55,83,TEXT("B"),Key == EControl::B ? 16 : 12,Key == EControl::B ? Ink : Paper,22,.5f);
			Text(X+15,83,TEXT("X"),12,Paper,18,.5f);
			Text(X+35,63,TEXT("Y"),12,Paper,18,.5f);
		}
		Text(X,243,bLeft ? TEXT("LEFT") : TEXT("RIGHT"),15,Trim,150,.5f);
	}

	void Trigger(bool bLeft)
	{
		// Inner side view. Separate the bumper, curved index trigger
		// and grip paddle so only the moving trigger is highlighted.
		FBookArt Art(*this);
		Art.Place({12,7});
		Art.Brush(Trim, {{115,37,8},{123,17,8}});
		Art.Brush(Shell, {{115,37,5},{123,17,5}});
		Art.Brush(Trim, {{111,10,7},{138,20,7}});
		Art.Brush(Face, {{111,10,4},{138,20,4}});
		Art.Brush(Trim, {{118,95,34},{143,180,35}});
		Art.Brush(Shell, {{118,95,31},{143,180,32}});
		Art.Brush(Face, {{137,108,15},{155,181,17}});
		Art.Brush(Rubber, {{99,112,12},{107,143,12}});
		Art.Brush(Edge, {{99,113,9},{107,142,9}});
		Art.Brush(Face, {{100,113,6},{108,142,6}});
		Art.Shape(Trim, {{53,22},{181,63},{166,86},{136,110},{94,104},{70,80},{52,47}});
		Art.Shape(Shell, {{56,26},{176,63},{162,86},{136,107},{96,101},{73,78},{56,45}});
		Art.Brush(Trim, {{53,26,12},{180,65,12}});
		Art.Brush(Face, {{53,26,9},{180,65,9}});
		Art.Brush(Edge, {{49,44,8},{51,65,13}});
		Art.Brush(Rubber, {{49,44,5},{51,65,10}});
		Art.Shape(Amber, {{54,70},{78,79},{91,96},{81,106},{68,111},{53,113},{35,110},{30,105},{32,98},{46,91},{52,83}});
		Art.Brush(Paper, {{36,105,2},{51,108,2},{67,106,2}});
		Arrow(Art, {22,137}, {.85f,-.53f});
		Art.Print();
		Text(114,243,bLeft ? TEXT("LEFT") : TEXT("RIGHT"),15,Trim,150,.5f);
	}

	void Cuff()
	{
		FBookArt Art(*this);
		Art.Place({10,8});
		const auto Skin = FCampMesh::Paint(0xe4a273, 1.f);
		const auto Light = FCampMesh::Paint(0xffc694, 1.f);
		Art.Brush(Skin, {{101,162,28},{104,99,42},{107,84,38}});
		Art.Brush(Skin, {{96,124,27},{68,118,20},{41,88,11}});
		Art.Brush(Light, {{62,106,9},{41,88,10}});
		for (int32 I=0; I<4; ++I)
		{
			const float X = 73.f + 22*I, Y = I == 3 ? 41.f : I == 1 ? 10.f : 21.f;
			Art.Brush(Skin, {{X,84,11},{X,Y+16,9},{X+I-1,Y,8}});
			Art.Brush(Light, {{X-2,64,6},{X+I-3,Y,6}});
		}
		Art.Shape(Shell, {{62,145},{140,145},{152,238},{50,238}});
		Art.Shape(Face, {{67,148},{135,148},{146,238},{56,238}});
		Art.Brush(Blue, {{72,161,7},{130,161,7}});
		for (int32 I=0; I<5; ++I)
			Art.Brush(I<3 ? Paper : Edge, {{82,179.f+I*10,3},{120,179.f+I*10,3}});
		Art.Print();
	}
};

class SControls : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SControls) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&, EControl InKey, const FString& Copy)
	{
		Key = InKey;
		Copy.ParseIntoArrayLines(Lines);
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {900., 264.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FDiagram P{Geo, Out, Layer};
		static const FSlateRoundedBoxBrush Card(FLinearColor::White, 23.f);
		const bool bPlain = Key == EControl::None;
		const bool bWalk = Key == EControl::Walk;
		const float H = bPlain ? 44.f + Lines.Num() * 56.f : 264.f;
		const float Width = bPlain ? 800.f : 900.f;
		FSlateDrawElement::MakeBox(Out, P.Layer++, Geo.ToPaintGeometry(FVector2f(Width,H),
			FSlateLayoutTransform(FVector2f(450-Width*.5f,132-H*.5f))), &Card, ESlateDrawEffect::None, Ink);
		if (Key == EControl::Left || Key == EControl::Right) P.Trigger(Key == EControl::Left);
		else if (Key == EControl::Cuffs) P.Cuff();
		else if (!bPlain)
		{
			if (bWalk) P.Pad(102, true, Key);
			P.Pad(bWalk ? 300 : 112, false, Key);
		}
		const float X = bWalk ? 420.f : 240.f;
		const float Gap = bPlain ? 56.f : Lines.Num() == 5 ? 49.f : Lines.Num() >= 4 ? 55.f : 65.f;
		for (int32 J = 0; J < Lines.Num(); ++J)
		{
			const float Y = 132.f + Gap * (J - (Lines.Num()-1)*.5f);
			P.Text(bPlain ? 450.f : X, Y, Lines[J], J == 0 ? 34 : 28,
				J == 0 ? Amber : Key == EControl::Cuffs && J == 1 ? Blue : Paper,
				bPlain ? 740.f : 874.f-X, bPlain ? .5f : 0.f);
		}
		return P.Layer;
	}
private:
	EControl Key = EControl::None;
	TArray<FString> Lines;
};
}

void FClimbTutorial::HideHint()
{
	if (Panel.IsValid() && Panel->IsVisible())
	{
		Panel->SetVisibility(false);
		Panel->SetComponentTickEnabled(false);
	}
}

void FClimbTutorial::ShowHint(EHint Control, const TCHAR* Text, const TCHAR* Detail)
{
	using namespace Climbing101;
	if (!Panel.IsValid())
	{
		AActor* Owner = Target.Mesh->GetOwner();
		auto* Widget = NewObject<UWidgetComponent>(Owner);
		Owner->AddInstanceComponent(Widget);
		Widget->SetupAttachment(Owner->GetRootComponent());
		Widget->SetAbsolute(true, true, true);
		Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Widget->SetCastShadow(false);
		Widget->SetDrawSize(FVector2D(900., 264.));
		Widget->SetManuallyRedraw(true);
		Widget->SetTickWhenOffscreen(true);
		Widget->SetVisibility(false);
		Widget->RegisterComponent();
		Widget->SetTickMode(ETickMode::Disabled);
		Widget->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ClimbMenu")));
		Panel = Widget;
	}
	const bool bChanged = Hint != Control || Message != Text || Status != Detail || bLastVR != bInVR;
	if (bChanged)
	{
		Hint = Control;
		Message = Text;
		Status = Detail;
		bLastVR = bInVR;
		EControl Key = EControl::None;
		FString Copy = Message;
		switch (Control)
		{
		case EHint::Walk:
			Key = EControl::Walk;
			Copy += bInVR ? TEXT("\nLeft stick moves in any direction.\nFlick right stick sideways to turn.") :
				TEXT("\nNum 8 / 4 / 2 / 6 to walk.\nNum 7 / 9 to turn.");
			break;
		case EHint::Cuffs:
			Key = EControl::Cuffs;
			Copy = TEXT("Look at your wrists\nBlue shows stamina. Marks show grip.\nLow stamina weakens both hands.\nBetter holds let you hang on longer.");
			Copy += bInVR ? TEXT("\nSqueeze the grip to start.") : TEXT("\nClick to start.");
			break;
		case EHint::Lower:
			Key = EControl::Down;
			Copy = bInVR ? TEXT("Rappel to the ground\nPull the right stick down.\nRelease to stop.") :
				TEXT("Rappel to the ground\nHold Num 3 to descend.\nRelease to stop.");
			break;
		case EHint::LeftTrigger:
		case EHint::RightTrigger:
			Key = Control == EHint::LeftTrigger ? EControl::Left : EControl::Right;
			break;
		case EHint::FirstTopo:
		case EHint::NutTopo:
		case EHint::CamTopo:
		{
			const auto Controls = FClimbControls::Detect(bInVR);
			Key = Controls.bTrackpad ? EControl::Pad : Controls.bClickToSelect ? EControl::Stick : EControl::B;
			Copy = !bInVR ? TEXT("Press G to open the topo") : Controls.bTrackpad ? TEXT("Click right pad to open the topo") :
				Controls.bClickToSelect ? TEXT("Click right stick to open the topo") : TEXT("Press right B to open the topo");
			Copy += Control == EHint::FirstTopo ? TEXT("\nStart on First Step, an easy top rope.\nLook for big jugs beside the crack.") :
				Control == EHint::NutTopo ? TEXT("\nLead Double Take with nuts.\nLook for four pinches and a side seam.") :
				TEXT("\nNext up is Bell Mouth.\nRack off a few nuts to fit the cams.\nUse cams in the wide, parallel crack.");
			break;
		}
		default: break;
		}
		if (!Status.IsEmpty()) Copy += TEXT("\n") + Status;
		Panel->SetSlateWidget(SNew(SControls, Key, Copy));
	}
	// Use headset pitch as well as yaw. Leave the centre clear for the
	// hold, the cam in hand or the player's own wrist displays.
	const bool bWatchCam = (Control == EHint::LeftTrigger || Control == EHint::RightTrigger) &&
		!Returning() && !bTriggerLearned;
	const bool bNutRing = Step == EStep::Lead && Line == Nuts && Target.Mesh->IsVisible();
	const double Offset = bWatchCam ? (bBelowCam ? -13. : 13.) : Choosing() ? -6. : bNutRing ? -20. :
		Step == EStep::Climb || Step == EStep::Lead ? -16. : AtMat() ? 19. : 14.;
	const FQuat Facing = View.GetRotation() * FRotator(Offset, 0., 0.).Quaternion();
	const FVector P = View.GetLocation() + Facing.GetAxisX() * 76.;
	Panel->SetWorldTransform(FTransform(Facing * FQuat(FVector::UpVector, UE_DOUBLE_PI), P, FVector(bNutRing ? .068 : .079)));
	if (bChanged || !Panel->IsVisible())
	{
		Panel->SetVisibility(true);
		Panel->RequestRenderUpdate();
	}
}
