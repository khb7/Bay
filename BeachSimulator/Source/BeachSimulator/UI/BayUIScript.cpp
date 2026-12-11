#include "BayUIScript.h"
#include "BayConfirm.h"
#include "BayGameUserSettings.h"
#include "BayHud.h"
#include "BayPauseMenu.h"
#include "BaySettingsScreen.h"
#include "BaySession.h"
#include "BayTitleScreen.h"
#include "BayStyle.h"
#include "BayPlayerController.h"
#include "BayToolModel.h"
#include "BayToolWheel.h"
#include "BayUISubsystem.h"
#include "CommonActivatableWidget.h"
#include "CommonInputModeTypes.h"
#include "Components/ScrollBox.h"
#include "RHI.h"
#include "HAL/IConsoleManager.h"
#include "../Play/SandWaves.h"
#include "../Play/EnvironmentClock.h"
#include "../Net/SandNetSession.h"
#include "BayAutosave.h"
#include "BayBeachState.h"
#include "BayBeachList.h"
#include "BayNewBeach.h"
#include "BaySaveFiles.h"
#include "BayUndo.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Misc/ConfigCacheIni.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/GameInstance.h"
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
	if (bOk) { ++NPass; UE_LOG(LogBayUIScript, Display, TEXT("UITEST %s PASS%s%s"), Name, Why.IsEmpty() ? TEXT("") : TEXT(" "), *Why); }   // ui-02 t3: 통과도 값을 남김 (기록용)
	else { UE_LOG(LogBayUIScript, Error, TEXT("UITEST %s FAIL %s"), Name, *Why); }
}

void FBayUIScriptRun::Shot(const TCHAR* Name)
{
	if (ShotDir.IsEmpty()) { return; }
	FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, FString(Name) + TEXT(".png")), true, false);
}

namespace BayUIInject
{
	FVector2D ToAbs(const FVector2D& Px)
	{
		FSceneViewport* V = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewport() : nullptr;
		if (!V || V->GetSizeXY().X <= 0) { return Px; }
		const FGeometry& G = V->GetCachedGeometry();
		const FVector2D N(Px.X / V->GetSizeXY().X, Px.Y / V->GetSizeXY().Y);
		return FVector2D(G.LocalToAbsolute(FVector2f(N * FVector2D(G.GetLocalSize()))));
	}

	FVector2D FromAbs(const FVector2D& Abs)
	{
		FSceneViewport* V = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewport() : nullptr;
		if (!V || V->GetSizeXY().X <= 0) { return Abs; }
		const FGeometry& G = V->GetCachedGeometry();
		const FVector2D L(G.AbsoluteToLocal(FVector2f(Abs)));
		const FVector2D Sz(G.GetLocalSize());
		return FVector2D(L.X / Sz.X * V->GetSizeXY().X, L.Y / Sz.Y * V->GetSizeXY().Y);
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

	// ---- 시나리오: hud — 레이어 · HUD 도구 칸 · 힌트 (Task 3). `-sandwaves -nest` 와 같이. -sandwavesshot 를 같이 주면 루트 없음만 본다 ----
	UBayHud* Hud(const FBayUIScriptRun& R)
	{
		const UBayUISubsystem* Sub = UBayUISubsystem::Get(R.World);
		return Sub ? Cast<UBayHud>(Sub->GetActiveWidget(EBayUILayer::Game)) : nullptr;
	}

	/** 슬롯 키를 누르고 (다음 프레임 뗌) 컨트롤러 도구가 Want 가 될 때까지 */
	void AddSelect(TArray<FBayUIStep>& S, FKey Key, EBayTool Want)
	{
		S.Add([Key](FBayUIScriptRun& R) { BayUIInject::Key(Key, true); return true; });
		S.Add([Key, Want](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 1) { BayUIInject::Key(Key, false); }
			return R.StepFrame >= 2 && (R.PC()->Tools.Current == Want || R.StepFrame >= 30);
		});
		S.Add(Wait(2));
	}

	FString HudState(const UBayHud* H)
	{
		return H ? FString::Printf(TEXT("HUD 칸 %d · 힌트 '%s' / '%s'"), (int32)H->GetShownTool(), *H->GetHintText(EBayAction::Primary).ToString(), *H->GetHintText(EBayAction::Secondary).ToString()) : FString(TEXT("HUD 없음"));
	}

	FBayUIStep CtrlTap(FKey Key);   // undo 시나리오 쪽

	void BuildHud(TArray<FBayUIStep>& S)
	{
		if (!BayShouldShowUI(false, FCommandLine::Get()))
		{
			S.Add([](FBayUIScriptRun& R)
			{
				if (R.StepTime() < 3.0) { return false; }
				const UBayUISubsystem* Sub = UBayUISubsystem::Get(R.World);
				R.Check(TEXT("NoUiInShot"), Sub && !Sub->HasRoot(), Sub ? TEXT("루트 있음") : TEXT("UI 서브시스템 없음"));
				R.bStop = true;
				return true;
			});
			return;
		}
		S.Add(WaitReady(3.0));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayUISubsystem* Sub = UBayUISubsystem::Get(R.World);
			const bool bOk = Sub && Sub->HasRoot() && Sub->TopActiveLayer() == EBayUILayer::Game && Hud(R);
			R.Check(TEXT("HudLayers"), bOk, Sub ? FString::Printf(TEXT("루트 %d · 맨 위 층 %d · HUD %d"), Sub->HasRoot(), (int32)Sub->TopActiveLayer(), Hud(R) != nullptr) : FString(TEXT("UI 서브시스템 없음")));
			BayUIInject::MouseMove(ViewSize(R) * 0.5);   // 장치 = 마우스 · 키보드
			return true;
		});
		AddSelect(S, EKeys::One, EBayTool::Shovel);
		S.Add([](FBayUIScriptRun& R) { R.Shot(TEXT("hud_shovel")); return true; });
		S.Add(Wait(3));
		AddSelect(S, EKeys::Five, EBayTool::Water);
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const bool bOk = H && H->GetShownTool() == EBayTool::Water && H->GetHintText(EBayAction::Primary).ToString() == TEXT("좌클릭 붓기")
				&& H->GetHintText(EBayAction::Secondary).ToString() == TEXT("우클릭 준비 중") && !H->IsSlotMuted(EBayTool::Water);
			R.Check(TEXT("HudToolHint"), bOk, HudState(H));
			BayUIInject::Key(EKeys::Gamepad_RightTrigger, true);   // 패드로 바꿈 (디지털 누름만 — 아날로그 축이 없으니 붓지 않음)
			return true;
		});
		S.Add([](FBayUIScriptRun& R)   // 장치 바뀜 알림 → 힌트 글자
		{
			if (R.StepFrame == 1) { BayUIInject::Key(EKeys::Gamepad_RightTrigger, false); }
			if (R.StepFrame < 1) { return false; }
			const UBayHud* H = Hud(R);
			const bool bOk = H && H->GetHintText(EBayAction::Primary).ToString() == TEXT("RT 붓기") && H->GetHintText(EBayAction::Secondary).ToString() == TEXT("LT 준비 중");
			if (!bOk && R.StepFrame < 30) { return false; }
			R.Check(TEXT("HudGlyphDevice"), bOk, HudState(H));
			return true;
		});
		S.Add(Wait(2));
		AddSelect(S, EKeys::Two, EBayTool::Form);
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const bool bOk = H && H->GetShownTool() == EBayTool::Form && H->IsSlotMuted(EBayTool::Form)
				&& H->GetHintText(EBayAction::Primary).ToString().EndsWith(TEXT("준비 중")) && H->GetHintText(EBayAction::Secondary).ToString().EndsWith(TEXT("준비 중"));
			R.Check(TEXT("HudUnavailableSlot"), bOk, HudState(H));
			R.Shot(TEXT("hud_form"));
			return true;
		});
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)   // 시계가 시뮬 시각을 따라감 (시뮬 소스 등록 확인)
		{
			const UBayHud* H = Hud(R);
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FBayHudData D;
			if (SW) { SW->GetHudData(D); }
			if ((!H || H->GetShownSec() < 2) && R.StepTime() < 10.0) { return false; }
			const bool bOk = H && SW && FMath::Abs(H->GetShownSec() - FMath::FloorToInt(D.SimTime)) <= 1 && H->GetShownSec() >= 2 && D.BrushRadiusM > 0.f;   // 위젯 틱과 한 프레임 어긋날 수 있음
			R.Check(TEXT("HudSimSource"), bOk, FString::Printf(TEXT("HUD 초 %d · 시뮬 %.2f s · 브러시 %.2f m"), H ? H->GetShownSec() : -1, D.SimTime, D.BrushRadiusM));
			return true;
		});
		// ui-03: HUD 숨기기 — F1 로 숨김 → 숨긴 채 Ctrl+Z (되돌릴 것 없음) 알림은 뜸 → 패드 보기로 다시 보임
		auto TapKey = [](FKey Key) -> FBayUIStep
		{
			return [Key](FBayUIScriptRun& R)
			{
				if (R.StepFrame == 0) { BayUIInject::Key(Key, true); return false; }
				if (R.StepFrame == 1) { BayUIInject::Key(Key, false); return false; }
				return R.StepFrame >= 3;
			};
		};
		auto Shown = [](const UBayHud* H) { return FString::Printf(TEXT("숨김 %d · 컨트롤러 %d · 알림 '%s'"), H ? H->IsHudHidden() : -1, H && H->GetOwningPlayer<ABayPlayerController>() ? H->GetOwningPlayer<ABayPlayerController>()->IsHudHidden() : -1, H ? *H->GetUndoToast().ToString() : TEXT("")); };
		S.Add(TapKey(EKeys::F1));
		S.Add([Shown](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			// 엔진 디버그 키 (F1 와이어프레임) 는 DefaultInput.ini 에서 뺐다 — 보기 모드가 그대로여야
			const int32 VM = GEngine && GEngine->GameViewport ? GEngine->GameViewport->ViewModeIndex : -1;
			R.Check(TEXT("HudHideF1"), H && H->IsHudHidden() && VM == VMI_Lit, Shown(H) + FString::Printf(TEXT(" · 보기 모드 %d (Lit %d)"), VM, (int32)VMI_Lit));
			R.Shot(TEXT("hud_hidden"));
			return true;
		});
		S.Add(Wait(3));
		S.Add(CtrlTap(EKeys::Z));
		S.Add([Shown](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const bool bOk = H && H->IsHudHidden() && !H->GetUndoToast().IsEmpty();
			if (!bOk && R.StepFrame < 30) { return false; }
			R.Check(TEXT("HudHiddenToast"), bOk, Shown(H));
			R.Shot(TEXT("hud_hidden_toast"));
			return true;
		});
		S.Add(TapKey(EKeys::Gamepad_Special_Left));
		S.Add([Shown](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			R.Check(TEXT("HudShowPad"), H && !H->IsHudHidden(), Shown(H));
			return true;
		});
	}

	// ---- Task 5 공통: 층 · 키 한 번 · 기다림 · 위젯 클릭 · 놀이 입력 설정 ----
	UBayUISubsystem* UISub(const FBayUIScriptRun& R) { return UBayUISubsystem::Get(R.World); }

	template<class T> T* ActiveOn(const FBayUIScriptRun& R, EBayUILayer L)
	{
		const UBayUISubsystem* S = UISub(R);
		return S ? Cast<T>(S->GetActiveWidget(L)) : nullptr;
	}

	EBayUILayer TopLayer(const FBayUIScriptRun& R)
	{
		const UBayUISubsystem* S = UISub(R);
		return S ? S->TopActiveLayer() : EBayUILayer::Game;
	}

	/** 키 한 번: 프레임 0 누름 · 1 뗌 */
	FBayUIStep Tap(FKey Key)
	{
		return [Key](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { BayUIInject::Key(Key, true); return false; }
			BayUIInject::Key(Key, false);
			return true;
		};
	}

	/** Pred 가 참이 될 때까지 (최대 Frames). 넘으면 FAIL Name 쓰고 남은 단계 건너뜀 */
	FBayUIStep Until(const TCHAR* Name, TFunction<bool(FBayUIScriptRun&)> Pred, int32 Frames = 60)
	{
		return [Name, Pred, Frames](FBayUIScriptRun& R)
		{
			if (Pred(R)) { return true; }
			if (R.StepFrame < Frames) { return false; }
			R.Check(Name, false, FString::Printf(TEXT("%d 프레임 안에 안 됨 (맨 위 층 %d)"), Frames, (int32)TopLayer(R)));
			R.bStop = true;
			return true;
		};
	}

	/** 위젯 가운데를 실제 왼쪽 클릭 (커서 이동 → 누름 → 다음 프레임 뗌). 그려진 뒤 (2 프레임) 에 누름. 못 찾으면 FAIL */
	FBayUIStep Click(const TCHAR* Name, TFunction<UWidget*(FBayUIScriptRun&)> Find)
	{
		struct FS { int32 DownFrame = -1; FVector2D Px; };
		TSharedRef<FS> St = MakeShared<FS>();
		return [Name, Find, St](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { St->DownFrame = -1; }
			if (St->DownFrame < 0)
			{
				UWidget* W = R.StepFrame >= 2 ? Find(R) : nullptr;
				if (W && R.StepFrame == 2)   // 스크롤 상자 안이면 보이게 굴림 (안 보이는 줄은 크기 0)
				{
					for (UWidget* P = W->GetParent(); P; P = P->GetParent())
					{
						if (UScrollBox* SB = Cast<UScrollBox>(P)) { SB->ScrollWidgetIntoView(W, false); break; }
					}
					return false;
				}
				const FGeometry G = W ? W->GetCachedGeometry() : FGeometry();
				if (!W || G.GetLocalSize().X <= 0.f || !W->GetIsEnabled())
				{
					if (R.StepFrame < 60) { return false; }
					UWidget* W2 = Find(R);
					R.Check(Name, false, FString::Printf(TEXT("클릭할 위젯 없음 (맨 위 층 %d · 위젯 %d · 켜짐 %d · 크기 %.0f)"), (int32)TopLayer(R), W2 != nullptr, W2 && W2->GetIsEnabled(), W2 ? W2->GetCachedGeometry().GetLocalSize().X : -1.f));
					R.Shot(TEXT("click_fail"));
					R.bStop = true;
					return true;
				}
				St->Px = BayUIInject::FromAbs(FVector2D(G.GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f))));
				BayUIInject::MouseMove(St->Px);
				BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px);
				St->DownFrame = R.StepFrame;
				return false;
			}
			if (R.StepFrame == St->DownFrame + 1) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px); }
			return R.StepFrame >= St->DownFrame + 3;
		};
	}

	/** 놀이 입력 설정 (BeginPlay 의 GameAndUI 와 같음) 으로 돌아왔나: 마우스 누르는 동안만 가둠 · 안 가둠 · 커서 보임 · Game 입력 켬 · CommonUI All */
	bool GameplayInputBack(FBayUIScriptRun& R, FString& Why)
	{
		UGameViewportClient* GVC = GEngine ? GEngine->GameViewport : nullptr;
		ABayPlayerController* PC = R.PC();
		const UCommonUIActionRouterBase* Router = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
		if (!GVC || !PC) { Why = TEXT("뷰포트 · 컨트롤러 없음"); return false; }
		const EMouseCaptureMode Cap = GVC->GetMouseCaptureMode();
		const EMouseLockMode Lock = GVC->GetMouseLockMode();
		const ECommonInputMode Mode = Router ? Router->GetActiveInputMode() : ECommonInputMode::All;
		Why = FString::Printf(TEXT("가둠 %d (기대 %d) · 잠금 %d · 가둘 때 커서 숨김 %d · 입력 무시 %d · Game 입력 %d · 커서 %d · CommonUI 모드 %d"),
			(int32)Cap, (int32)EMouseCaptureMode::CaptureDuringMouseDown, (int32)Lock, GVC->HideCursorDuringCapture(), GVC->IgnoreInput(), PC->IsGameInputEnabled(), PC->ShouldShowMouseCursor(), (int32)Mode);
		return Cap == EMouseCaptureMode::CaptureDuringMouseDown && Lock == EMouseLockMode::DoNotLock && !GVC->HideCursorDuringCapture() && !GVC->IgnoreInput()
			&& PC->IsGameInputEnabled() && PC->ShouldShowMouseCursor() && Mode == ECommonInputMode::All;
	}

	UEnhancedInputUserSettings* InputUS(const FBayUIScriptRun& R) { return R.PC() ? R.PC()->GetInputUserSettings() : nullptr; }

	/** Back 키 (Esc · B) 를 6 프레임마다 눌러 Menu · Modal 을 하나씩 닫아 Game 까지 (최대 90 프레임) */
	void AddCloseAll(TArray<FBayUIStep>& S, const TCHAR* Name, FKey Back = EKeys::Escape)
	{
		S.Add([Name, Back](FBayUIScriptRun& R)
		{
			const int32 Phase = R.StepFrame % 6;
			if (Phase == 1) { BayUIInject::Key(Back, false); }
			if (TopLayer(R) == EBayUILayer::Game && Phase != 0) { return true; }
			if (Phase == 0 && TopLayer(R) != EBayUILayer::Game) { BayUIInject::Key(Back, true); }
			if (R.StepFrame < 90) { return false; }
			R.Check(Name, false, FString::Printf(TEXT("Back 으로 Game 까지 안 닫힘 (층 %d)"), (int32)TopLayer(R)));
			R.bStop = true;
			return true;
		});
	}

	/** Esc → 일시정지 → "설정" → 탭 */
	void AddOpenSettings(TArray<FBayUIStep>& S, EBaySettingsTab Tab)
	{
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("PauseOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }));
		S.Add(Click(TEXT("ClickSettings"), [](FBayUIScriptRun& R) -> UWidget* { const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu); return P ? P->GetItem(EBayPauseItem::Settings) : nullptr; }));
		S.Add(Until(TEXT("SettingsOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu) != nullptr; }));
		S.Add(Click(TEXT("ClickTab"), [Tab](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetTabButton(Tab) : nullptr; }));
		S.Add(Until(TEXT("SettingsTab"), [Tab](FBayUIScriptRun& R) { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W && W->GetTab() == Tab; }));
		S.Add(Wait(2));
	}

	/** 게임에서 Key 를 쥐고 PrimaryDepth 최대 (Frames 프레임) */
	FBayUIStep HoldPrimary(FKey Key, TSharedRef<float> MaxDepth, int32 Frames = 20)
	{
		return [Key, MaxDepth, Frames](FBayUIScriptRun& R)
		{
			const FVector2D C = ViewSize(R) * 0.5;
			if (R.StepFrame == 0)
			{
				*MaxDepth = 0.f;
				if (Key.IsMouseButton()) { BayUIInject::MouseButton(Key, true, C); } else { BayUIInject::Key(Key, true); }
				return false;
			}
			*MaxDepth = FMath::Max(*MaxDepth, R.PC()->GetFrame().PrimaryDepth);
			if (R.StepFrame < Frames) { return false; }
			if (Key.IsMouseButton()) { BayUIInject::MouseButton(Key, false, C); } else { BayUIInject::Key(Key, false); }
			return true;
		};
	}

	// ---- 시나리오: wheel — 도구 원형 메뉴 (Task 4). `-sandwaves -nest` 와 같이: Tab 누름 → 층 · 열려 있는 동안 주 동작이 안 먹음 · 왼쪽 아래 (240°) → 뗌 → 물 ----
	void BuildWheel(TArray<FBayUIStep>& S)
	{
		struct FState { FBayHudData Hud0; double Dug = 0.0, Piled = 0.0; float Water = 0.f; FVector2D Center; };
		TSharedRef<FState> St = MakeShared<FState>();
		S.Add(WaitReady(4.0));
		S.Add([St](FBayUIScriptRun& R)
		{
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			if (!SW) { R.Check(TEXT("WheelSandWaves"), false, TEXT("-sandwaves 없음")); R.bStop = true; return true; }
			SW->GetToolTotals(St->Dug, St->Piled, St->Water);
			SW->GetHudData(St->Hud0);
			St->Center = ViewSize(R) * 0.5;
			BayUIInject::MouseMove(St->Center);   // 장치 = 마우스 · 키보드, 커서 = 가운데 (땅 위)
			return true;
		});
		S.Add([](FBayUIScriptRun& R) { return R.StepFrame >= 3; });
		S.Add([St](FBayUIScriptRun& R)   // t5: 커서를 오른쪽 (90° = 형틀 칸) 에 둔 채 연다 — 연 프레임의 옛 커서를 읽으면 형틀이 골라짐
		{
			BayUIInject::MouseMove(St->Center + FVector2D(0.3 * FMath::Min(ViewSize(R).X, ViewSize(R).Y), 0.0));
			return true;
		});
		S.Add([](FBayUIScriptRun& R) { return R.StepFrame >= 3; });
		S.Add([](FBayUIScriptRun& R) { BayUIInject::Key(EKeys::Tab, true); return true; });   // 쥐고 있는다
		S.Add([St](FBayUIScriptRun& R)
		{
			// 연 프레임에 옛 위치 (오른쪽) 의 마우스 이동을 Slate 에만 넣는다 (OS 커서는 SetMouseLocation 으로 가운데) — 실제 장치에서 큐에 남은 이동과 같은 꼴.
			//   첫 프레임 건너뜀이 없으면 이 옛 위치를 읽어 오른쪽 칸 (2) 이 골라진다 (건너뜀 끈 RED 확인)
			if (!R.PC()->IsWheelOpen()) { return R.StepFrame >= 30; }
			FSlateApplication& SA = FSlateApplication::Get();
			const FVector2D Old = BayUIInject::ToAbs(St->Center + FVector2D(0.3 * FMath::Min(ViewSize(R).X, ViewSize(R).Y), 0.0));
			SA.ProcessMouseMoveEvent(FPointerEvent(0, 0, Old, Old - FVector2D(4.0, 0.0), SA.GetPressedMouseButtons(), EKeys::Invalid, 0.f, SA.GetModifierKeys()));
			UE_LOG(LogBayUIScript, Display, TEXT("UITEST 옛 커서 넣음: 프레임 %llu · 연 프레임 %llu"), (uint64)GFrameCounter, R.PC()->GetWheelOpenFrame());
			return true;
		});
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayUISubsystem* Sub = UBayUISubsystem::Get(R.World);
			const bool bOpen = Sub && Sub->TopActiveLayer() == EBayUILayer::GameMenu && Cast<UBayToolWheel>(Sub->GetActiveWidget(EBayUILayer::GameMenu));
			if (!bOpen && R.StepFrame < 30) { return false; }
			R.Check(TEXT("WheelOpens"), bOpen && R.PC()->IsWheelOpen(), FString::Printf(TEXT("맨 위 층 %d"), Sub ? (int32)Sub->TopActiveLayer() : -1));
			BayUIInject::MouseButton(EKeys::LeftMouseButton, true, ViewSize(R) * 0.5);   // 열린 채 주 동작 (삽 = 파기) — 안 먹어야 함
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Center);
			return R.StepFrame >= 34;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			double D = 0.0, P = 0.0; float W = 0.f;
			FBayHudData H;
			if (SW) { SW->GetToolTotals(D, P, W); SW->GetHudData(H); }
			const bool bOk = SW && R.PC()->IsWheelOpen() && D == St->Dug && P == St->Piled && W == St->Water && H.HandFill01 == St->Hud0.HandFill01;
			R.Check(TEXT("WheelBlocksTools"), bOk, FString::Printf(TEXT("열림 %d · 파냄 %+.3f L · 손 %.4f → %.4f"), R.PC()->IsWheelOpen(), (D - St->Dug) * 1e3, St->Hud0.HandFill01, H.HandFill01));
			const UBayToolWheel* Wh = ActiveOn<UBayToolWheel>(R, EBayUILayer::GameMenu);
			R.Check(TEXT("WheelIgnoresStaleCursor"), Wh && Wh->GetSelected() == -1, FString::Printf(TEXT("연 뒤 고른 칸 %d (기대 -1 — 커서는 가운데로 옮겨짐)"), Wh ? Wh->GetSelected() : -2));
			// 왼쪽 아래 (위에서 시계 방향 240°) 로 커서를 옮김
			const double Dist = 0.3 * FMath::Min(ViewSize(R).X, ViewSize(R).Y), A = FMath::DegreesToRadians(240.0);
			BayUIInject::MouseMove(St->Center + FVector2D(Dist * FMath::Sin(A), -Dist * FMath::Cos(A)));
			return true;
		});
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 5) { return false; }
			R.Shot(TEXT("wheel"));
			return true;
		});
		S.Add([](FBayUIScriptRun& R)   // 스크린샷이 찍힌 뒤에 뗌
		{
			if (R.StepFrame < 10) { return false; }
			BayUIInject::Key(EKeys::Tab, false);
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			const UBayUISubsystem* Sub = UBayUISubsystem::Get(R.World);
			const bool bDone = R.PC()->Tools.Current == EBayTool::Water && Sub && Sub->TopActiveLayer() == EBayUILayer::Game;
			if (!bDone && R.StepFrame < 30) { return false; }
			R.Check(TEXT("WheelSelects"), bDone && !R.PC()->IsWheelOpen(), FString::Printf(TEXT("도구 %d · 맨 위 층 %d · 열림 %d"), (int32)R.PC()->Tools.Current, Sub ? (int32)Sub->TopActiveLayer() : -1, R.PC()->IsWheelOpen()));
			return true;
		});
		S.Add([](FBayUIScriptRun& R)   // t5: 닫힌 뒤 놀이 입력 설정으로 돌아옴
		{
			if (R.StepFrame < 5) { return false; }
			FString Why;
			R.Check(TEXT("InputRestoredWheel"), GameplayInputBack(R, Why), Why);
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: pause — 일시정지 · 설정 · 확인창 (Task 5). `-sandwaves -nest` 와 같이. 끝에 글자 1.5 를 남김 → 다음 실행 `-uiscript=persist` 가 읽고 되돌림 ----
	void BuildPause(TArray<FBayUIStep>& S)
	{
		struct FState { FBayHudData Hud0; double Dug = 0.0, Piled = 0.0; float Water = 0.f; float SimT = 0.f; };
		TSharedRef<FState> St = MakeShared<FState>();
		TSharedRef<float> Depth = MakeShared<float>(0.f), Depth2 = MakeShared<float>(0.f);
		S.Add(WaitReady(4.0));
		S.Add([](FBayUIScriptRun& R)
		{
			if (!R.World->GetSubsystem<USandWavesSubsystem>() || !UISub(R) || !UISub(R)->HasRoot()) { R.Check(TEXT("PauseSetup"), false, TEXT("-sandwaves · UI 루트 없음")); R.bStop = true; return true; }
			// 앞 실행이 남긴 값 지움 (글자 1 · 조작 기본값)
			if (UBayGameUserSettings* GS = UBayGameUserSettings::Get(); GS && (GS->GetTextScale() != 1.f || !GS->GetAutosave() || GS->GetAutosaveMinutes() != 10))
			{
				GS->SetTextScale(1.f); GS->SetAutosave(true); GS->SetAutosaveMinutes(10); GS->ApplySettings(true);   // ui-02 t5: 자동 저장도 기본값
			}
			if (BayCurrentKey(InputUS(R), TEXT("Primary")) != EKeys::LeftMouseButton) { BayResetRemaps(InputUS(R)); }
			BayUIInject::MouseMove(ViewSize(R) * 0.5);   // 장치 = 마우스 · 키보드
			return true;
		});
		S.Add(Wait(3));
		// 1. Esc → Menu · 시뮬 멈춤 · 도구 안 먹음
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("PauseOpens"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Menu && ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu); }, 30));
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu);
			const FString T = P ? P->GetCloseHintText().ToString() : FString();
			R.Check(TEXT("PauseHintKeyboard"), T == TEXT("Esc 닫기") && R.PC()->GetDevice() == EBayDevice::MouseKeyboard, FString::Printf(TEXT("글자 '%s' · 장치 %d"), *T, (int32)R.PC()->GetDevice()));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			SW->GetToolTotals(St->Dug, St->Piled, St->Water);
			SW->GetHudData(St->Hud0);
			St->SimT = St->Hud0.SimTime;
			R.Shot(TEXT("pause"));
			const FVector2D P(ViewSize(R).X * 0.08, ViewSize(R).Y * 0.5);   // 판 밖 (어두운 바탕) — 버튼을 안 누름
			BayUIInject::MouseMove(P);
			BayUIInject::MouseButton(EKeys::LeftMouseButton, true, P);
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 120) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, FVector2D(ViewSize(R).X * 0.08, ViewSize(R).Y * 0.5)); }
			if (R.StepFrame < 124) { return false; }
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FBayHudData H; SW->GetHudData(H);
			double D, P; float W; SW->GetToolTotals(D, P, W);
			const UBayUISubsystem* Sub = UISub(R);
			R.Check(TEXT("PauseFreezesSim"), H.SimTime == St->SimT && TopLayer(R) == EBayUILayer::Menu && Sub->IsBlocking() && SW->IsSimPaused() && !R.PC()->IsGameInputEnabled(),
				FString::Printf(TEXT("시뮬 %.3f → %.3f s · 층 %d · 막음 %d · 멈춤 %d · Game 입력 %d"), St->SimT, H.SimTime, (int32)TopLayer(R), Sub->IsBlocking(), SW->IsSimPaused(), R.PC()->IsGameInputEnabled()));
			R.Check(TEXT("PauseBlocksTools"), D == St->Dug && P == St->Piled && W == St->Water && H.HandFill01 == St->Hud0.HandFill01,
				FString::Printf(TEXT("파냄 %+.3f L · 쌓음 %+.3f L · 물 %+.3f L · 손 %.4f → %.4f"), (D - St->Dug) * 1e3, (P - St->Piled) * 1e3, (W - St->Water) * 1e3, St->Hud0.HandFill01, H.HandFill01));
			return true;
		});
		// 2. Esc → Game · 시뮬 다시 돎 · 놀이 입력 설정
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("PauseCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			FBayHudData H; R.World->GetSubsystem<USandWavesSubsystem>()->GetHudData(H);
			R.Check(TEXT("ResumeRuns"), H.SimTime > St->SimT && !UISub(R)->IsBlocking(), FString::Printf(TEXT("시뮬 %.3f → %.3f s · 막음 %d"), St->SimT, H.SimTime, UISub(R)->IsBlocking()));
			FString Why;
			R.Check(TEXT("InputRestoredPause"), GameplayInputBack(R, Why), Why);
			return true;
		});
		// 3. 설정 → 글자 1.5 → 적용 → 다시 그림 (설정 · HUD) · 저장
		AddOpenSettings(S, EBaySettingsTab::Text);
		S.Add(Click(TEXT("ClickScale150"), [](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetTextScaleButton(3) : nullptr; }));
		S.Add(Click(TEXT("ClickApply"), [](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetApplyButton() : nullptr; }));
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu);
			FString Saved;
			GConfig->GetString(TEXT("/Script/BeachSimulator.BayGameUserSettings"), TEXT("TextScale"), Saved, GGameUserSettingsIni);
			const int32 Want = FBayStyle::Font(FBayStyle::FontTitle);
			R.Check(TEXT("SettingsApplyScale"), GS && GS->GetTextScale() == 1.5f && FBayStyle::GetTextScale() == 1.5f && W && W->GetFirstTextSize() == Want && Want == 42 && FCString::Atof(*Saved) == 1.5f,
				FString::Printf(TEXT("설정 %.2f · 스타일 %.2f · 설정 화면 제목 %d (기대 %d) · ini '%s'"), GS ? GS->GetTextScale() : -1.f, FBayStyle::GetTextScale(), W ? W->GetFirstTextSize() : -1, Want, *Saved));
			R.Shot(TEXT("settings_scale150"));
			return true;
		});
		S.Add(Wait(5));
		AddCloseAll(S, TEXT("SettingsCloses"));
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			R.Check(TEXT("HudRescales"), H && H->GetClockFontSize() == FBayStyle::Font(FBayStyle::FontBody) && H->GetClockFontSize() == 30, FString::Printf(TEXT("HUD 시계 글꼴 %d (기대 30)"), H ? H->GetClockFontSize() : -1));
			R.Shot(TEXT("hud_scale150"));
			return true;
		});
		S.Add(Wait(5));
		// 4. 조작 → 주 동작 (마우스 · 키보드) 을 G 로 → 게임에서 G = 주, 좌클릭 = 아님
		AddOpenSettings(S, EBaySettingsTab::Controls);
		S.Add(Click(TEXT("ClickPrimaryKey"), [](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetKeyButton(TEXT("Primary")) : nullptr; }));
		S.Add(Until(TEXT("RemapCapture"), [](FBayUIScriptRun& R) { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W && W->IsCapturing(); }, 10));
		S.Add(Wait(2));
		S.Add(Tap(EKeys::G));
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)
		{
			const FKey K = BayCurrentKey(InputUS(R), TEXT("Primary"));
			if (K != EKeys::G) { R.Check(TEXT("RemapWorks"), false, FString::Printf(TEXT("주 동작 키 %s (G 아님)"), *K.ToString())); }
			R.Shot(TEXT("settings_controls"));
			return true;
		});
		AddCloseAll(S, TEXT("RemapCloses"));
		S.Add(Wait(5));
		S.Add(HoldPrimary(EKeys::G, Depth));
		S.Add(Wait(5));
		S.Add(HoldPrimary(EKeys::LeftMouseButton, Depth2));
		S.Add([Depth, Depth2](FBayUIScriptRun& R)
		{
			// HUD 힌트도 재지정을 따름 (주 동작 = "G 파기")
			const UBayHud* H = Hud(R);
			const FString HintP = H ? H->GetHintText(EBayAction::Primary).ToString() : FString();
			R.Check(TEXT("RemapWorks"), *Depth > 0.f && *Depth2 == 0.f && BayCurrentKey(InputUS(R), TEXT("Primary")) == EKeys::G && HintP.StartsWith(TEXT("G ")),
				FString::Printf(TEXT("G → 주 %.2f · 좌클릭 → 주 %.2f · HUD 힌트 '%s'"), *Depth, *Depth2, *HintP));
			R.Shot(TEXT("hud_remap_g"));
			return true;
		});
		S.Add(Wait(5));
		// 5. 기본값 되돌리기 → 확인창 (Back = 아니요 → 그대로 · 예 → 기본값) → 좌클릭 다시 주
		AddOpenSettings(S, EBaySettingsTab::Controls);
		S.Add(Click(TEXT("ClickReset"), [](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetResetControlsButton() : nullptr; }));
		S.Add(Until(TEXT("ConfirmOpens"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Modal && ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); }, 30));
		S.Add([](FBayUIScriptRun& R) { if (R.StepFrame < 3) { return false; } R.Shot(TEXT("confirm")); return true; });
		S.Add(Wait(3));
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("ConfirmBackCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Menu; }, 30));
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			R.Check(TEXT("ConfirmBackIsNo"), BayCurrentKey(InputUS(R), TEXT("Primary")) == EKeys::G && ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu) && UISub(R)->IsBlocking(),
				FString::Printf(TEXT("주 동작 키 %s · 설정 %d"), *BayCurrentKey(InputUS(R), TEXT("Primary")).ToString(), ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu) != nullptr));
			return true;
		});
		S.Add(Click(TEXT("ClickReset"), [](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); return W ? W->GetResetControlsButton() : nullptr; }));
		S.Add(Until(TEXT("ConfirmOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayConfirm>(R, EBayUILayer::Modal) != nullptr; }, 30));
		S.Add(Click(TEXT("ClickYes"), [](FBayUIScriptRun& R) -> UWidget* { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C ? C->GetYes() : nullptr; }));
		S.Add(Until(TEXT("ConfirmYesCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Menu; }, 30));
		AddCloseAll(S, TEXT("ResetCloses"));
		S.Add(Wait(5));
		S.Add(HoldPrimary(EKeys::LeftMouseButton, Depth));
		S.Add(Wait(5));
		S.Add(HoldPrimary(EKeys::G, Depth2));
		S.Add([Depth, Depth2](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const FString HintP = H ? H->GetHintText(EBayAction::Primary).ToString() : FString();
			R.Check(TEXT("RemapReset"), *Depth > 0.f && *Depth2 == 0.f && BayCurrentKey(InputUS(R), TEXT("Primary")) == EKeys::LeftMouseButton && HintP.StartsWith(TEXT("좌클릭 ")),
				FString::Printf(TEXT("좌클릭 → 주 %.2f · G → 주 %.2f · HUD 힌트 '%s'"), *Depth, *Depth2, *HintP));
			return true;
		});
		S.Add(Wait(5));
		// 6. 패드만으로: 메뉴 버튼 → 십자 아래로 "설정" 까지 → A → B (설정 닫기) → B (일시정지 닫기, CommonUI Back) → Game
		struct FPad { int32 NDown = 0; bool bFocus = false; };
		TSharedRef<FPad> Pad = MakeShared<FPad>();
		S.Add(Tap(EKeys::Gamepad_Special_Right));
		S.Add(Until(TEXT("PadNavigates"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }, 30));
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu);
			const FString T = P ? P->GetCloseHintText().ToString() : FString();
			R.Check(TEXT("PauseHintPad"), T == TEXT("B 닫기") && R.PC()->GetDevice() == EBayDevice::Gamepad, FString::Printf(TEXT("글자 '%s' · 장치 %d"), *T, (int32)R.PC()->GetDevice()));
			return true;
		});
		// 메뉴 버튼 (Start) 으로도 닫힘 (Esc 와 같은 토글) → 다시 열어 아래 흐름으로
		S.Add(Tap(EKeys::Gamepad_Special_Right));
		S.Add(Until(TEXT("PadStartCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add(Wait(10));
		S.Add([](FBayUIScriptRun& R)
		{
			R.Check(TEXT("PadStartCloses"), TopLayer(R) == EBayUILayer::Game && !UISub(R)->IsBlocking(), FString::Printf(TEXT("층 %d · 막음 %d (다시 열리면 안 됨)"), (int32)TopLayer(R), UISub(R)->IsBlocking()));
			return true;
		});
		S.Add(Tap(EKeys::Gamepad_Special_Right));
		S.Add(Until(TEXT("PadNavigates"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }, 30));
		S.Add(Wait(3));
		S.Add([Pad](FBayUIScriptRun& R)
		{
			const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu);
			const UBayButton* B = P ? P->GetItem(EBayPauseItem::Settings) : nullptr;
			if (B && B->HasKeyboardFocus()) { Pad->bFocus = true; return true; }
			const int32 Phase = R.StepFrame % 4;   // 4 프레임마다 십자 아래 한 번
			if (Phase == 0) { BayUIInject::Key(EKeys::Gamepad_DPad_Down, true); ++Pad->NDown; }
			else if (Phase == 1) { BayUIInject::Key(EKeys::Gamepad_DPad_Down, false); }
			return Pad->NDown > 8 && Phase == 3;
		});
		S.Add([Pad](FBayUIScriptRun& R)
		{
			if (!Pad->bFocus) { R.Check(TEXT("PadNavigates"), false, FString::Printf(TEXT("십자 아래 %d 번에도 '설정' 포커스 아님 · 장치 %d"), Pad->NDown, (int32)R.PC()->GetDevice())); R.bStop = true; }
			return true;
		});
		S.Add([](FBayUIScriptRun& R) { R.Shot(TEXT("pause_pad")); return true; });
		S.Add(Tap(EKeys::Gamepad_FaceButton_Bottom));
		S.Add(Until(TEXT("PadNavigates"), [](FBayUIScriptRun& R) { return ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu) != nullptr; }, 30));
		S.Add(Wait(3));
		S.Add(Tap(EKeys::Gamepad_FaceButton_Right));
		S.Add(Until(TEXT("PadNavigates"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }, 30));
		S.Add(Wait(3));
		S.Add(Tap(EKeys::Gamepad_FaceButton_Right));
		S.Add(Until(TEXT("PadNavigates"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add([Pad](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 5) { return false; }
			FString Why;
			const bool bIn = GameplayInputBack(R, Why);
			R.Check(TEXT("PadNavigates"), Pad->bFocus && TopLayer(R) == EBayUILayer::Game && !UISub(R)->IsBlocking() && R.PC()->GetDevice() == EBayDevice::Gamepad && bIn,
				FString::Printf(TEXT("십자 %d 번 · 층 %d · 장치 %d · %s"), Pad->NDown, (int32)TopLayer(R), (int32)R.PC()->GetDevice(), *Why));
			BayUIInject::MouseMove(ViewSize(R) * 0.5);   // 마우스로 되돌림
			return true;
		});
		S.Add(Wait(3));
		// 7. ui-02 t5: 저장 쪽 — 자동 저장 기본 (켬 · 10 분) → + 두 번 (20 분) → 끔 (간격 단추 꺼짐) → 적용 → ini. 다음 실행 persist 가 읽음
		auto SetW = [](FBayUIScriptRun& R) { return ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu); };
		AddOpenSettings(S, EBaySettingsTab::Save);
		S.Add([SetW](FBayUIScriptRun& R)
		{
			const UBaySettingsScreen* W = SetW(R);
			const FString Tg = W && W->GetAutosaveToggle() ? W->GetAutosaveToggle()->Label->GetText().ToString() : FString();
			const FString Mn = W ? W->GetAutosaveMinutesText().ToString() : FString();
			R.Check(TEXT("AutosaveRowsDefault"), W && Tg == TEXT("켬") && Mn == TEXT("10 분") && W->GetAutosaveMinus()->GetIsEnabled() && W->GetAutosavePlus()->GetIsEnabled(),
				FString::Printf(TEXT("자동 저장 '%s' · 간격 '%s'"), *Tg, *Mn));
			return true;
		});
		S.Add(Click(TEXT("ClickAutosavePlus"), [SetW](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = SetW(R); return W ? W->GetAutosavePlus() : nullptr; }));
		S.Add(Click(TEXT("ClickAutosavePlus"), [SetW](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = SetW(R); return W ? W->GetAutosavePlus() : nullptr; }));
		S.Add(Click(TEXT("ClickAutosaveToggle"), [SetW](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = SetW(R); return W ? W->GetAutosaveToggle() : nullptr; }));
		S.Add(Wait(3));
		S.Add([SetW](FBayUIScriptRun& R)
		{
			const UBaySettingsScreen* W = SetW(R);
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			const FString Tg = W && W->GetAutosaveToggle() ? W->GetAutosaveToggle()->Label->GetText().ToString() : FString();
			R.Check(TEXT("AutosaveRowsPending"), W && !W->GetPendingAutosave() && W->GetPendingAutosaveMinutes() == 20 && Tg == TEXT("끔") && W->GetAutosaveMinutesText().ToString() == TEXT("20 분")
				&& !W->GetAutosaveMinus()->GetIsEnabled() && !W->GetAutosavePlus()->GetIsEnabled() && GS && GS->GetAutosave() && GS->GetAutosaveMinutes() == 10,
				FString::Printf(TEXT("대기 %d · %d 분 · '%s' '%s' · − %d + %d (끄면 꺼짐) · 적용 전 설정 %d · %d 분"), W && W->GetPendingAutosave(), W ? W->GetPendingAutosaveMinutes() : -1, *Tg, W ? *W->GetAutosaveMinutesText().ToString() : TEXT(""),
					W && W->GetAutosaveMinus()->GetIsEnabled(), W && W->GetAutosavePlus()->GetIsEnabled(), GS && GS->GetAutosave(), GS ? GS->GetAutosaveMinutes() : -1));
			R.Shot(TEXT("settings_save"));
			return true;
		});
		S.Add(Click(TEXT("ClickApply"), [SetW](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = SetW(R); return W ? W->GetApplyButton() : nullptr; }));
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			bool bIni = true; int32 IniMin = -1;
			GConfig->GetBool(TEXT("/Script/BeachSimulator.BayGameUserSettings"), TEXT("bAutosave"), bIni, GGameUserSettingsIni);
			GConfig->GetInt(TEXT("/Script/BeachSimulator.BayGameUserSettings"), TEXT("AutosaveMinutes"), IniMin, GGameUserSettingsIni);
			R.Check(TEXT("AutosaveSettingsApply"), GS && !GS->GetAutosave() && GS->GetAutosaveMinutes() == 20 && !bIni && IniMin == 20,
				FString::Printf(TEXT("설정 %d · %d 분 · ini %d · %d 분"), GS && GS->GetAutosave(), GS ? GS->GetAutosaveMinutes() : -1, bIni, IniMin));
			return true;
		});
		AddCloseAll(S, TEXT("AutosaveCloses"));
		S.Add(Wait(5));
		// 8. ui-02 t5 (ui-01a 이월 M2): 주 동작 G 로 바꿔 둔 채 끝냄 → persist 가 재시작 뒤 G 를 읽고 되돌림
		AddOpenSettings(S, EBaySettingsTab::Controls);
		S.Add(Click(TEXT("ClickPrimaryKey"), [SetW](FBayUIScriptRun& R) -> UWidget* { const UBaySettingsScreen* W = SetW(R); return W ? W->GetKeyButton(TEXT("Primary")) : nullptr; }));
		S.Add(Until(TEXT("RemapCapture"), [SetW](FBayUIScriptRun& R) { const UBaySettingsScreen* W = SetW(R); return W && W->IsCapturing(); }, 10));
		S.Add(Wait(2));
		S.Add(Tap(EKeys::G));
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)
		{
			const FKey K = BayCurrentKey(InputUS(R), TEXT("Primary"));
			R.Check(TEXT("RemapLeftForPersist"), K == EKeys::G, FString::Printf(TEXT("주 동작 키 %s (다음 실행 persist 가 G 를 읽어야 함)"), *K.ToString()));
			return true;
		});
		AddCloseAll(S, TEXT("RemapCloses"));
		S.Add(Wait(3));
	}

	// ---- 시나리오: persist — pause 다음 실행: 글자 1.5 가 GameUserSettings.ini 에서 읽혀 HUD 가 처음부터 1.5. 끝에 기본값 (1.0 · 조작) 으로 되돌려 저장 ----
	//      ui-02 t5: + 자동 저장 (끔 · 20 분) · 주 동작 G (ui-01a 이월 M2 — 1 회차 pause 가 저장, 2 회차 여기서 BayCurrentKey == G) → 기본값으로
	void BuildPersist(TArray<FBayUIStep>& S)
	{
		TSharedRef<float> Depth = MakeShared<float>(0.f), Depth2 = MakeShared<float>(0.f);
		S.Add(WaitReady(3.0));
		// ui-02 t5: 자동 저장 설정 (pause 가 끔 · 20 분) 과 키 재지정 (ui-01a 이월 M2 — pause 가 주 동작 G) 이 재시작 뒤 읽힘 — 설정 값 · 화면 · 게임에서 G 가 주 동작
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			R.Check(TEXT("AutosavePersist"), GS && !GS->GetAutosave() && GS->GetAutosaveMinutes() == 20, FString::Printf(TEXT("자동 저장 %d · %d 분 (기대 0 · 20)"), GS && GS->GetAutosave(), GS ? GS->GetAutosaveMinutes() : -1));
			return true;
		});
		S.Add(HoldPrimary(EKeys::G, Depth));
		S.Add(Wait(5));
		S.Add(HoldPrimary(EKeys::LeftMouseButton, Depth2));
		S.Add([Depth, Depth2](FBayUIScriptRun& R)
		{
			const FKey K = BayCurrentKey(InputUS(R), TEXT("Primary"));
			R.Check(TEXT("RemapPersist"), K == EKeys::G && *Depth > 0.f && *Depth2 == 0.f, FString::Printf(TEXT("재시작 뒤 주 동작 키 %s · G → 주 %.2f · 좌클릭 → 주 %.2f"), *K.ToString(), *Depth, *Depth2));
			return true;
		});
		S.Add(Wait(5));
		AddOpenSettings(S, EBaySettingsTab::Save);
		S.Add([](FBayUIScriptRun& R)
		{
			const UBaySettingsScreen* W = ActiveOn<UBaySettingsScreen>(R, EBayUILayer::Menu);
			const FString Tg = W && W->GetAutosaveToggle() ? W->GetAutosaveToggle()->Label->GetText().ToString() : FString();
			const FString Mn = W ? W->GetAutosaveMinutesText().ToString() : FString();
			R.Check(TEXT("AutosaveRowsPersist"), Tg == TEXT("끔") && Mn == TEXT("20 분"), FString::Printf(TEXT("자동 저장 '%s' · 간격 '%s'"), *Tg, *Mn));
			R.Shot(TEXT("settings_save_persist"));
			return true;
		});
		AddCloseAll(S, TEXT("SettingsCloses"));
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			const UBayHud* H = Hud(R);
			R.Check(TEXT("SettingsPersist"), GS && GS->GetTextScale() == 1.5f && FBayStyle::GetTextScale() == 1.5f && H && H->GetClockFontSize() == 30,
				FString::Printf(TEXT("설정 %.2f · 스타일 %.2f · HUD 시계 글꼴 %d (기대 30)"), GS ? GS->GetTextScale() : -1.f, FBayStyle::GetTextScale(), H ? H->GetClockFontSize() : -1));
			R.Shot(TEXT("hud_persist150"));
			return true;
		});
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			if (GS) { GS->SetTextScale(1.f); GS->SetAutosave(true); GS->SetAutosaveMinutes(UBayGameUserSettings::AutosaveMinutesDefault); GS->ApplySettings(true); }
			BayResetRemaps(InputUS(R));
			return true;
		});
		S.Add(Wait(3));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			const UBayHud* H = Hud(R);
			R.Check(TEXT("SettingsRestored"), GS && GS->GetTextScale() == 1.f && H && H->GetClockFontSize() == FBayStyle::FontBody && BayCurrentKey(InputUS(R), TEXT("Primary")) == EKeys::LeftMouseButton && GS->GetAutosave() && GS->GetAutosaveMinutes() == 10,
				FString::Printf(TEXT("설정 %.2f · HUD 시계 글꼴 %d · 주 동작 %s · 자동 저장 %d · %d 분"), GS ? GS->GetTextScale() : -1.f, H ? H->GetClockFontSize() : -1, *BayCurrentKey(InputUS(R), TEXT("Primary")).ToString(), GS && GS->GetAutosave(), GS ? GS->GetAutosaveMinutes() : -1));
			return true;
		});
	}

	// ---- 시나리오: perf — 10 s 기다린 뒤 60 s 동안 게임 스레드 · GPU 프레임 평균 (UI 켬 / -noui 비교, Task 3 · 7) ----
	void BuildPerf(TArray<FBayUIStep>& S)
	{
		struct FState { double Game = 0.0, Gpu = 0.0, Wall = 0.0; int32 N = 0; double Start = 0.0; };
		TSharedRef<FState> St = MakeShared<FState>();
		S.Add([](FBayUIScriptRun& R) { return R.StepTime() >= 10.0; });
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { R.StepLimit = 90.0; St->Start = FPlatformTime::Seconds(); return false; }
			St->Game += FPlatformTime::ToMilliseconds(GGameThreadTime);
			St->Gpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
			++St->N;
			if (R.StepTime() < 60.0) { return false; }
			const double N = FMath::Max(St->N, 1);
			UE_LOG(LogBayUIScript, Display, TEXT("UIPERF UI %d · %d 프레임 · 벽 %.3f ms · 게임 스레드 %.3f ms · GPU %.3f ms"), BayShouldShowUI(false, FCommandLine::Get()) ? 1 : 0, St->N,
				1000.0 * (FPlatformTime::Seconds() - St->Start) / N, St->Game / N, St->Gpu / N);
			R.Check(TEXT("Perf"), St->N > 0, TEXT("프레임 없음"));
			return true;
		});
	}

	/** 맵을 다시 열기 전 표시. 새 월드는 맵 로드 횟수로 안다 — 새 UWorld 가 옛 것과 같은 주소에 잡힐 수 있다 (ui-02 t4 에서 봄: t3 title 흔들림 "월드 바뀜 0") */
	struct FBayWorldMark
	{
		UWorld* World = nullptr; int32 Loads = -1;
		void Mark(const FBayUIScriptRun& R) { World = R.World; Loads = R.MapLoads; }
		bool IsNew(const FBayUIScriptRun& R) const { return Loads >= 0 && R.MapLoads != Loads; }
	};

	/** ui-02 t4: 새 해변 화면이 뜸 (기본 이름 · 지역 · 조건 꺼짐) → 월드 기억 → [시작] */
	void AddNewBeachStart(TArray<FBayUIStep>& S, const TCHAR* Name, TSharedRef<FBayWorldMark> Old, const TCHAR* WantName)
	{
		S.Add(Until(Name, [](FBayUIScriptRun& R) { return ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu) != nullptr; }, 60));
		S.Add([Name, WantName, Old](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			const UBayNewBeach* N = ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu);
			R.Check(Name, N && N->GetName() == WantName && !N->GetRegion()->GetIsEnabled() && !N->GetCondition()->GetIsEnabled() && N->GetStart()->GetIsEnabled(),
				FString::Printf(TEXT("이름 '%s' (기대 '%s') · 지역 %d · 조건 %d · 시작 %d"), N ? *N->GetName() : TEXT(""), WantName, N && N->GetRegion()->GetIsEnabled(), N && N->GetCondition()->GetIsEnabled(), N && N->GetStart()->GetIsEnabled()));
			Old->Mark(R);
			return true;
		});
		S.Add(Click(TEXT("ClickStart"), [](FBayUIScriptRun& R) -> UWidget* { const UBayNewBeach* N = ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu); return N ? N->GetStart() : nullptr; }));
	}

	// ---- 시나리오: title — 플래그 없이 (Task 6): 타이틀 (Menu · 시뮬 없음) → 새 해변 (같은 맵 다시 · 시뮬 · Game) → 처음 안내 (장치별 글자 · W 로 사라짐 · 저장)
	//      → Esc · 타이틀로 · 확인 예 → 타이틀 → 다시 새 해변 (안내 안 뜸). 시작 때 bSeenCameraHint 를 지우고 끝에 원래 값으로 되돌려 저장 (실행 순서 무관) ----
	bool IsTitleUp(const FBayUIScriptRun& R)
	{
		const UBayUISubsystem* Sub = UISub(R);
		return Sub && Sub->TopActiveLayer() == EBayUILayer::Menu && ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu) && !Sub->GetSimSource() && !R.World->GetSubsystem<USandWavesSubsystem>();
	}

	FString TitleState(const FBayUIScriptRun& R)
	{
		const UBayUISubsystem* Sub = UISub(R);
		// ui-02 t3: Game 층 스택 (위젯 수 · 맨 위 · 활성) · 월드 주소 — "HUD 0" 이 다시 나면 설명할 수 있게
		return FString::Printf(TEXT("맵 %s · 층 %d · 타이틀 %d · 시뮬 소스 %d · SandWaves %d · HUD %d · Game 층 [%s] · 월드 %p"), *R.World->GetMapName(), (int32)TopLayer(R),
			ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu) != nullptr, Sub && Sub->GetSimSource(), R.World->GetSubsystem<USandWavesSubsystem>() != nullptr, Hud(R) != nullptr,
			Sub ? *Sub->DescribeLayer(EBayUILayer::Game) : TEXT("UI 없음"), R.World);
	}

	/** 맵이 다시 열려 (월드가 바뀜) Pred 가 참이 될 때까지 (맵 읽기 포함 최대 120 s) */
	FBayUIStep UntilNewWorld(const TCHAR* Name, TSharedRef<FBayWorldMark> Old, TFunction<bool(FBayUIScriptRun&)> Pred)
	{
		return [Name, Old, Pred](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { R.StepLimit = 150.0; }
			if (Old->IsNew(R) && R.PC() && R.PC()->GetInputSet() && Pred(R)) { return true; }
			if (R.StepTime() < 120.0) { return false; }
			R.Check(Name, false, FString::Printf(TEXT("120 s 안에 안 됨 (월드 바뀜 %d (맵 로드 %d → %d) · 옛 월드 %p · %s)"), Old->IsNew(R), Old->Loads, R.MapLoads, Old->World, *TitleState(R)));
			R.bStop = true;
			return true;
		};
	}

	/** Esc → 일시정지 "타이틀로" → 확인 (글) → 예 → 맵 다시 → 타이틀 · 시뮬 없음 · 세션 해변 없음 */
	void AddBackToTitle(TArray<FBayUIStep>& S, const TCHAR* Name, TSharedRef<FBayWorldMark> Old, EBayConfirmChoice Choice = EBayConfirmChoice::Alt)
	{
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(Name, [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }));
		S.Add(Click(TEXT("ClickTitleItem"), [](FBayUIScriptRun& R) -> UWidget* { const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu); return P ? P->GetItem(EBayPauseItem::Title) : nullptr; }));
		S.Add(Until(Name, [](FBayUIScriptRun& R) { return ActiveOn<UBayConfirm>(R, EBayUILayer::Modal) != nullptr; }));
		S.Add([Name](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal);
			const FString M = C ? C->GetMessage().ToString() : FString();
			// ui-02 t4 세 갈래: 저장하고 나가기 · 저장 안 하고 나가기 · 취소 (처음 포커스 = 취소)
			auto L = [C](const UBayButton* B) { return B && B->Label ? B->Label->GetText().ToString() : FString(TEXT("(없음)")); };
			const bool b3 = C && L(C->GetYes()) == TEXT("저장하고 나가기") && L(C->GetAlt()) == TEXT("저장 안 하고 나가기") && L(C->GetNo()) == TEXT("취소") && C->GetAlt()->IsVisible();
			if (M != TEXT("저장하지 않은 변화는 사라집니다") || !b3) { R.Check(Name, false, FString::Printf(TEXT("확인 글 '%s' · 단추 '%s' '%s' '%s'"), *M, C ? *L(C->GetYes()) : TEXT(""), C ? *L(C->GetAlt()) : TEXT(""), C ? *L(C->GetNo()) : TEXT(""))); }
			R.Shot(TEXT("title_confirm"));
			return true;
		});
		S.Add([Old](FBayUIScriptRun& R) { Old->Mark(R); return true; });
		S.Add(Click(TEXT("ClickLeave"), [Choice](FBayUIScriptRun& R) -> UWidget* { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C ? (Choice == EBayConfirmChoice::Yes ? C->GetYes() : C->GetAlt()) : nullptr; }));
		S.Add(UntilNewWorld(Name, Old, [](FBayUIScriptRun& R) { return IsTitleUp(R); }));
		S.Add([Name](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 10) { return false; }
			const UBaySession* Ses = UBaySession::Get(R.World);
			R.Check(Name, IsTitleUp(R) && !Hud(R) && Ses && !Ses->HasBeach() && UISub(R)->IsBlocking(), FString::Printf(TEXT("%s · 세션 해변 %d"), *TitleState(R), Ses && Ses->HasBeach()));
			R.Shot(TEXT("title_back"));
			return true;
		});
	}

	void BuildTitle(TArray<FBayUIStep>& S)
	{
		TSharedRef<FBayWorldMark> Old = MakeShared<FBayWorldMark>();
		auto ClickTitle = [](const TCHAR* Name, EBayTitleItem I)
		{
			return Click(Name, [I](FBayUIScriptRun& R) -> UWidget* { const UBayTitleScreen* T = ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu); return T ? T->GetItem(I) : nullptr; });
		};
		S.Add(WaitReady(3.0));
		S.Add([](FBayUIScriptRun& R)
		{
			// 앞 실행이 남긴 "본 적 있음" 을 지움 (끝에 실행기가 원래 값으로 되돌림 — Start 의 Cleanup)
			UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			if (GS) { GS->bSeenCameraHint = false; GS->SaveSettings(); }
			if (InputUS(R) && BayCurrentKey(InputUS(R), TEXT("Primary")) != EKeys::LeftMouseButton) { BayResetRemaps(InputUS(R)); }
			BayUIInject::MouseMove(ViewSize(R) * 0.5);   // 장치 = 마우스 · 키보드
			return true;
		});
		// 1. 시작 → 타이틀 (Menu) · 시뮬 없음 · HUD 없음 · 이어하기 비활성
		S.Add([](FBayUIScriptRun& R)
		{
			if (!IsTitleUp(R) && R.StepFrame < 60) { return false; }
			const UBayTitleScreen* T = ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu);
			auto On = [T](EBayTitleItem I) { const UBayButton* B = T ? T->GetItem(I) : nullptr; return B ? (int32)B->GetIsEnabled() : -1; };
			const bool bItems = On(EBayTitleItem::NewBeach) == 1 && On(EBayTitleItem::Continue) == 0 && On(EBayTitleItem::Settings) == 1 && On(EBayTitleItem::Quit) == 1;
			R.Check(TEXT("TitleShown"), IsTitleUp(R) && !Hud(R) && bItems && UISub(R)->IsBlocking(),
				FString::Printf(TEXT("%s · 항목 켜짐 %d %d %d %d (기대 1 0 1 1) · 막음 %d"), *TitleState(R), On(EBayTitleItem::NewBeach), On(EBayTitleItem::Continue), On(EBayTitleItem::Settings), On(EBayTitleItem::Quit), UISub(R) && UISub(R)->IsBlocking()));
			R.Shot(TEXT("title"));
			return true;
		});
		S.Add(Wait(5));
		// 2. 새 해변 → 같은 맵 다시 → 시뮬 · Game 층 · 5 s 뒤 시뮬 4 s 넘음
		S.Add(ClickTitle(TEXT("ClickNewBeach"), EBayTitleItem::NewBeach));
		AddNewBeachStart(S, TEXT("NewBeachScreen"), Old, TEXT("해변 1"));
		S.Add(UntilNewWorld(TEXT("StartsBeach"), Old, [](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R); }));
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepTime() < 5.0) { return false; }
			const UBayUISubsystem* Sub = UISub(R);
			const UBaySession* Ses = UBaySession::Get(R.World);
			FBayHudData D;
			if (Sub && Sub->GetSimSource()) { Sub->GetSimSource()->GetHudData(D); }
			const bool bOk = Sub && Sub->GetSimSource() && R.World->GetSubsystem<USandWavesSubsystem>() && Sub->TopActiveLayer() == EBayUILayer::Game && !ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu)
				&& D.SimTime > 4.f && Ses && Ses->HasBeach() && Ses->GetBeachArgs() == UBaySession::DefaultBeachArgs && !Sub->IsBlocking() && Ses->GetCurrentName() == TEXT("해변 1") && !Ses->GetCurrentBeachId().IsEmpty();
			R.Check(TEXT("StartsBeach"), bOk, FString::Printf(TEXT("%s · 시뮬 %.2f s · 세션 인자 '%s' · 막음 %d"), *TitleState(R), D.SimTime, Ses ? *Ses->GetBeachArgs() : TEXT("(없음)"), Sub && Sub->IsBlocking()));
			return true;
		});
		// 3. 처음 안내: 마우스 글자 → 패드로 바꾸면 패드 글자 → 마우스로 → W 1 초 → 사라짐 · 저장
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const FString T = H ? H->GetCameraHintText().ToString() : FString();
			if (!(H && H->IsCameraHintShown() && T.Contains(TEXT("WASD"))) && R.StepFrame < 30) { return false; }
			R.Check(TEXT("CameraHintShown"), H && H->IsCameraHintShown() && T.Contains(TEXT("WASD")) && T.Contains(TEXT("가운데 끌기")), FString::Printf(TEXT("보임 %d · '%s'"), H && H->IsCameraHintShown(), *T));
			R.Shot(TEXT("camera_hint"));
			return true;
		});
		S.Add(Wait(5));   // 스크린샷은 다음 그림에서 — 장치를 바꾸기 전에
		S.Add([](FBayUIScriptRun& R)
		{
			BayUIInject::Key(EKeys::Gamepad_RightTrigger, true);   // 패드로 (디지털 누름만 — 아날로그 축이 없어 도구가 안 먹고 카메라도 안 움직임)
			return true;
		});
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 1) { BayUIInject::Key(EKeys::Gamepad_RightTrigger, false); }
			if (R.StepFrame < 1) { return false; }
			const UBayHud* H = Hud(R);
			const FString T = H ? H->GetCameraHintText().ToString() : FString();
			const bool bOk = H && H->IsCameraHintShown() && T.Contains(TEXT("왼 스틱")) && T.Contains(TEXT("오른 스틱"));
			if (!bOk && R.StepFrame < 30) { return false; }
			R.Check(TEXT("CameraHintDevice"), bOk, FString::Printf(TEXT("장치 %d · 보임 %d · '%s'"), (int32)R.PC()->GetDevice(), H && H->IsCameraHintShown(), *T));
			R.Shot(TEXT("camera_hint_pad"));
			return true;
		});
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			BayUIInject::MouseMove(ViewSize(R) * 0.5);   // 마우스로 되돌림 (움직임 아님 — 둘러보기는 가운데 끌기)
			return true;
		});
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const bool bBack = R.PC()->GetDevice() == EBayDevice::MouseKeyboard && H && H->IsCameraHintShown() && H->GetCameraHintText().ToString().Contains(TEXT("WASD"));
			if (!bBack && R.StepFrame < 30) { BayUIInject::MouseMove(ViewSize(R) * 0.5 + FVector2D(R.StepFrame % 2 ? 3.0 : -3.0, 0.0)); return false; }
			if (!bBack) { R.Check(TEXT("CameraHintDevice"), false, TEXT("마우스로 돌아와도 글자가 안 바뀜 · 또는 안내가 사라짐")); }
			BayUIInject::Key(EKeys::W, true);
			return true;
		});
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepTime() < 1.0) { return false; }
			BayUIInject::Key(EKeys::W, false);
			return true;
		});
		S.Add(Wait(5));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayHud* H = Hud(R);
			const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			bool bIni = false;
			GConfig->GetBool(TEXT("/Script/BeachSimulator.BayGameUserSettings"), TEXT("bSeenCameraHint"), bIni, GGameUserSettingsIni);
			R.Check(TEXT("CameraHintOnce"), H && !H->IsCameraHintShown() && GS && GS->bSeenCameraHint && bIni,
				FString::Printf(TEXT("보임 %d · 설정 %d · ini %d"), H && H->IsCameraHintShown(), GS && GS->bSeenCameraHint, bIni));
			R.Shot(TEXT("camera_hint_gone"));
			return true;
		});
		// 4. Esc → 타이틀로 → 세 갈래 확인 → 저장하고 나가기 → 타이틀 · 시뮬 없음 · ui-02 t4: 저장 1 개 → 이어하기 켜짐
		AddBackToTitle(S, TEXT("BackToTitle"), Old, EBayConfirmChoice::Yes);
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayTitleScreen* T = ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu);
			const UBayButton* C = T ? T->GetItem(EBayTitleItem::Continue) : nullptr;
			const TArray<FBaySaveHeader> L = BaySaveFiles::List();
			R.Check(TEXT("TitleContinueOn"), C && C->GetIsEnabled() && L.Num() == 1 && L[0].Name == TEXT("해변 1") && L[0].bLoadable,
				FString::Printf(TEXT("이어하기 켜짐 %d · 저장 %d 개 '%s' 열림 %d"), C && C->GetIsEnabled(), L.Num(), L.Num() ? *L[0].Name : TEXT(""), L.Num() && L[0].bLoadable));
			R.Shot(TEXT("title_continue"));
			return true;
		});
		// 5. 다시 새 해변 (기본 이름 "해변 2") → 시뮬 돎 · 안내 안 뜸 (본 적 있음)
		S.Add(ClickTitle(TEXT("ClickNewBeach"), EBayTitleItem::NewBeach));
		AddNewBeachStart(S, TEXT("NewBeachScreen2"), Old, TEXT("해변 2"));
		S.Add(UntilNewWorld(TEXT("BeachAgain"), Old, [](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R); }));
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepTime() < 3.0) { return false; }
			const UBayUISubsystem* Sub = UISub(R);
			FBayHudData D;
			if (Sub && Sub->GetSimSource()) { Sub->GetSimSource()->GetHudData(D); }
			const UBayHud* H = Hud(R);
			R.Check(TEXT("BeachAgain"), Sub && Sub->TopActiveLayer() == EBayUILayer::Game && D.SimTime > 2.f && H && !H->IsCameraHintShown(),
				FString::Printf(TEXT("%s · 시뮬 %.2f s · 안내 보임 %d"), *TitleState(R), D.SimTime, H && H->IsCameraHintShown()));
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: flagtitle — 플래그 실행 (`-sandwaves -nest`) 은 타이틀 없이 바로 해변, 거기서 타이틀로 → 명령줄 플래그가 있어도 타이틀 (세션이 정함) ----
	void BuildFlagTitle(TArray<FBayUIStep>& S)
	{
		TSharedRef<FBayWorldMark> Old = MakeShared<FBayWorldMark>();
		S.Add(WaitReady(4.0));
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayUISubsystem* Sub = UISub(R);
			const UBaySession* Ses = UBaySession::Get(R.World);
			R.Check(TEXT("FlagNoTitle"), Sub && Sub->GetSimSource() && Hud(R) && TopLayer(R) == EBayUILayer::Game && !ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu) && Ses && !Ses->HasDecided(),
				FString::Printf(TEXT("%s · 세션 정함 %d"), *TitleState(R), Ses && Ses->HasDecided()));
			BayUIInject::MouseMove(ViewSize(R) * 0.5);
			return true;
		});
		S.Add(Wait(3));
		AddBackToTitle(S, TEXT("FlagBackToTitle"), Old);
	}

	// ---- 시나리오: state — ui-02 t2 해변 상태 뜨기 · 적용 (게임 실제 길: 벽시계 Δt · async 격자). `-sandwaves -nest` 와 같이 ----
	void BuildState(TArray<FBayUIStep>& S)
	{
		struct FState { TSharedPtr<FBayBeachState> A, B; bool bA = false, bB = false; float TA = -1.f, TBefore = -1.f; };
		TSharedRef<FState> St = MakeShared<FState>();
		auto GridT = [](const TSharedPtr<FBayBeachState>& X) { const TConstArrayView<uint8> T = X.IsValid() ? FSandGridGpu::StateBuffer(X->Inner, TEXT("Time")) : TConstArrayView<uint8>(); return T.Num() >= 12 ? ((const float*)T.GetData())[2] : -1.f; };
		auto Env = [](FBayUIScriptRun& R) { const UEnvironmentClock* E = R.World->GetSubsystem<UEnvironmentClock>(); return E ? E->Clock().SimTime : -1.0; };
		S.Add(WaitReady(4.0));
		S.Add([St](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FText Why;
			if (!SW || !SW->CanSave(Why)) { R.Check(TEXT("StateCanSave"), false, SW ? Why.ToString() : FString(TEXT("-sandwaves 없음"))); R.bStop = true; return true; }
			R.Check(TEXT("StateCanSave"), true, TEXT(""));
			SW->BeginCaptureState([St](TSharedPtr<FBayBeachState> X) { St->A = X; St->bA = true; });
			return true;
		});
		S.Add(Until(TEXT("StateCaptureDone"), [St](FBayUIScriptRun&) { return St->bA; }, 600));
		S.Add([St, GridT](FBayUIScriptRun& R)
		{
			const FBayBeachState* A = St->A.Get();
			St->TA = GridT(St->A);
			R.Check(TEXT("StateCapture"), A && A->Inner.Num() > 0 && A->Outer.Num() > 0 && A->NX > 0 && A->OuterNX > 0 && (A->SwashLastDry.Num() == A->NX || A->SwashLastDry.IsEmpty()) && St->TA > 0.f,
				A ? FString::Printf(TEXT("안쪽 %.1f MB · 바깥 %.1f MB · %d×%d / %d×%d · 시계 %.3f · 격자 %.3f s · 인자 '%s'"), A->Inner.Num() / 1048576.0, A->Outer.Num() / 1048576.0, A->NX, A->NY, A->OuterNX, A->OuterNY, A->EnvSimTime, St->TA, *A->Args) : FString(TEXT("nullptr")));
			return true;
		});
		S.Add(Wait(120));
		// 적용 — 바로 · 첫 프레임 · 30 프레임 뒤 시각
		S.Add([St, Env](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FBayHudData H0; SW->GetHudData(H0); St->TBefore = H0.SimTime;
			FText Err;
			const bool bOk = St->A.IsValid() && SW->ApplyState(*St->A, Err);
			FBayHudData H; SW->GetHudData(H);
			R.Check(TEXT("StateApply"), bOk && H.SimTime == St->TA && Env(R) == St->A->EnvSimTime && St->TBefore > St->TA + 0.2f,
				FString::Printf(TEXT("적용 %d %s · 시뮬 %.3f → %.3f s (뜬 %.3f) · 시계 %.3f (뜬 %.3f)"), bOk, *Err.ToString(), St->TBefore, H.SimTime, St->TA, Env(R), St->A.IsValid() ? St->A->EnvSimTime : -1.0));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 1) { return false; }
			FBayHudData H; R.World->GetSubsystem<USandWavesSubsystem>()->GetHudData(H);
			R.Check(TEXT("StateApplyFirstFrame"), H.SimTime >= St->TA && H.SimTime < St->TA + 0.5f, FString::Printf(TEXT("적용 뒤 첫 프레임 시뮬 %.3f s (뜬 %.3f · 적용 전 %.3f)"), H.SimTime, St->TA, St->TBefore));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			FBayHudData H; R.World->GetSubsystem<USandWavesSubsystem>()->GetHudData(H);
			R.Check(TEXT("StateResumes"), H.SimTime > St->TA && H.SimTime < St->TA + 2.f, FString::Printf(TEXT("30 프레임 뒤 시뮬 %.3f s (뜬 %.3f)"), H.SimTime, St->TA));
			return true;
		});
		// 멈춤 (Esc 메뉴) 중 뜨기 · 적용 — 시각이 흐르지 않음
		S.Add([](FBayUIScriptRun& R) { BayUIInject::MouseMove(ViewSize(R) * 0.5); return true; });
		S.Add(Wait(3));
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("StatePauseOpens"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Menu && R.World->GetSubsystem<USandWavesSubsystem>()->IsSimPaused(); }, 30));
		S.Add([St](FBayUIScriptRun& R)
		{
			R.World->GetSubsystem<USandWavesSubsystem>()->BeginCaptureState([St](TSharedPtr<FBayBeachState> X) { St->B = X; St->bB = true; });
			return true;
		});
		S.Add(Until(TEXT("StatePausedCaptureDone"), [St](FBayUIScriptRun&) { return St->bB; }, 600));
		S.Add([St, GridT, Env](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FBayHudData H0; SW->GetHudData(H0);
			const float TB = GridT(St->B);
			FText Err;
			const bool bOk = St->B.IsValid() && SW->ApplyState(*St->A, Err);
			FBayHudData H; SW->GetHudData(H);
			R.Check(TEXT("StatePaused"), St->B.IsValid() && TB > St->TA && bOk && H.SimTime == St->TA && Env(R) == St->A->EnvSimTime && SW->IsSimPaused(),
				FString::Printf(TEXT("멈춤 뜨기 %d (격자 %.3f s · HUD %.3f) · 멈춘 채 적용 %d %s → 시뮬 %.3f s · 시계 %.3f"), St->B.IsValid(), TB, H0.SimTime, bOk, *Err.ToString(), H.SimTime, Env(R)));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			FBayHudData H; SW->GetHudData(H);
			R.Check(TEXT("StatePausedHolds"), H.SimTime == St->TA, FString::Printf(TEXT("멈춘 30 프레임 뒤 시뮬 %.3f s (뜬 %.3f)"), H.SimTime, St->TA));
			// 다른 인자 묶음은 거부 · 해변 그대로
			FBayBeachState Bad = *St->A; Bad.Args += TEXT(" -other");
			FText Err;
			const bool bBad = SW->ApplyState(Bad, Err);
			R.Check(TEXT("StateRejectsArgs"), !bBad && !Err.IsEmpty(), Err.ToString());
			return true;
		});
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("StatePauseCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add(Wait(3));
	}

	// ---- 시나리오: undo — 되돌리기 · 다시하기 10 단계 (ui-02 Task 3). `-sandwaves -nest` ----
	//   삽 3 번 → Ctrl+Z 3 번 = 첫 삽 직전 (파냄 · 손 · 시계 · 격자 시각 · 바닥) → Ctrl+Y = 첫 삽 뒤 → 삽 11 번 → Ctrl+Z 11 번 중 10 번 → 누르는 중 Ctrl+Z 무시
	FBayUIStep CtrlTap(FKey Key)
	{
		// Ctrl 을 한 프레임 먼저 (화음 액션이 쥔 상태로 평가되게) → 키 누름 → 둘 다 뗌
		return [Key](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { BayUIInject::Key(EKeys::LeftControl, true); return false; }
			if (R.StepFrame == 1) { BayUIInject::Key(Key, true); return false; }
			BayUIInject::Key(Key, false);
			BayUIInject::Key(EKeys::LeftControl, false);
			return true;
		};
	}

	void BuildUndo(TArray<FBayUIStep>& S)
	{
		struct FState
		{
			FVector2D Px;
			double Dug0 = 0.0, D1 = -1.0, PrevEnv = -1.0, EnvPre = -1.0, EnvAt = -1.0, DBatch1 = -1.0, DHeld = -1.0;
			float Hand0 = 0.f, PrevT = -1.f, TPre = -1.f, TAt = -1.f;
			TArray<float> Bed0, Bed3;
			int32 Depth = 0, NApplied = 0, DepthAfter11 = 0;
			bool bFirstSeen = false;
		};
		TSharedRef<FState> St = MakeShared<FState>();
		auto SW = [](FBayUIScriptRun& R) { return R.World->GetSubsystem<USandWavesSubsystem>(); };
		auto Dug = [SW](FBayUIScriptRun& R) { double D, P; float W; SW(R)->GetToolTotals(D, P, W); return D; };
		auto Env = [](FBayUIScriptRun& R) { const UEnvironmentClock* E = R.World->GetSubsystem<UEnvironmentClock>(); return E ? E->Clock().SimTime : -1.0; };
		auto HudT = [SW](FBayUIScriptRun& R) { FBayHudData H; SW(R)->GetHudData(H); return H.SimTime; };
		auto Toast = [](FBayUIScriptRun& R) { const UBayHud* H = Hud(R); return H ? H->GetUndoToast().ToString() : FString(TEXT("(HUD 없음)")); };
		// 삽 한 번: 누름 → 4 프레임 뒤 뗌 → 뗀 게 시뮬에 닿을 때까지 6 프레임 더
		auto Shovel = [St](TArray<FBayUIStep>& Out)
		{
			Out.Add([St](FBayUIScriptRun& R)
			{
				if (R.StepFrame == 0) { BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px); }
				if (R.StepFrame == 4) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px); }
				return R.StepFrame >= 10;
			});
		};
		// Ctrl+K 를 누르고 되돌리기 깊이가 바뀔 때까지 (최대 30 프레임) — 바뀌면 St->NApplied 하나 더
		//   바뀐 프레임의 시계 · HUD 시각도 남김 (시뮬 Tick 의 되돌리기는 Advance 뒤라 그 프레임 끝 값 = 복원 값)
		//   한 단계 안에서 누르면서 매 프레임 본다 — 바뀐 그 프레임에 읽어야 시계가 한 번 더 흐르기 전 값
		auto CtrlUntilDepth = [St, SW, Env, HudT](TArray<FBayUIStep>& Out, FKey K)
		{
			Out.Add([St, SW, Env, HudT, K](FBayUIScriptRun& R)
			{
				if (R.StepFrame == 0) { St->Depth = SW(R)->UndoDepth(); BayUIInject::Key(EKeys::LeftControl, true); return false; }   // Ctrl 한 프레임 먼저 (화음)
				if (R.StepFrame == 1) { BayUIInject::Key(K, true); }
				if (R.StepFrame == 2) { BayUIInject::Key(K, false); BayUIInject::Key(EKeys::LeftControl, false); }
				if (R.StepFrame >= 2 && SW(R)->UndoDepth() != St->Depth) { ++St->NApplied; St->EnvAt = Env(R); St->TAt = HudT(R); return true; }   // Z 는 프레임 1 에 눌러 2 부터 바뀜
				return R.StepFrame >= 30;
			});
		};

		S.Add(WaitReady(4.0));
		S.Add([St, SW, Dug](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = SW(R);
			if (!W) { R.Check(TEXT("UndoRing"), false, TEXT("-sandwaves 없음")); R.bStop = true; return true; }
			FText Why;
			const bool bOff = !W->CanUndo(Why);   // 아직 아무것도 안 함 → 되돌릴 것 없음
			R.Check(TEXT("UndoRing"), W->UndoMaxDepth() == 10 && W->UndoDepth() == 0 && bOff, FString::Printf(TEXT("최대 %d · 깊이 %d · 처음 '%s'"), W->UndoMaxDepth(), W->UndoDepth(), *Why.ToString()));
			const FVector2D V = ViewSize(R);
			St->Px = FVector2D(FMath::RoundToDouble(V.X * 0.5), FMath::RoundToDouble(V.Y * 0.5));
			BayUIInject::MouseMove(St->Px);
			St->Dug0 = Dug(R); St->Hand0 = W->GetHandM3();
			return true;
		});
		AddSelect(S, EKeys::One, EBayTool::Shovel);
		// 첫 삽: 시뮬이 누름을 본 프레임 (파냄이 처음 는 프레임) 의 바로 앞 단계에서 읽은 시계 · 격자 시각 = 뜬 순간 (뜨기는 그 프레임 스탬프 전)
		S.Add([St, SW, Dug, Env, HudT](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0)
			{
				SW(R)->TestDownloadBed(St->Bed0);
				St->PrevEnv = Env(R); St->PrevT = HudT(R);
				BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px);
				return false;
			}
			if (!St->bFirstSeen)
			{
				if (Dug(R) > St->Dug0) { St->bFirstSeen = true; St->EnvPre = St->PrevEnv; St->TPre = St->PrevT; }
				else { St->PrevEnv = Env(R); St->PrevT = HudT(R); }
			}
			if (R.StepFrame == 4) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px); }
			return R.StepFrame >= 10 && (St->bFirstSeen || R.StepFrame >= 60);
		});
		S.Add([St, Dug](FBayUIScriptRun& R) { St->D1 = Dug(R); return true; });
		Shovel(S);
		Shovel(S);
		S.Add([St, SW, Dug](FBayUIScriptRun& R)
		{
			SW(R)->TestDownloadBed(St->Bed3);
			const double D3 = Dug(R);
			R.Check(TEXT("UndoThreeStrokes"), St->bFirstSeen && St->D1 > St->Dug0 && D3 > St->D1 && SW(R)->UndoDepth() == 3,
				FString::Printf(TEXT("파냄 %.2f → %.2f → … %.2f L · 깊이 %d · 첫 누름 봄 %d"), St->Dug0 * 1e3, St->D1 * 1e3, D3 * 1e3, SW(R)->UndoDepth(), (int32)St->bFirstSeen));
			return true;
		});
		for (int32 k = 0; k < 3; ++k) { CtrlUntilDepth(S, EKeys::Z); }
		S.Add(Wait(5));   // 복원 뒤 GPU 작업이 돈 다음 바닥을 읽는다
		S.Add([St, SW, Dug, Env, HudT, Toast](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = SW(R);
			TArray<float> BedU; W->TestDownloadBed(BedU);
			double Sh = 0.0, Un = 0.0; int32 N = 0;
			if (BedU.Num() == St->Bed0.Num() && St->Bed3.Num() == St->Bed0.Num())
			{
				for (int32 c = 0; c < BedU.Num(); ++c)
				{
					if (FMath::Abs(St->Bed3[c] - St->Bed0[c]) <= 2e-3f) { continue; }   // 삽이 바꾼 꼭짓점
					++N; Sh += FMath::Abs(St->Bed3[c] - St->Bed0[c]); Un += FMath::Abs(BedU[c] - St->Bed0[c]);
				}
			}
			// 시계 = 첫 삽 직전과 정확히 같음 · 격자 시각 (HUD) = 뜬 순간 GPU 시각 — 첫 삽 직전 HUD 값 (readback 이라 1–3 프레임 늦음) 이상, 0.15 s 안
			const bool bOk = St->NApplied == 3 && W->UndoDepth() == 0 && W->RedoDepth() == 3 && Dug(R) == St->Dug0 && St->Dug0 == 0.0 && W->GetHandM3() == St->Hand0
				&& St->EnvAt == St->EnvPre && St->TAt >= St->TPre && St->TAt < St->TPre + 0.15f && N > 0 && Un < 0.05 * Sh;
			R.Check(TEXT("UndoRestores"), bOk, FString::Printf(TEXT("적용 %d · 깊이 %d/%d · 파냄 %.3f L (처음 %.3f) · 손 %.3f / %.3f L · 시계 %.4f (첫 삽 직전 %.4f) · 격자 시각 %.4f (첫 삽 직전 HUD %.4f) · 삽 꼭짓점 %d 개 |Δ| 합 삽 %.4f → 되돌린 뒤 %.4f m · 알림 '%s'"),
				St->NApplied, W->UndoDepth(), W->RedoDepth(), Dug(R) * 1e3, St->Dug0 * 1e3, W->GetHandM3() * 1e3f, St->Hand0 * 1e3f, St->EnvAt, St->EnvPre, St->TAt, St->TPre, N, Sh, Un, *Toast(R)));
			R.Shot(TEXT("undo"));
			return true;
		});
		S.Add([St](FBayUIScriptRun& R) { St->NApplied = 0; return true; });
		CtrlUntilDepth(S, EKeys::Y);
		S.Add([St, SW, Dug, Toast](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = SW(R);
			R.Check(TEXT("RedoRestores"), St->NApplied == 1 && W->UndoDepth() == 1 && W->RedoDepth() == 2 && Dug(R) == St->D1,
				FString::Printf(TEXT("적용 %d · 깊이 %d/%d · 파냄 %.3f L (첫 삽 뒤 %.3f) · 알림 '%s'"), St->NApplied, W->UndoDepth(), W->RedoDepth(), Dug(R) * 1e3, St->D1 * 1e3, *Toast(R)));
			return true;
		});
		// 삽 11 번 → 되돌리기 11 번 중 10 번
		for (int32 k = 0; k < 11; ++k)
		{
			Shovel(S);
			if (k == 0) { S.Add([St, Dug](FBayUIScriptRun& R) { St->DBatch1 = Dug(R); return true; }); }   // 묶음 첫 삽 뒤 파냄 (10 번 되돌린 끝)
		}
		S.Add([St, SW](FBayUIScriptRun& R) { St->NApplied = 0; St->DepthAfter11 = SW(R)->UndoDepth(); return true; });
		for (int32 k = 0; k < 11; ++k) { CtrlUntilDepth(S, EKeys::Z); }
		S.Add([St, SW, Dug, Toast](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = SW(R);
			R.Check(TEXT("UndoRingTen"), St->DepthAfter11 == 10 && St->NApplied == 10 && W->UndoDepth() == 0 && W->RedoDepth() == 10 && Dug(R) == St->DBatch1 && Toast(R).Contains(TEXT("되돌릴 것 없음")),
				FString::Printf(TEXT("삽 11 번 뒤 깊이 %d · 11 번 중 적용 %d · 깊이 %d/%d · 파냄 %.3f L (묶음 첫 삽 뒤 %.3f) · 알림 '%s'"), St->DepthAfter11, St->NApplied, W->UndoDepth(), W->RedoDepth(), Dug(R) * 1e3, St->DBatch1 * 1e3, *Toast(R)));
			return true;
		});
		// 누르는 중 Ctrl+Z — 무시 (깊이 · 파냄 그대로, 알림에 이유)
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame == 0) { BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px); }
			return R.StepFrame >= 5;
		});
		S.Add([St, SW, Dug](FBayUIScriptRun& R) { St->Depth = SW(R)->UndoDepth(); St->DHeld = Dug(R); return true; });
		S.Add(CtrlTap(EKeys::Z));
		S.Add([St, SW, Dug, Toast](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 8) { return false; }
			USandWavesSubsystem* W = SW(R);
			FText Why;
			const bool bCan = W->CanUndo(Why);
			R.Check(TEXT("UndoWhileHeld"), St->Depth == 1 && W->UndoDepth() == 1 && Dug(R) >= St->DHeld && !bCan && Toast(R).Contains(TEXT("누르는 중")),
				FString::Printf(TEXT("누른 채 깊이 %d → %d · 파냄 %.3f → %.3f L · CanUndo %d '%s' · 알림 '%s'"), St->Depth, W->UndoDepth(), St->DHeld * 1e3, Dug(R) * 1e3, (int32)bCan, *Why.ToString(), *Toast(R)));
			BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px);
			return true;
		});
		S.Add(Wait(6));
		CtrlUntilDepth(S, EKeys::Z);
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			R.Check(TEXT("UndoAfterRelease"), SW(R)->UndoDepth() == 0 && St->NApplied >= 1, FString::Printf(TEXT("뗀 뒤 깊이 %d"), SW(R)->UndoDepth()));
			return true;
		});
		S.Add(Wait(3));
	}


	// ---- 시나리오: save — ui-02 t4 저장 · 목록 · 불러오기. `-sandwaves -nest` (플래그 실행 — 정규화한 인자로 저장 · 보통 길로 불러옴) ----
	//   삽 2 번 → 일시정지 → 저장 → (제자리 적용 = 되돌리기 비움) → 타이틀로 (저장 안 하고) → 이어하기 → 목록 1 개 · 썸네일 → [새 해변] 화면 → 뒤로 → 고름
	//   → 첫 Tick 전에 적용 (기본 장면 안 흐름) · 파냄 · 시뮬 시각 · 손 = 저장 때 · 되돌리기 0/0 → 이어 흐름
	void BuildSave(TArray<FBayUIStep>& S)
	{
		struct FState
		{
			FVector2D Px; double Dug = 0.0; float Hand = 0.f, HudT = 0.f; int32 Depth = 0, Serial0 = 0, Frames = 0; float MaxDt = 0.f, SumDt = 0.f;
			FBaySaveHeader H; FString Id;
		};
		TSharedRef<FState> St = MakeShared<FState>();
		TSharedRef<FBayWorldMark> Old = MakeShared<FBayWorldMark>();
		auto SW = [](FBayUIScriptRun& R) { return R.World->GetSubsystem<USandWavesSubsystem>(); };
		auto Shovel = [St](TArray<FBayUIStep>& Out)
		{
			Out.Add([St](FBayUIScriptRun& R)
			{
				if (R.StepFrame == 0) { BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px); }
				if (R.StepFrame == 4) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px); }
				return R.StepFrame >= 10;
			});
		};
		S.Add(WaitReady(4.0));
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			if (!SW(R) || !UISub(R) || !UISub(R)->HasRoot()) { R.Check(TEXT("SaveSetup"), false, TEXT("-sandwaves · UI 루트 없음")); R.bStop = true; return true; }
			R.Check(TEXT("SaveSetup"), !BaySaveFiles::HasAny(), FString::Printf(TEXT("임시 저장 폴더 '%s' · 저장 있음 %d"), *BaySaveFiles::Dir(), BaySaveFiles::HasAny()));
			// ui-02 t5 (R6): 이미 저장이 하나 있는 폴더 (사용자와 같은 상황) — 플래그 실행의 첫 저장이 기본 이름을 지을 때 목록 판정 (장면 만들기) 을 안 돌리는지 SaveNoHitch 가 본다.
			//   목록을 미리 부르지 않는다 (지문 캐시를 데우지 않게). SaveWritten 앞에서 지움
			{
				FBayBeachState Seed; Seed.Args = BayNormalizeBeachArgs(UBaySession::DefaultBeachArgs);
				FBaySaveHeader Sh; Sh.Name = TEXT("씨앗"); Sh.LastPlayedUtc = FDateTime(2026, 1, 1);
				FString E;
				if (!BaySaveFiles::Write(TEXT("seed"), Sh, Seed, E)) { R.Check(TEXT("SaveSetup"), false, TEXT("씨앗 저장 못 씀: ") + E); }
			}
			const FVector2D V = ViewSize(R);
			St->Px = FVector2D(FMath::RoundToDouble(V.X * 0.5), FMath::RoundToDouble(V.Y * 0.5));
			BayUIInject::MouseMove(St->Px);
			return true;
		});
		AddSelect(S, EKeys::One, EBayTool::Shovel);
		Shovel(S);
		Shovel(S);
		S.Add(Wait(10));
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("SavePauseOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr && R.World->GetSubsystem<USandWavesSubsystem>()->IsSimPaused(); }, 30));
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }   // 멈춘 뒤 (도구 · 시각 고정)
			double P; float W; SW(R)->GetToolTotals(St->Dug, P, W);
			St->Hand = SW(R)->GetHandM3();
			FBayHudData H; SW(R)->GetHudData(H); St->HudT = H.SimTime;
			St->Depth = SW(R)->UndoDepth();
			const UBayPauseMenu* M = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu);
			const UBayButton* B = M ? M->GetItem(EBayPauseItem::Save) : nullptr;
			R.Check(TEXT("SaveButtonOn"), B && B->GetIsEnabled() && St->Dug > 0.0 && St->Depth == 2, FString::Printf(TEXT("저장 켜짐 %d · 파냄 %.3f L · 손 %.3f L · 시뮬 %.3f s · 되돌리기 %d"), B && B->GetIsEnabled(), St->Dug * 1e3, St->Hand * 1e3f, St->HudT, St->Depth));
			St->Serial0 = UBaySession::Get(R.World)->GetSaveSerial();
			return true;
		});
		{
			// ui-02 t5 (R6): 클릭 단계 안에서도 잰다 — 단추가 눌리는 프레임 (마우스 뗌 → SaveNow) 의 벽 시간은 이 단계 안 다음 틱에 보인다 (단계는 뗀 뒤 2 프레임 더 감)
			FBayUIStep C = Click(TEXT("ClickSave"), [](FBayUIScriptRun& R) -> UWidget* { const UBayPauseMenu* M = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu); return M ? M->GetItem(EBayPauseItem::Save) : nullptr; });
			S.Add([St, C](FBayUIScriptRun& R)
			{
				if (R.StepFrame > 0) { St->MaxDt = FMath::Max(St->MaxDt, (float)R.WallDt); St->SumDt += (float)R.WallDt; ++St->Frames; }
				if (R.StepFrame > 0 && R.WallDt > 0.03) { UE_LOG(LogTemp, Display, TEXT("ui-02 클릭 단계 긴 프레임 %.1f ms (단계 프레임 %d · 엔진 프레임 %llu)"), R.WallDt * 1e3, R.StepFrame, GFrameCounter); }
				return C(R);
			});
		}
		// 저장 끝까지 — 그동안 프레임 시간 (끊김) 과 HUD 표시
		S.Add([St](FBayUIScriptRun& R)
		{
			const UBaySession* Ses = UBaySession::Get(R.World);
			const float Dt = (float)R.WallDt;   // 벽 시간 (FApp::GetDeltaTime 은 한 프레임 끊김 88 ms 를 못 봤음)
			St->MaxDt = FMath::Max(St->MaxDt, Dt); St->SumDt += Dt; ++St->Frames;
			if (Dt > 0.03f) { UE_LOG(LogTemp, Display, TEXT("ui-02 저장 중 긴 프레임 %.1f ms (단계 프레임 %d · 엔진 프레임 %llu)"), Dt * 1e3f, R.StepFrame, GFrameCounter); }
			if (R.StepFrame == 2) { const UBayHud* H = Hud(R); R.Check(TEXT("SaveHudMark"), H && Ses->IsSaving() && H->GetSaveMark().ToString() == TEXT("저장 중…"), FString::Printf(TEXT("저장 중 %d · 표시 '%s'"), Ses->IsSaving(), H ? *H->GetSaveMark().ToString() : TEXT("HUD 없음"))); }   // 스크린샷은 저장 뒤 (엔진 스크린샷 자체가 ~0.4 s 끊김 — 측정과 겹치지 않게)
			if (Ses->GetSaveSerial() != St->Serial0) { return true; }
			if (R.StepTime() < 60.0) { return false; }
			R.Check(TEXT("SaveDone"), false, TEXT("60 s 안에 저장이 안 끝남"));
			R.bStop = true;
			return true;
		});
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 2) { return false; }
			const UBaySession* Ses = UBaySession::Get(R.World);
			BaySaveFiles::Delete(TEXT("seed"));
			const TArray<FBaySaveHeader> L = BaySaveFiles::List();
			if (L.Num() == 1) { St->H = L[0]; St->Id = L[0].Id; }
			FBayHudData H; SW(R)->GetHudData(H);
			const UBayHud* Hd = Hud(R);
			const bool bOk = Ses->GetLastSaveOk() && L.Num() == 1 && L[0].bLoadable && !L[0].bFromBak && L[0].ThumbPng.Num() > 0 && L[0].Id == Ses->GetCurrentBeachId()
				&& L[0].Args == TEXT("-nest -sandwaves") && L[0].SimTime >= St->HudT && L[0].SimTime < St->HudT + 0.2 && H.SimTime == St->HudT && Hd && Hd->GetSaveMark().ToString() == TEXT("저장함");
			R.Check(TEXT("SaveWritten"), bOk, FString::Printf(TEXT("성공 %d '%s' · 목록 %d · 열림 %d '%s' · 이름 '%s' · 인자 '%s' · 썸네일 %d B · 파일 시뮬 %.3f s (멈춘 HUD %.3f → 지금 %.3f) · 표시 '%s' · 걸림 %.0f ms"),
				Ses->GetLastSaveOk(), *Ses->GetLastSaveNote().ToString(), L.Num(), L.Num() && L[0].bLoadable, L.Num() ? *L[0].WhyNot.ToString() : TEXT(""), L.Num() ? *L[0].Name : TEXT(""), L.Num() ? *L[0].Args : TEXT(""),
				L.Num() ? L[0].ThumbPng.Num() : 0, L.Num() ? L[0].SimTime : -1.0, St->HudT, H.SimTime, Hd ? *Hd->GetSaveMark().ToString() : TEXT(""), Ses->GetLastSaveSec() * 1e3));
			R.Check(TEXT("SaveNoHitch"), St->MaxDt <= 0.05f, FString::Printf(TEXT("저장 중 %d 프레임 (클릭 프레임 포함) · 평균 %.1f ms · 최대 %.1f ms (≤ 50)"), St->Frames, St->Frames ? St->SumDt / St->Frames * 1e3f : 0.f, St->MaxDt * 1e3f));
			R.Shot(TEXT("saved"));
			if (!R.ShotDir.IsEmpty() && L.Num() == 1) { FFileHelper::SaveArrayToFile(L[0].ThumbPng, *FPaths::Combine(R.ShotDir, TEXT("save_thumb.png"))); }
			// 제자리 적용 (파일에서 읽은 상태) — 불러오기는 되돌리기 단계가 아님: 고리 비움
			FBaySaveHeader Hh; FBayBeachState Bs; FString E; FText Err;
			const bool bRead = BaySaveFiles::Read(St->Id, Hh, Bs, E);
			const int32 D0 = SW(R)->UndoDepth();
			const bool bApply = bRead && SW(R)->ApplyState(Bs, Err);
			R.Check(TEXT("SaveApplyClearsUndo"), bRead && bApply && D0 == 2 && SW(R)->UndoDepth() == 0 && SW(R)->RedoDepth() == 0,
				FString::Printf(TEXT("읽기 %d %s · 적용 %d %s · 되돌리기 %d → %d/%d"), bRead, *E, bApply, *Err.ToString(), D0, SW(R)->UndoDepth(), SW(R)->RedoDepth()));
			return true;
		});
		// 멈춤 메뉴 닫고 (AddBackToTitle 이 Esc 로 다시 엶)
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("SaveBackToTitle"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add(Wait(5));
		AddBackToTitle(S, TEXT("SaveBackToTitle"), Old, EBayConfirmChoice::Alt);
		S.Add([](FBayUIScriptRun& R)
		{
			const UBayTitleScreen* T = ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu);
			const UBayButton* C = T ? T->GetItem(EBayTitleItem::Continue) : nullptr;
			R.Check(TEXT("SaveContinueOn"), C && C->GetIsEnabled(), FString::Printf(TEXT("이어하기 켜짐 %d"), C && C->GetIsEnabled()));
			return true;
		});
		S.Add(Click(TEXT("ClickContinue"), [](FBayUIScriptRun& R) -> UWidget* { const UBayTitleScreen* T = ActiveOn<UBayTitleScreen>(R, EBayUILayer::Menu); return T ? T->GetItem(EBayTitleItem::Continue) : nullptr; }));
		S.Add(Until(TEXT("ListOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayBeachList>(R, EBayUILayer::Menu) != nullptr; }, 60));
		S.Add([St](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 5) { return false; }
			const UBayBeachList* L = ActiveOn<UBayBeachList>(R, EBayUILayer::Menu);
			const UTexture2D* T = L ? L->GetRowThumb(0) : nullptr;
			const FBaySaveHeader* H = L ? L->GetRowHeader(0) : nullptr;
			R.Check(TEXT("ListShowsSave"), L && L->NumRows() == 1 && T && T->GetSizeX() == 256 && T->GetSizeY() == 160 && H && H->Id == St->Id && L->GetRowButton(0)->GetIsEnabled() && L->GetRowDelete(0)->GetIsEnabled(),
				FString::Printf(TEXT("줄 %d · 썸네일 %dx%d · id %s · 켜짐 %d · 상태 '%s'"), L ? L->NumRows() : -1, T ? T->GetSizeX() : 0, T ? T->GetSizeY() : 0, H ? *H->Id : TEXT(""), L && L->GetRowButton(0) && L->GetRowButton(0)->GetIsEnabled(), L ? *L->GetRowStatus(0).ToString() : TEXT("")));
			R.Shot(TEXT("beach_list"));
			return true;
		});
		S.Add(Wait(5));
		S.Add(Click(TEXT("ClickListNew"), [](FBayUIScriptRun& R) -> UWidget* { const UBayBeachList* L = ActiveOn<UBayBeachList>(R, EBayUILayer::Menu); return L ? L->GetNewBeach() : nullptr; }));
		S.Add(Until(TEXT("NewBeachOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu) != nullptr; }, 60));
		S.Add([](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 5) { return false; }
			const UBayNewBeach* N = ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu);
			R.Check(TEXT("NewBeachScreen"), N && N->GetName() == TEXT("해변 2") && !N->GetRegion()->GetIsEnabled() && !N->GetCondition()->GetIsEnabled() && N->GetStart()->GetIsEnabled(),
				FString::Printf(TEXT("이름 '%s' · 지역 %d · 조건 %d"), N ? *N->GetName() : TEXT(""), N && N->GetRegion()->GetIsEnabled(), N && N->GetCondition()->GetIsEnabled()));
			R.Shot(TEXT("new_beach"));
			return true;
		});
		S.Add([](FBayUIScriptRun& R)   // ui-02 t6 (R7-3): 치는 동안은 자르지 않음 (한글 조합을 깨지 않게) — 확정 (Enter · 포커스 잃음) 때 64 글자로
		{
			UBayNewBeach* N = ActiveOn<UBayNewBeach>(R, EBayUILayer::Menu);
			if (!N) { R.Check(TEXT("NameCapOnCommit"), false, TEXT("새 해변 화면 없음")); return true; }
			const FString Long = FString::ChrN(200, TEXT('가'));
			N->TestSetName(Long);
			const int32 Typed = N->GetName().Len();
			N->TestCommitName();
			const FString C = N->GetName();
			R.Check(TEXT("NameCapOnCommit"), Typed == 200 && C.Len() == BayMaxBeachName && C == Long.Left(BayMaxBeachName), FString::Printf(TEXT("치는 중 %d 글자 (200 그대로여야) · 확정 뒤 %d 글자 (기대 %d)"), Typed, C.Len(), BayMaxBeachName));
			return true;
		});
		S.Add(Wait(5));
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("ListBack"), [](FBayUIScriptRun& R) { return ActiveOn<UBayBeachList>(R, EBayUILayer::Menu) != nullptr; }, 60));
		S.Add(Wait(3));
		S.Add([Old](FBayUIScriptRun& R) { Old->Mark(R); return true; });
		S.Add(Click(TEXT("ClickRow"), [](FBayUIScriptRun& R) -> UWidget* { const UBayBeachList* L = ActiveOn<UBayBeachList>(R, EBayUILayer::Menu); return L ? L->GetRowButton(0) : nullptr; }));
		S.Add(UntilNewWorld(TEXT("SaveLoads"), Old, [](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R) && R.World->GetSubsystem<USandWavesSubsystem>(); }));
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			const USandWavesSubsystem* W = SW(R);
			const FBayLoadInfo& I = W->GetLoadInfo();
			const UBaySession* Ses = UBaySession::Get(R.World);
			double Dug, P; float Wt; W->GetToolTotals(Dug, P, Wt);
			const bool bOk = I.bApplied && I.Id == St->Id && I.EnvBefore == 0.0 && I.GridBefore == 0.f && I.SimTimeAfter == (float)St->H.SimTime && (float)Dug == (float)St->Dug && W->GetHandM3() == St->Hand
				&& W->UndoDepth() == 0 && W->RedoDepth() == 0 && Ses->GetCurrentBeachId() == St->Id && Ses->GetBeachArgs() == TEXT("-nest -sandwaves");
			R.Check(TEXT("SaveLoadApplied"), bOk, FString::Printf(TEXT("적용 %d (Tick %d · 읽기 %.0f ms) · 적용 전 시계 %.4f · 격자 %.4f · 적용 직후 시뮬 %.4f (파일 %.4f) · 파냄 %.4f L (저장 %.4f) · 손 %.4f L (저장 %.4f) · 되돌리기 %d/%d · id %s · 인자 '%s' %s"),
				I.bApplied, I.FrameApplied, I.ReadMs, I.EnvBefore, I.GridBefore, I.SimTimeAfter, St->H.SimTime, Dug * 1e3, St->Dug * 1e3, W->GetHandM3() * 1e3f, St->Hand * 1e3f, W->UndoDepth(), W->RedoDepth(), *Ses->GetCurrentBeachId(), *Ses->GetBeachArgs(), *I.Err));
			return true;
		});
		S.Add([St, SW](FBayUIScriptRun& R)
		{
			if (R.StepTime() < 2.0) { return false; }
			FBayHudData H; SW(R)->GetHudData(H);
			const FBayLoadInfo& I = SW(R)->GetLoadInfo();
			R.Check(TEXT("SaveLoadResumes"), H.SimTime > I.SimTimeAfter + 0.5f && H.SimTime < I.SimTimeAfter + 30.f && !UISub(R)->IsBlocking(), FString::Printf(TEXT("시뮬 %.3f → %.3f s"), I.SimTimeAfter, H.SimTime));
			R.Shot(TEXT("save_loaded"));
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: autosave — ui-02 t5. `-sandwaves -nest -ExecCmds="Bay.AutosaveSeconds 5"` (없으면 스크립트가 5 로). 임시 저장 폴더
	//   ① 시계가 0 에서 7 s 안에 파일 (간격 5 s · HUD "자동 저장함") ② 두 번째 자동 저장 동안 프레임 최대 (벽) ≤ 저장 없는 구간 최대 + 5 ms
	//   ③ 도구를 누른 채 간격을 넘김 → 뗄 때까지 안 씀 → 떼면 씀 ④ 멈춤 메뉴 동안 안 셈 ⑤ 쓰기 실패 → HUD "자동 저장 실패" · .bay 그대로
	void BuildAutosave(TArray<FBayUIStep>& S)
	{
		struct FState
		{
			FVector2D Px; double ZeroWall = 0.0, ZeroPlay = 0.0, Interval = 5.0; int32 Starts0 = 0, Serial0 = 0;
			TArray<double> Dt; TArray<bool> Saving; int32 FirstSave = -1, LastSave = -1;
			double HeldStart = 0.0, PlayPaused = 0.0, ElapsedPaused = 0.0; int32 HeldStarts = 0; bool bHeldWrote = false;
			TArray<uint8> Bay0; FString Id;
		};
		TSharedRef<FState> St = MakeShared<FState>();
		auto Ses = [](FBayUIScriptRun& R) { return UBaySession::Get(R.World); };
		auto HudMark = [](FBayUIScriptRun& R) { const UBayHud* H = Hud(R); return H ? H->GetSaveMark().ToString() : FString(TEXT("(HUD 없음)")); };
		auto BayPath = [](const FString& Id) { return FPaths::Combine(BaySaveFiles::Dir(), Id + TEXT(".bay")); };
		S.Add(WaitReady(1.0));
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			if (!R.World->GetSubsystem<USandWavesSubsystem>() || !UISub(R) || !UISub(R)->HasRoot() || !Se) { R.Check(TEXT("AutosaveSetup"), false, TEXT("-sandwaves · UI 루트 없음")); R.bStop = true; return true; }
			IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(TEXT("Bay.AutosaveSeconds"));
			const float Cv0 = Cv ? Cv->GetFloat() : -1.f;
			if (Cv && Cv0 != 5.f) { Cv->Set(5.f, ECVF_SetByConsole); }
			R.Cleanup.Add([]() { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("Bay.AutosaveSeconds"))) { C->Set(0.f, ECVF_SetByConsole); } BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::None); });
			UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			if (GS && (!GS->GetAutosave()))
			{
				R.Cleanup.Add([]() { if (UBayGameUserSettings* G = UBayGameUserSettings::Get()) { G->SetAutosave(false); G->SaveSettings(); } });
				GS->SetAutosave(true);   // 앞 실행이 끈 채 남겼으면 (켜는 순간 시계 0 부터)
			}
			// 시계 0 의 벽 시각 = 지금 − 센 시간 (멈춤 없음)
			const double E = Se->GetAutosave().GetElapsed();
			St->ZeroWall = FPlatformTime::Seconds() - E; St->ZeroPlay = Se->GetPlaySec() - E; St->Starts0 = Se->GetAutosaveStarts();
			R.Check(TEXT("AutosaveSetup"), Cv && !BaySaveFiles::HasAny() && St->Starts0 == 0 && GS && GS->GetAutosave(),
				FString::Printf(TEXT("Bay.AutosaveSeconds %.1f (명령줄 값) · 시계 %.2f s · 저장 %d · 시작 %d"), Cv0, E, BaySaveFiles::HasAny(), St->Starts0));
			St->Px = ViewSize(R) * 0.5;
			BayUIInject::MouseMove(St->Px);
			return true;
		});
		// ① 첫 자동 저장
		S.Add([St, Ses, HudMark](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			const bool bDone = Se->GetAutosaveStarts() > St->Starts0 && !Se->IsSaving() && Se->GetSaveSerial() > 0;
			if (!bDone && R.StepTime() < 15.0) { return false; }
			if (bDone && HudMark(R) != TEXT("자동 저장함") && R.StepTime() < 15.0) { return false; }   // HUD 는 다음 틱에 바꿈
			const double Wall = FPlatformTime::Seconds() - St->ZeroWall;
			const double StartPlay = Se->GetLastAutosavePlaySec() - St->ZeroPlay;
			const TArray<FBaySaveHeader> L = BaySaveFiles::List();
			St->Id = Se->GetCurrentBeachId();
			const FString Mark = HudMark(R);
			R.Check(TEXT("AutosaveWrites"), bDone && Wall <= 7.0 && StartPlay >= 5.0 && StartPlay < 5.5 && Se->GetLastAutosaveReason() == EBayAutosaveReason::Interval && Se->GetLastSaveOk() && L.Num() == 1 && L[0].Id == St->Id && L[0].bLoadable && Mark == TEXT("자동 저장함"),
				FString::Printf(TEXT("시작 플레이 %.2f s (시계 0 기준) · 파일까지 %.2f s (≤ 7) · 이유 %d · 성공 %d '%s' · 목록 %d '%s' · HUD '%s' · 걸림 %.0f ms"),
					StartPlay, Wall, (int32)Se->GetLastAutosaveReason(), Se->GetLastSaveOk(), *Se->GetLastSaveNote().ToString(), L.Num(), L.Num() ? *L[0].Name : TEXT(""), *Mark, Se->GetLastSaveSec() * 1e3));
			R.Shot(TEXT("autosave_hud"));
			if (!bDone) { R.bStop = true; }
			St->Starts0 = Se->GetAutosaveStarts();
			return true;
		});
		// ② 두 번째 자동 저장까지 프레임 벽 시간 — 저장 없는 구간 (첫 저장 끝 + 30 프레임부터) 과 저장 구간
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			R.StepLimit = 30.0;
			UBaySession* Se = Ses(R);
			if (R.StepFrame < 30) { return false; }
			St->Dt.Add(R.WallDt); St->Saving.Add(Se->IsSaving());
			const int32 I = St->Dt.Num() - 1;
			if (Se->IsSaving()) { if (St->FirstSave < 0) { St->FirstSave = I; } St->LastSave = I; }
			if (St->LastSave < 0 || I < St->LastSave + 3)
			{
				if (R.StepTime() < 20.0) { return false; }
				R.Check(TEXT("AutosaveNoHitch"), false, TEXT("두 번째 자동 저장이 20 s 안에 안 끝남"));
				return true;
			}
			// 저장 구간 = 처음 본 프레임 ~ 마지막 본 프레임 + 2 (시작 · 끝 프레임의 일이 다음 틱 Δt 에 보임 — 틱 순서 무관). 그 앞이 저장 없는 구간
			double Base = 0.0, Save = 0.0, SaveSum = 0.0; int32 NSave = 0;
			for (int32 k = 0; k < St->Dt.Num(); ++k)
			{
				if (k < St->FirstSave - 1) { Base = FMath::Max(Base, St->Dt[k]); }
				else if (k >= St->FirstSave && k <= St->LastSave + 2) { Save = FMath::Max(Save, St->Dt[k]); SaveSum += St->Dt[k]; ++NSave; }
			}
			R.Check(TEXT("AutosaveNoHitch"), Se->GetAutosaveStarts() == St->Starts0 + 1 && Se->GetLastSaveOk() && Save <= Base + 0.005,
				FString::Printf(TEXT("저장 없는 %d 프레임 최대 %.1f ms · 저장 %d 프레임 최대 %.1f ms (≤ %.1f) 평균 %.1f ms · 시작 %d → %d · 성공 %d"),
					FMath::Max(St->FirstSave - 1, 0), Base * 1e3, NSave, Save * 1e3, (Base + 0.005) * 1e3, NSave ? SaveSum / NSave * 1e3 : 0.0, St->Starts0, Se->GetAutosaveStarts(), Se->GetLastSaveOk()));
			St->Starts0 = Se->GetAutosaveStarts();
			return true;
		});
		// ③ 삽을 누른 채 간격 넘김 → 안 씀 → 떼면 씀
		AddSelect(S, EKeys::One, EBayTool::Shovel);
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			R.StepLimit = 30.0;
			UBaySession* Se = Ses(R);
			const USandWavesSubsystem* SW = R.World->GetSubsystem<USandWavesSubsystem>();
			if (R.StepFrame == 0) { BayUIInject::MouseButton(EKeys::LeftMouseButton, true, St->Px); St->HeldStart = FPlatformTime::Seconds(); St->HeldStarts = Se->GetAutosaveStarts(); return false; }
			if (Se->GetAutosaveStarts() != St->HeldStarts || Se->IsSaving()) { St->bHeldWrote = true; }
			// 간격 + 1.5 s 를 넘기고 시계가 이미 때 (≥ 간격) 를 지남
			if (FPlatformTime::Seconds() - St->HeldStart < St->Interval + 1.5) { return false; }
			const double E = Se->GetAutosave().GetElapsed();
			const bool bHeld = SW->IsToolHeld();
			R.Check(TEXT("AutosaveHeldWaits"), !St->bHeldWrote && bHeld && E >= St->Interval, FString::Printf(TEXT("누른 채 %.1f s · 시계 %.2f s (간격 %.0f) · 누름 %d · 그동안 씀 %d"), FPlatformTime::Seconds() - St->HeldStart, E, St->Interval, bHeld, St->bHeldWrote));
			BayUIInject::MouseButton(EKeys::LeftMouseButton, false, St->Px);
			St->HeldStart = FPlatformTime::Seconds();
			return true;
		});
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			const bool bStarted = Se->GetAutosaveStarts() > St->HeldStarts;
			if (!bStarted && R.StepFrame < 60) { return false; }
			const double After = FPlatformTime::Seconds() - St->HeldStart;
			R.Check(TEXT("AutosaveDefersWhileHeld"), !St->bHeldWrote && bStarted && After < 0.5 && Se->GetLastAutosaveReason() == EBayAutosaveReason::Interval,
				FString::Printf(TEXT("누른 동안 씀 %d · 뗀 뒤 %.0f ms 에 시작 %d (%d 프레임) · 이유 %d"), St->bHeldWrote, After * 1e3, bStarted, R.StepFrame, (int32)Se->GetLastAutosaveReason()));
			return true;
		});
		S.Add([Ses](FBayUIScriptRun& R) { return !Ses(R)->IsSaving() && R.StepFrame >= 3; });
		// ④ 멈춤 메뉴 동안 안 셈 (간격 + 2 s)
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("AutosavePauseOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr && R.World->GetSubsystem<USandWavesSubsystem>()->IsSimPaused(); }, 30));
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			if (R.StepFrame == 0) { St->PlayPaused = Se->GetPlaySec(); St->ElapsedPaused = Se->GetAutosave().GetElapsed(); St->HeldStarts = Se->GetAutosaveStarts(); return false; }
			if (R.StepTime() < St->Interval + 2.0) { return false; }
			R.Check(TEXT("AutosavePausedStops"), Se->GetAutosaveStarts() == St->HeldStarts && Se->GetPlaySec() == St->PlayPaused && Se->GetAutosave().GetElapsed() == St->ElapsedPaused,
				FString::Printf(TEXT("멈춤 %.1f s · 시작 %d → %d · 플레이 %.2f → %.2f s · 시계 %.2f → %.2f s"), R.StepTime(), St->HeldStarts, Se->GetAutosaveStarts(), St->PlayPaused, Se->GetPlaySec(), St->ElapsedPaused, Se->GetAutosave().GetElapsed()));
			return true;
		});
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("AutosavePauseCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		// ⑤ 쓰기 실패 → HUD 에 보임 · 좋은 .bay 그대로 · .tmp 없음
		S.Add([St, Ses, BayPath](FBayUIScriptRun& R)
		{
			FFileHelper::LoadFileToArray(St->Bay0, *BayPath(St->Id));
			BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::MidTmp);
			St->HeldStarts = Ses(R)->GetAutosaveStarts();
			St->Serial0 = Ses(R)->GetSaveSerial();
			return true;
		});
		S.Add([St, Ses, HudMark, BayPath](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			const bool bDone = Se->GetAutosaveStarts() > St->HeldStarts && Se->GetSaveSerial() != St->Serial0 && !Se->IsSaving();
			if (!bDone && R.StepTime() < 15.0) { return false; }
			if (bDone && !HudMark(R).StartsWith(TEXT("자동 저장 실패")) && R.StepTime() < 15.0) { return false; }   // HUD 가 다음 틱에 바꿈
			BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::None);
			TArray<uint8> Bay1; FFileHelper::LoadFileToArray(Bay1, *BayPath(St->Id));
			const bool bTmp = IFileManager::Get().FileExists(*(BayPath(St->Id) + TEXT(".tmp")));
			const FString Mark = HudMark(R);
			R.Check(TEXT("AutosaveFailVisible"), bDone && !Se->GetLastSaveOk() && Mark.StartsWith(TEXT("자동 저장 실패")) && St->Bay0.Num() > 0 && Bay1 == St->Bay0 && !bTmp,
				FString::Printf(TEXT("끝 %d · 성공 %d · HUD '%s' · .bay %d B 그대로 %d · .tmp %d"), bDone, Se->GetLastSaveOk(), *Mark, St->Bay0.Num(), Bay1 == St->Bay0, bTmp));
			R.Shot(TEXT("autosave_fail"));
			// ui-02 t6 (R7-2): 실패한 자동 저장은 60 s 뒤 다시 (한 간격 뒤가 아님)
			const FBayAutosaveClock& Ck = Se->GetAutosave();
			R.Check(TEXT("AutosaveRetryArmed"), Ck.IsRetryPending() && Ck.GetRetryIn() > FBayAutosaveClock::RetrySec - 5.0 && Ck.GetRetryIn() <= FBayAutosaveClock::RetrySec,
				FString::Printf(TEXT("다시 할 차례 %d · %.1f s 뒤 (기대 ≤ %.0f s)"), Ck.IsRetryPending(), Ck.GetRetryIn(), FBayAutosaveClock::RetrySec));
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: savewait — ui-02 t6 (R7-1). `-sandwaves -nest`. 임시 저장 폴더
	//   ① 저장 중 불러오기 → 저장이 끝난 뒤에 맵이 바뀜 ② 저장 중 새 해변 → 같음
	//   ③ 세션을 거치지 않고 맵이 바뀜 (OpenLevel — 접속 끊김 같은 경우) → 기다리던 · 받던 상태 뜨기 콜백이 실패 (nullptr) 로 끝나 '저장 중' 이 남지 않음
	void BuildSaveWait(TArray<FBayUIStep>& S)
	{
		struct FState { FString IdA; int32 Serial0 = 0; bool bChangedWhileSaving = false, bShot = false; int32 CbCalls = 0; bool bCbNull = false; };
		TSharedRef<FState> St = MakeShared<FState>();
		TSharedRef<FBayWorldMark> Old = MakeShared<FBayWorldMark>();
		auto Ses = [](FBayUIScriptRun& R) { return UBaySession::Get(R.World); };
		auto SW = [](FBayUIScriptRun& R) { return R.World->GetSubsystem<USandWavesSubsystem>(); };
		// 저장이 끝날 때까지 — 그동안 월드가 바뀌면 기록
		auto WaitSave = [St, Old, Ses](const TCHAR* Name)
		{
			return [St, Old, Ses, Name](FBayUIScriptRun& R)
			{
				R.StepLimit = 70.0;
				UBaySession* Se = Ses(R);
				const bool bDone = Se->GetSaveSerial() != St->Serial0;
				if (!bDone && Old->IsNew(R)) { St->bChangedWhileSaving = true; }
				if (!St->bShot && R.StepFrame == 3 && Se->IsSaving()) { R.Shot(TEXT("saving")); St->bShot = true; }   // HUD "저장 중…"
				if (bDone) { return true; }
				if (R.StepTime() < 60.0) { return false; }
				R.Check(Name, false, TEXT("60 s 안에 저장이 안 끝남"));
				R.bStop = true;
				return true;
			};
		};
		S.Add(WaitReady(2.0));
		S.Add([St, Ses, SW](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			if (!SW(R) || !UISub(R) || !UISub(R)->HasRoot() || !Se) { R.Check(TEXT("SaveWaitSetup"), false, TEXT("-sandwaves · UI 루트 없음")); R.bStop = true; return true; }
			St->Serial0 = Se->GetSaveSerial();
			const bool bAny = BaySaveFiles::HasAny();
			const bool bStarted = Se->SaveNow();
			R.Check(TEXT("SaveWaitSetup"), !bAny && bStarted, FString::Printf(TEXT("저장 있음 %d · 시작 %d"), bAny, bStarted));
			if (!bStarted) { R.bStop = true; }
			return true;
		});
		S.Add(WaitSave(TEXT("SaveWaitFirst")));
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			St->IdA = Se->GetCurrentBeachId();
			const TArray<FBaySaveHeader> L = BaySaveFiles::List();
			R.Check(TEXT("SaveWaitFirst"), Se->GetLastSaveOk() && L.Num() == 1 && L[0].Id == St->IdA && L[0].bLoadable, FString::Printf(TEXT("성공 %d · 목록 %d · id %s"), Se->GetLastSaveOk(), L.Num(), *St->IdA));
			return true;
		});
		// ① 저장 중 불러오기
		S.Add([St, Old, Ses](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 10) { return false; }
			UBaySession* Se = Ses(R);
			Old->Mark(R);
			St->Serial0 = Se->GetSaveSerial(); St->bChangedWhileSaving = false; St->bShot = false;
			const bool bSave = Se->SaveNow();
			FText E;
			const bool bLoad = Se->LoadBeach(St->IdA, E);
			R.Check(TEXT("LoadDuringSaveAccepted"), bSave && bLoad && Se->IsSaving(), FString::Printf(TEXT("저장 시작 %d · 불러오기 %d '%s' · 저장 중 %d"), bSave, bLoad, *E.ToString(), Se->IsSaving()));
			return true;
		});
		S.Add(WaitSave(TEXT("LoadWaitsForSave")));
		S.Add(UntilNewWorld(TEXT("LoadWaitsForSave"), Old, [SW](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R) && SW(R); }));
		S.Add([St, Ses, SW](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			UBaySession* Se = Ses(R);
			const FBayLoadInfo& I = SW(R)->GetLoadInfo();
			R.Check(TEXT("LoadWaitsForSave"), !St->bChangedWhileSaving && Se->GetLastSaveOk() && I.bApplied && I.Id == St->IdA && Se->GetCurrentBeachId() == St->IdA,
				FString::Printf(TEXT("저장 중 맵 바뀜 %d · 저장 성공 %d '%s' · 적용 %d (id %s) · 지금 id %s %s"), St->bChangedWhileSaving, Se->GetLastSaveOk(), *Se->GetLastSaveNote().ToString(), I.bApplied, *I.Id, *Se->GetCurrentBeachId(), *I.Err));
			return true;
		});
		// ② 저장 중 새 해변
		S.Add([St, Old, Ses](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			UBaySession* Se = Ses(R);
			Old->Mark(R);
			St->Serial0 = Se->GetSaveSerial(); St->bChangedWhileSaving = false;
			const bool bSave = Se->SaveNow();
			Se->StartNewBeach(TEXT("기다린 해변"));
			R.Check(TEXT("NewBeachDuringSave"), bSave && Se->IsSaving() && Se->GetCurrentBeachId() == St->IdA, FString::Printf(TEXT("저장 시작 %d · 저장 중 %d · 지금 id %s (그대로 %s)"), bSave, Se->IsSaving(), *Se->GetCurrentBeachId(), *St->IdA));
			return true;
		});
		S.Add(WaitSave(TEXT("NewBeachWaitsForSave")));
		S.Add(UntilNewWorld(TEXT("NewBeachWaitsForSave"), Old, [SW](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R) && SW(R); }));
		S.Add([St, Ses, SW](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			UBaySession* Se = Ses(R);
			const TArray<FBaySaveHeader> L = BaySaveFiles::List();
			R.Check(TEXT("NewBeachWaitsForSave"), !St->bChangedWhileSaving && Se->GetLastSaveOk() && Se->GetCurrentName() == TEXT("기다린 해변") && Se->GetCurrentBeachId() != St->IdA && !SW(R)->GetLoadInfo().bApplied && L.Num() == 1,
				FString::Printf(TEXT("저장 중 맵 바뀜 %d · 저장 성공 %d · 이름 '%s' · id %s · 적용 %d · 목록 %d"), St->bChangedWhileSaving, Se->GetLastSaveOk(), *Se->GetCurrentName(), *Se->GetCurrentBeachId(), SW(R)->GetLoadInfo().bApplied, L.Num()));
			return true;
		});
		// ③ 세션을 거치지 않은 맵 바뀜 — 뜨기 콜백이 실패로 끝남
		S.Add([St, Old, Ses](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 30) { return false; }
			UBaySession* Se = Ses(R);
			IBaySimSource* Src = UISub(R)->GetSimSource();
			Old->Mark(R);
			St->Serial0 = Se->GetSaveSerial(); St->CbCalls = 0; St->bCbNull = false;
			const bool bSave = Se->SaveNow();
			Src->BeginCaptureState([St](TSharedPtr<FBayBeachState> P) { ++St->CbCalls; St->bCbNull = !P.IsValid(); });
			UGameplayStatics::OpenLevel(R.World, FName(*UWorld::RemovePIEPrefix(R.World->GetOutermost()->GetName())));
			R.Check(TEXT("MapChangeDuringCaptureStarts"), bSave && Se->IsSaving(), FString::Printf(TEXT("저장 시작 %d"), bSave));
			return true;
		});
		S.Add(UntilNewWorld(TEXT("CaptureFailsOnMapChange"), Old, [SW](FBayUIScriptRun& R) { return UISub(R) && UISub(R)->GetSimSource() && Hud(R) && SW(R); }));
		S.Add([St, Ses](FBayUIScriptRun& R)
		{
			UBaySession* Se = Ses(R);
			if (Se->IsSaving() && R.StepTime() < 5.0) { return false; }
			R.Check(TEXT("CaptureFailsOnMapChange"), St->CbCalls == 1 && St->bCbNull && !Se->IsSaving() && Se->GetSaveSerial() != St->Serial0 && !Se->GetLastSaveOk(),
				FString::Printf(TEXT("콜백 %d 번 (null %d) · 저장 중 %d · 끝남 %d · 성공 %d '%s'"), St->CbCalls, St->bCbNull, Se->IsSaving(), Se->GetSaveSerial() != St->Serial0, Se->GetLastSaveOk(), *Se->GetLastSaveNote().ToString()));
			return true;
		});
		S.Add(Wait(3));
	}

	// ---- 시나리오: hostsave — ui-02 t6 (R7-4). `-sandwaves -nest -mphost`. 가짜 손님 둘 (relay 없음, -nettest 와 같은 시험 고리) + 매 프레임 손님 명령 도착 (HostOnStamps 와 같은 Apply 길 — SandWaves 틱 사이에)
	//   ① 손님이 있는 채 간격 자동 저장이 끝남 ② 손님 나감 → 저장이 끝남 ③ 멈춤 중 손님 나감 (명령은 계속 옴) → 저장이 끝남
	//   최종 리뷰: 손님 있는 방장 수동 저장 · 메뉴 저장 단추 켜짐 (I1) ④ 저장하고 나가기 중 저장 못 하게 됨 → 다시 물음 (I2) ⑤ 넷 명령이 오는 중 누른 획도 되돌리기 (M2)
	//   (③ 은 고치기 전 FAIL: 멈춘 동안 온 명령이 격자에 쌓인 스탬프로 남아 RequestState 가 거부 — SandWaves::ApplyRemote 가 다음 도는 Tick 까지 잡아 둠)
	void BuildHostSave(TArray<FBayUIStep>& S)
	{
		struct FState { int32 Starts0 = 0, Serial0 = 0, NInject = 0; FTSTicker::FDelegateHandle Inject; };
		TSharedRef<FState> St = MakeShared<FState>();
		auto Ses = [](FBayUIScriptRun& R) { return UBaySession::Get(R.World); };
		auto Mark = [St, Ses](FBayUIScriptRun& R) { St->Starts0 = Ses(R)->GetAutosaveStarts(); St->Serial0 = Ses(R)->GetSaveSerial(); };
		auto WaitAuto = [St, Ses](const TCHAR* Name, EBayAutosaveReason Want, const TCHAR* Shot)
		{
			return [St, Ses, Name, Want, Shot](FBayUIScriptRun& R)
			{
				UBaySession* Se = Ses(R);
				const bool bDone = Se->GetAutosaveStarts() > St->Starts0 && Se->GetSaveSerial() != St->Serial0 && !Se->IsSaving();
				if (!bDone && R.StepTime() < 20.0) { return false; }
				FSandNetSession* N = FSandNetSession::Get();
				R.Check(Name, bDone && Se->GetLastSaveOk() && Se->GetLastAutosaveReason() == Want,
					FString::Printf(TEXT("끝 %d · 시작 %d → %d · 성공 %d '%s' · 이유 %d (기대 %d) · 손님 %d · 손님 명령 %d 개 · 걸림 %.0f ms"), bDone, St->Starts0, Se->GetAutosaveStarts(), Se->GetLastSaveOk(), *Se->GetLastSaveNote().ToString(),
						(int32)Se->GetLastAutosaveReason(), (int32)Want, N ? N->NumClients() : -1, St->NInject, Se->GetLastSaveSec() * 1e3));
				if (Shot) { R.Shot(Shot); }
				return true;
			};
		};
		S.Add(WaitReady(2.0));
		S.Add([St, Ses, Mark](FBayUIScriptRun& R)
		{
			FSandNetSession* N = FSandNetSession::Get();
			UBaySession* Se = Ses(R);
			if (!R.World->GetSubsystem<USandWavesSubsystem>() || !Se || !N || N->Mode() != ESandNetMode::Host) { R.Check(TEXT("HostSaveSetup"), false, TEXT("-sandwaves -mphost 아님")); R.bStop = true; return true; }
			if (IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(TEXT("Bay.AutosaveSeconds"))) { Cv->Set(3.f, ECVF_SetByConsole); }
			UBayGameUserSettings* GS = UBayGameUserSettings::Get();
			if (GS && !GS->GetAutosave()) { GS->SetAutosave(true); R.Cleanup.Add([]() { if (UBayGameUserSettings* G = UBayGameUserSettings::Get()) { G->SetAutosave(false); G->SaveSettings(); } }); }
			// 매 프레임 손님 명령 하나 (작은 파기) — 실제로는 월드 틱의 RPC 가 SandWaves 틱 사이에 넣는다. 이 틱커도 SandWaves 틱 사이
			St->Inject = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([St](float) { if (FSandNetSession* M = FSandNetSession::Get()) { M->TestReceiveStamp(1e-6f); ++St->NInject; } return true; }));
			R.Cleanup.Add([St]()
			{
				FTSTicker::GetCoreTicker().RemoveTicker(St->Inject);
				if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("Bay.AutosaveSeconds"))) { C->Set(0.f, ECVF_SetByConsole); }
			});
			N->TestAddFakeClient();
			N->TestAddFakeClient();
			Mark(R);
			R.Check(TEXT("HostSaveSetup"), N->NumClients() == 2 && (!GS || GS->GetAutosave()), FString::Printf(TEXT("손님 %d · 자동 저장 %d"), N->NumClients(), GS && GS->GetAutosave()));
			// 최종 리뷰 I1 (설계 §3.1 방장이 저장): 손님 있는 방장도 수동 저장 · 저장하고 나가기 됨. 불러오기 · 적용 · 되돌리기는 여전히 안 됨
			FText Why, WhyApply;
			const bool bCan = Se->CanSaveNow(Why), bApply = BayNetAllowsApply(N, WhyApply);
			R.Check(TEXT("HostManualSaveWithGuest"), bCan && !bApply, FString::Printf(TEXT("손님 %d · 저장 %d '%s' · 적용 %d '%s'"), N->NumClients(), bCan, *Why.ToString(), bApply, *WhyApply.ToString()));
			return true;
		});
		S.Add(WaitAuto(TEXT("HostIntervalSaveWithGuest"), EBayAutosaveReason::Interval, TEXT("host_autosave")));
		S.Add([St, Mark](FBayUIScriptRun& R)
		{
			if (IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(TEXT("Bay.AutosaveSeconds"))) { Cv->Set(600.f, ECVF_SetByConsole); }   // 이제 간격은 안 옴
			Mark(R);
			FSandNetSession::Get()->TestRemoveFakeClients();   // 둘 나감 → 저장 한 번
			return true;
		});
		S.Add(WaitAuto(TEXT("HostGuestLeaveSave"), EBayAutosaveReason::GuestLeft, nullptr));
		// ③ 멈춤 중 (메뉴) — 시뮬이 안 돌아 Advance 가 없음. 손님 명령은 계속 옴
		S.Add([](FBayUIScriptRun& R) { if (R.StepFrame == 0) { FSandNetSession::Get()->TestAddFakeClient(); FSandNetSession::Get()->TestAddFakeClient(); } return R.StepFrame >= 5; });
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("HostPauseOpens"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr && R.World->GetSubsystem<USandWavesSubsystem>()->IsSimPaused(); }, 30));
		S.Add([Mark](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 10) { return false; }   // 멈춘 동안 명령이 쌓이게
			// 최종 리뷰 I1: 손님 둘이 있는 방장의 일시정지 메뉴 "저장" 단추가 켜짐
			const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu);
			const UBayButton* B = P ? P->GetItem(EBayPauseItem::Save) : nullptr;
			const UBaySession* Se = UBaySession::Get(R.World);
			R.Check(TEXT("HostPauseSaveEnabled"), B && B->GetIsEnabled() && FSandNetSession::Get()->NumClients() == 2 && Se && !Se->IsSaving(),
				FString::Printf(TEXT("단추 %d · 켜짐 %d · 손님 %d · 저장 중 %d"), B != nullptr, B && B->GetIsEnabled(), FSandNetSession::Get()->NumClients(), Se && Se->IsSaving()));
			Mark(R);
			FSandNetSession::Get()->TestRemoveFakeClients();
			return true;
		});
		S.Add(WaitAuto(TEXT("HostPausedGuestLeaveSave"), EBayAutosaveReason::GuestLeft, nullptr));
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("HostPauseCloses"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		S.Add([St](FBayUIScriptRun& R)   // 멈춘 동안 온 명령도 빠지지 않고 적용됨 — 파냄 누계 = 받은 명령 합 (마지막 몇 프레임 차이만)
		{
			if (R.StepFrame < 10) { return false; }
			double D, P; float W;
			R.World->GetSubsystem<USandWavesSubsystem>()->GetToolTotals(D, P, W);
			const double Want = St->NInject * 1e-6;
			R.Check(TEXT("HostStampsNotLost"), FMath::Abs(D - Want) <= 3.5e-6 + 1e-4 * Want, FString::Printf(TEXT("파냄 %.4f mL · 받은 명령 %d 개 = %.4f mL"), D * 1e6, St->NInject, Want * 1e6));
			return true;
		});
		// ④ 최종 리뷰 I2: "저장하고 나가기" 를 고른 사이 저장할 수 없게 됨 → 저장 없이 나가지 않고 다시 묻는다 (아니오 → 그대로)
		TSharedRef<FBayWorldMark> Old = MakeShared<FBayWorldMark>();
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("SaveExitBlockedAsks"), [](FBayUIScriptRun& R) { return ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr; }, 30));
		S.Add(Click(TEXT("SaveExitBlockedAsks"), [](FBayUIScriptRun& R) -> UWidget* { const UBayPauseMenu* P = ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu); return P ? P->GetItem(EBayPauseItem::Title) : nullptr; }));
		S.Add(Until(TEXT("SaveExitBlockedAsks"), [](FBayUIScriptRun& R) { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C && C->GetAlt() && C->GetAlt()->IsVisible(); }, 30));
		S.Add([St, Ses, Old](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal);
			UBaySession* Se = Ses(R);
			const bool bYesOn = C && C->GetYes() && C->GetYes()->GetIsEnabled();
			if (!bYesOn) { R.Check(TEXT("SaveExitBlockedAsks"), false, TEXT("저장하고 나가기 단추가 꺼짐 (저장할 수 있어야 함)")); R.bStop = true; return true; }
			St->Serial0 = Se->GetSaveSerial();
			Old->Mark(R);
			Se->SetTestSaveBlocked(true);   // 확인창이 떠 있는 사이 저장할 수 없게 됨
			R.Cleanup.Add([WSe = TWeakObjectPtr<UBaySession>(Se)]() { if (UBaySession* X = WSe.Get()) { X->SetTestSaveBlocked(false); } });
			return true;
		});
		S.Add(Click(TEXT("SaveExitBlockedAsks"), [](FBayUIScriptRun& R) -> UWidget* { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C ? C->GetYes() : nullptr; }));
		S.Add(Until(TEXT("SaveExitBlockedAsks"), [](FBayUIScriptRun& R) { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C && C->GetMessage().ToString().StartsWith(TEXT("저장할 수 없음")); }, 30));
		S.Add([St, Ses, Old](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 3) { return false; }
			const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal);
			UBaySession* Se = Ses(R);
			const FString M = C ? C->GetMessage().ToString() : FString();
			R.Check(TEXT("SaveExitBlockedAsks"), M == TEXT("저장할 수 없음 — 시험: 저장 막음 · 저장 안 하고 나갈까요?") && !Old->IsNew(R) && !Se->HasDecided() && !Se->IsSaving() && Se->GetSaveSerial() == St->Serial0,
				FString::Printf(TEXT("글 '%s' · 월드 바뀜 %d · 타이틀로 정함 %d · 저장 중 %d · 저장 끝남 %d"), *M, Old->IsNew(R), Se->HasDecided(), Se->IsSaving(), Se->GetSaveSerial() != St->Serial0));
			R.Shot(TEXT("save_exit_blocked"));
			return true;
		});
		S.Add(Click(TEXT("SaveExitBlockedNo"), [](FBayUIScriptRun& R) -> UWidget* { const UBayConfirm* C = ActiveOn<UBayConfirm>(R, EBayUILayer::Modal); return C ? C->GetNo() : nullptr; }));
		S.Add([Ses, Old](FBayUIScriptRun& R)
		{
			if (R.StepFrame < 10) { return false; }
			UBaySession* Se = Ses(R);
			Se->SetTestSaveBlocked(false);
			R.Check(TEXT("SaveExitBlockedNo"), !ActiveOn<UBayConfirm>(R, EBayUILayer::Modal) && ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) && !Old->IsNew(R) && !Se->HasDecided(),
				FString::Printf(TEXT("확인창 %d · 메뉴 %d · 월드 바뀜 %d · 타이틀로 정함 %d"), ActiveOn<UBayConfirm>(R, EBayUILayer::Modal) != nullptr, ActiveOn<UBayPauseMenu>(R, EBayUILayer::Menu) != nullptr, Old->IsNew(R), Se->HasDecided()));
			return true;
		});
		S.Add(Tap(EKeys::Escape));
		S.Add(Until(TEXT("SaveExitBlockedNo"), [](FBayUIScriptRun& R) { return TopLayer(R) == EBayUILayer::Game; }, 30));
		// ⑤ 최종 리뷰 M2: 혼자 된 방장 — 넷 명령이 매 프레임 오는 중에 삽을 누른 획도 되돌리기 칸이 뜬다
		//   (고치기 전: Tick 처음의 FlushHeldRemote 가 격자에 스탬프를 쌓아 같은 프레임 CaptureSlot 이 거부 → 이 획은 조용히 되돌리기 없음)
		struct FUndoSt { int32 Depth0 = -1; int32 Inject0 = 0; FVector2D Px; };
		TSharedRef<FUndoSt> Us = MakeShared<FUndoSt>();
		S.Add([Us](FBayUIScriptRun& R) { Us->Px = FVector2D(FMath::RoundToDouble(ViewSize(R).X * 0.5), FMath::RoundToDouble(ViewSize(R).Y * 0.5)); BayUIInject::MouseMove(Us->Px); return R.StepFrame >= 3; });
		AddSelect(S, EKeys::One, EBayTool::Shovel);
		S.Add([St, Us](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = R.World->GetSubsystem<USandWavesSubsystem>();
			if (R.StepFrame == 0) { Us->Depth0 = W->UndoDepth(); Us->Inject0 = St->NInject; BayUIInject::MouseButton(EKeys::LeftMouseButton, true, Us->Px); }
			if (R.StepFrame == 4) { BayUIInject::MouseButton(EKeys::LeftMouseButton, false, Us->Px); }
			return R.StepFrame >= 12;
		});
		S.Add([St, Us](FBayUIScriptRun& R)
		{
			USandWavesSubsystem* W = R.World->GetSubsystem<USandWavesSubsystem>();
			FText Why;
			const bool bAllowed = W->CanUndo(Why);   // 혼자 · 뗌 · 깊이 > 0
			R.Check(TEXT("HostUndoWithHeldRemote"), bAllowed && W->UndoDepth() == Us->Depth0 + 1 && St->NInject > Us->Inject0 && FSandNetSession::Get()->NumClients() == 0,
				FString::Printf(TEXT("되돌리기 됨 %d '%s' · 깊이 %d → %d · 그동안 넷 명령 %d 개 · 손님 %d"), bAllowed, *Why.ToString(), Us->Depth0, W->UndoDepth(), St->NInject - Us->Inject0, FSandNetSession::Get()->NumClients()));
			return true;
		});
	}

	struct FBayUIScenario { const TCHAR* Name; void (*Build)(TArray<FBayUIStep>&); };
	/** 시나리오 표 — 뒤 Task 가 hud · wheel · pause · title 을 더한다 */
	const FBayUIScenario GScenarios[] = {
		{ TEXT("device"), &BuildDevice },
		{ TEXT("tools"), &BuildTools },
		{ TEXT("press"), &BuildPress },
		{ TEXT("hud"), &BuildHud },
		{ TEXT("wheel"), &BuildWheel },
		{ TEXT("perf"), &BuildPerf },
		{ TEXT("pause"), &BuildPause },
		{ TEXT("persist"), &BuildPersist },
		{ TEXT("title"), &BuildTitle },
		{ TEXT("flagtitle"), &BuildFlagTitle },
		{ TEXT("state"), &BuildState },
		{ TEXT("undo"), &BuildUndo },
		{ TEXT("save"), &BuildSave },
		{ TEXT("autosave"), &BuildAutosave },
		{ TEXT("savewait"), &BuildSaveWait },   // ui-02 t6
		{ TEXT("hostsave"), &BuildHostSave },
	};
}

// ---- 실행기 ----

bool UBayUIScriptSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Name;
	return !IsRunningCommandlet() && FParse::Value(FCommandLine::Get(), TEXT("uiscript="), Name) && Super::ShouldCreateSubsystem(Outer);
}

void UBayUIScriptSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// ui-02 t4: 시험은 사용자 저장을 건드리지 않는다 — -savedir= 가 없으면 빈 임시 폴더 (맵 · 타이틀보다 먼저), 끝나면 지움
	FString SaveDir;
	if (!FParse::Value(FCommandLine::Get(), TEXT("savedir="), SaveDir))
	{
		const FString Tmp = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UITestSaves"), FGuid::NewGuid().ToString()));
		BaySaveFiles::SetDirOverride(Tmp);
		Run.Cleanup.Add([Tmp]() { BaySaveFiles::SetDirOverride(FString()); IFileManager::Get().DeleteDirectory(*Tmp, false, true); });
	}
	MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UBayUIScriptSubsystem::OnPostLoadMap);
}

void UBayUIScriptSubsystem::OnPostLoadMap(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance() || !World->IsGameWorld()) { return; }
	Run.World = World;
	++Run.MapLoads;
	if (!bStarted) { Start(*World); }
}

void UBayUIScriptSubsystem::Start(UWorld& World)
{
	bStarted = true;
	const TCHAR* Cmd = FCommandLine::Get();
	FString Name;
	FParse::Value(Cmd, TEXT("uiscript="), Name);
	FParse::Value(Cmd, TEXT("uishot="), Run.ShotDir);
	Run.World = &World;
	// 시나리오가 처음 안내를 보고 · 지워도 (카메라를 움직이면 참이 됨) 실행 뒤엔 원래 값 — 실행 순서 무관, 사용자 설정을 안 남김
	if (const UBayGameUserSettings* GS = UBayGameUserSettings::Get())
	{
		Run.Cleanup.Add([Seen0 = GS->bSeenCameraHint]() { if (UBayGameUserSettings* G = UBayGameUserSettings::Get(); G && G->bSeenCameraHint != Seen0) { G->bSeenCameraHint = Seen0; G->SaveSettings(); } });
	}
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
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

void UBayUIScriptSubsystem::Finish()
{
	for (TFunction<void()>& F : Run.Cleanup) { F(); }
	Run.Cleanup.Reset();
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
	Run.World = GetGameInstance()->GetWorld();   // 맵을 다시 열면 새 월드
	{ const double Now = FPlatformTime::Seconds(); Run.WallDt = Run.LastWall > 0.0 ? Now - Run.LastWall : 0.0; Run.LastWall = Now; }
	if (StepIdx >= Steps.Num()) { Finish(); return true; }
	if (Run.bStop) { Finish(); return true; }
	if (Run.StepTime() > Run.StepLimit)
	{
		Run.Check(TEXT("Timeout"), false, FString::Printf(TEXT("단계 %d 가 %.0f s 넘음"), StepIdx, Run.StepLimit));
		Finish();
		return true;
	}
	if (Steps[StepIdx](Run))
	{
		++StepIdx;
		Run.StepFrame = 0;
		Run.StepStart = FPlatformTime::Seconds();
		Run.StepLimit = 30.0;
	}
	else { ++Run.StepFrame; }
	return true;
}
