#include "BayPlayerController.h"
#include "BayPauseMenu.h"
#include "BayUISubsystem.h"
#include "BaySimSource.h"
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "Misc/CommandLine.h"
#include "UserSettings/EnhancedInputUserSettings.h"

void ABayPlayerController::BeginPlay()
{
	Super::BeginPlay();
	// 커서 보이는 놀이 모드 (SandWaves 와 같은 설정). UI 를 안 띄우는 실행 (-sandplay · -sandwavesshot 등) 은 각 화면이 정한 그대로
	if (IsLocalController() && BayShouldShowUI(false, FCommandLine::Get()))
	{
		bShowMouseCursor = true;
		FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	TryInitInput();
}

void ABayPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UCommonInputSubsystem* CIS = UCommonInputSubsystem::Get(GetLocalPlayer())) { CIS->OnInputMethodChangedNative.Remove(MethodHandle); }
	// TryInitInput 의 RegisterInputMappingContext 짝 — 사용자 설정은 맵을 넘어 살아서 컨트롤러마다 새 IMC 가 쌓이지 않게
	if (InputSet && InputSet->Game) { if (UEnhancedInputUserSettings* US = GetInputUserSettings()) { US->UnregisterInputMappingContext(InputSet->Game); } }
	Super::EndPlay(Reason);
}

bool ABayPlayerController::TryInitInput()
{
	if (bInputReady) { return true; }
	ULocalPlayer* LP = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* EIS = LP ? LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!EIS) { return false; }
	InputSet = UBayInputSet::Create(this);
	// 재지정: Game 컨텍스트를 사용자 설정에 등록해야 저장된 키 (SaveGames) 가 매핑을 다시 만들 때 쓰인다 (코드로 만든 컨텍스트도 같음)
	if (UEnhancedInputUserSettings* US = EIS->GetUserSettings()) { US->RegisterInputMappingContext(InputSet->Game); }
	EIS->AddMappingContext(InputSet->System, 1);
	if (bGameInput) { EIS->AddMappingContext(InputSet->Game, 0); }
	if (UCommonInputSubsystem* CIS = UCommonInputSubsystem::Get(LP))
	{
		Device = CIS->GetCurrentInputType() == ECommonInputType::Gamepad ? EBayDevice::Gamepad : EBayDevice::MouseKeyboard;
		MethodHandle = CIS->OnInputMethodChangedNative.AddWeakLambda(this, [this](ECommonInputType T) { SetDevice(T == ECommonInputType::Gamepad ? EBayDevice::Gamepad : EBayDevice::MouseKeyboard); });
	}
	bInputReady = true;
	return true;
}

void ABayPlayerController::SetDevice(EBayDevice D)
{
	if (D == Device) { return; }
	Device = D;
	// 장치를 바꾸면 이전 장치의 눌린 키를 놓는다 — 마우스 좌 버튼을 쥔 채 트리거를 당겨도 주 동작은 트리거 깊이 (다시 누를 때까지 무시)
	if (PlayerInput) { PlayerInput->FlushPressedKeys(); }
	bWasDragging = false;
	OnDeviceChanged.Broadcast(D);
}

void ABayPlayerController::SetGameInputEnabled(bool b)
{
	if (b == bGameInput) { return; }
	bGameInput = b;
	UEnhancedInputLocalPlayerSubsystem* EIS = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!EIS || !InputSet) { return; }
	if (b) { EIS->AddMappingContext(InputSet->Game, 0); }
	else { EIS->RemoveMappingContext(InputSet->Game); }
}

UEnhancedInputUserSettings* ABayPlayerController::GetInputUserSettings() const
{
	const UEnhancedInputLocalPlayerSubsystem* EIS = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return EIS ? EIS->GetUserSettings() : nullptr;
}

void ABayPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);   // 입력 처리 (Enhanced Input 평가) 뒤에 묶음을 채운다
	TryInitInput();
	BuildFrame();
	// 멈춤: 누를 때 한 번 (트리거). 메뉴가 떠 있으면 CommonUI 가 게임 입력을 막고 Esc · B 는 메뉴의 Back 으로 간다
	if (InputSet && bGameInput && ActionTriggered(InputSet->Pause)) { OpenPause(); }
	// ui-02 t3: 되돌리기 · 다시하기 (누를 때 한 번) — 시뮬 원천에 요청만, 처리 · 거부 이유는 시뮬 Tick 이 (원형 메뉴가 열려 있으면 안 받음)
	if (InputSet && bGameInput && !Wheel)
	{
		const UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
		if (IBaySimSource* Src = Sub ? Sub->GetSimSource() : nullptr)
		{
			if (ActionTriggered(InputSet->Undo)) { Src->Undo(); }
			if (ActionTriggered(InputSet->Redo)) { Src->Redo(); }
		}
	}
	// ui-03: HUD 숨기기 — 원형 메뉴가 열려 있어도 받음 (메뉴 위에서는 Game 컨텍스트가 빠져 안 걸림)
	if (InputSet && bGameInput && ActionTriggered(InputSet->HideHud)) { bHudHidden = !bHudHidden; }
}

void ABayPlayerController::OpenPause()
{
	UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
	if (!Sub || !Sub->HasRoot() || Sub->GetActiveWidget(EBayUILayer::Menu)) { return; }
	Sub->Push(EBayUILayer::Menu, UBayPauseMenu::StaticClass());   // 서브시스템이 시뮬 멈춤 · Game 입력 뺌
}

bool ABayPlayerController::ActionTriggered(const UInputAction* A) const
{
	const UEnhancedPlayerInput* EPI = Cast<UEnhancedPlayerInput>(PlayerInput);
	const FInputActionInstance* I = EPI && A ? EPI->FindActionInstanceData(A) : nullptr;
	return I && I->GetTriggerEvent() == ETriggerEvent::Triggered;
}

void ABayPlayerController::BuildFrame()
{
	FBayInputFrame F;
	F.Device = Device;
	float Mx = 0.f, My = 0.f;
	const bool bMouse = GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	if (Device == EBayDevice::Gamepad)
	{
		int32 W = 0, H = 0;
		GetViewportSize(W, H);
		F.AimScreen = FVector2D(W * 0.5, H * 0.5);
		F.bAimValid = W > 0 && H > 0;
	}
	else
	{
		F.AimScreen = Mouse;
		F.bAimValid = bMouse;
	}
	const UEnhancedPlayerInput* EPI = Cast<UEnhancedPlayerInput>(PlayerInput);
	const bool bUsable = EPI && InputSet && bGameInput;
	// 원형 메뉴: 쥔 동안 값이 남는 액션이라 GetActionValue 로 읽음 (누를 때 한 번이 아님). 메뉴가 위에 오면 (bGameInput 꺼짐) 취소
	UpdateWheel(bUsable && EPI->GetActionValue(InputSet->ToolWheel).Get<bool>(), !bUsable);
	if (!bUsable || Wheel)   // 열려 있는 동안은 묶음이 빔 — 카메라 멈춤 · 도구 안 먹음 · 도구 고르기 안 받음 (조준 위치만 남음)
	{
		bWasDragging = false;
		Frame = F;
		return;
	}
	auto Value = [EPI](const UInputAction* A) { return EPI->GetActionValue(A); };
	auto Fired = [this](const UInputAction* A) { return ActionTriggered(A); };
	const FVector M = Value(InputSet->Move).Get<FVector>();
	F.Move = FVector(FMath::Clamp(M.X, -1.0, 1.0), FMath::Clamp(M.Y, -1.0, 1.0), FMath::Clamp(M.Z, -1.0, 1.0));
	F.bBoost = Value(InputSet->Boost).Get<bool>();
	F.PrimaryDepth = FMath::Clamp(Value(InputSet->Primary).Get<float>(), 0.f, 1.f);
	F.SecondaryDepth = FMath::Clamp(Value(InputSet->Secondary).Get<float>(), 0.f, 1.f);
	F.bAnalog = Device == EBayDevice::Gamepad;
	F.BrushSteps = Fired(InputSet->BrushSize) ? FMath::RoundToInt(Value(InputSet->BrushSize).Get<float>()) : 0;   // 값은 쥔 동안에도 남는다 — 트리거가 걸린 프레임만
	// 둘러보기: 가운데 버튼을 쥔 프레임 사이 마우스 픽셀 차 (예전 SandWaves 와 같음), 아니면 오른 스틱
	const bool bDrag = bMouse && Value(InputSet->LookDrag).Get<bool>();
	if (bDrag && bWasDragging) { F.Look = Mouse - LastMouse; }
	bWasDragging = bDrag;
	LastMouse = Mouse;
	const FVector2D Stick = Value(InputSet->Look).Get<FVector2D>();
	if (!bDrag && !Stick.IsNearlyZero()) { F.Look = Stick; F.bLookIsStick = true; }
	// 도구 고르기
	const EBayTool Before = Tools.Current;
	for (int32 k = 0; k < 6; ++k)
	{
		if (Fired(InputSet->ToolSlot[k])) { Tools.Select((EBayTool)k); }
	}
	if (Fired(InputSet->ToolPrev)) { Tools.Cycle(-1); }
	if (Fired(InputSet->ToolNext)) { Tools.Cycle(+1); }
	Frame = F;
	if (Tools.Current != Before) { OnToolChanged.Broadcast(); }
}

void ABayPlayerController::UpdateWheel(bool bHeld, bool bCancel)
{
	if (bHeld && !Wheel)
	{
		UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
		Wheel = Sub && Sub->HasRoot() ? Cast<UBayToolWheel>(Sub->Push(EBayUILayer::GameMenu, UBayToolWheel::StaticClass())) : nullptr;
		WheelOpenFrame = GFrameCounter;
		if (Wheel && Device == EBayDevice::MouseKeyboard)
		{
			int32 W = 0, H = 0;
			GetViewportSize(W, H);
			SetMouseLocation(W / 2, H / 2);   // 가운데에서 어느 쪽으로 움직였나로 고른다
		}
	}
	else if (Wheel && !bHeld)
	{
		if (!bCancel && GFrameCounter > WheelOpenFrame + 1) { Wheel->UpdateFromInput(this); }   // 뗀 프레임의 마지막 방향까지
		const int32 Sel = bCancel ? -1 : Wheel->GetSelected();
		Wheel->DeactivateWidget();
		Wheel = nullptr;
		if (Sel >= 0 && Tools.Current != (EBayTool)Sel)
		{
			Tools.Select((EBayTool)Sel);
			OnToolChanged.Broadcast();
		}
	}
	else if (Wheel && GFrameCounter > WheelOpenFrame + 1) { Wheel->UpdateFromInput(this); }   // 연 프레임 · 그 다음 프레임은 건너뜀 (커서를 옮긴 게 아직 안 보임)
}
