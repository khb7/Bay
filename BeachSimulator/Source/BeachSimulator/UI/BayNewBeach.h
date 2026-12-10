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
	/** ui-02 t6 시험: 이름 상자에 글을 넣음 (치는 것처럼 OnTextChanged) · 확정 (Enter · 포커스 잃음) */
	void TestSetName(const FString& S);
	void TestCommitName();

protected:
	virtual void BuildTree() override;
	virtual void NativeOnActivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override { return Start; }
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
	/** 이름 상자 글자 상한 (BayMaxBeachName) — ui-02 t6 (R7-3): 확정 (Enter · 포커스 잃음) 때 잘라 다시 넣음. [시작] 은 StartNewBeach 가 자름 */
	UFUNCTION() void OnNameCommitted(const FText& Text, ETextCommit::Type Method);

	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Start = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Region = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Condition = nullptr;
};
