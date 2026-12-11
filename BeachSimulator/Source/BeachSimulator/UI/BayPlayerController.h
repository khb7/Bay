// ui-01a t2 — 입력 묶음 (FBayInputFrame) 을 프레임마다 채우는 컨트롤러. 도구 고르기 (1–6 · LB/RB) 도 여기서.
//   장치 판정 = CommonInput (UCommonInputSubsystem). 장치가 바뀌면 눌린 키를 놓는다 (이전 장치의 주 동작이 끊김)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BayInput.h"
#include "BayToolModel.h"
#include "BayToolWheel.h"
#include "BayPlayerController.generated.h"

class UEnhancedInputUserSettings;

UCLASS()
class ABayPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	const FBayInputFrame& GetFrame() const { return Frame; }
	EBayDevice GetDevice() const { return Device; }   // 묶음이 아직 안 채워진 첫 프레임에도 맞는 값 (HUD 처음 힌트)
	FBayToolState Tools;                    // 고르기는 컨트롤러가 처리 (1–6 · LB/RB)
	void SetGameInputEnabled(bool b);       // 메뉴 위에서는 Game 컨텍스트를 뺌 (Task 5 — UBayUISubsystem 이 Menu · Modal 층을 보고 부름)
	bool IsGameInputEnabled() const { return bGameInput; }
	/** Enhanced Input 사용자 설정 (재지정). 꺼져 있으면 null */
	UEnhancedInputUserSettings* GetInputUserSettings() const;
	const UBayInputSet* GetInputSet() const { return InputSet; }
	/** 이번 프레임 트리거가 걸렸나 (ETriggerEvent::Triggered). "누를 때 한 번" 액션 (ToolSlot · ToolPrev/Next · BrushSize 십자 · Pause) 은
	 *  반드시 이것으로 읽는다 — GetActionValue 는 트리거와 상관없이 쥔 동안 값을 돌려준다. */
	bool ActionTriggered(const UInputAction* A) const;
	/** 도구 원형 메뉴가 열려 있나 (Tab · Y 를 쥔 동안) */
	bool IsWheelOpen() const { return Wheel != nullptr; }
	/** ui-03: HUD 숨김 (F1 · 패드 보기로 토글). 저장 안 함 — 해변에 들어올 때마다 보임으로 시작 (컨트롤러가 맵마다 새로 생김) */
	bool IsHudHidden() const { return bHudHidden; }
	void SetHudHidden(bool b) { bHudHidden = b; }
	uint64 GetWheelOpenFrame() const { return WheelOpenFrame; }   // 시험용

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
	/** Esc · 메뉴 버튼: 일시정지 메뉴를 Menu 층에 (이미 떠 있으면 그대로) */
	void OpenPause();

	UPROPERTY()
	TObjectPtr<UBayInputSet> InputSet = nullptr;
	UPROPERTY()
	TObjectPtr<UBayToolWheel> Wheel = nullptr;
	FBayInputFrame Frame;
	EBayDevice Device = EBayDevice::MouseKeyboard;
	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bWasDragging = false, bGameInput = true, bInputReady = false;
	uint64 WheelOpenFrame = 0;   // 연 프레임 (GFrameCounter) — 그 다음 프레임까지는 커서를 안 읽음 (SetMouseLocation 직후 옛 커서)
	FDelegateHandle MethodHandle;
	bool bHudHidden = false;   // ui-03
};
