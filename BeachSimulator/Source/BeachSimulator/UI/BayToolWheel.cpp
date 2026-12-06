#include "BayToolWheel.h"
#include "BayPlayerController.h"
#include "BayStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CommonInputModeTypes.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "Bay"

namespace
{
	constexpr float WheelRadius = 170.f;   // 기준 해상도 (세로 1080) 의 칸 가운데까지 거리
	constexpr float PickRadiusFrac = 0.15f; // 마우스: 가운데에서 이만큼 (짧은 변 비율) 이 방향 길이 1

	FSlateRoundedBoxBrush CellBrush(bool bOn)
	{
		return bOn ? FSlateRoundedBoxBrush(FBayStyle::Paper, 8.f, FBayStyle::Accent, 3.f) : FSlateRoundedBoxBrush(FBayStyle::Paper, 8.f, FBayStyle::Paper, 3.f);
	}

	bool SlotHasAvailable(EBayTool T)
	{
		const FBayToolSlot& S = BayToolSlot(T);
		return S.bAvailable[0] || S.bAvailable[1];
	}
}

UBayToolWheel::UBayToolWheel(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// 포커스 · 클릭을 잡지 않는다 — 키 뗌 · 마우스가 게임 뷰포트로 가야 함
	bSupportsActivationFocus = false;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 UBayToolWheel::SlotFromDirection(FVector2D Dir, float DeadZone)
{
	if (Dir.Size() < DeadZone) { return -1; }
	// 위 (0, 1) 에서 시계 방향 각도
	double Deg = FMath::RadiansToDegrees(FMath::Atan2(Dir.X, Dir.Y));
	if (Deg < 0.0) { Deg += 360.0; }
	return FMath::FloorToInt((Deg + 30.0) / 60.0) % 6;
}

TOptional<FUIInputConfig> UBayToolWheel::GetDesiredInputConfig() const
{
	// 게임 + 메뉴: 게임 입력은 그대로 오고 (키 뗌), 커서는 보임 · 가두지 않음
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

TSharedRef<SWidget> UBayToolWheel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildTree(); }
	return Super::RebuildWidget();
}

void UBayToolWheel::BuildTree()
{
	auto Text = [this](int32 Size, const FLinearColor& C)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
		T->SetFont(FBayStyle::FontInfo(Size));
		T->SetColorAndOpacity(FSlateColor(C));
		T->SetShadowOffset(FVector2D(1.0, 1.0));
		T->SetShadowColorAndOpacity(FBayStyle::Shadow);
		return T;
	};
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Wheel"));
	// 뒤를 살짝 어둡게
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.35f));
	UOverlaySlot* DS = Root->AddChildToOverlay(Dim);
	DS->SetHorizontalAlignment(HAlign_Fill);
	DS->SetVerticalAlignment(VAlign_Fill);
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	UOverlaySlot* CS = Root->AddChildToOverlay(Canvas);
	CS->SetHorizontalAlignment(HAlign_Fill);
	CS->SetVerticalAlignment(VAlign_Fill);

	auto PlaceAt = [Canvas](UWidget* W, const FVector2D& Pos)
	{
		UCanvasPanelSlot* S = Canvas->AddChildToCanvas(W);
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5, 0.5));
		S->SetAutoSize(true);
		S->SetPosition(Pos);
	};
	for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
	{
		const double A = FMath::DegreesToRadians(60.0 * k);   // 위에서 시계 방향
		SlotText[k] = Text(FBayStyle::FontBody, FBayStyle::Ink);
		SlotText[k]->SetText(BayToolSlot((EBayTool)k).Name);
		SlotText[k]->SetJustification(ETextJustify::Center);
		UBorder* B = WidgetTree->ConstructWidget<UBorder>();
		B->SetBrush(CellBrush(false));
		B->SetPadding(FMargin(14.f, 10.f));
		B->SetHorizontalAlignment(HAlign_Center);
		B->SetContent(SlotText[k]);
		SlotBox[k] = B;
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(110.f);
		Size->SetContent(B);
		PlaceAt(Size, FVector2D(WheelRadius * FMath::Sin(A), -WheelRadius * FMath::Cos(A)));
	}
	// 가운데: 고른 도구 이름 · 비활성 알림
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	CenterName = Text(FBayStyle::FontBody, FBayStyle::Accent);
	CenterNote = Text(FBayStyle::FontSmall, FBayStyle::InkMuted);
	UVerticalBoxSlot* NS = V->AddChildToVerticalBox(CenterName);
	NS->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(CenterNote);
	TS->SetHorizontalAlignment(HAlign_Center);
	PlaceAt(V, FVector2D::ZeroVector);

	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;
}

ABayPlayerController* UBayToolWheel::BayPC() const
{
	return Cast<ABayPlayerController>(GetOwningPlayer());
}

void UBayToolWheel::NativeConstruct()
{
	Super::NativeConstruct();
	Selected = -1;
	Refresh();
}

void UBayToolWheel::UpdateFromInput(const ABayPlayerController* PC)
{
	if (!PC) { return; }
	FVector2D Dir = FVector2D::ZeroVector;
	if (PC->GetDevice() == EBayDevice::Gamepad)
	{
		float X = 0.f, Y = 0.f;
		PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, X, Y);
		Dir = FVector2D(X, Y);
	}
	else
	{
		int32 W = 0, H = 0;
		float Mx = 0.f, My = 0.f;
		PC->GetViewportSize(W, H);
		if (W > 0 && H > 0 && PC->GetMousePosition(Mx, My))
		{
			const double R = PickRadiusFrac * FMath::Min(W, H);
			Dir = FVector2D((Mx - W * 0.5) / R, -(My - H * 0.5) / R);   // 화면 y 는 아래 → 뒤집음
		}
	}
	const int32 S = SlotFromDirection(Dir);
	if (S >= 0 && S != Selected) { Selected = S; Refresh(); }
}

void UBayToolWheel::Refresh()
{
	const ABayPlayerController* PC = BayPC();
	const int32 Cur = PC ? (int32)PC->Tools.Current : 0;
	const int32 On = Selected >= 0 ? Selected : Cur;   // 아직 안 골랐으면 지금 도구를 밝게
	for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
	{
		if (!SlotBox[k]) { continue; }
		const bool bAvail = SlotHasAvailable((EBayTool)k);
		SlotBox[k]->SetBrush(CellBrush(k == On));
		SlotText[k]->SetColorAndOpacity(FSlateColor(!bAvail ? FBayStyle::InkMuted : k == On ? FBayStyle::Accent : FBayStyle::Ink));
	}
	if (CenterName)
	{
		CenterName->SetText(BayToolSlot((EBayTool)On).Name);
		CenterNote->SetText(SlotHasAvailable((EBayTool)On) ? FText::GetEmpty() : LOCTEXT("WheelNotReady", "준비 중"));
	}
}

#undef LOCTEXT_NAMESPACE
