// ui-01a 시험 — 커맨드릿 `-run=SpikeSweep -uitest`. 항목마다 `UITEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1

#include "BayToolModel.h"
#include "BayToolWheel.h"
#include "BayInput.h"
#include "BayStyle.h"
#include "InputAction.h"
#include "InputMappingContext.h"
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
	UE_LOG(LogBayUITest, Display, TEXT("UITEST 끝: 실패 %d"), BayUITest::NFail);
	return BayUITest::NFail > 0 ? 1 : 0;
}
