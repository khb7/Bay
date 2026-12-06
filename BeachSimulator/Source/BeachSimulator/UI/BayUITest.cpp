// ui-01a 시험 — 커맨드릿 `-run=SpikeSweep -uitest`. 항목마다 `UITEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1

#include "BayToolModel.h"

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
	UE_LOG(LogBayUITest, Display, TEXT("UITEST 끝: 실패 %d"), BayUITest::NFail);
	return BayUITest::NFail > 0 ? 1 : 0;
}
