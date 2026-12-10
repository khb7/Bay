#include "BaySettingsScreen.h"
#include "BayGameUserSettings.h"
#include "BayInput.h"
#include "BayPlayerController.h"
#include "BayUISubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/Overlay.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#define LOCTEXT_NAMESPACE "Bay"

namespace
{
	constexpr float PageHeight = 440.f;   // 기준 1080 — 1.5 배 글자에서도 세로 800 안에 들게 (조작 줄은 스크롤)

	FText QualityName(int32 Q)
	{
		static const FText Names[4] = { LOCTEXT("QualityLow", "낮음"), LOCTEXT("QualityMid", "보통"), LOCTEXT("QualityHigh", "높음"), LOCTEXT("QualityEpic", "최고") };
		return Q >= 0 && Q < 4 ? Names[Q] : LOCTEXT("QualityCustom", "사용자 지정");
	}

	FText WindowModeName(EWindowMode::Type M)
	{
		return M == EWindowMode::Fullscreen ? LOCTEXT("ModeFull", "전체 화면") : M == EWindowMode::WindowedFullscreen ? LOCTEXT("ModeBorderless", "창 전체 화면") : LOCTEXT("ModeWindowed", "창");
	}

}

UBaySettingsScreen::UBaySettingsScreen(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);   // 키 잡기 동안 포커스를 받아 미리보기 키를 먼저 봄
}

TOptional<FUIInputConfig> UBaySettingsScreen::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

UWidget* UBaySettingsScreen::NativeGetDesiredFocusTarget() const
{
	return Tabs[(int32)Tab];
}

UBayButton* UBaySettingsScreen::GetTextScaleButton(int32 Step) const
{
	return Step >= 0 && Step < UBayGameUserSettings::NumTextScaleSteps ? ScaleButtons[Step].Get() : nullptr;
}

UBayButton* UBaySettingsScreen::GetKeyButton(FName MappingName) const
{
	const TObjectPtr<UBayButton>* B = KeyButtons.Find(MappingName);
	return B ? B->Get() : nullptr;
}

UEnhancedInputUserSettings* UBaySettingsScreen::InputSettings() const
{
	const ABayPlayerController* PC = Cast<ABayPlayerController>(GetOwningPlayer());
	return PC ? PC->GetInputUserSettings() : nullptr;
}

// ---- 트리 ----

void UBaySettingsScreen::BuildTree()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(MakeText(FBayStyle::FontTitle, FBayStyle::Ink, LOCTEXT("SettingsTitle", "설정")));
	TS->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

	// 탭
	UHorizontalBox* TabRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	const FText TabNames[(int32)EBaySettingsTab::Count] = {
		LOCTEXT("TabGraphics", "그래픽"), LOCTEXT("TabSound", "소리"), LOCTEXT("TabControls", "조작"), LOCTEXT("TabText", "글자 크기"), LOCTEXT("TabSave", "저장"), LOCTEXT("TabObserve", "관찰 모드 색") };
	for (int32 k = 0; k < (int32)EBaySettingsTab::Count; ++k)
	{
		const bool bOn = k != (int32)EBaySettingsTab::Sound && k != (int32)EBaySettingsTab::ObserveColor;   // 소리 없음 · 관찰 모드는 ui-03
		Tabs[k] = MakeButton(TabNames[k], FBayStyle::FontSmall, [this, k]() { SelectTab((EBaySettingsTab)k); }, bOn);
		UHorizontalBoxSlot* S = TabRow->AddChildToHorizontalBox(Tabs[k]);
		S->SetPadding(FMargin(k == 0 ? 0.f : FBayStyle::Gap, 0.f, 0.f, 0.f));
	}
	UVerticalBoxSlot* TabSlot = V->AddChildToVerticalBox(TabRow);
	TabSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	// 쪽
	Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	Pages->AddChild(BuildGraphicsPage());
	Pages->AddChild(MakeText(FBayStyle::FontBody, FBayStyle::InkMuted, LOCTEXT("SoundNone", "소리가 아직 없습니다 (준비 중)")));
	Pages->AddChild(BuildControlsPage());
	Pages->AddChild(BuildTextPage());
	Pages->AddChild(BuildSavePage());   // ui-02 t5
	Pages->AddChild(MakeText(FBayStyle::FontBody, FBayStyle::InkMuted, LOCTEXT("ObserveNone", "관찰 모드 색 (준비 중)")));
	USizeBox* PageBox = WidgetTree->ConstructWidget<USizeBox>();
	PageBox->SetHeightOverride(PageHeight);
	PageBox->SetContent(Pages);
	V->AddChildToVerticalBox(PageBox);

	// 아래: 적용 · 닫기
	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>();
	UBayText* CloseHint = MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted);
	SetCloseHint(CloseHint, LOCTEXT("SettingsHint", "{0} 닫기 (적용 안 한 값은 버림)"));   // 장치별 Back 글자 (Esc / B)
	UHorizontalBoxSlot* HintSlot = Bottom->AddChildToHorizontalBox(CloseHint);
	HintSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	HintSlot->SetVerticalAlignment(VAlign_Center);
	ApplyButton = MakeButton(LOCTEXT("SettingsApply", "적용"), FBayStyle::FontBody, [this]() { Apply(); });
	UBayButton* Close = MakeButton(LOCTEXT("SettingsClose", "닫기"), FBayStyle::FontBody, [this]() { DeactivateWidget(); });
	Bottom->AddChildToHorizontalBox(ApplyButton)->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
	Bottom->AddChildToHorizontalBox(Close)->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
	UVerticalBoxSlot* BS = V->AddChildToVerticalBox(Bottom);
	BS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));

	WidgetTree->RootWidget = MakeMenuFrame(V, 1100.f);
}

UWidget* UBaySettingsScreen::BuildGraphicsPage()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	auto Row = [this, V](const FText& Label, TFunction<void()> Click)
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* LS = H->AddChildToHorizontalBox(MakeText(FBayStyle::FontBody, FBayStyle::Ink, Label));
		LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LS->SetVerticalAlignment(VAlign_Center);
		UBayButton* B = MakeButton(FText::GetEmpty(), FBayStyle::FontBody, MoveTemp(Click));
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(300.f);
		Size->SetContent(B);
		H->AddChildToHorizontalBox(Size);
		V->AddChildToVerticalBox(H)->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
		return B;
	};
	// 누를 때마다 다음 값 (적용 전까지는 대기 값)
	QualityButton = Row(LOCTEXT("GfxQuality", "전체 품질"), [this]() { PendingQuality = (FMath::Max(PendingQuality, -1) + 1) % 4; RefreshGraphics(); });
	ResolutionButton = Row(LOCTEXT("GfxResolution", "해상도"), [this]()
	{
		if (Resolutions.IsEmpty()) { return; }
		const int32 I = Resolutions.IndexOfByKey(PendingResolution);
		PendingResolution = Resolutions[(I + 1) % Resolutions.Num()];
		RefreshGraphics();
	});
	WindowModeButton = Row(LOCTEXT("GfxWindowMode", "창 모드"), [this]()
	{
		PendingWindowMode = PendingWindowMode == EWindowMode::Fullscreen ? EWindowMode::WindowedFullscreen : PendingWindowMode == EWindowMode::WindowedFullscreen ? EWindowMode::Windowed : EWindowMode::Fullscreen;
		RefreshGraphics();
	});
	VSyncButton = Row(LOCTEXT("GfxVSync", "수직 동기"), [this]() { bPendingVSync = !bPendingVSync; RefreshGraphics(); });
	return V;
}

UWidget* UBaySettingsScreen::BuildControlsPage()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	auto Centered = [](UBayText* T) { T->SetJustification(ETextJustify::Center); return T; };
	auto ColumnBox = [this](UWidget* W)
	{
		USizeBox* S = WidgetTree->ConstructWidget<USizeBox>();
		S->SetWidthOverride(300.f);
		S->SetContent(W);
		return S;
	};
	// 머리 줄
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		H->AddChildToHorizontalBox(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("CtlAction", "동작")))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		H->AddChildToHorizontalBox(ColumnBox(Centered(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("CtlMK", "마우스 · 키보드")))))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		H->AddChildToHorizontalBox(ColumnBox(Centered(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("CtlPad", "패드")))))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		V->AddChildToVerticalBox(H)->SetPadding(FMargin(0.f, 0.f, 18.f, 4.f));
	}
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	auto KeyCell = [this, &ColumnBox](FName Name, bool bPad) -> UWidget*
	{
		if (Name.IsNone())
		{
			UBayText* T = MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("CtlNoKey", "—"));
			T->SetJustification(ETextJustify::Center);
			return ColumnBox(T);
		}
		UBayButton* B = MakeButton(FText::GetEmpty(), FBayStyle::FontSmall, [this, Name, bPad]() { BeginCapture(Name, bPad); });
		B->SetClipping(EWidgetClipping::ClipToBounds);   // 긴 키 이름이 옆 칸으로 안 넘침
		KeyButtons.Add(Name, B);
		return ColumnBox(B);
	};
	for (const FBayRemapRow& R : BayRemapRows())
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* LS = H->AddChildToHorizontalBox(MakeText(FBayStyle::FontSmall, FBayStyle::Ink, R.Label));
		LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LS->SetVerticalAlignment(VAlign_Center);
		H->AddChildToHorizontalBox(KeyCell(R.MouseKeyboard, false))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		H->AddChildToHorizontalBox(KeyCell(R.Gamepad, true))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		Scroll->AddChild(H);
	}
	{
		// 멈춤 (Esc · 메뉴) 은 고정 — 메뉴를 여닫는 키
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		H->AddChildToHorizontalBox(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("CtlPause", "일시정지 (고정)")))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		H->AddChildToHorizontalBox(ColumnBox(Centered(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, BayGlyph(TEXT("Pause"), EBayDevice::MouseKeyboard)))))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		H->AddChildToHorizontalBox(ColumnBox(Centered(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, BayGlyph(TEXT("Pause"), EBayDevice::Gamepad)))))->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		Scroll->AddChild(H);
	}
	UVerticalBoxSlot* SS = V->AddChildToVerticalBox(Scroll);
	SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox* Foot = WidgetTree->ConstructWidget<UHorizontalBox>();
	CaptureHint = MakeText(FBayStyle::FontSmall, FBayStyle::Accent);
	UHorizontalBoxSlot* CS = Foot->AddChildToHorizontalBox(CaptureHint);
	CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CS->SetVerticalAlignment(VAlign_Center);
	ResetButton = MakeButton(LOCTEXT("CtlReset", "기본값 되돌리기"), FBayStyle::FontSmall, [this]()
	{
		UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
		if (!Sub) { return; }
		TWeakObjectPtr<UBaySettingsScreen> Weak(this);
		Sub->Confirm(LOCTEXT("CtlResetAsk", "조작을 모두 기본값으로 되돌릴까요?"), [Weak](bool bYes)
		{
			if (!bYes || !Weak.IsValid()) { return; }
			BayResetRemaps(Weak->InputSettings());
			Weak->RefreshKeys();
		});
	});
	Foot->AddChildToHorizontalBox(ResetButton);
	V->AddChildToVerticalBox(Foot)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	return V;
}

UWidget* UBaySettingsScreen::BuildTextPage()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	V->AddChildToVerticalBox(MakeText(FBayStyle::FontBody, FBayStyle::Ink, LOCTEXT("TextScaleLabel", "글자 크기 (적용 후 모든 화면)")))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (int32 k = 0; k < UBayGameUserSettings::NumTextScaleSteps; ++k)
	{
		const float S = UBayGameUserSettings::TextScaleSteps[k];
		FNumberFormattingOptions Fmt; Fmt.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(2);
		ScaleButtons[k] = MakeButton(FText::Format(LOCTEXT("TextScaleStep", "{0} 배"), FText::AsNumber(S, &Fmt)), FBayStyle::FontBody, [this, S]() { PendingTextScale = S; RefreshTextScale(); });
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(140.f);
		Size->SetContent(ScaleButtons[k]);
		H->AddChildToHorizontalBox(Size)->SetPadding(FMargin(k == 0 ? 0.f : FBayStyle::Gap, 0.f, 0.f, 0.f));
	}
	V->AddChildToVerticalBox(H);
	return V;
}

UWidget* UBaySettingsScreen::BuildSavePage()
{
	// ui-02 t5 (설계 §3.1): 자동 저장 켬 · 간격. 손님이 나갈 때 저장도 이 켬을 따른다
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	auto Label = [this](UHorizontalBox* H, const FText& T)
	{
		UHorizontalBoxSlot* LS = H->AddChildToHorizontalBox(MakeText(FBayStyle::FontBody, FBayStyle::Ink, T));
		LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LS->SetVerticalAlignment(VAlign_Center);
	};
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		Label(H, LOCTEXT("AutosaveLabel", "자동 저장"));
		AutosaveButton = MakeButton(FText::GetEmpty(), FBayStyle::FontBody, [this]() { bPendingAutosave = !bPendingAutosave; RefreshSave(); });
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(300.f);
		Size->SetContent(AutosaveButton);
		H->AddChildToHorizontalBox(Size);
		V->AddChildToVerticalBox(H)->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
	}
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		Label(H, LOCTEXT("AutosaveInterval", "간격"));
		AutosaveMinus = MakeButton(LOCTEXT("AutosaveMinus", "−"), FBayStyle::FontBody, [this]() { PendingAutosaveMinutes = UBayGameUserSettings::StepAutosaveMinutes(PendingAutosaveMinutes, -1); RefreshSave(); });
		AutosavePlus = MakeButton(LOCTEXT("AutosavePlus", "+"), FBayStyle::FontBody, [this]() { PendingAutosaveMinutes = UBayGameUserSettings::StepAutosaveMinutes(PendingAutosaveMinutes, 1); RefreshSave(); });
		AutosaveMinutesText = MakeText(FBayStyle::FontBody, FBayStyle::Ink);
		AutosaveMinutesText->SetJustification(ETextJustify::Center);
		USizeBox* Mid = WidgetTree->ConstructWidget<USizeBox>();
		Mid->SetWidthOverride(140.f);
		Mid->SetContent(AutosaveMinutesText);
		H->AddChildToHorizontalBox(AutosaveMinus);
		UHorizontalBoxSlot* MS = H->AddChildToHorizontalBox(Mid);
		MS->SetVerticalAlignment(VAlign_Center);
		MS->SetPadding(FMargin(FBayStyle::Gap, 0.f));
		H->AddChildToHorizontalBox(AutosavePlus);
		V->AddChildToVerticalBox(H)->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
	}
	V->AddChildToVerticalBox(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, LOCTEXT("AutosaveNote", "멈춤 메뉴가 떠 있는 동안은 세지 않음 · 도구를 누르는 중이면 뗀 뒤에 · 방장은 손님이 나갈 때도 저장")))->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	return V;
}

FText UBaySettingsScreen::GetAutosaveMinutesText() const
{
	return AutosaveMinutesText ? AutosaveMinutesText->GetText() : FText::GetEmpty();
}

void UBaySettingsScreen::RefreshSave()
{
	if (AutosaveButton) { AutosaveButton->Label->SetText(bPendingAutosave ? LOCTEXT("On", "켬") : LOCTEXT("Off", "끔")); }
	if (AutosaveMinutesText) { AutosaveMinutesText->SetText(FText::Format(LOCTEXT("AutosaveMinutes", "{0} 분"), FText::AsNumber(PendingAutosaveMinutes))); }
	// 끄면 간격은 보이되 꺼짐 · 끝 단계면 그쪽 단추 꺼짐
	if (AutosaveMinus) { AutosaveMinus->SetIsEnabled(bPendingAutosave && PendingAutosaveMinutes > UBayGameUserSettings::AutosaveMinutesMin); }
	if (AutosavePlus) { AutosavePlus->SetIsEnabled(bPendingAutosave && PendingAutosaveMinutes < UBayGameUserSettings::AutosaveMinutesMax); }
}

// ---- 상태 ----

void UBaySettingsScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	CaptureName = NAME_None;
	LoadPending();
	SelectTab(EBaySettingsTab::Graphics);
	RefreshKeys();
}

void UBaySettingsScreen::NativeOnDeactivated()
{
	CaptureName = NAME_None;
	Super::NativeOnDeactivated();
}

void UBaySettingsScreen::LoadPending()
{
	const UBayGameUserSettings* S = UBayGameUserSettings::Get();
	PendingQuality = LoadedQuality = S ? S->GetOverallScalabilityLevel() : -1;
	PendingResolution = S ? S->GetScreenResolution() : FIntPoint(1280, 800);
	PendingWindowMode = S ? S->GetFullscreenMode() : EWindowMode::Windowed;
	bPendingVSync = S && S->IsVSyncEnabled();
	PendingTextScale = S ? S->GetTextScale() : FBayStyle::GetTextScale();
	bPendingAutosave = S ? S->GetAutosave() : true;
	PendingAutosaveMinutes = S ? S->GetAutosaveMinutes() : UBayGameUserSettings::AutosaveMinutesDefault;
	Resolutions.Reset();
	UKismetSystemLibrary::GetConvenientWindowedResolutions(Resolutions);
	Resolutions.AddUnique(PendingResolution);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	RefreshGraphics();
	RefreshTextScale();
	RefreshSave();
}

void UBaySettingsScreen::SelectTab(EBaySettingsTab T)
{
	Tab = T;
	if (Pages) { Pages->SetActiveWidgetIndex((int32)T); }
	for (int32 k = 0; k < (int32)EBaySettingsTab::Count; ++k)
	{
		if (Tabs[k]) { Tabs[k]->bSelected = k == (int32)T; }
	}
}

void UBaySettingsScreen::RefreshGraphics()
{
	if (QualityButton) { QualityButton->Label->SetText(QualityName(PendingQuality)); }
	if (ResolutionButton) { ResolutionButton->Label->SetText(FText::Format(LOCTEXT("GfxRes", "{0} × {1}"), FText::AsNumber(PendingResolution.X, &FNumberFormattingOptions::DefaultNoGrouping()), FText::AsNumber(PendingResolution.Y, &FNumberFormattingOptions::DefaultNoGrouping()))); }
	if (WindowModeButton) { WindowModeButton->Label->SetText(WindowModeName(PendingWindowMode)); }
	if (VSyncButton) { VSyncButton->Label->SetText(bPendingVSync ? LOCTEXT("On", "켬") : LOCTEXT("Off", "끔")); }
}

void UBaySettingsScreen::RefreshTextScale()
{
	for (int32 k = 0; k < UBayGameUserSettings::NumTextScaleSteps; ++k)
	{
		if (ScaleButtons[k]) { ScaleButtons[k]->bSelected = FMath::IsNearlyEqual(PendingTextScale, UBayGameUserSettings::TextScaleSteps[k]); }
	}
}

void UBaySettingsScreen::RefreshKeys()
{
	const UEnhancedInputUserSettings* US = InputSettings();
	for (const TPair<FName, TObjectPtr<UBayButton>>& P : KeyButtons)
	{
		if (!P.Value) { continue; }
		const FKey Cur = BayCurrentKey(US, P.Key), Def = BayDefaultKey(US, P.Key);
		const bool bCapturing = CaptureName == P.Key;
		P.Value->Label->SetText(bCapturing ? LOCTEXT("CtlPress", "…") : BayKeyLabel(Cur));
		P.Value->SetIsEnabled(US && BayCanRebind(Def));   // 스틱 · 휠 축은 보이되 비활성
		P.Value->bSelected = bCapturing || (Cur.IsValid() && Cur != Def);   // 바꾼 키 표시
	}
	if (CaptureHint)
	{
		CaptureHint->SetText(CaptureName.IsNone() ? FText::GetEmpty()
			: bCapturePad ? LOCTEXT("CtlCapturePad", "패드 버튼을 누르세요 (메뉴 버튼 취소)") : LOCTEXT("CtlCaptureMK", "키나 마우스 버튼을 누르세요 (Esc 취소)"));
	}
}

void UBaySettingsScreen::Apply()
{
	UBayGameUserSettings* S = UBayGameUserSettings::Get();
	if (!S) { return; }
	if (PendingQuality >= 0 && PendingQuality != LoadedQuality) { S->SetOverallScalabilityLevel(PendingQuality); }   // 사용자 지정은 손대지 않음
	S->SetScreenResolution(PendingResolution);
	S->SetFullscreenMode(PendingWindowMode);
	S->SetVSyncEnabled(bPendingVSync);
	S->SetTextScale(PendingTextScale);
	S->SetAutosave(bPendingAutosave);   // ui-02 t5
	S->SetAutosaveMinutes(PendingAutosaveMinutes);
	S->ApplySettings(true);   // 명령줄 (-windowed -resx) 이 있으면 그것이 이김. 저장 (SaveSettings) 포함
	LoadPending();
}

// ---- 키 잡기 ----

void UBaySettingsScreen::BeginCapture(FName MappingName, bool bPad)
{
	CaptureName = MappingName;
	bCapturePad = bPad;
	SetKeyboardFocus();   // 미리보기 키 · 버튼이 단추보다 먼저 이 위젯으로
	RefreshKeys();
}

void UBaySettingsScreen::EndCapture(const FKey& Key)
{
	const FName Name = CaptureName;
	CaptureName = NAME_None;
	if (Key.IsValid()) { BayRemap(InputSettings(), Name, Key); }   // 바로 저장 (Enhanced Input)
	RefreshKeys();
	if (UBayButton* B = GetKeyButton(Name)) { B->SetKeyboardFocus(); }
}

FReply UBaySettingsScreen::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CaptureName.IsNone()) { return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent); }
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Escape || K == EKeys::Gamepad_Special_Right) { EndCapture(EKeys::Invalid); }
	else if (K.IsGamepadKey() == bCapturePad && BayCanRebind(BayNormalizeCapturedKey(K)) && !K.IsTouch()) { EndCapture(BayNormalizeCapturedKey(K)); }
	return FReply::Handled();   // 잡는 동안 다른 키는 삼킴 (Back · 탐색 안 됨)
}

FReply UBaySettingsScreen::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (CaptureName.IsNone()) { return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent); }
	if (!bCapturePad) { EndCapture(InMouseEvent.GetEffectingButton()); }
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
