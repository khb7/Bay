#include "BayHud.h"
#include "BaySession.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "BayGameUserSettings.h"
#include "BayPlayerController.h"
#include "BayStyle.h"
#include "BayUISubsystem.h"
#include "CommonInputModeTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "Bay"

namespace
{
	const FName GlyphAction[2] = { TEXT("Primary"), TEXT("Secondary") };

	FSlateRoundedBoxBrush PanelBrush(bool bCurrent)
	{
		return bCurrent ? FSlateRoundedBoxBrush(FBayStyle::Paper, 6.f, FBayStyle::Accent, 2.f) : FSlateRoundedBoxBrush(FBayStyle::Paper, 6.f, FBayStyle::Paper, 2.f);
	}

	// ui-03: 도구 칸 — 그림 아이콘 (Content/UI/Icons/<이름>.svg, 시안 Docs/design/ui-icons/mock-v2.html). 크기는 1080 기준 (800 에서 칸 56 · 그림 48 px)
	const TCHAR* const SlotIconFile[(int32)EBayTool::Count] = { TEXT("shovel"), TEXT("form"), TEXT("hand"), TEXT("carver"), TEXT("water"), TEXT("finish") };
	constexpr float SlotSize = 76.f, SlotIconSize = 64.f;
	const FLinearColor SlotFill = FLinearColor::FromSRGBColor(FColor(14, 34, 48, 158)), SlotEdge = FLinearColor::FromSRGBColor(FColor(150, 205, 230, 71));
	const FLinearColor SlotFillCur = FLinearColor::FromSRGBColor(FColor(20, 52, 70, 199)), SlotEdgeCur = FLinearColor::FromSRGBColor(FColor(170, 230, 255, 242));
	const FLinearColor SlotIconMuted(1.f, 1.f, 1.f, 0.38f);   // 아직 없는 도구 — 흐리게

	FSlateRoundedBoxBrush SlotBrush(bool bCurrent)
	{
		return bCurrent ? FSlateRoundedBoxBrush(SlotFillCur, 12.f, SlotEdgeCur, 2.f) : FSlateRoundedBoxBrush(SlotFill, 12.f, SlotEdge, 2.f);
	}

	bool SlotHasAvailable(EBayTool T)
	{
		const FBayToolSlot& S = BayToolSlot(T);
		return S.bAvailable[0] || S.bAvailable[1];
	}
}

UBayHud::UBayHud(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// HUD 는 포커스 · 입력을 잡지 않는다 (게임 뷰포트가 그대로 받음) — 입력 설정도 안 바꿈 (GetDesiredInputConfig 는 놀이 설정 GameplayInputConfig — 메뉴가 없을 때 입력 모드를 게임으로 둠)
	bSupportsActivationFocus = false;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FUIInputConfig UBayHud::GameplayInputConfig()
{
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, EMouseLockMode::DoNotLock, false);
}

int32 UBayHud::GetClockFontSize() const
{
	return Clock ? Clock->GetAppliedSize() : -1;
}

void UBayHud::BuildTree()
{
	auto Text = [this](int32 Size, const FLinearColor& C) { return MakeText(Size, C); };
	auto Panel = [this](UWidget* Content, const FMargin& Pad)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>();
		B->SetBrush(PanelBrush(false));
		B->SetPadding(Pad);
		B->SetContent(Content);
		return B;
	};
	const FMargin PanelPad(12.f, 6.f);

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Hud"));
	auto Place = [Root](UWidget* W, EHorizontalAlignment H, EVerticalAlignment V)
	{
		UOverlaySlot* S = Root->AddChildToOverlay(W);
		S->SetHorizontalAlignment(H);
		S->SetVerticalAlignment(V);
		S->SetPadding(FMargin(FBayStyle::Margin));
	};

	// 왼쪽 위: 시계 · 조위 자리
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
		Clock = Text(FBayStyle::FontBody, FBayStyle::Ink);
		Tide = Text(FBayStyle::FontSmall, FBayStyle::InkMuted);
		V->AddChildToVerticalBox(Clock);
		V->AddChildToVerticalBox(Tide);
		UBorder* P = Panel(V, PanelPad);
		Persistent.Add(P);
		Place(P, HAlign_Left, VAlign_Top);
	}
	// 아래 가운데: 힌트 줄 위 · 도구 6 칸
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		for (int32 a = 0; a < 2; ++a)
		{
			Hint[a] = Text(FBayStyle::FontSmall, FBayStyle::Ink);
			UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(Hint[a]);
			S->SetPadding(FMargin(a == 0 ? 0.f : 28.f, 0.f, 0.f, 0.f));
		}
		UVerticalBoxSlot* HS = V->AddChildToVerticalBox(Panel(HintRow, PanelPad));
		HS->SetHorizontalAlignment(HAlign_Center);
		HS->SetPadding(FMargin(0.f, 0.f, 0.f, FBayStyle::Gap));
		UHorizontalBox* Tools = WidgetTree->ConstructWidget<UHorizontalBox>();
		for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
		{
			SlotIcon[k] = WidgetTree->ConstructWidget<UImage>();
			SlotIcon[k]->SetBrush(FSlateVectorImageBrush(FPaths::ProjectContentDir() / TEXT("UI/Icons") / SlotIconFile[k] + TEXT(".svg"), FVector2D(SlotIconSize)));
			USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
			Size->SetWidthOverride(SlotSize);
			Size->SetHeightOverride(SlotSize);
			SlotBox[k] = Panel(SlotIcon[k], FMargin(0.f));
			SlotBox[k]->SetBrush(SlotBrush(false));
			SlotBox[k]->SetHorizontalAlignment(HAlign_Center);
			SlotBox[k]->SetVerticalAlignment(VAlign_Center);
			Size->SetContent(SlotBox[k]);
			UHorizontalBoxSlot* S = Tools->AddChildToHorizontalBox(Size);
			S->SetPadding(FMargin(k == 0 ? 0.f : FBayStyle::Gap, 0.f, 0.f, 0.f));
		}
		UVerticalBoxSlot* TS = V->AddChildToVerticalBox(Tools);
		TS->SetHorizontalAlignment(HAlign_Center);
		Persistent.Add(V);
		Place(V, HAlign_Center, VAlign_Bottom);
	}
	// 오른쪽 아래: 브러시 · 손 막대
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
		Brush = Text(FBayStyle::FontSmall, FBayStyle::Ink);
		V->AddChildToVerticalBox(Brush);
		UHorizontalBox* HandRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UBayText* HandLabel = Text(FBayStyle::FontSmall, FBayStyle::Ink);
		HandLabel->SetText(LOCTEXT("HudHand", "손"));
		UHorizontalBoxSlot* LS = HandRow->AddChildToHorizontalBox(HandLabel);
		LS->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		LS->SetVerticalAlignment(VAlign_Center);
		HandBar = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle BarStyle;   // 기본 스타일은 빈 막대가 흰색이라 가득 찬 것처럼 보임 → 빈 곳은 옅게
		BarStyle.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.15f), 3.f));
		BarStyle.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		BarStyle.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		HandBar->SetWidgetStyle(BarStyle);
		HandBar->SetFillColorAndOpacity(FBayStyle::Accent);
		HandBar->SetPercent(0.f);
		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>();
		BarSize->SetWidthOverride(160.f);
		BarSize->SetHeightOverride(10.f);
		BarSize->SetContent(HandBar);
		UHorizontalBoxSlot* BS = HandRow->AddChildToHorizontalBox(BarSize);
		BS->SetVerticalAlignment(VAlign_Center);
		V->AddChildToVerticalBox(HandRow);
		UBorder* P = Panel(V, PanelPad);
		Persistent.Add(P);
		Place(P, HAlign_Right, VAlign_Bottom);
	}
	// 위 가운데: 처음 안내 (카메라 조작 한 줄) — 보일지는 NativeConstruct 에서
	{
		CameraHint = Text(FBayStyle::FontBody, FBayStyle::Ink);
		CameraHintBox = Panel(CameraHint, FMargin(18.f, 10.f));
		CameraHintBox->SetVisibility(ESlateVisibility::Collapsed);
		UOverlaySlot* S = Root->AddChildToOverlay(CameraHintBox);
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Top);
		S->SetPadding(FMargin(FBayStyle::Margin, FBayStyle::Margin * 4.f, FBayStyle::Margin, 0.f));
	}
	// ui-02 t3: 위 가운데 맨 위 — 되돌리기 알림 (처음 안내보다 위 줄)
	{
		UndoToast = Text(FBayStyle::FontBody, FBayStyle::Ink);
		UndoToastBox = Panel(UndoToast, FMargin(18.f, 8.f));
		UndoToastBox->SetVisibility(ESlateVisibility::Collapsed);
		UOverlaySlot* S = Root->AddChildToOverlay(UndoToastBox);
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Top);
		S->SetPadding(FMargin(FBayStyle::Margin));
	}
	// ui-02 t4: 오른쪽 위 — 저장 중 작은 표시 (설계 §5 모서리)
	{
		SaveMark = Text(FBayStyle::FontSmall, FBayStyle::Ink);
		SaveMarkBox = Panel(SaveMark, PanelPad);
		SaveMarkBox->SetVisibility(ESlateVisibility::Collapsed);
		Place(SaveMarkBox, HAlign_Right, VAlign_Top);
	}
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;
}

ABayPlayerController* UBayHud::BayPC() const
{
	return Cast<ABayPlayerController>(GetOwningPlayer());
}

bool UBayHud::PCHidden() const
{
	const ABayPlayerController* PC = BayPC();
	return PC && PC->IsHudHidden();
}

void UBayHud::NativeConstruct()
{
	Super::NativeConstruct();
	if (ABayPlayerController* PC = BayPC())
	{
		ShownDevice = PC->GetDevice();
		ToolHandle = PC->OnToolChanged.AddWeakLambda(this, [this]() { RefreshTools(); });
		DeviceHandle = PC->OnDeviceChanged.AddWeakLambda(this, [this](EBayDevice D) { ShownDevice = D; RefreshTools(); });
		BoundPC = PC;
	}
	ShownSec = ShownBrushCm = ShownTide = -1;
	ShownFill = -1.f;
	ApplyHidden(PCHidden());
	const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
	SetCameraHint(GS && !GS->bSeenCameraHint);
	RefreshTools();
}

void UBayHud::NativeDestruct()
{
	if (ABayPlayerController* PC = BoundPC.Get())
	{
		PC->OnToolChanged.Remove(ToolHandle);
		PC->OnDeviceChanged.Remove(DeviceHandle);
	}
	BoundPC.Reset();
	if (UEnhancedInputUserSettings* US = BoundUS.Get()) { US->OnSettingsChanged.RemoveDynamic(this, &UBayHud::OnInputSettingsChanged); }
	BoundUS.Reset();
	Super::NativeDestruct();
}

bool UBayHud::IsCameraHintShown() const
{
	return bCameraHint && CameraHintBox && CameraHintBox->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UBayHud::GetCameraHintText() const
{
	return CameraHintText;
}

FText UBayHud::GetSaveMark() const
{
	return SaveMarkBox && SaveMark && SaveMarkBox->GetVisibility() != ESlateVisibility::Collapsed ? SaveMark->GetText() : FText::GetEmpty();
}

FText UBayHud::GetUndoToast() const
{
	return UndoToastBox && UndoToast && UndoToastBox->GetVisibility() != ESlateVisibility::Collapsed ? UndoToast->GetText() : FText::GetEmpty();
}

void UBayHud::SetCameraHint(bool bShow)
{
	bCameraHint = bShow;
	if (CameraHintBox) { CameraHintBox->SetVisibility(bShow && !bShownHidden ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
}

void UBayHud::ApplyHidden(bool bHidden)
{
	// ui-03: 늘 보이는 판만 접는다 — 알림 (되돌리기 · 저장) 은 플레이어 행동의 응답이라 숨김 중에도 잠깐 뜸 (완전히 깨끗한 화면은 사진 모드)
	bShownHidden = bHidden;
	for (UWidget* W : Persistent) { if (W) { W->SetVisibility(bHidden ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible); } }
	SetCameraHint(bCameraHint);
}

bool UBayHud::IsSlotMuted(EBayTool T) const
{
	return !SlotHasAvailable(T);
}

void UBayHud::RefreshTools()
{
	if (const ABayPlayerController* PC = BayPC()) { ShownTool = PC->Tools.Current; }
	for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
	{
		if (!SlotBox[k]) { continue; }
		const bool bCur = (int32)ShownTool == k, bAvail = SlotHasAvailable((EBayTool)k);
		SlotBox[k]->SetBrush(SlotBrush(bCur));
		SlotIcon[k]->SetColorAndOpacity(bAvail ? FLinearColor::White : SlotIconMuted);
	}
	// 재지정 (설정 화면 · 기본값 되돌리기) 때 힌트 글자를 다시 씀 — MapPlayerKey · ResetKeyProfileIdToDefault 가 바로 알림.
	//   입력 설정은 컨트롤러 입력 준비 뒤에 생기므로 처음 잡히는 때 묶는다
	const ABayPlayerController* PC = BayPC();
	UEnhancedInputUserSettings* US = PC ? PC->GetInputUserSettings() : nullptr;
	if (US && BoundUS.Get() != US)
	{
		US->OnSettingsChanged.AddUniqueDynamic(this, &UBayHud::OnInputSettingsChanged);
		BoundUS = US;
	}
	// 처음 안내: 장치별 글자 (재지정 반영 — 여러 키 묶음은 정적 글자)
	CameraHintText = FText::Format(LOCTEXT("HudCameraHint", "{0} 이동 · {1} 둘러보기"), BayHintGlyph(US, TEXT("Move"), ShownDevice), BayHintGlyph(US, TEXT("Look"), ShownDevice));
	if (CameraHint) { CameraHint->SetText(CameraHintText); }
	const FBayToolSlot& S = BayToolSlot(ShownTool);
	for (int32 a = 0; a < 2; ++a)
	{
		const FText Glyph = BayHintGlyph(US, GlyphAction[a], ShownDevice);
		HintText[a] = FText::Format(LOCTEXT("HudHint", "{0} {1}"), Glyph, S.bAvailable[a] ? S.ActionName[a] : LOCTEXT("HudNotReady", "준비 중"));
		if (Hint[a])
		{
			Hint[a]->SetText(HintText[a]);
			Hint[a]->SetColorAndOpacity(FSlateColor(S.bAvailable[a] ? FBayStyle::Ink : FBayStyle::InkMuted));
		}
	}
}

void UBayHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (PCHidden() != bShownHidden) { ApplyHidden(!bShownHidden); }   // ui-03
	if (!BoundUS.IsValid())
	{
		const ABayPlayerController* PC = BayPC();
		if (PC && PC->GetInputUserSettings()) { RefreshTools(); }   // 입력 설정이 HUD 보다 늦게 생긴 경우 (한 번)
	}
	// 처음 안내: 카메라를 처음 움직이면 (이동 · 둘러보기 — 메뉴가 떠 있으면 묶음이 비어 안 걸림) 끄고 저장
	if (bCameraHint)
	{
		const ABayPlayerController* PC = BayPC();
		const FBayInputFrame* F = PC ? &PC->GetFrame() : nullptr;
		if (F && (!F->Move.IsNearlyZero() || !F->Look.IsNearlyZero()))
		{
			SetCameraHint(false);
			if (UBayGameUserSettings* GS = UBayGameUserSettings::Get()) { GS->bSeenCameraHint = true; GS->SaveSettings(); }
		}
	}
	const UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
	const IBaySimSource* Src = Sub ? Sub->GetSimSource() : nullptr;
	FBayHudData D;
	if (Src) { Src->GetHudData(D); }
	// 보이는 값이 바뀔 때만 글자를 만든다
	const int32 Sec = FMath::Max(0, FMath::FloorToInt(D.SimTime));
	if (Sec != ShownSec && Clock)
	{
		ShownSec = Sec;
		static const FNumberFormattingOptions Two = FNumberFormattingOptions().SetMinimumIntegralDigits(2).SetUseGrouping(false);
		Clock->SetText(FText::Format(LOCTEXT("HudClock", "{0}:{1}"), FText::AsNumber(Sec / 60, &Two), FText::AsNumber(Sec % 60, &Two)));
	}
	const int32 Cm = FMath::RoundToInt(D.BrushRadiusM * 100.f);
	if (Cm != ShownBrushCm && Brush)
	{
		ShownBrushCm = Cm;
		Brush->SetText(FText::Format(LOCTEXT("HudBrush", "브러시 {0} cm"), FText::AsNumber(Cm)));
	}
	const int32 TideState = D.bTideKnown ? 1 : 0;
	if (TideState != ShownTide && Tide)
	{
		ShownTide = TideState;
		// 조석은 M5 — 그 전엔 자리만 (보이되 비활성)
		Tide->SetText(D.bTideKnown ? LOCTEXT("HudTide", "조석") : LOCTEXT("HudTideUnknown", "조석 —"));
		Tide->SetColorAndOpacity(FSlateColor(D.bTideKnown ? FBayStyle::Ink : FBayStyle::InkMuted));
	}
	// ui-02 t3: 되돌리기 알림 — 새 알림이면 2 s 보임
	if (D.UndoNoteSerial != ShownUndoSerial && UndoToast)
	{
		ShownUndoSerial = D.UndoNoteSerial;
		UndoToast->SetText(D.UndoNote);
		UndoToastUntil = FPlatformTime::Seconds() + 2.0;
		UndoToastBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (UndoToastUntil > 0.0 && FPlatformTime::Seconds() > UndoToastUntil && UndoToastBox)
	{
		UndoToastUntil = 0.0;
		UndoToastBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	// ui-02 t4: 저장 표시 — 저장 중엔 계속, 끝나면 결과 2 s (실패는 4 s). t5: 자동 저장도 같은 자리 ("자동 저장 중…" → "자동 저장함" / "자동 저장 실패 — …")
	if (const UBaySession* Ses = UBaySession::Get(this); Ses && SaveMark)
	{
		if (ShownSaveSerial < 0) { ShownSaveSerial = Ses->GetSaveSerial(); }   // 맵 전의 결과는 안 보임
		const bool bSaving = Ses->IsSaving();
		if (bSaving && !bShownSaving)
		{
			SaveMark->SetText(Ses->IsAutoSaving() ? LOCTEXT("HudAutosaving", "자동 저장 중…") : LOCTEXT("HudSaving", "저장 중…"));   // ui-02 t5
			SaveMarkBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			SaveMarkUntil = 0.0;
		}
		bShownSaving = bSaving;
		if (!bSaving && Ses->GetSaveSerial() != ShownSaveSerial)
		{
			ShownSaveSerial = Ses->GetSaveSerial();
			SaveMark->SetText(Ses->GetLastSaveNote());
			SaveMarkBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			SaveMarkUntil = FPlatformTime::Seconds() + (Ses->GetLastSaveOk() ? 2.0 : 4.0);
		}
		if (!bSaving && SaveMarkUntil > 0.0 && FPlatformTime::Seconds() > SaveMarkUntil)
		{
			SaveMarkUntil = 0.0;
			SaveMarkBox->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	const float Fill = FMath::Clamp(D.HandFill01, 0.f, 1.f);
	if (!FMath::IsNearlyEqual(Fill, ShownFill, 1e-3f) && HandBar)
	{
		ShownFill = Fill;
		HandBar->SetPercent(Fill);
	}
}

#undef LOCTEXT_NAMESPACE
