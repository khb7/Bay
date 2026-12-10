// ui-02 t4 — 새 해변 화면 (Menu 층, 설계 §5): 이름 (기본 "해변 N") · 지역 프리셋 (M7, 보이되 꺼짐) · 시작 조건 (M5 E6, 보이되 꺼짐) · [시작] → UBaySession::StartNewBeach.
//   타이틀 [새 해변] · 해변 목록 [새 해변] 에서 연다. Back (Esc · B) = 닫기
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayNewBeach.generated.h"

class UEditableTextBox;

UCLASS()
class UBayNewBeach : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayNewBeach(const FObjectInitializer& ObjectInitializer);
	// 시험용
	UBayButton* GetStart() const { return Start; }
	UBayButton* GetRegion() const { return Region; }
	UBayButton* GetCondition() const { return Condition; }
	FString GetName() const;

protected:
	virtual void BuildTree() override;
	virtual void NativeOnActivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override { return Start; }
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
	/** ui-02 t5 (R6): 이름 상자 글자 상한 (BayMaxBeachName) — 넘으면 잘라 다시 넣음 */
	UFUNCTION() void OnNameChanged(const FText& Text);

	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Start = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Region = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Condition = nullptr;
};
