#include "ClimbTutorial.h"

#include "BookPrint.h"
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
const auto Shell = FCampMesh::Paint(0xa6c2bf, 1.f);
const auto Face = FCampMesh::Paint(0x24494d, 1.f);
enum class EControl { B, Stick, Pad, Walk, Down, Left, Right, Cuffs };

struct FDiagram : FBookPrint
{
	using FBookPrint::FBookPrint;

	void Disc(float X, float Y, float R, FLinearColor Color)
	{
		Box(X - R, Y - R, 2 * R, 2 * R, Color, true);
		++Layer;
	}

	void Arrow(float X, float Y, float DX, float DY)
	{
		const FVector2f Start(X, Y), D(DX, DY), Side(-DY, DX);
		Line({Start, Start + D * 30.f}, Amber, 5);
		Line({Start + D * 19.f - Side * 10.f, Start + D * 30.f, Start + D * 19.f + Side * 10.f}, Amber, 5);
	}

	void Pad(float X, bool bLeft, EControl Key)
	{
		const float S = bLeft ? -1.f : 1.f;
		// Looking down at the thumb controls. The stick is inboard.
		Line({{X, 92}, {X + S * 16, 158}}, Shell, 46);
		Disc(X + S * 16, 158, 23, Shell);
		Disc(X, 81, 56, Shell);
		Disc(X, 81, 49, Face);
		const bool bTopo = Key == EControl::B;
		const float Stick = X - S * 19;
		if (Key == EControl::Pad) Disc(X, 81, 37, Amber);
		else
		{
			Disc(Stick, 70, 21, bTopo ? Ink : Amber);
			Disc(Stick, 70, 14, bTopo ? Shell : Ink);
			Disc(X + S * 21, 64, bTopo ? 17 : 13, bTopo ? Amber : Shell);
			Text(X + S * 21, 64, bLeft ? TEXT("Y") : TEXT("B"), 16, Ink, 19, .5f);
			Disc(X + S * 10, 99, 13, Shell);
			Text(X + S * 10, 99, bLeft ? TEXT("X") : TEXT("A"), 14, Ink, 18, .5f);
		}
		++Layer;
		if (Key == EControl::Down) Arrow(Stick, 94, 0, 1);
		if (Key == EControl::Walk)
		{
			if (bLeft) Arrow(Stick, 46, 0, -1);
			else
			{
				Arrow(Stick - 23, 70, -1, 0);
				Arrow(Stick + 23, 70, 1, 0);
			}
		}
		Text(X, 206, bLeft ? TEXT("LEFT") : TEXT("RIGHT"), 16, Shell, 105, .5f);
	}

	void Trigger(bool bLeft)
	{
		// Side view exposes the index trigger underneath the thumb plate.
		Line({{73,74},{115,157}}, Shell, 51);
		Disc(115, 157, 25, Shell);
		Line({{90,93},{120,150}}, Face, 12);
		Line({{44,63},{54,92},{73,99}}, Amber, 23);
		Line({{48,34},{48,51}}, Shell, 15);
		Box(32, 24, 33, 12, Shell, true);
		Box(21, 45, 99, 32, Paper, true);
		++Layer;
		Arrow(18, 123, .8f, -.6f);
		Text(91, 206, bLeft ? TEXT("LEFT") : TEXT("RIGHT"), 16, Shell, 120, .5f);
	}

	void Cuff()
	{
		Box(22, 53, 142, 113, Face, true);
		++Layer;
		Box(37, 65, 112, 14, FCampMesh::Paint(0x59c0ff, 1.f), true);
		for (int32 J = 0; J < 5; ++J) Box(64, 91 + J * 13, 58, 8, J < 2 ? Ink : Paper, true);
	}
};

class SControls : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SControls) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&, EControl InKey, const TCHAR* InTitle, const TCHAR* InFirst, const TCHAR* InSecond)
	{
		Key = InKey;
		Title = InTitle;
		First = InFirst;
		Second = InSecond;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {780., 230.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FDiagram P{Geo, Out, Layer};
		static const FSlateRoundedBoxBrush Card(FLinearColor::White, 23.f);
		FSlateDrawElement::MakeBox(Out, P.Layer++, Geo.ToPaintGeometry(), &Card, ESlateDrawEffect::None, Ink);
		const bool bWalk = Key == EControl::Walk;
		if (Key == EControl::Left || Key == EControl::Right) P.Trigger(Key == EControl::Left);
		else if (Key == EControl::Cuffs) P.Cuff();
		else
		{
			if (bWalk) P.Pad(79, true, Key);
			P.Pad(bWalk ? 221 : 92, false, Key);
		}
		const float X = bWalk ? 313.f : 190.f;
		const bool bCuffs = Key == EControl::Cuffs;
		P.Text(X, bCuffs ? 39 : 53, Title, 32, Amber, 753 - X);
		P.Text(X, bCuffs ? 91 : 117, First, 26, Paper, 753 - X);
		if (bCuffs) P.Text(X, 135, TEXT("Better holds slow grip loss."), 26, Paper, 753 - X);
		P.Text(X, bCuffs ? 179 : 167, Second, 26, Paper, 753 - X);
		return P.Layer;
	}
private:
	EControl Key = EControl::B;
	FString Title, First, Second;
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

void FClimbTutorial::ShowHint(EHint Control, const FVector& Eye, const FQuat& Look, bool bVR)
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
		Widget->SetDrawSize(FVector2D(780., 230.));
		Widget->SetManuallyRedraw(true);
		Widget->SetTickWhenOffscreen(true);
		Widget->SetVisibility(false);
		Widget->RegisterComponent();
		Widget->SetTickMode(ETickMode::Disabled);
		Widget->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ClimbMenu")));
		Panel = Widget;
	}
	const bool bRedraw = Hint != Control || bLastVR != bVR || !Panel->IsVisible();
	if (Hint != Control || bLastVR != bVR)
	{
		Hint = Control;
		bLastVR = bVR;
		auto Draw = [&](EControl Key, const TCHAR* Title, const TCHAR* A, const TCHAR* B)
		{
			Panel->SetSlateWidget(SNew(SControls, Key, Title, A, B));
		};
		switch (Control)
		{
		case EHint::Walk:
			Draw(EControl::Walk, TEXT("Walk to Silver Birch"), bVR ? TEXT("Left stick to walk.") : TEXT("Num 8 / 4 / 2 / 6 to walk."),
				bVR ? TEXT("Flick right stick sideways to turn.") : TEXT("Num 7 / 9 to turn."));
			break;
		case EHint::Cuffs:
			Draw(EControl::Cuffs, TEXT("Top rope   /   Silver Birch"), TEXT("Blue shows stamina. Marks show grip."),
				bVR ? TEXT("Low stamina weakens grip. Squeeze to start.") : TEXT("Low stamina weakens grip. Click to start."));
			break;
		case EHint::Lower:
			Draw(EControl::Down, TEXT("Rappel to the ground"), bVR ? TEXT("Pull the right stick down.") : TEXT("Hold Num 3 to descend."),
				TEXT("Release to stop."));
			break;
		case EHint::LeftTrigger:
		case EHint::RightTrigger:
			Draw(Control == EHint::LeftTrigger ? EControl::Left : EControl::Right, TEXT("Close the cam lobes"),
				bVR ? TEXT("Hold the grip. Squeeze the trigger.") : TEXT("Hold the mouse button and Ctrl."),
				TEXT("Ease off the trigger inside the crack."));
			break;
		default:
			const auto Controls = FClimbControls::Detect(bVR);
			Draw(Controls.bTrackpad ? EControl::Pad : Controls.bClickToSelect ? EControl::Stick : EControl::B,
				!bVR ? TEXT("Press G to open the topo") : Controls.bTrackpad ? TEXT("Click right pad to open the topo") :
				Controls.bClickToSelect ? TEXT("Click right stick to open the topo") : TEXT("Press right B to open the topo"),
				Control == EHint::FirstTopo ? TEXT("Start on First Step, an easy top rope.") :
				Control == EHint::NutTopo ? TEXT("Lead Double Take with nuts.") : TEXT("Next up is Bell Mouth."),
				Control == EHint::FirstTopo ? TEXT("Look for big jugs beside the crack.") :
				Control == EHint::NutTopo ? TEXT("Its short crack narrows in three places.") : TEXT("Use cams in the wide, parallel crack."));
			break;
		}
	}
	const bool bAbove = Control == EHint::Walk || Control == EHint::LeftTrigger || Control == EHint::RightTrigger;
	const FVector P = Eye + Look.RotateVector({72., 0., bAbove ? 19. : -9.});
	Panel->SetWorldTransform(FTransform((Eye - P).Rotation(), P, FVector(.079)));
	Panel->SetVisibility(true);
	if (bRedraw) Panel->RequestRenderUpdate();
}
