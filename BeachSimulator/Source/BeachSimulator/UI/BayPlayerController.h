// ui-01a t2 — 입력 묶음 (FBayInputFrame) 을 프레임마다 채우는 컨트롤러. 도구 고르기 (1–6 · LB/RB) 도 여기서.
//   장치 판정 = CommonInput (UCommonInputSubsystem). 장치가 바뀌면 눌린 키를 놓는다 (이전 장치의 주 동작이 끊김)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BayInput.h"
#include "BayToolModel.h"
#include "BayToolWheel.h"
#include "BayPlayerController.generated.h"

UCLASS()
class ABayPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	const FBayInputFrame& GetFrame() const { return Frame; }
	EBayDevice GetDevice() const { return Device; }   // 묶음이 아직 안 채워진 첫 프레임에도 맞는 값 (HUD 처음 힌트)
	FBayToolState Tools;                    // 고르기는 컨트롤러가 처리 (1–6 · LB/RB)
	void SetGameInputEnabled(bool b);       // 메뉴 위에서는 Game 컨텍스트를 뺌 (Task 5)
	const UBayInputSet* GetInputSet() const { return InputSet; }
	/** 이번 프레임 트리거가 걸렸나 (ETriggerEvent::Triggered). "누를 때 한 번" 액션 (ToolSlot · ToolPrev/Next · BrushSize 십자 · Pause) 은
	 *  반드시 이것으로 읽는다 — GetActionValue 는 트리거와 상관없이 쥔 동안 값을 돌려준다. */
	bool ActionTriggered(const UInputAction* A) const;
	/** 도구 원형 메뉴가 열려 있나 (Tab · Y 를 쥔 동안) */
	bool IsWheelOpen() const { return Wheel != nullptr; }

	FSimpleMulticastDelegate OnToolChanged;
	DECLARE_EVENT_OneParam(ABayPlayerController, FOnDeviceChanged, EBayDevice);
	FOnDeviceChanged OnDeviceChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	bool TryInitInput();
	void SetDevice(EBayDevice D);
	void BuildFrame();
	/** 원형 메뉴: 쥐면 GameMenu 층에 올리고, 쥔 동안 방향을 갱신하고, 떼면 (bCancel 이면 안 바꾸고) 고른 칸으로 바꾸고 닫는다 */
	void UpdateWheel(bool bHeld, bool bCancel);

	UPROPERTY()
	TObjectPtr<UBayInputSet> InputSet = nullptr;
	UPROPERTY()
	TObjectPtr<UBayToolWheel> Wheel = nullptr;
	FBayInputFrame Frame;
	EBayDevice Device = EBayDevice::MouseKeyboard;
	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bWasDragging = false, bGameInput = true, bInputReady = false;
	FDelegateHandle MethodHandle;
};
