// ui-01a t5 — 확인창 (Modal 층): 글 + 예 · 아니요. UBayUISubsystem::Confirm 이 띄운다. Back (Esc · B) = 아니요. 처음 포커스 = 아니요 (실수로 A 를 눌러도 안전)
//   ui-02 t4: 세 갈래 (Setup3 — 예 · 둘째 · 취소, 예는 끌 수 있음 · 글자 지정). 타이틀로: 저장하고 나가기 / 저장 안 하고 나가기 / 취소
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayConfirm.generated.h"

/** 세 갈래 확인창의 고른 것 (Back = No) */
enum class EBayConfirmChoice : uint8 { Yes, Alt, No };

UCLASS()
class UBayConfirm : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayConfirm(const FObjectInitializer& ObjectInitializer);

	void Setup(const FText& Message, TFunction<void(bool)> InDone);
	/** 세 갈래: Yes · Alt · No 글자, Yes 켬 여부 (꺼도 보임). 처음 포커스 · Back = No */
	void Setup3(const FText& Message, const FText& YesLabel, const FText& AltLabel, const FText& NoLabel, bool bYesEnabled, TFunction<void(EBayConfirmChoice)> InDone);
	UBayButton* GetYes() const { return Yes; }
	UBayButton* GetNo() const { return No; }
	UBayButton* GetAlt() const { return Alt; }
	FText GetMessage() const;

protected:
	virtual void BuildTree() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override { return No; }
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual bool NativeOnHandleBackAction() override;

private:
	/** 창을 닫고 (Deactivate) 그 다음 Done — Done 안에서 다른 창을 띄워도 됨 */
	void Finish(EBayConfirmChoice C);
	/** 단추 칸 크기 규칙 (두 갈래 Fill · 세 갈래 Automatic) */
	void SetSlotRule(ESlateSizeRule::Type Rule);

	UPROPERTY() TObjectPtr<UBayText> Message = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Yes = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> No = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Alt = nullptr;   // 세 갈래일 때만 보임
	UPROPERTY() TArray<TObjectPtr<class UHorizontalBoxSlot>> Slots;
	TFunction<void(EBayConfirmChoice)> Done;
};
