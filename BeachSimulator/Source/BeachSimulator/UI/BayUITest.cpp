// ui-01a 시험 — 커맨드릿 `-run=SpikeSweep -uitest`. 항목마다 `UITEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1

#include "BayToolModel.h"
#include "BayToolWheel.h"
#include "BayInput.h"
#include "BayStyle.h"
#include "BayGameUserSettings.h"
#include "BaySession.h"
#include "BaySaveFiles.h"
#include "BayBeachState.h"
#include "BayAutosave.h"
#include "BayUISubsystem.h"
#include "../Play/SandWaves.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputTriggers.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogBayUITest, Log, All);

namespace BayUITest
{
	int32 NFail = 0;
	void Report(const TCHAR* Name, bool bOk, const FString& Why = FString())
	{
		if (bOk) { UE_LOG(LogBayUITest, Display, TEXT("UITEST %s PASS"), Name); }
		else { ++NFail; UE_LOG(LogBayUITest, Error, TEXT("UITEST %s FAIL %s"), Name, *Why); }
	}

	void ToolTable()
	{
		struct FRow { const TCHAR* Name; const TCHAR* A0; const TCHAR* A1; };
		static const FRow Rows[(int32)EBayTool::Count] = {
			{ TEXT("삽"), TEXT("파기"), TEXT("쌓기") },
			{ TEXT("형틀"), TEXT("놓고 채우기"), TEXT("빼기") },
			{ TEXT("손"), TEXT("다지기"), TEXT("터널") },
			{ TEXT("조각칼"), TEXT("깎기"), TEXT("절단") },
			{ TEXT("물"), TEXT("붓기"), TEXT("분무") },
			{ TEXT("마감"), TEXT("불기"), TEXT("고정") },
		};
		FString Why;
		int32 NAvail = 0;
		for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
		{
			const FBayToolSlot& S = BayToolSlot((EBayTool)k);
			if (S.Name.ToString() != Rows[k].Name) { Why += FString::Printf(TEXT("[%d] 이름 '%s' "), k, *S.Name.ToString()); }
			if (S.ActionName[0].ToString() != Rows[k].A0) { Why += FString::Printf(TEXT("[%d] 주 '%s' "), k, *S.ActionName[0].ToString()); }
			if (S.ActionName[1].ToString() != Rows[k].A1) { Why += FString::Printf(TEXT("[%d] 보조 '%s' "), k, *S.ActionName[1].ToString()); }
			for (int32 a = 0; a < 2; ++a)
			{
				const bool bWant = (k == (int32)EBayTool::Shovel) || (k == (int32)EBayTool::Water && a == 0);
				if (S.bAvailable[a] != bWant) { Why += FString::Printf(TEXT("[%d,%d] 가능 %d "), k, a, S.bAvailable[a]); }
				NAvail += S.bAvailable[a] ? 1 : 0;
			}
		}
		if (NAvail != 3) { Why += FString::Printf(TEXT("가능 %d 칸 "), NAvail); }
		Report(TEXT("ToolTable"), Why.IsEmpty(), Why);
	}

	void CycleWraps()
	{
		FBayToolState S; S.Select(EBayTool::Finish); S.Cycle(+1);
		const bool bA = S.Current == EBayTool::Shovel;
		S.Cycle(-1);
		const bool bB = S.Current == EBayTool::Finish;
		S.Select(EBayTool::Hand); S.Cycle(+1);
		const bool bC = S.Current == EBayTool::Carver;   // 비활성 도구도 고를 수 있음
		Report(TEXT("CycleWraps"), bA && bB && bC, FString::Printf(TEXT("%d %d %d"), bA, bB, bC));
	}

	void ToSim()
	{
		ESandTool O = ESandTool::Dig;
		const bool bA = BayToolToSim(EBayTool::Shovel, EBayAction::Primary, O) && O == ESandTool::Dig;
		const bool bB = BayToolToSim(EBayTool::Shovel, EBayAction::Secondary, O) && O == ESandTool::Pile;
		const bool bC = BayToolToSim(EBayTool::Water, EBayAction::Primary, O) && O == ESandTool::Pour;
		Report(TEXT("ToSim"), bA && bB && bC, FString::Printf(TEXT("%d %d %d"), bA, bB, bC));
	}

	void UnavailableNoStamp()
	{
		int32 NTrue = 0, NCall = 0;
		for (int32 k = 0; k < (int32)EBayTool::Count; ++k)
		{
			for (int32 a = 0; a < 2; ++a)
			{
				const bool bAvail = (k == (int32)EBayTool::Shovel) || (k == (int32)EBayTool::Water && a == 0);
				if (bAvail) { continue; }
				ESandTool O = ESandTool::Dig; ++NCall;
				if (BayToolToSim((EBayTool)k, (EBayAction)a, O)) { ++NTrue; }
			}
		}
		Report(TEXT("UnavailableNoStamp"), NCall == 9 && NTrue == 0, FString::Printf(TEXT("호출 %d · true %d"), NCall, NTrue));
	}

	void StrengthMul()
	{
		const bool bOk = FMath::IsNearlyEqual(BayStrengthMul(false, 0.f, false), 1.f) && FMath::IsNearlyEqual(BayStrengthMul(false, 0.f, true), 3.f)
			&& FMath::IsNearlyEqual(BayStrengthMul(true, 0.5f, false), 1.f) && FMath::IsNearlyEqual(BayStrengthMul(true, 1.f, false), 3.f)
			&& FMath::IsNearlyEqual(BayStrengthMul(true, 0.75f, false), 2.f) && FMath::IsNearlyEqual(BayStrengthMul(true, 0.2f, false), 1.f)
			&& FMath::IsNearlyEqual(BayStrengthMul(true, 1.5f, false), 3.f);
		Report(TEXT("StrengthMul"), bOk, FString::Printf(TEXT("%g %g %g %g"), BayStrengthMul(false, 0.f, false), BayStrengthMul(false, 0.f, true), BayStrengthMul(true, 0.5f, false), BayStrengthMul(true, 0.75f, false)));
	}

	void ShouldShowUI()
	{
		struct FCase { bool bCmdlet; const TCHAR* Cmd; bool bWant; };
		static const FCase Cases[] = {
			{ true, TEXT(""), false },
			{ false, TEXT(""), true },
			{ false, TEXT("-sandwaves -nest"), true },
			{ false, TEXT("-sandwaves -sandwavesshot=x"), false },
			{ false, TEXT("-sandplay"), false },
			{ false, TEXT("-sandplay -sandplayshot=x"), false },
			{ false, TEXT("-sandsurfacetest -sandsim"), false },
			{ false, TEXT("-sandwaves -noui"), false },
		};
		FString Why;
		for (const FCase& C : Cases)
		{
			if (BayShouldShowUI(C.bCmdlet, C.Cmd) != C.bWant) { Why += FString::Printf(TEXT("(%d '%s') "), C.bCmdlet, C.Cmd); }
		}
		Report(TEXT("ShouldShowUI"), Why.IsEmpty(), Why);
	}

	void KeyMap()
	{
		// Task 2 키 배치 표 그대로. 여분 키 없음 · F (예전 물붓기) 없음
		struct FRow { bool bGame; FKey Key; const TCHAR* Action; };
		const FRow Rows[] = {
			{ true, EKeys::W, TEXT("IA_Move") }, { true, EKeys::S, TEXT("IA_Move") }, { true, EKeys::A, TEXT("IA_Move") }, { true, EKeys::D, TEXT("IA_Move") },
			{ true, EKeys::Q, TEXT("IA_Move") }, { true, EKeys::E, TEXT("IA_Move") },
			{ true, EKeys::Gamepad_Left2D, TEXT("IA_Move") }, { true, EKeys::Gamepad_DPad_Up, TEXT("IA_Move") }, { true, EKeys::Gamepad_DPad_Down, TEXT("IA_Move") },
			{ true, EKeys::MiddleMouseButton, TEXT("IA_LookDrag") }, { true, EKeys::Gamepad_Right2D, TEXT("IA_Look") },
			{ true, EKeys::LeftShift, TEXT("IA_Boost") }, { true, EKeys::Gamepad_LeftThumbstick, TEXT("IA_Boost") },
			{ true, EKeys::LeftMouseButton, TEXT("IA_Primary") }, { true, EKeys::Gamepad_RightTriggerAxis, TEXT("IA_Primary") },
			{ true, EKeys::RightMouseButton, TEXT("IA_Secondary") }, { true, EKeys::Gamepad_LeftTriggerAxis, TEXT("IA_Secondary") },
			{ true, EKeys::MouseWheelAxis, TEXT("IA_BrushSize") }, { true, EKeys::Gamepad_DPad_Left, TEXT("IA_BrushSize") }, { true, EKeys::Gamepad_DPad_Right, TEXT("IA_BrushSize") },
			{ true, EKeys::One, TEXT("IA_ToolSlot1") }, { true, EKeys::Two, TEXT("IA_ToolSlot2") }, { true, EKeys::Three, TEXT("IA_ToolSlot3") },
			{ true, EKeys::Four, TEXT("IA_ToolSlot4") }, { true, EKeys::Five, TEXT("IA_ToolSlot5") }, { true, EKeys::Six, TEXT("IA_ToolSlot6") },
			{ true, EKeys::Gamepad_LeftShoulder, TEXT("IA_ToolPrev") }, { true, EKeys::Gamepad_RightShoulder, TEXT("IA_ToolNext") },
			{ true, EKeys::Tab, TEXT("IA_ToolWheel") }, { true, EKeys::Gamepad_FaceButton_Top, TEXT("IA_ToolWheel") },
			{ false, EKeys::Escape, TEXT("IA_Pause") }, { false, EKeys::Gamepad_Special_Right, TEXT("IA_Pause") },
			// ui-02 t3: 되돌리기 Ctrl+Z · 패드 X, 다시하기 Ctrl+Y (Ctrl = System 의 화음 액션)
			{ true, EKeys::Z, TEXT("IA_Undo") }, { true, EKeys::Gamepad_FaceButton_Left, TEXT("IA_Undo") }, { true, EKeys::Y, TEXT("IA_Redo") },
			{ false, EKeys::LeftControl, TEXT("IA_UndoChord") }, { false, EKeys::RightControl, TEXT("IA_UndoChord") },
			// ui-03: HUD 숨기기 F1 · 패드 보기
			{ true, EKeys::F1, TEXT("IA_HideHud") }, { true, EKeys::Gamepad_Special_Left, TEXT("IA_HideHud") },
		};
		UBayInputSet* Set = UBayInputSet::Create(GetTransientPackage());
		if (!Set || !Set->Game || !Set->System) { Report(TEXT("KeyMap"), false, TEXT("컨텍스트 없음")); return; }
		FString Why;
		int32 NGame = 0, NSys = 0;
		for (const FRow& R : Rows)
		{
			const UInputMappingContext* C = R.bGame ? Set->Game : Set->System;
			(R.bGame ? NGame : NSys)++;
			const bool bHas = C->GetMappings().ContainsByPredicate([&R](const FEnhancedActionKeyMapping& M) { return M.Key == R.Key && M.Action && M.Action->GetFName() == FName(R.Action); });
			if (!bHas) { Why += FString::Printf(TEXT("%s→%s 없음 "), *R.Key.ToString(), R.Action); }
		}
		if (Set->Game->GetMappings().Num() != NGame) { Why += FString::Printf(TEXT("Game %d 개 (표 %d) "), Set->Game->GetMappings().Num(), NGame); }
		if (Set->System->GetMappings().Num() != NSys) { Why += FString::Printf(TEXT("System %d 개 (표 %d) "), Set->System->GetMappings().Num(), NSys); }
		for (const UInputMappingContext* C : { Set->Game.Get(), Set->System.Get() })
		{
			if (C->GetMappings().ContainsByPredicate([](const FEnhancedActionKeyMapping& M) { return M.Key == EKeys::F; })) { Why += TEXT("F 있음 "); }
		}
		// ui-02 t3: 키보드 되돌리기 · 다시하기는 Ctrl 화음이 붙어 있어야 (Z 만 눌러서는 안 됨)
		for (const FKey& K : { EKeys::Z, EKeys::Y })
		{
			const FEnhancedActionKeyMapping* M = Set->Game->GetMappings().FindByPredicate([&K](const FEnhancedActionKeyMapping& X) { return X.Key == K; });
			const bool bChord = M && M->Triggers.ContainsByPredicate([Set](const UInputTrigger* T) { const UInputTriggerChordAction* C = Cast<UInputTriggerChordAction>(T); return C && C->ChordAction == Set->UndoChord; });
			if (!bChord) { Why += FString::Printf(TEXT("%s 에 Ctrl 화음 없음 "), *K.ToString()); }
		}
		Report(TEXT("KeyMap"), Why.IsEmpty(), Why);
	}

	void TextScaleMinPx()
	{
		// 글자 배율 0.8 · 1.0 · 1.5 에서 최소 글꼴이 세로 800 (Deck) 에서 12 px 이상 (DPI 곡선 1080 = 1.0 → 800 = 0.741)
		const float Before = FBayStyle::GetTextScale();
		FString Why;
		for (const float S : { 0.8f, 1.0f, 1.5f })
		{
			FBayStyle::SetTextScale(S);
			const float Px = FBayStyle::Font(FBayStyle::MinFont) * 800.f / 1080.f;
			if (Px < 12.f) { Why += FString::Printf(TEXT("배율 %.1f → %.2f px "), S, Px); }
		}
		FBayStyle::SetTextScale(Before);
		Report(TEXT("TextScaleMinPx"), Why.IsEmpty(), Why);
	}

	void WheelSlots()
	{
		// 위에서 시계 방향 각도 → 칸. 경계 30° + k·60° 에서 바뀜, 330° 는 다시 0 칸, 길이 0.2 는 안 바꿈
		struct FRow { float Deg; float Len; int32 Want; };
		static const FRow Rows[] = {
			{ 0.f, 1.f, 0 }, { 29.f, 1.f, 0 }, { 31.f, 1.f, 1 }, { 89.f, 1.f, 1 }, { 91.f, 1.f, 2 },
			{ 149.f, 1.f, 2 }, { 151.f, 1.f, 3 }, { 240.f, 1.f, 4 }, { 330.f, 1.f, 0 }, { 329.f, 1.f, 5 }, { 359.f, 1.f, 0 },
			{ 240.f, 0.2f, -1 }, { 0.f, 0.f, -1 }, { 240.f, 0.4f, 4 },
		};
		FString Why;
		for (const FRow& R : Rows)
		{
			const double A = FMath::DegreesToRadians((double)R.Deg);
			const int32 Got = UBayToolWheel::SlotFromDirection(FVector2D(FMath::Sin(A), FMath::Cos(A)) * R.Len);
			if (Got != R.Want) { Why += FString::Printf(TEXT("%.0f° 길이 %.1f → %d (기대 %d) "), R.Deg, R.Len, Got, R.Want); }
		}
		Report(TEXT("WheelSlots"), Why.IsEmpty(), Why);
	}

	void GlyphTable()
	{
		struct FRow { const TCHAR* Action; EBayDevice D; const TCHAR* Want; };
		static const FRow Rows[] = {
			{ TEXT("Primary"), EBayDevice::MouseKeyboard, TEXT("좌클릭") }, { TEXT("Primary"), EBayDevice::Gamepad, TEXT("RT") },
			{ TEXT("Secondary"), EBayDevice::MouseKeyboard, TEXT("우클릭") }, { TEXT("Secondary"), EBayDevice::Gamepad, TEXT("LT") },
			{ TEXT("ToolWheel"), EBayDevice::MouseKeyboard, TEXT("Tab") }, { TEXT("ToolWheel"), EBayDevice::Gamepad, TEXT("Y") },
			{ TEXT("Pause"), EBayDevice::MouseKeyboard, TEXT("Esc") },
			{ TEXT("Undo"), EBayDevice::MouseKeyboard, TEXT("Ctrl+Z") }, { TEXT("Undo"), EBayDevice::Gamepad, TEXT("X") },
			{ TEXT("Redo"), EBayDevice::MouseKeyboard, TEXT("Ctrl+Y") }, { TEXT("Redo"), EBayDevice::Gamepad, TEXT("") },
		};
		FString Why;
		for (const FRow& R : Rows)
		{
			const FString Got = BayGlyph(FName(R.Action), R.D).ToString();
			if (Got != R.Want) { Why += FString::Printf(TEXT("%s/%d '%s' (기대 '%s') "), R.Action, (int32)R.D, *Got, R.Want); }
		}
		if (!BayGlyph(TEXT("NoSuchAction"), EBayDevice::Gamepad).IsEmpty()) { Why += TEXT("없는 동작이 빈 글자 아님 "); }
		Report(TEXT("GlyphTable"), Why.IsEmpty(), Why);
	}

	void TextScaleSettings()
	{
		// 설정 글자 크기 단계 0.8 · 1.0 · 1.25 · 1.5, 기본 1, 범위 밖은 자름, 관찰 모드 색 기본 0
		UBayGameUserSettings* S = NewObject<UBayGameUserSettings>(GetTransientPackage());
		FString Why;
		const float Want[] = { 0.8f, 1.0f, 1.25f, 1.5f };
		if (UBayGameUserSettings::NumTextScaleSteps != 4) { Why += FString::Printf(TEXT("단계 %d 개 "), UBayGameUserSettings::NumTextScaleSteps); }
		for (int32 k = 0; k < 4 && k < UBayGameUserSettings::NumTextScaleSteps; ++k)
		{
			if (UBayGameUserSettings::TextScaleSteps[k] != Want[k]) { Why += FString::Printf(TEXT("[%d] %.2f "), k, UBayGameUserSettings::TextScaleSteps[k]); }
		}
		S->SetToDefaults();
		if (S->GetTextScale() != 1.f || S->ObserveColorScheme != 0) { Why += FString::Printf(TEXT("기본 %.2f / %d "), S->GetTextScale(), S->ObserveColorScheme); }
		S->SetTextScale(3.f);
		if (S->GetTextScale() != 1.5f) { Why += FString::Printf(TEXT("3 → %.2f "), S->GetTextScale()); }
		S->SetTextScale(0.1f);
		if (S->GetTextScale() != 0.8f) { Why += FString::Printf(TEXT("0.1 → %.2f "), S->GetTextScale()); }
		// 배율 번호: 바뀌면 늘고 같은 값은 그대로 (이미 만든 위젯이 글꼴을 다시 쓰는 신호)
		const float Before = FBayStyle::GetTextScale();
		const int32 N0 = FBayStyle::GetTextScaleSerial();
		FBayStyle::SetTextScale(Before);
		const int32 N1 = FBayStyle::GetTextScaleSerial();
		FBayStyle::SetTextScale(Before == 1.5f ? 1.f : 1.5f);
		const int32 N2 = FBayStyle::GetTextScaleSerial();
		FBayStyle::SetTextScale(Before);
		if (N1 != N0 || N2 != N0 + 1) { Why += FString::Printf(TEXT("배율 번호 %d %d %d "), N0, N1, N2); }
		Report(TEXT("TextScaleSettings"), Why.IsEmpty(), Why);
	}

	void RemapNames()
	{
		// 재지정: Game 컨텍스트의 묶음마다 고유한 매핑 이름 (슬롯 First 하나), System (멈춤) 은 재지정 안 함. 설정 표의 이름은 모두 Game 에 있음
		UBayInputSet* Set = UBayInputSet::Create(GetTransientPackage());
		FString Why;
		TSet<FName> Names;
		for (const FEnhancedActionKeyMapping& M : Set->Game->GetMappings())
		{
			const FName N = M.GetMappingName();
			if (!M.IsPlayerMappable() || N.IsNone()) { Why += FString::Printf(TEXT("%s 재지정 안 됨 "), *M.Key.ToString()); continue; }
			bool bDup = false;
			Names.Add(N, &bDup);
			if (bDup) { Why += FString::Printf(TEXT("%s 이름 겹침 "), *N.ToString()); }
		}
		for (const FEnhancedActionKeyMapping& M : Set->System->GetMappings())
		{
			if (M.IsPlayerMappable()) { Why += FString::Printf(TEXT("System %s 재지정됨 "), *M.Key.ToString()); }
		}
		int32 NCells = 0;
		for (const FBayRemapRow& R : BayRemapRows())
		{
			for (const FName N : { R.MouseKeyboard, R.Gamepad })
			{
				if (N.IsNone()) { continue; }
				++NCells;
				if (!Names.Contains(N)) { Why += FString::Printf(TEXT("표 %s 없음 "), *N.ToString()); }
			}
		}
		if (NCells != Names.Num()) { Why += FString::Printf(TEXT("표 칸 %d / 매핑 %d "), NCells, Names.Num()); }
		for (const TCHAR* N : { TEXT("Undo"), TEXT("Undo_Pad"), TEXT("Redo") })   // ui-02 t3 되돌리기 · 다시하기 줄
		{
			if (!BayRemapRows().ContainsByPredicate([N](const FBayRemapRow& R) { return R.MouseKeyboard == FName(N) || R.Gamepad == FName(N); })) { Why += FString::Printf(TEXT("재지정 표에 %s 없음 "), N); }
		}
		// 바꿀 수 있는 키: 버튼 · 트리거 (스틱 · 휠 축은 아님). 트리거 디지털은 축으로 묶음
		const bool bRebind = BayCanRebind(EKeys::LeftMouseButton) && BayCanRebind(EKeys::Gamepad_RightTriggerAxis) && BayCanRebind(EKeys::G)
			&& !BayCanRebind(EKeys::Gamepad_Left2D) && !BayCanRebind(EKeys::MouseWheelAxis) && BayNormalizeCapturedKey(EKeys::Gamepad_RightTrigger) == EKeys::Gamepad_RightTriggerAxis;
		if (!bRebind) { Why += TEXT("BayCanRebind 규칙 "); }
		Report(TEXT("RemapNames"), Why.IsEmpty(), Why);
	}
}

namespace BayUITest
{
	// t6: 세션이 정했으면 세션 인자, 아니면 명령줄. 타이틀로 (빈 인자) 는 플래그 실행에서도 시뮬을 안 만든다
	void SessionDecides()
	{
		struct FCase { bool bDecided; const TCHAR* Args; const TCHAR* Cmd; bool bWant; const TCHAR* WantCmd; };
		const FCase Cases[] = {
			{ false, TEXT(""), TEXT("-game -sandwaves -nest"), true, TEXT("-game -sandwaves -nest") },    // 플래그 실행
			{ false, TEXT(""), TEXT("-game -windowed"), false, TEXT("-game -windowed") },                // 플래그 없음 → 타이틀
			{ true, UBaySession::DefaultBeachArgs, TEXT("-game -windowed"), true, TEXT("-sandwaves -nest") },   // 새 해변
			{ true, TEXT(""), TEXT("-game -sandwaves -nest"), false, TEXT("") },                         // 플래그 실행에서 타이틀로
			{ false, TEXT(""), TEXT("-game -sandwaves -sandwavesshot=x"), true, TEXT("-game -sandwaves -sandwavesshot=x") },
		};
		FString Why;
		for (const FCase& C : Cases)
		{
			const FString Args(C.Args);   // 돌려받는 포인터가 이 문자열을 가리킴
			const TCHAR* Got = BayBeachCmd(C.bDecided, Args, C.Cmd);
			if (FCString::Strcmp(Got ? Got : TEXT("(null)"), C.WantCmd) != 0 || BayWantsSandWaves(Got) != C.bWant)
			{
				Why += FString::Printf(TEXT("[%d '%s' '%s' → '%s' 시뮬 %d] "), C.bDecided, C.Args, C.Cmd, Got ? Got : TEXT("(null)"), BayWantsSandWaves(Got));
			}
		}
		if (FCString::Strcmp(UBaySession::DefaultBeachArgs, TEXT("-sandwaves -nest")) != 0) { Why += TEXT("DefaultBeachArgs "); }
		Report(TEXT("SessionDecides"), Why.IsEmpty(), Why);
	}
}


namespace BayUITest
{
	// ---- ui-02 t4: 실행 인자 정규화 (R5) · 저장 파일 ----
	void BeachArgsNormalize()
	{
		struct FCase { const TCHAR* In; const TCHAR* Want; };
		const FCase Cases[] = {
			{ TEXT("-sandwaves -nest"), TEXT("-nest -sandwaves") },
			{ TEXT("-nest -sandwaves"), TEXT("-nest -sandwaves") },   // 순서 무관
			{ TEXT("C:/Bay/BeachSimulator.uproject -game -windowed -resx=1280 -resy=800 -sandwaves -nest -uiscript=save -uishot=C:/x -abslog=C:/x/a.log -unattended"), TEXT("-nest -sandwaves") },
			{ TEXT("-game -sandwaves -nest -waveseed=7 -tide -tidea=0.8 -log -nosplash \"-ExecCmds=Bay.DevHud 0\" -ExecCmds=\"stat fps\" -ini:Engine:[X]:Y=1"), TEXT("-nest -sandwaves -tide -tidea=0.8 -waveseed=7") },
			{ TEXT("-SandWaves -NEST -WaveSeed=Ab"), TEXT("-nest -sandwaves -waveseed=Ab") },   // 키는 소문자 · 값은 그대로
			{ TEXT("-sandwaves -nest -nest -mphost -mpjoin=127.0.0.1 -savedir=C:/t -t6profile -abcvar=r.X -wavetooltest"), TEXT("-nest -sandwaves") },
			{ TEXT("-sandwaves -sus -wavecells=640 -futureflag"), TEXT("-futureflag -sandwaves -sus -wavecells=640") },   // 모르는 플래그는 남김 (다른 해변으로 봄 — 안전한 쪽)
			{ TEXT(""), TEXT("") },
			// ui-02 t5 (R6): 같은 키가 여럿이면 첫 값 (FParse::Value 가 읽는 값) 만 — 정렬이 다른 값을 앞에 세우지 않게
			{ TEXT("-sandwaves -nest -waveseed=2 -waveseed=1"), TEXT("-nest -sandwaves -waveseed=2") },
			{ TEXT("-sandwaves -WaveSeed=9 -nest -waveseed=1 -tidea=0.5 -tidea=0.1"), TEXT("-nest -sandwaves -tidea=0.5 -waveseed=9") },
			{ TEXT("-sandwaves -tide -tide=3 -Tide=4 -tide"), TEXT("-sandwaves -tide -tide=3") },   // 값 없는 -tide (Param) 와 -tide= (Value) 는 따로
		};
		FString Why;
		for (const FCase& C : Cases)
		{
			const FString Got = BayNormalizeBeachArgs(C.In);
			if (Got != C.Want) { Why += FString::Printf(TEXT("['%s' → '%s' (기대 '%s')] "), C.In, *Got, C.Want); }
			if (BayNormalizeBeachArgs(*Got) != Got) { Why += FString::Printf(TEXT("[두 번 '%s'] "), *Got); }
			// 뜻 보존: 장면이 읽는 값 (FParse::Value · 첫 값) 이 정규화 전후 같음
			for (const TCHAR* K : { TEXT("waveseed="), TEXT("tidea="), TEXT("wavecells="), TEXT("tide=") })
			{
				FString A, B;
				const bool bA = FParse::Value(C.In, K, A), bB = FParse::Value(*Got, K, B);
				if (bA != bB || A != B) { Why += FString::Printf(TEXT("['%s' %s '%s' → '%s'] "), C.In, K, *A, *B); }
			}
			for (const TCHAR* K : { TEXT("tide"), TEXT("nest"), TEXT("sus") })
			{
				if (FParse::Param(C.In, K) != FParse::Param(*Got, K)) { Why += FString::Printf(TEXT("['%s' -%s %d → %d] "), C.In, K, FParse::Param(C.In, K), FParse::Param(*Got, K)); }
			}
		}
		Report(TEXT("BeachArgsNormalize"), Why.IsEmpty(), Why);
	}

	/** 시험 상태 (작은 묶음) — 지문이 지금 빌드와 맞게 격자 크기는 BuildWaveScene 값 */
	FBayBeachState FakeState(float Dug, int32 Seed)
	{
		FBayBeachState S;
		S.Args = BayNormalizeBeachArgs(UBaySession::DefaultBeachArgs);
		FWaveScene Sc; BuildWaveScene(*S.Args, Sc);
		S.NX = Sc.NX; S.NY = Sc.NY; S.OuterNX = Sc.bNest ? Sc.GO.NX : 0; S.OuterNY = Sc.bNest ? Sc.GO.NY : 0;
		S.EnvSimTime = 123.25 + Seed; S.EnvRealTime = 130.5; S.HandM3 = 0.0125f; S.BrushR = 0.3f; S.ToolWaterM3 = 0.002f; S.DugM3 = Dug; S.PiledM3 = 0.004f;
		S.CamPos = FVector(1.5, -2.25, 3.0); S.Yaw = 33.f; S.Pitch = -21.f;
		S.SwashLastDry = { 1.f, 2.f, 3.f + Seed };
		for (int32 k = 0; k < 4096; ++k) { S.Inner.Add((uint8)(k * 7 + Seed)); }
		for (int32 k = 0; k < 1024; ++k) { S.Outer.Add((uint8)(k * 3 + Seed)); }
		return S;
	}

	TArray<uint8> StateBytes(const FBayBeachState& S)
	{
		TArray<uint8> B; FMemoryWriter W(B); W << const_cast<FBayBeachState&>(S); return B;
	}

	FBaySaveHeader FakeHeader(const TCHAR* Name, double SimT)
	{
		FBaySaveHeader H;
		H.Name = Name; H.SimTime = SimT;
		H.LastPlayedUtc = FDateTime(2026, 12, 9, 10, 20, 30);
		H.ThumbPng = { 0x89, 'P', 'N', 'G', 1, 2, 3 };
		return H;
	}

	FString TestDir;
	FString P(const FString& Id, const TCHAR* Ext) { return FPaths::Combine(TestDir, Id + Ext); }
	void TruncateHalf(const FString& Path)
	{
		TArray<uint8> B; FFileHelper::LoadFileToArray(B, *Path);
		B.SetNum(B.Num() / 2);
		FFileHelper::SaveArrayToFile(B, *Path);
	}

	void SaveFileRoundTrip()
	{
		FString Why, Err;
		const FBayBeachState S = FakeState(0.0101f, 0);
		const FBaySaveHeader H = FakeHeader(TEXT("해변 시험"), 42.5);
		if (!BaySaveFiles::Write(TEXT("rt"), H, S, Err)) { Why += TEXT("쓰기 실패: ") + Err; }
		FBaySaveHeader H2; FBayBeachState S2;
		if (!BaySaveFiles::Read(TEXT("rt"), H2, S2, Err)) { Why += TEXT(" 읽기 실패: ") + Err; }
		if (StateBytes(S2) != StateBytes(S)) { Why += TEXT(" 묶음 다름"); }
		if (H2.Id != TEXT("rt") || H2.Name != H.Name || H2.LastPlayedUtc != H.LastPlayedUtc || H2.SimTime != H.SimTime || H2.ThumbPng != H.ThumbPng || H2.bFromBak || H2.bBroken
			|| H2.Args != S.Args || H2.Fingerprint != BaySaveFiles::CurrentFingerprint(S))
		{
			Why += FString::Printf(TEXT(" 머리 다름 [%s '%s' %s %g %d B 지문 '%s']"), *H2.Id, *H2.Name, *H2.LastPlayedUtc.ToString(), H2.SimTime, H2.ThumbPng.Num(), *H2.Fingerprint);
		}
		const TArray<FBaySaveHeader> L = BaySaveFiles::List();
		if (L.Num() != 1 || !L[0].bLoadable || L[0].Name != H.Name || L[0].ThumbPng != H.ThumbPng) { Why += FString::Printf(TEXT(" 목록 %d · 열림 %d '%s'"), L.Num(), L.Num() ? (int32)L[0].bLoadable : -1, L.Num() ? *L[0].WhyNot.ToString() : TEXT("")); }
		if (!IFileManager::Get().FileExists(*P(TEXT("rt"), TEXT(".bay"))) || IFileManager::Get().FileExists(*P(TEXT("rt"), TEXT(".bay.tmp")))) { Why += TEXT(" 파일 (.bay 있음 · .tmp 없음) 아님"); }
		// 두 번째 쓰기 → 첫 것이 .bak
		BaySaveFiles::Write(TEXT("rt"), FakeHeader(TEXT("둘째"), 50.0), FakeState(0.02f, 1), Err);
		if (!IFileManager::Get().FileExists(*P(TEXT("rt"), TEXT(".bay.bak")))) { Why += TEXT(" .bak 없음"); }
		BaySaveFiles::Delete(TEXT("rt"));
		if (BaySaveFiles::HasAny()) { Why += TEXT(" 지운 뒤 남음"); }
		Report(TEXT("SaveFileRoundTrip"), Why.IsEmpty(), Why);
	}

	void SaveFileTruncated()
	{
		FString Why, Err;
		BaySaveFiles::Write(TEXT("tr"), FakeHeader(TEXT("하나"), 1.0), FakeState(0.01f, 0), Err);
		BaySaveFiles::Write(TEXT("tr"), FakeHeader(TEXT("둘"), 2.0), FakeState(0.02f, 1), Err);
		TruncateHalf(P(TEXT("tr"), TEXT(".bay")));
		TArray<FBaySaveHeader> L = BaySaveFiles::List();
		if (L.Num() != 1 || !L[0].bFromBak || L[0].bBroken || L[0].Name != TEXT("하나") || !L[0].bLoadable) { Why += FString::Printf(TEXT("잘린 .bay: 목록 %d · bak %d · 깨짐 %d · '%s'"), L.Num(), L.Num() && L[0].bFromBak, L.Num() && L[0].bBroken, L.Num() ? *L[0].Name : TEXT("")); }
		FBaySaveHeader H; FBayBeachState S;
		if (!BaySaveFiles::Read(TEXT("tr"), H, S, Err) || !H.bFromBak || StateBytes(S) != StateBytes(FakeState(0.01f, 0))) { Why += TEXT(" 읽기가 .bak 아님"); }
		// 깨진 .bay 는 .bak 으로 안 옮김 — 좋은 .bak (하나) 를 지킨다
		BaySaveFiles::Write(TEXT("tr"), FakeHeader(TEXT("셋"), 3.0), FakeState(0.03f, 2), Err);
		FBaySaveHeader B;
		{
			FString E; IFileManager::Get().Move(*P(TEXT("tr2"), TEXT(".bay")), *P(TEXT("tr"), TEXT(".bay.bak")));   // .bak 만 따로 읽어 봄
			if (!BaySaveFiles::ReadHeader(TEXT("tr2"), B, E) || B.Name != TEXT("하나")) { Why += FString::Printf(TEXT(" 깨진 .bay 가 .bak 을 덮음 ('%s')"), *B.Name); }
			BaySaveFiles::Delete(TEXT("tr2"));
		}
		// .bak 도 없으면 깨짐
		TruncateHalf(P(TEXT("tr"), TEXT(".bay")));
		L = BaySaveFiles::List();
		if (L.Num() != 1 || !L[0].bBroken || L[0].bLoadable || L[0].WhyNot.ToString() != TEXT("열 수 없음 (파일이 깨짐)")) { Why += FString::Printf(TEXT(" 둘 다 깨짐: 목록 %d · 깨짐 %d · '%s'"), L.Num(), L.Num() && L[0].bBroken, L.Num() ? *L[0].WhyNot.ToString() : TEXT("")); }
		if (BaySaveFiles::Read(TEXT("tr"), H, S, Err)) { Why += TEXT(" 깨진 파일을 읽음"); }
		// 길이 값이 터무니없는 머리 (이름 2^31 글자) — 할당 없이 깨짐으로
		{
			TArray<uint8> Bad; FMemoryWriter Wr(Bad);
			uint32 M = BaySaveFiles::Magic, V = BaySaveFiles::FormatVersion; int32 Huge = 0x7ffffff0;
			Wr << M << V << Huge; for (int32 k = 0; k < 64; ++k) { uint8 Z = 'a'; Wr << Z; }
			FFileHelper::SaveArrayToFile(Bad, *P(TEXT("huge"), TEXT(".bay")));
			const TArray<FBaySaveHeader> L3 = BaySaveFiles::List();
			const FBaySaveHeader* Hh = L3.FindByPredicate([](const FBaySaveHeader& X) { return X.Id == TEXT("huge"); });
			if (!Hh || !Hh->bBroken) { Why += TEXT(" 큰 길이 머리가 깨짐이 아님"); }
			BaySaveFiles::Delete(TEXT("huge"));
		}
		// 몸의 배열 개수가 터무니없음 — 할당 없이 오류
		{
			TArray<uint8> Bad = StateBytes(FakeState(0.01f, 0));
			const int32 InnerCountAt = Bad.Num() - (1024 + 4) - (4096 + 4);   // 끝에서: Outer (개수 + 1024) · Inner (개수 + 4096)
			*(int32*)(Bad.GetData() + InnerCountAt) = 0x7ffffff0;
			FMemoryReader R(Bad); FBayBeachState X; R << X;
			if (!R.IsError() || X.Inner.Num() != 0) { Why += FString::Printf(TEXT(" 큰 배열 개수를 읽음 (오류 %d · %d B)"), R.IsError(), X.Inner.Num()); }
		}
		BaySaveFiles::Delete(TEXT("tr"));
		Report(TEXT("SaveFileTruncated"), Why.IsEmpty(), Why);
	}

	void SaveFileFallbackBak()
	{
		FString Why, Err;
		BaySaveFiles::Write(TEXT("fb"), FakeHeader(TEXT("하나"), 1.0), FakeState(0.01f, 0), Err);
		BaySaveFiles::Write(TEXT("fb"), FakeHeader(TEXT("둘"), 2.0), FakeState(0.02f, 1), Err);
		// .bay 몸의 마지막 바이트를 바꿈 (크기 그대로 — 머리는 멀쩡, 몸 CRC 가 다름)
		TArray<uint8> B; FFileHelper::LoadFileToArray(B, *P(TEXT("fb"), TEXT(".bay")));
		B.Last() ^= 0x5A;
		FFileHelper::SaveArrayToFile(B, *P(TEXT("fb"), TEXT(".bay")));
		FBaySaveHeader H; FBayBeachState S;
		const bool bOk = BaySaveFiles::Read(TEXT("fb"), H, S, Err);
		if (!bOk || !H.bFromBak || H.Name != TEXT("하나") || StateBytes(S) != StateBytes(FakeState(0.01f, 0))) { Why += FString::Printf(TEXT("읽기 %d · bak %d · '%s' %s"), bOk, H.bFromBak, *H.Name, *Err); }
		BaySaveFiles::Delete(TEXT("fb"));
		Report(TEXT("SaveFileFallbackBak"), Why.IsEmpty(), Why);
	}

	void SaveFingerprintMismatch()
	{
		FString Why, Err;
		FBayBeachState Other = FakeState(0.01f, 0);
		Other.NX += 64;   // 다른 격자 크기 (다른 빌드 · 기본값)
		BaySaveFiles::Write(TEXT("fpa"), FakeHeader(TEXT("다른 격자"), 1.0), Other, Err);
		FBaySaveHeader Hb = FakeHeader(TEXT("다른 빌드"), 2.0);
		Hb.Fingerprint = TEXT("f1 s1 cl0 pv- t00000000 i1x1 o0x0 | -nest -sandwaves");
		BaySaveFiles::Write(TEXT("fpb"), Hb, FakeState(0.01f, 0), Err);
		FBaySaveHeader Hc = FakeHeader(TEXT("맞음"), 3.0);
		Hc.LastPlayedUtc += FTimespan::FromHours(1.0);   // 가장 최근 → 목록 맨 위
		BaySaveFiles::Write(TEXT("fpc"), Hc, FakeState(0.01f, 0), Err);
		const TArray<FBaySaveHeader> L = BaySaveFiles::List();
		for (const FBaySaveHeader& H : L)
		{
			const bool bWant = H.Id == TEXT("fpc");
			if (H.bLoadable != bWant || (!bWant && H.WhyNot.ToString() != TEXT("이 버전에서 열 수 없음"))) { Why += FString::Printf(TEXT("[%s 열림 %d '%s'] "), *H.Id, H.bLoadable, *H.WhyNot.ToString()); }
		}
		if (L.Num() != 3) { Why += FString::Printf(TEXT("목록 %d"), L.Num()); }
		else if (L[0].Id != TEXT("fpc") || L[1].Id != TEXT("fpa")) { Why += TEXT(" 순서 (최근 먼저 · 같으면 id) 아님"); }
		BaySaveFiles::Delete(TEXT("fpa")); BaySaveFiles::Delete(TEXT("fpb")); BaySaveFiles::Delete(TEXT("fpc"));
		Report(TEXT("SaveFingerprintMismatch"), Why.IsEmpty(), Why);
	}

	void SaveWriteAtomic()
	{
		FString Why, Err;
		IFileManager& FM = IFileManager::Get();
		BaySaveFiles::Write(TEXT("at"), FakeHeader(TEXT("하나"), 1.0), FakeState(0.01f, 0), Err);
		const TArray<uint8> Before = [&]() { TArray<uint8> B; FFileHelper::LoadFileToArray(B, *P(TEXT("at"), TEXT(".bay"))); return B; }();
		// ① .tmp 쓰기 도중 실패 → .bay 바이트 그대로 · .tmp 없음
		BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::MidTmp);
		const bool bW1 = BaySaveFiles::Write(TEXT("at"), FakeHeader(TEXT("둘"), 2.0), FakeState(0.02f, 1), Err);
		TArray<uint8> After; FFileHelper::LoadFileToArray(After, *P(TEXT("at"), TEXT(".bay")));
		if (bW1 || After != Before || FM.FileExists(*P(TEXT("at"), TEXT(".bay.tmp"))) || FM.FileExists(*P(TEXT("at"), TEXT(".bay.bak")))) { Why += FString::Printf(TEXT("도중 실패: 성공 %d · .bay 같음 %d · .tmp %d"), bW1, After == Before, FM.FileExists(*P(TEXT("at"), TEXT(".bay.tmp")))); }
		// ② .bay → .bak 뒤 꺼짐 → .bay 없음 · 목록은 .bak (하나)
		BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::AfterBak);
		const bool bW2 = BaySaveFiles::Write(TEXT("at"), FakeHeader(TEXT("둘"), 2.0), FakeState(0.02f, 1), Err);
		BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::None);
		const TArray<FBaySaveHeader> L = BaySaveFiles::List();
		if (bW2 || L.Num() != 1 || !L[0].bFromBak || L[0].Name != TEXT("하나") || !L[0].bLoadable) { Why += FString::Printf(TEXT(" .bak 뒤 꺼짐: 목록 %d · bak %d · '%s'"), L.Num(), L.Num() && L[0].bFromBak, L.Num() ? *L[0].Name : TEXT("")); }
		// ③ 다시 쓰기 → 정상 (.tmp 남은 것 덮음)
		const bool bW3 = BaySaveFiles::Write(TEXT("at"), FakeHeader(TEXT("셋"), 3.0), FakeState(0.03f, 2), Err);
		FBaySaveHeader H; FBayBeachState S;
		if (!bW3 || !BaySaveFiles::Read(TEXT("at"), H, S, Err) || H.Name != TEXT("셋") || H.bFromBak || FM.FileExists(*P(TEXT("at"), TEXT(".bay.tmp")))) { Why += FString::Printf(TEXT(" 다시 쓰기 %d '%s' %s"), bW3, *H.Name, *Err); }
		// 지우기: .bay · .bak · .tmp 다
		FFileHelper::SaveStringToFile(TEXT("x"), *P(TEXT("at"), TEXT(".bay.tmp")));
		BaySaveFiles::Delete(TEXT("at"));
		for (const TCHAR* E : { TEXT(".bay"), TEXT(".bay.bak"), TEXT(".bay.tmp") }) { if (FM.FileExists(*P(TEXT("at"), E))) { Why += FString::Printf(TEXT(" 지운 뒤 %s 남음"), E); } }
		Report(TEXT("SaveWriteAtomic"), Why.IsEmpty(), Why);
	}

	/** ui-02 t5 (R6): 기본 이름은 머리만 — 목록 판정 (BuildWaveScene) 을 안 돌림. 미리 채운 지문은 장면을 안 만듦 */
	void SaveDefaultNameNoScene()
	{
		FString Why, Err;
		FBayBeachState S = FakeState(0.01f, 0);
		S.Args = TEXT("-sandwaves -nest -uitestunique") + FGuid::NewGuid().ToString(EGuidFormats::Digits);   // 캐시에 없는 인자
		BaySaveFiles::Write(TEXT("dn"), FakeHeader(TEXT("해변 1"), 1.0), S, Err);
		const int32 N0 = BaySaveFiles::NumSceneBuilds();
		const FString Name = BaySaveFiles::DefaultName();
		const int32 N1 = BaySaveFiles::NumSceneBuilds();
		if (Name != TEXT("해변 2") || N1 != N0) { Why += FString::Printf(TEXT("이름 '%s' · 장면 만들기 %d 번 "), *Name, N1 - N0); }
		// 미리 채움: 그 인자의 기대 지문 = 상태의 지문, 장면 안 만듦
		const FString Args2 = TEXT("-sandwaves -nest -uitestprime") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
		BaySaveFiles::PrimeExpectedFingerprint(Args2, S.NX, S.NY, S.OuterNX, S.OuterNY);
		FBayBeachState S2 = S; S2.Args = Args2;
		const FString Fp = BaySaveFiles::ExpectedFingerprint(Args2);
		const int32 N2 = BaySaveFiles::NumSceneBuilds();
		if (Fp != BaySaveFiles::CurrentFingerprint(S2) || N2 != N1) { Why += FString::Printf(TEXT("미리 채움: 지문 '%s' (기대 '%s') · 장면 만들기 %d 번"), *Fp, *BaySaveFiles::CurrentFingerprint(S2), N2 - N1); }
		BaySaveFiles::Delete(TEXT("dn"));
		Report(TEXT("SaveDefaultNameNoScene"), Why.IsEmpty(), Why);
	}

	/** ui-02 t5 (R6): 짝 없는 .tmp (첫 저장 도중 꺼짐) 는 목록이 지움 — 쓰는 중인 것 · 짝 (.bak) 있는 것은 둠 */
	void SaveOrphanTmp()
	{
		FString Why, Err;
		IFileManager& FM = IFileManager::Get();
		FFileHelper::SaveStringToFile(TEXT("반쯤"), *P(TEXT("orph"), TEXT(".bay.tmp")));
		FFileHelper::SaveStringToFile(TEXT("쓰는 중"), *P(TEXT("busy"), TEXT(".bay.tmp")));
		BaySaveFiles::Write(TEXT("pair"), FakeHeader(TEXT("짝"), 1.0), FakeState(0.01f, 0), Err);
		FFileHelper::SaveStringToFile(TEXT("짝 있음"), *P(TEXT("pair"), TEXT(".bay.tmp")));
		BaySaveFiles::TestSetInFlight(TEXT("busy"), true);
		const TArray<FBaySaveHeader> L = BaySaveFiles::List();
		BaySaveFiles::TestSetInFlight(TEXT("busy"), false);
		if (FM.FileExists(*P(TEXT("orph"), TEXT(".bay.tmp")))) { Why += TEXT("짝 없는 .tmp 남음 "); }
		if (!FM.FileExists(*P(TEXT("busy"), TEXT(".bay.tmp")))) { Why += TEXT("쓰는 중인 .tmp 지움 "); }
		if (!FM.FileExists(*P(TEXT("pair"), TEXT(".bay.tmp")))) { Why += TEXT("짝 있는 .tmp 지움 "); }
		if (L.Num() != 1) { Why += FString::Printf(TEXT("목록 %d 개"), L.Num()); }
		BaySaveFiles::Delete(TEXT("busy")); BaySaveFiles::Delete(TEXT("pair")); BaySaveFiles::Delete(TEXT("orph"));
		Report(TEXT("SaveOrphanTmp"), Why.IsEmpty(), Why);
	}

	/** ui-02 t5 (R6): 이름 상한 64 글자 · 앞뒤 공백 뗌 · 서로게이트 짝 안 가름 */
	void BeachNameCap()
	{
		FString Why;
		const FString Long = FString::ChrN(200, TEXT('가'));
		const FString A = BayClampBeachName(TEXT("  ") + Long + TEXT("  "));
		if (A.Len() != BayMaxBeachName || A != Long.Left(BayMaxBeachName)) { Why += FString::Printf(TEXT("긴 이름 → %d 글자 "), A.Len()); }
		if (BayClampBeachName(TEXT("  모래성 ")) != TEXT("모래성")) { Why += FString::Printf(TEXT("공백 '%s' "), *BayClampBeachName(TEXT("  모래성 "))); }
		// 63 글자 + 이모지 (서로게이트 2) → 63 글자 (짝을 반만 남기지 않음)
		FString E = FString::ChrN(63, TEXT('a')); E.AppendChar((TCHAR)0xD83C); E.AppendChar((TCHAR)0xDF0A); E += TEXT("bbb");
		const FString B = BayClampBeachName(E);
		if (B.Len() > BayMaxBeachName || (B.Len() > 0 && (B[B.Len() - 1] >= 0xD800 && B[B.Len() - 1] <= 0xDBFF))) { Why += FString::Printf(TEXT("서로게이트 → %d 글자 · 끝 %04x "), B.Len(), B.Len() ? (int32)B[B.Len() - 1] : 0); }
		Report(TEXT("BeachNameCap"), Why.IsEmpty(), Why);
	}

	/** ui-02 t5: 자동 저장 설정 — 기본 켬 · 10 분, 2–60 분 자름, 단계 오르내림 */
	void AutosaveSettings()
	{
		UBayGameUserSettings* S = NewObject<UBayGameUserSettings>(GetTransientPackage());
		FString Why;
		S->SetToDefaults();
		if (!S->GetAutosave() || S->GetAutosaveMinutes() != 10) { Why += FString::Printf(TEXT("기본 %d / %d 분 "), S->GetAutosave(), S->GetAutosaveMinutes()); }
		S->SetAutosaveMinutes(1); const int32 A = S->GetAutosaveMinutes();
		S->SetAutosaveMinutes(99); const int32 B = S->GetAutosaveMinutes();
		if (A != 2 || B != 60) { Why += FString::Printf(TEXT("1 → %d · 99 → %d "), A, B); }
		struct FStep { int32 M, Dir, Want; };
		const FStep Steps[] = { { 10, 1, 15 }, { 10, -1, 5 }, { 2, -1, 2 }, { 60, 1, 60 }, { 12, 1, 15 }, { 12, -1, 10 }, { 45, 1, 60 } };
		for (const FStep& T : Steps)
		{
			const int32 Got = UBayGameUserSettings::StepAutosaveMinutes(T.M, T.Dir);
			if (Got != T.Want) { Why += FString::Printf(TEXT("[%d %+d → %d (기대 %d)] "), T.M, T.Dir, Got, T.Want); }
		}
		S->SetAutosave(false); S->SetAutosaveMinutes(25); S->SetToDefaults();
		if (!S->GetAutosave() || S->GetAutosaveMinutes() != 10) { Why += TEXT("SetToDefaults 가 안 되돌림 "); }
		if (BayAutosaveIntervalSec(0.f, 10) != 600.0 || BayAutosaveIntervalSec(5.f, 10) != 5.0) { Why += TEXT("간격 (콘솔 0 = 설정) "); }
		Report(TEXT("AutosaveSettings"), Why.IsEmpty(), Why);
	}

	/** ui-02 t5: 자동 저장 시계 — 실제 플레이 시간 · 멈춤 중 안 셈 · 누르는 중 미룸 · 저장 못 하면 기다림 · 끄면 없음 */
	void AutosaveClock()
	{
		FString Why;
		auto Expect = [&Why](const TCHAR* What, EBayAutosaveReason Got, EBayAutosaveReason Want) { if (Got != Want) { Why += FString::Printf(TEXT("[%s %d (기대 %d)] "), What, (int32)Got, (int32)Want); } };
		FBayAutosaveClock C;
		FBayAutosaveInput In; In.IntervalSec = 5.0;
		Expect(TEXT("4.9 s"), C.Tick(4.9, In), EBayAutosaveReason::None);
		Expect(TEXT("5.0 s"), C.Tick(0.1, In), EBayAutosaveReason::Interval);
		if (C.GetElapsed() != 0.0) { Why += TEXT("저장 뒤 시계 안 비움 "); }
		In.bSimRunning = false;
		Expect(TEXT("멈춤 10 s"), C.Tick(10.0, In), EBayAutosaveReason::None);
		if (C.GetElapsed() != 0.0) { Why += FString::Printf(TEXT("멈춤 중 셈 %.1f "), C.GetElapsed()); }
		In.bSimRunning = true;
		In.bToolHeld = true;
		Expect(TEXT("누른 채 6 s"), C.Tick(6.0, In), EBayAutosaveReason::None);
		Expect(TEXT("누른 채 더"), C.Tick(1.0, In), EBayAutosaveReason::None);
		In.bToolHeld = false;
		Expect(TEXT("뗌"), C.Tick(0.016, In), EBayAutosaveReason::Interval);
		In.bCanSave = false;
		Expect(TEXT("저장 못 함 6 s"), C.Tick(6.0, In), EBayAutosaveReason::None);
		In.bCanSave = true;
		Expect(TEXT("저장 됨"), C.Tick(0.016, In), EBayAutosaveReason::Interval);
		C.Tick(3.0, In); C.OnSaved();
		Expect(TEXT("수동 저장 뒤 3 s"), C.Tick(3.0, In), EBayAutosaveReason::None);
		In.bEnabled = false;
		C.RequestGuestLeft();
		Expect(TEXT("끔 10 s"), C.Tick(10.0, In), EBayAutosaveReason::None);
		In.bEnabled = true;
		Expect(TEXT("다시 켬"), C.Tick(0.016, In), EBayAutosaveReason::None);   // 끈 동안 쌓인 것 없음
		if (C.GetNumFired() != 3) { Why += FString::Printf(TEXT("저장 %d 번 (기대 3) "), C.GetNumFired()); }
		Report(TEXT("AutosaveClock"), Why.IsEmpty(), Why);
	}

	/** ui-02 t6 (R7-2): 실패한 자동 저장은 60 s 뒤 다시 (한 간격 뒤가 아님) · 손님 퇴장 저장이면 그 요청을 남김 · 성공 · 끔 · 새 해변이 비움 */
	void AutosaveRetry()
	{
		FString Why;
		auto Expect = [&Why](const TCHAR* What, EBayAutosaveReason Got, EBayAutosaveReason Want) { if (Got != Want) { Why += FString::Printf(TEXT("[%s %d (기대 %d)] "), What, (int32)Got, (int32)Want); } };
		FBayAutosaveClock C;
		FBayAutosaveInput In; In.IntervalSec = 600.0;
		Expect(TEXT("간격"), C.Tick(600.0, In), EBayAutosaveReason::Interval);
		C.OnFailed(EBayAutosaveReason::Interval);
		if (!C.IsRetryPending()) { Why += TEXT("간격 실패 뒤 다시 할 차례 없음 "); }
		Expect(TEXT("실패 뒤 59.9 s"), C.Tick(59.9, In), EBayAutosaveReason::None);
		Expect(TEXT("실패 뒤 60 s"), C.Tick(0.1, In), EBayAutosaveReason::Interval);
		if (C.IsRetryPending()) { Why += TEXT("다시 한 뒤에도 차례 남음 "); }
		Expect(TEXT("다시 한 뒤 1 s"), C.Tick(1.0, In), EBayAutosaveReason::None);
		// 손님 퇴장 저장 실패 → 요청이 남고 60 s 뒤 손님 퇴장으로 다시 (그 사이 다른 손님이 나가도 기다림)
		C.RequestGuestLeft();
		Expect(TEXT("손님 나감"), C.Tick(0.016, In), EBayAutosaveReason::GuestLeft);
		C.OnFailed(EBayAutosaveReason::GuestLeft);
		if (C.GetPendingGuestLeft() < 1) { Why += FString::Printf(TEXT("손님 퇴장 요청 안 남음 (%d) "), C.GetPendingGuestLeft()); }
		Expect(TEXT("손님 실패 뒤 30 s"), C.Tick(30.0, In), EBayAutosaveReason::None);
		C.RequestGuestLeft();
		Expect(TEXT("또 나감 (기다리는 중)"), C.Tick(29.9, In), EBayAutosaveReason::None);
		In.bToolHeld = true;
		Expect(TEXT("60 s · 누르는 중"), C.Tick(0.2, In), EBayAutosaveReason::None);
		In.bToolHeld = false;
		Expect(TEXT("뗌"), C.Tick(0.016, In), EBayAutosaveReason::GuestLeft);
		if (C.GetPendingGuestLeft() != 0 || C.IsRetryPending()) { Why += FString::Printf(TEXT("다시 한 뒤 요청 %d · 차례 %d "), C.GetPendingGuestLeft(), C.IsRetryPending()); }
		// 기다리는 동안 다른 저장 성공 → 다시 안 함
		Expect(TEXT("간격 2"), C.Tick(600.0, In), EBayAutosaveReason::Interval);
		C.OnFailed(EBayAutosaveReason::Interval);
		C.OnSaved();
		Expect(TEXT("성공 뒤 60 s"), C.Tick(60.0, In), EBayAutosaveReason::None);
		// 끔 · 새 해변은 비움
		Expect(TEXT("간격 3"), C.Tick(600.0, In), EBayAutosaveReason::Interval);
		C.OnFailed(EBayAutosaveReason::GuestLeft);
		C.Reset();
		if (C.IsRetryPending() || C.GetPendingGuestLeft() != 0) { Why += TEXT("Reset 이 안 비움 "); }
		Expect(TEXT("Reset 뒤 60 s"), C.Tick(60.0, In), EBayAutosaveReason::None);
		if (C.GetNumFired() != 6) { Why += FString::Printf(TEXT("저장 %d 번 (기대 6) "), C.GetNumFired()); }
		Report(TEXT("AutosaveRetry"), Why.IsEmpty(), Why);
	}

	/** ui-02 t6 (ui-01a 이월 M6): UI 서브시스템은 시뮬 소스를 약하게 든다 — 소스 UObject 가 버려지면 GetSimSource 가 null (저장 콜백 · 맵 바뀜 뒤 끊긴 포인터 없음) */
	void SimSourceWeak()
	{
		FString Why;
		UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
		UBayUISubsystem* UI = NewObject<UBayUISubsystem>(GI);
		UWorld* W = UWorld::CreateWorld(EWorldType::None, false);
		USandWavesSubsystem* SW = NewObject<USandWavesSubsystem>(W);
		UI->SetSimSource(SW);
		if (UI->GetSimSource() != SW) { Why += TEXT("등록한 소스가 안 나옴 "); }
		SW->MarkAsGarbage();
		if (UI->GetSimSource() != nullptr) { Why += TEXT("버린 소스가 그대로 나옴 (날 포인터) "); }
		UI->SetSimSource(nullptr);
		W->DestroyWorld(false);
		Report(TEXT("SimSourceWeak"), Why.IsEmpty(), Why);
	}

	void SaveFiles()
	{
		TestDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UITestSaves"), FGuid::NewGuid().ToString()));
		BaySaveFiles::SetDirOverride(TestDir);
		if (BaySaveFiles::HasAny()) { Report(TEXT("SaveFileRoundTrip"), false, TEXT("시험 폴더가 비어 있지 않음")); }
		SaveFileRoundTrip();
		SaveFileTruncated();
		SaveFileFallbackBak();
		SaveFingerprintMismatch();
		SaveWriteAtomic();
		SaveDefaultNameNoScene();   // ui-02 t5 (R6)
		SaveOrphanTmp();
		BaySaveFiles::SetTestFail(BaySaveFiles::ETestFail::None);
		BaySaveFiles::SetDirOverride(FString());
		IFileManager::Get().DeleteDirectory(*TestDir, false, true);   // 시험 폴더만
	}
}

int32 RunBayUITest(const FString& Params)
{
	BayUITest::NFail = 0;
	BayUITest::ToolTable();
	BayUITest::CycleWraps();
	BayUITest::ToSim();
	BayUITest::UnavailableNoStamp();
	BayUITest::StrengthMul();
	BayUITest::ShouldShowUI();
	BayUITest::KeyMap();
	BayUITest::TextScaleMinPx();
	BayUITest::GlyphTable();
	BayUITest::WheelSlots();
	BayUITest::TextScaleSettings();
	BayUITest::RemapNames();
	BayUITest::SessionDecides();
	BayUITest::BeachArgsNormalize();   // ui-02 t4
	BayUITest::SaveFiles();
	BayUITest::BeachNameCap();   // ui-02 t5 (R6)
	BayUITest::AutosaveSettings();   // ui-02 t5
	BayUITest::AutosaveClock();
	BayUITest::AutosaveRetry();   // ui-02 t6
	BayUITest::SimSourceWeak();
	if (FParse::Param(*Params, TEXT("uitestfail"))) { BayUITest::Report(TEXT("ForcedFail"), false, TEXT("-uitestfail (종료 코드 시험)")); }
	UE_LOG(LogBayUITest, Display, TEXT("UITEST 끝: 실패 %d"), BayUITest::NFail);
	return BayUITest::NFail > 0 ? 1 : 0;
}
