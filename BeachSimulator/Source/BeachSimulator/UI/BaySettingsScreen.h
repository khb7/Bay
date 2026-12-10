// ui-01a t5 — 설정 화면 (Menu 층, 일시정지 위로 쌓임). 탭: 그래픽 · 소리 (비활성) · 조작 · 글자 크기 · 관찰 모드 색 (비활성, ui-03).
//   그래픽 (전체 품질 0–3 · 해상도 · 창 모드 · 수직 동기) 과 글자 크기는 "적용" 때 UGameUserSettings 에 넣고 ApplySettings → 저장 (GameUserSettings.ini).
//   조작 = Enhanced Input User Settings 재지정 (Task 2 표의 액션, 마우스 · 키보드 / 패드 칸 따로). 칸을 누르고 같은 장치의 키를 누르면 바로 저장.
//   ui-02 t5 저장 쪽: 자동 저장 켬 · 간격 (2–60 분, 단계) — 그래픽처럼 "적용" 때 넣고 저장.
//   "기본값 되돌리기" 는 확인창 (UBayUISubsystem::Confirm) 을 거친다. Back (Esc · B) = 닫기 (적용 안 한 값은 버림)
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "BaySettingsScreen.generated.h"

class UWidgetSwitcher;

enum class EBaySettingsTab : uint8 { Graphics, Sound, Controls, Text, Save, ObserveColor, Count };   // ui-02 t5: 저장 (자동 저장 켬 · 간격)

UCLASS()
class UBaySettingsScreen : public UBayWidget
{
	GENERATED_BODY()

public:
	UBaySettingsScreen(const FObjectInitializer& ObjectInitializer);

	// 시험용 (스크립트가 실제 단추를 누름)
	UBayButton* GetTabButton(EBaySettingsTab T) const { return (uint8)T < (uint8)EBaySettingsTab::Count ? Tabs[(int32)T].Get() : nullptr; }
	UBayButton* GetTextScaleButton(int32 Step) const;
	UBayButton* GetApplyButton() const { return ApplyButton; }
	UBayButton* GetResetControlsButton() const { return ResetButton; }
	UBayButton* GetKeyButton(FName MappingName) const;
	EBaySettingsTab GetTab() const { return Tab; }
	float GetPendingTextScale() const { return PendingTextScale; }
	UBayButton* GetAutosaveToggle() const { return AutosaveButton; }
	UBayButton* GetAutosaveMinus() const { return AutosaveMinus; }
	UBayButton* GetAutosavePlus() const { return AutosavePlus; }
	bool GetPendingAutosave() const { return bPendingAutosave; }
	int32 GetPendingAutosaveMinutes() const { return PendingAutosaveMinutes; }
	FText GetAutosaveMinutesText() const;
	bool IsCapturing() const { return !CaptureName.IsNone(); }

protected:
	virtual void BuildTree() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	UWidget* BuildGraphicsPage();
	UWidget* BuildControlsPage();
	UWidget* BuildTextPage();
	UWidget* BuildSavePage();
	void RefreshSave();
	void SelectTab(EBaySettingsTab T);
	void LoadPending();      // 지금 설정 값으로 (열 때 · 적용 뒤)
	void RefreshGraphics();
	void RefreshTextScale();
	void RefreshKeys();
	void Apply();
	void BeginCapture(FName MappingName, bool bPad);
	void EndCapture(const FKey& Key);   // Invalid = 취소
	class UEnhancedInputUserSettings* InputSettings() const;

	UPROPERTY() TObjectPtr<UBayButton> Tabs[(int32)EBaySettingsTab::Count];
	UPROPERTY() TObjectPtr<UWidgetSwitcher> Pages = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> QualityButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> ResolutionButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> WindowModeButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> VSyncButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> ScaleButtons[4];
	UPROPERTY() TObjectPtr<UBayButton> ApplyButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> ResetButton = nullptr;
	UPROPERTY() TObjectPtr<UBayText> CaptureHint = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> AutosaveButton = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> AutosaveMinus = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> AutosavePlus = nullptr;
	UPROPERTY() TObjectPtr<UBayText> AutosaveMinutesText = nullptr;
	UPROPERTY() TMap<FName, TObjectPtr<UBayButton>> KeyButtons;

	EBaySettingsTab Tab = EBaySettingsTab::Graphics;
	int32 PendingQuality = -1, LoadedQuality = -1;
	FIntPoint PendingResolution = FIntPoint::ZeroValue;
	EWindowMode::Type PendingWindowMode = EWindowMode::Windowed;
	bool bPendingVSync = false;
	float PendingTextScale = 1.f;
	bool bPendingAutosave = true;
	int32 PendingAutosaveMinutes = 10;
	TArray<FIntPoint> Resolutions;
	FName CaptureName;
	bool bCapturePad = false;
};
