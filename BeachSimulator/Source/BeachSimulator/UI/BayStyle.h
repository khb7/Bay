// ui-01a t3 — 스타일 토큰 (임시 값, 겉모습 단계에서 다듬음). 글자 크기는 기준 해상도 세로 1080 의 값 — DPI 곡선 (DefaultEngine.ini) 이 짧은 변으로 늘이고 줄인다
//   t5: 글자 배율이 바뀌면 (설정 적용) 이미 만든 위젯도 다음 틱에 글꼴을 다시 쓴다 — UBayText (기준 크기를 앎) · UBayWidget (배율 번호가 바뀌면 다시 씀)
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Fonts/SlateFontInfo.h"
#include "BayStyle.generated.h"

namespace FBayStyle
{
	constexpr int32 MinFont = 17;     // 1080 기준 → 800 에서 12.6 px (Deck 권장 12 px)
	constexpr int32 FontBody = 20;
	constexpr int32 FontSmall = MinFont;
	constexpr int32 FontTitle = 28;
	constexpr float Margin = 24.f;    // 화면 가장자리
	constexpr float Gap = 6.f;

	/** 설정 글자 배율 (UBayGameUserSettings 가 읽을 때 · 적용할 때 넣음). 기본 1. 바뀌면 배율 번호가 하나 늘어남 */
	void SetTextScale(float Scale);
	float GetTextScale();
	int32 GetTextScaleSerial();
	/** Base × 글자 배율, MinFont 아래로 안 내려감 */
	int32 Font(int32 Base);
	FSlateFontInfo FontInfo(int32 Base);

	// 색 (임시)
	inline const FLinearColor Ink(0.95f, 0.95f, 0.92f, 1.f);
	inline const FLinearColor InkMuted(0.55f, 0.55f, 0.55f, 0.75f);   // 비활성
	inline const FLinearColor Paper(0.02f, 0.03f, 0.04f, 0.55f);      // 판 배경 · 반투명
	inline const FLinearColor PaperSolid(0.03f, 0.04f, 0.05f, 0.92f); // 메뉴 판
	inline const FLinearColor Dim(0.f, 0.f, 0.f, 0.45f);              // 메뉴 뒤 어둡게
	inline const FLinearColor Accent(1.f, 0.66f, 0.18f, 1.f);         // 현재 도구 · 포커스
	inline const FLinearColor Shadow(0.f, 0.f, 0.f, 0.6f);            // 글자 그림자 (모래 · 하늘 위에서 읽히게)
}

/** 기준 크기를 아는 글자 — 배율이 바뀌면 ApplyScale 로 다시 씀 */
UCLASS()
class UBayText : public UTextBlock
{
	GENERATED_BODY()

public:
	int32 BaseSize = FBayStyle::FontBody;
	void ApplyScale() { SetFont(FBayStyle::FontInfo(BaseSize)); }
	int32 GetAppliedSize() const { return GetFont().Size; }
};

/** 글자 단추 — 누르면 OnClick (네이티브 함수). 포커스 · 비활성 겉모습은 UBayWidget 이 칠함 */
UCLASS()
class UBayButton : public UButton
{
	GENERATED_BODY()

public:
	UBayButton(const FObjectInitializer& ObjectInitializer);
	TFunction<void()> OnClick;
	UPROPERTY() TObjectPtr<UBayText> Label = nullptr;
	bool bSelected = false;   // 고른 값 (글자 배율 · 탭) — 테두리 Accent

	/** 겉모습 (보통 · 포커스 · 고름 · 비활성) */
	void Restyle(bool bFocused);

private:
	UFUNCTION() void HandleClicked();
	int32 ShownStyle = -1;
};

/** ui-01a 위젯 바탕: C++ 위젯 트리 (BuildTree), 글자 배율이 바뀌면 글꼴을 다시 씀, 단추 포커스 겉모습 */
UCLASS(Abstract)
class UBayWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	/** 트리의 UBayText 를 지금 배율로 다시 씀 */
	void RefreshFonts();
	/** 시험용: 이 위젯의 글자 하나 (트리 첫 UBayText) 의 지금 크기 */
	int32 GetFirstTextSize() const;
	/** 시험용: 닫기 안내 글자 (SetCloseHint 한 것) 의 지금 글 */
	FText GetCloseHintText() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void BuildTree() {}

	/** 닫기 안내: Format 의 {0} 자리에 지금 장치의 Back 글자 (Esc / B). 활성인 동안 장치가 바뀌면 다시 씀 */
	void SetCloseHint(UBayText* Text, const FText& Format);

	UBayText* MakeText(int32 Size, const FLinearColor& Color, const FText& Content = FText::GetEmpty());
	UBayButton* MakeButton(const FText& Content, int32 Size = FBayStyle::FontBody, TFunction<void()> OnClick = nullptr, bool bEnabled = true);
	/** 화면을 덮는 어두운 바탕 + 가운데 판 (메뉴 · 확인창) — 판의 내용 자리를 돌려줌 */
	class UOverlay* MakeMenuFrame(class UWidget* PanelContent, float MinWidth);

	UPROPERTY() TArray<TObjectPtr<UBayButton>> Buttons;

private:
	void RefreshCloseHint();
	int32 FontSerial = -1;
	UPROPERTY() TObjectPtr<UBayText> CloseHintText = nullptr;
	FText CloseHintFormat;
	FDelegateHandle CloseHintHandle;
	TWeakObjectPtr<class ABayPlayerController> CloseHintPC;
};
