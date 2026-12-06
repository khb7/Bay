#include "BayUIScript.h"
#include "BayPlayerController.h"
#include "../Play/SandWaves.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Slate/SceneViewport.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

DEFINE_LOG_CATEGORY_STATIC(LogBayUIScript, Log, All);

// ---- 실행 문맥 · 가짜 입력 ----

ABayPlayerController* FBayUIScriptRun::PC() const
{
	return World ? Cast<ABayPlayerController>(UGameplayStatics::GetPlayerController(World, 0)) : nullptr;
}

void FBayUIScriptRun::Check(const TCHAR* Name, bool bOk, const FString& Why)
{
	++NTotal;
	if (bOk) { ++NPass; UE_LOG(LogBayUIScript, Display, TEXT("UITEST %s PASS"), Name); }
	else { UE_LOG(LogBayUIScript, Error, TEXT("UITEST %s FAIL %s"), Name, *Why); }
}

void FBayUIScriptRun::Shot(const TCHAR* Name)
{
	if (ShotDir.IsEmpty()) { return; }
	FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, FString(Name) + TEXT(".png")), true, false);
}

namespace BayUIInject
{
	static FVector2D ToAbs(const FVector2D& Px)
	{
		FSceneViewport* V = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewport() : nullptr;
		if (!V || V->GetSizeXY().X <= 0) { return Px; }
		const FGeometry& G = V->GetCachedGeometry();
		const FVector2D N(Px.X / V->GetSizeXY().X, Px.Y / V->GetSizeXY().Y);
		return FVector2D(G.LocalToAbsolute(FVector2f(N * FVector2D(G.GetLocalSize()))));
	}

	void MouseMove(const FVector2D& Px)
	{
		FSlateApplication& S = FSlateApplication::Get();
		if (FSceneViewport* V = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewport() : nullptr) { V->SetMouse(FMath::RoundToInt(Px.X), FMath::RoundToInt(Px.Y)); }
		const FVector2D A = ToAbs(Px);
		S.ProcessMouseMoveEvent(FPointerEvent(0, 0, A, A - FVector2D(4.0, 0.0), S.GetPressedMouseButtons(), EKeys::Invalid, 0.f, S.GetModifierKeys()));   // 차 ≠ 0 → CommonInput 이 마우스로
	}

	void MouseButton(const FKey& Key, bool bDown, const FVector2D& Px)
	{
		FSlateApplication& S = FSlateApplication::Get();
		const FVector2D A = ToAbs(Px);
		TSet<FKey> Pressed = S.GetPressedMouseButtons();
		if (bDown) { Pressed.Add(Key); } else { Pressed.Remove(Key); }
		const FPointerEvent E(0, 0, A, A, Pressed, Key, 0.f, S.GetModifierKeys());
		if (bDown) { S.ProcessMouseButtonDownEvent(nullptr, E); }
		else { S.ProcessMouseButtonUpEvent(E); }
	}

	void Key(const FKey& Key, bool bDown, bool bRepeat)
	{
		const FKeyEvent E(Key, FSlateApplication::Get().GetModifierKeys(), 0, bRepeat, 0, 0);
		if (bDown) { FSlateApplication::Get().ProcessKeyDownEvent(E); }
		else { FSlateApplication::Get().ProcessKeyUpEvent(E); }
	}

	void Wheel(float Notches, const FVector2D& Px)
	{
		FSlateApplication& S = FSlateApplication::Get();
		const FVector2D A = ToAbs(Px);
		S.ProcessMouseWheelOrGestureEvent(FPointerEvent(0, 0, A, A, S.GetPressedMouseButtons(), EKeys::Invalid, Notches, S.GetModifierKeys()), nullptr);
	}

	void Analog(const FKey& Key, float Value)
	{
		FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(Key, FSlateApplication::Get().GetModifierKeys(), 0, false, 0, 0, Value));
	}
}

// ---- 공통 단계 ----

namespace
{
	FBayUIStep Wait(int32 Frames) { return [Frames](FBayUIScriptRun& R) { return R.StepFrame >= Frames; }; }

	/** 컨트롤러 · 입력 · 뷰포트가 생기고 Sec 초 지난 뒤. 창을 앞으로 · 포커스를 뷰포트로 */
	FBayUIStep WaitReady(double Sec)
	{
		return [Sec](FBayUIScriptRun& R)
		{
			const ABayPlayerController* PC = R.PC();
			if (!PC || !PC->GetInputSet() || !GEngine->GameViewport || !GEngine->GameViewport->GetGameViewport() || R.StepTime() < Sec || R.StepFrame < 30) { return false; }
			if (TSharedPtr<SWindow> W = GEngine->GameViewport->GetWindow()) { W->BringToFront(true); }
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
			return true;
		};
	}

	FVector2D ViewSize(const FBayUIScriptRun& R)
	{
		int32 W = 0, H = 0;
		if (const ABayPlayerController* PC = R.PC()) { PC->GetViewportSize(W, H); }
		return FVector2D(W, H);
	}

	// ---- 시나리오: device — 마우스 → 패드 바꿈 (Task 2) ----
	void BuildDevice(TArray<FBayUIStep>& S)
	{
		struct FState { FVector2D Px; float Depth0 = 0.f; };
		TSharedRef<FState> St = MakeShared<FState>();
		S.Add(WaitReady(2.0));
		S.Add([St](FBayUIScriptRun& R)
		{
			const FVector2D V = ViewSize(R);
			St->Px = FVector2D(FMath::RoundToDouble(V.X * 0.875), FMath::RoundToDouble(V.Y * 0.5));   // 화면 오른쪽 1/4 가운데
			BayUIInject::MouseMove(St->Px);
			BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px);
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)   // 주 동작이 잡힌 프레임에 검사 (최대 30 프레임)
		{
			const FBayInputFrame& F = R.PC()->GetFrame();
			if (F.PrimaryDepth <= 0.f && R.StepFrame < 30) { return false; }
			const bool bOk = F.Device == EBayDevice::MouseKeyboard && F.bAimValid && FVector2D::Distance(F.AimScreen, St->Px) <= 1.5 && F.PrimaryDepth >= 0.99f && !F.bAnalog;
			R.Check(TEXT("InputDeviceMouse"), bOk, FString::Printf(TEXT("장치 %d · 조준 (%.1f, %.1f) / 커서 (%.1f, %.1f) · 주 %.2f · 프레임 %d"), (int32)F.Device, F.AimScreen.X, F.AimScreen.Y, St->Px.X, St->Px.Y, F.PrimaryDepth, R.StepFrame));
			return true;
		});
		S.Add([](FBayUIScriptRun& R)   // 좌 버튼을 쥔 채 패드 RT 0.8 — 실제 패드처럼 디지털 키 (장치 판정) + 아날로그 축
		{
			BayUIInject::Key(EKeys::Gamepad_RightTrigger, true);
			BayUIInject::Analog(EKeys::Gamepad_RightTriggerAxis, 0.8f);
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)   // 장치가 바뀐 바로 그 프레임
		{
			const FBayInputFrame& F = R.PC()->GetFrame();
			if (F.Device != EBayDevice::Gamepad && R.StepFrame < 30) { return false; }
			const FVector2D C = ViewSize(R) * 0.5;
			St->Depth0 = F.PrimaryDepth;
			const bool bOk = F.Device == EBayDevice::Gamepad && F.bAimValid && FVector2D::Distance(F.AimScreen, C) <= 0.5 && FMath::IsNearlyEqual(F.PrimaryDepth, 0.8f, 1e-3f) && F.bAnalog;
			R.Check(TEXT("InputDeviceSwitch"), bOk, FString::Printf(TEXT("장치 %d · 조준 (%.1f, %.1f) / 가운데 (%.1f, %.1f) · 주 %.3f · 프레임 %d"), (int32)F.Device, F.AimScreen.X, F.AimScreen.Y, C.X, C.Y, F.PrimaryDepth, R.StepFrame));
			R.Shot(TEXT("device"));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)   // 5 프레임 뒤에도 쥔 좌 버튼 (1.0) 이 돌아오지 않음 = 이전 주 동작 끊김
		{
			if (R.StepFrame < 5) { return false; }
			const FBayInputFrame& F = R.PC()->GetFrame();
			const bool bOk = F.Device == EBayDevice::Gamepad && FMath::IsNearlyEqual(St->Depth0, 0.8f, 1e-3f) && F.PrimaryDepth <= 0.8f + 1e-3f;
			R.Check(TEXT("InputDeviceSwitchHint"), bOk, FString::Printf(TEXT("바뀐 프레임 주 %.3f · 5 프레임 뒤 주 %.3f · 장치 %d"), St->Depth0, F.PrimaryDepth, (int32)F.Device));
			BayUIInject::Analog(EKeys::Gamepad_RightTriggerAxis, 0.f);
			BayUIInject::Key(EKeys::Gamepad_RightTrigger, false);
			BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px);
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: tools — 손 확인 대신 (`-sandwaves -nest` 와 같이): 1 + 좌 파기 · 우 쌓기 · 2 + 좌 아무 일 없음 · 5 + 좌 물 ----
	void BuildTools(TArray<FBayUIStep>& S)
	{
		struct FState { double Dug = 0.0, Piled = 0.0; float Water = 0.f; FVector2D Px; };
		TSharedRef<FState> St = MakeShared<FState>();
		auto Totals = [](FBayUIScriptRun& R, double& D, double& P, float& W)
		{
			D = P = 0.0; W = 0.f;
			if (const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>()) { SW->GetToolTotals(D, P, W); return true; }
			return false;
		};
		S.Add(WaitReady(4.0));
		S.Add([St, Totals](FBayUIScriptRun& R)
		{
			if (!Totals(R, St->Dug, St->Piled, St->Water)) { R.Check(TEXT("ToolsSandWaves"), false, TEXT("-sandwaves 없음")); }
			St->Px = ViewSize(R) * 0.5;
			BayUIInject::MouseMove(St->Px);
			return true;
		});
		// (키, 버튼, 이름, 바뀌어야 할 누계) — 누계 0 파냄 · 1 쌓음 · 2 물 · -1 아무것도
		struct FCase { FKey Slot; FKey Button; const TCHAR* Name; int32 Which; };
		const FCase Cases[] = {
			{ EKeys::One, EKeys::LeftMouseButton, TEXT("ToolDig"), 0 },
			{ EKeys::One, EKeys::RightMouseButton, TEXT("ToolPile"), 1 },
			{ EKeys::Two, EKeys::LeftMouseButton, TEXT("ToolUnavailable"), -1 },
			{ EKeys::Five, EKeys::LeftMouseButton, TEXT("ToolPour"), 2 },
		};
		for (const FCase& C : Cases)
		{
			S.Add([C](FBayUIScriptRun& R) { BayUIInject::Key(C.Slot, true); return true; });
			S.Add([St, C](FBayUIScriptRun& R)
			{
				if (R.StepFrame < 1) { return false; }   // 누름 · 뗌을 다른 프레임에
				BayUIInject::Key(C.Slot, false);
				BayUIInject::MouseButton(C.Button, true, St->Px);
				return true;
			});
			S.Add([St, C, Totals](FBayUIScriptRun& R)
			{
				if (R.StepFrame == 30) { BayUIInject::MouseButton(C.Button, false, St->Px); }   // 30 프레임 쥠
				if (R.StepFrame < 34) { return false; }   // 뗀 뒤 SandWaves 가 한 번 더 도는 프레임까지 기다려 다음 항목에 섞이지 않게
				double D, P; float W;
				Totals(R, D, P, W);
				const double Dd = D - St->Dug, Dp = P - St->Piled, Dw = W - St->Water;
				const bool bOk = C.Which == 0 ? Dd > 0.0 && Dp == 0.0 && Dw == 0.0
					: C.Which == 1 ? Dp > 0.0 && Dd == 0.0 && Dw == 0.0
					: C.Which == 2 ? Dw > 0.0 && Dd == 0.0 && Dp == 0.0
					: Dd == 0.0 && Dp == 0.0 && Dw == 0.0;
				R.Check(C.Name, bOk, FString::Printf(TEXT("도구 %d · 파냄 %+.2f L · 쌓음 %+.2f L · 물 %+.2f L"), (int32)R.PC()->Tools.Current, Dd * 1e3, Dp * 1e3, Dw * 1e3));
				St->Dug = D; St->Piled = P; St->Water = W;
				return true;
			});
		}
		S.Add([](FBayUIScriptRun& R) { R.Shot(TEXT("tools")); return true; });
		S.Add(Wait(3));
	}

	// ---- 시나리오: press — "누를 때 한 번" 액션은 쥐고 있어도 한 번 (Task 2 수정 I1) ----
	/** Key 를 Frames 프레임 쥐고 (반복 누름 포함) 떼고 2 프레임 더 — 그동안 묶음의 BrushSteps 를 *Sum 에 더함 */
	FBayUIStep HoldKey(FKey Key, int32 Frames, TSharedRef<int32> Sum)
	{
		return [Key, Frames, Sum](FBayUIScriptRun& R)
		{
			if (R.StepFrame > 0) { *Sum += R.PC()->GetFrame().BrushSteps; }   // 이전 프레임 주입분부터
			if (R.StepFrame == 0) { *Sum = 0; BayUIInject::Key(Key, true); }
			else if (R.StepFrame < Frames) { BayUIInject::Key(Key, true, true); }
			else if (R.StepFrame == Frames) { BayUIInject::Key(Key, false); }
			return R.StepFrame >= Frames + 2;
		};
	}

	void BuildPress(TArray<FBayUIStep>& S)
	{
		struct FState { EBayTool T0 = EBayTool::Shovel; int32 NChanged = 0; FDelegateHandle H; };
		TSharedRef<FState> St = MakeShared<FState>();
		TSharedRef<int32> Sum = MakeShared<int32>(0);
		S.Add(WaitReady(2.0));
		S.Add([St](FBayUIScriptRun& R)
		{
			St->T0 = R.PC()->Tools.Current;
			St->H = R.PC()->OnToolChanged.AddLambda([St]() { ++St->NChanged; });
			return true;
		});
		S.Add(HoldKey(EKeys::Gamepad_RightShoulder, 10, Sum));
		S.Add([St](FBayUIScriptRun& R)
		{
			FBayToolState Want; Want.Select(St->T0); Want.Cycle(+1);
			const EBayTool Now = R.PC()->Tools.Current;
			R.Check(TEXT("HoldToolNextOnce"), Now == Want.Current && St->NChanged == 1, FString::Printf(TEXT("처음 %d → 지금 %d (기대 %d) · 바뀜 알림 %d 번"), (int32)St->T0, (int32)Now, (int32)Want.Current, St->NChanged));
			R.PC()->OnToolChanged.Remove(St->H);
			return true;
		});
		S.Add(HoldKey(EKeys::Gamepad_DPad_Right, 10, Sum));
		S.Add([Sum](FBayUIScriptRun& R) { R.Check(TEXT("HoldBrushOnce"), *Sum == 1, FString::Printf(TEXT("십자 우 10 프레임 → 반지름 %d 단계"), *Sum)); return true; });
		S.Add([Sum](FBayUIScriptRun& R)   // 마우스로 돌아와 휠 한 칸
		{
			const FVector2D C = ViewSize(R) * 0.5;
			BayUIInject::MouseMove(C);
			BayUIInject::Wheel(1.f, C);
			*Sum = 0;
			return true;
		});
		S.Add([Sum](FBayUIScriptRun& R)
		{
			*Sum += R.PC()->GetFrame().BrushSteps;
			if (R.StepFrame < 5) { return false; }
			R.Check(TEXT("WheelOneStep"), *Sum == 1 && R.PC()->GetFrame().Device == EBayDevice::MouseKeyboard, FString::Printf(TEXT("휠 한 칸 → %d 단계 · 장치 %d"), *Sum, (int32)R.PC()->GetFrame().Device));
			return true;
		});
		S.Add(Wait(3));
	}

	struct FBayUIScenario { const TCHAR* Name; void (*Build)(TArray<FBayUIStep>&); };
	/** 시나리오 표 — 뒤 Task 가 hud · wheel · pause · title 을 더한다 */
	const FBayUIScenario GScenarios[] = {
		{ TEXT("device"), &BuildDevice },
		{ TEXT("tools"), &BuildTools },
		{ TEXT("press"), &BuildPress },
	};
}

// ---- 실행기 ----

bool UBayUIScriptSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Name;
	return FParse::Value(FCommandLine::Get(), TEXT("uiscript="), Name) && Super::ShouldCreateSubsystem(Outer);
}

void UBayUIScriptSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const TCHAR* Cmd = FCommandLine::Get();
	FString Name;
	FParse::Value(Cmd, TEXT("uiscript="), Name);
	FParse::Value(Cmd, TEXT("uishot="), Run.ShotDir);
	Run.World = &World;
	for (const FBayUIScenario& Sc : GScenarios)
	{
		if (Name.Equals(Sc.Name, ESearchCase::IgnoreCase)) { Sc.Build(Steps); }
	}
	if (Steps.IsEmpty())
	{
		Run.Check(TEXT("Scenario"), false, FString::Printf(TEXT("시나리오 '%s' 없음"), *Name));
		Finish();
	}
	// 창이 앞에 없어도 (자동 실행) 가짜 입력이 CommonInput · 뷰포트에 닿게
	FSlateApplication::Get().SetHandleDeviceInputWhenApplicationNotActive(true);
	UE_LOG(LogBayUIScript, Display, TEXT("UITEST 시작 %s (%d 단계)"), *Name, Steps.Num());
	Run.StepStart = FPlatformTime::Seconds();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBayUIScriptSubsystem::Tick));
}

void UBayUIScriptSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

void UBayUIScriptSubsystem::Finish()
{
	UE_LOG(LogBayUIScript, Display, TEXT("UITEST DONE %d/%d"), Run.NPass, Run.NTotal);
	ExitFrames = 10;   // 마지막 스크린샷이 써질 프레임을 남긴다
}

bool UBayUIScriptSubsystem::Tick(float DeltaTime)
{
	if (ExitFrames >= 0)
	{
		if (--ExitFrames < 0) { FPlatformMisc::RequestExit(false); return false; }
		return true;
	}
	if (StepIdx >= Steps.Num()) { Finish(); return true; }
	if (Run.StepTime() > 30.0)
	{
		Run.Check(TEXT("Timeout"), false, FString::Printf(TEXT("단계 %d 가 30 s 넘음"), StepIdx));
		Finish();
		return true;
	}
	if (Steps[StepIdx](Run))
	{
		++StepIdx;
		Run.StepFrame = 0;
		Run.StepStart = FPlatformTime::Seconds();
	}
	else { ++Run.StepFrame; }
	return true;
}
