// ui-01a t4 — 도구 원형 메뉴 (설계 §5.4): Tab · Y 를 누르는 동안 GameMenu 층에 뜨고, 방향으로 6 칸 중 하나를 고른다 (뗄 때 적용).
//   마우스 = 커서를 가운데로 옮겨 가운데에서 어느 쪽인가를 잼 · 패드 = 오른 스틱. 비활성 도구도 칸에 보이고 고를 수 있다.
//   열려 있는 동안 컨트롤러가 입력 묶음을 비운다 (카메라 멈춤 · 도구 안 먹음). 포커스는 안 잡음 (키 뗌이 게임으로 가야 함)
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "BayToolModel.h"
#include "BayToolWheel.generated.h"

class ABayPlayerController;
class UBorder;
class UTextBlock;

UCLASS()
class UBayToolWheel : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UBayToolWheel(const FObjectInitializer& ObjectInitializer);

	/** Dir (y 가 위) 이 가리키는 칸. 6 칸, 칸 k 의 가운데 = 위에서 시계 방향 k·60° (0 삽 · 1 형틀 · 2 손 · 3 조각칼 · 4 물 · 5 마감), 경계는 30° + k·60°.
	 *  길이 < DeadZone → −1 (안 바꿈) */
	static int32 SlotFromDirection(FVector2D Dir, float DeadZone = 0.4f);

	/** 컨트롤러가 열린 동안 매 프레임 부름 — 입력 장치에서 방향을 읽어 고른 칸을 갱신 */
	void UpdateFromInput(const ABayPlayerController* PC);
	/** 고른 칸 (가운데 근처라 아직 안 골랐으면 −1 = 안 바꿈) */
	int32 GetSelected() const { return Selected; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
	void BuildTree();
	void Refresh();
	ABayPlayerController* BayPC() const;

	UPROPERTY() TObjectPtr<UBorder> SlotBox[(int32)EBayTool::Count];
	UPROPERTY() TObjectPtr<UTextBlock> SlotText[(int32)EBayTool::Count];
	UPROPERTY() TObjectPtr<UTextBlock> CenterName = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> CenterNote = nullptr;

	int32 Selected = -1;
};
