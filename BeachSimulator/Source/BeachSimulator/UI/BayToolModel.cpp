// ui-01a t1 — 도구 6 칸 모델 (BayToolModel.h)

#include "BayToolModel.h"
#include "Internationalization/Text.h"
#include "Misc/Parse.h"

#define LOCTEXT_NAMESPACE "Bay"

const FBayToolSlot& BayToolSlot(EBayTool T)
{
	// 설계 §5.2 표. 지금 쓸 수 있는 것 = 삽 주 · 보조, 물 주
	static const FBayToolSlot Table[(int32)EBayTool::Count] = {
		{ LOCTEXT("ToolShovel", "삽"),     { LOCTEXT("ShovelPri", "파기"),       LOCTEXT("ShovelSec", "쌓기") }, { true, true } },
		{ LOCTEXT("ToolForm", "형틀"),     { LOCTEXT("FormPri", "놓고 채우기"),   LOCTEXT("FormSec", "빼기") },   { false, false } },
		{ LOCTEXT("ToolHand", "손"),       { LOCTEXT("HandPri", "다지기"),       LOCTEXT("HandSec", "터널") },   { false, false } },
		{ LOCTEXT("ToolCarver", "조각칼"), { LOCTEXT("CarverPri", "깎기"),       LOCTEXT("CarverSec", "절단") }, { false, false } },
		{ LOCTEXT("ToolWater", "물"),      { LOCTEXT("WaterPri", "붓기"),        LOCTEXT("WaterSec", "분무") },  { true, false } },
		{ LOCTEXT("ToolFinish", "마감"),   { LOCTEXT("FinishPri", "불기"),       LOCTEXT("FinishSec", "고정") }, { false, false } },
	};
	return Table[FMath::Clamp((int32)T, 0, (int32)EBayTool::Count - 1)];
}

void FBayToolState::Select(EBayTool T)
{
	if ((uint8)T < (uint8)EBayTool::Count) { Current = T; }
}

void FBayToolState::Cycle(int32 Dir)
{
	const int32 N = (int32)EBayTool::Count;
	Current = (EBayTool)((((int32)Current + Dir) % N + N) % N);
}

bool BayToolToSim(EBayTool T, EBayAction A, ESandTool& Out)
{
	if ((uint8)T >= (uint8)EBayTool::Count) { return false; }
	if (!BayToolSlot(T).bAvailable[(int32)A]) { return false; }
	if (T == EBayTool::Shovel) { Out = (A == EBayAction::Primary) ? ESandTool::Dig : ESandTool::Pile; return true; }
	if (T == EBayTool::Water && A == EBayAction::Primary) { Out = ESandTool::Pour; return true; }
	return false;
}

float BayStrengthMul(bool bAnalog, float Depth, bool bBoost)
{
	if (bAnalog) { return 1.f + 2.f * FMath::Clamp((Depth - 0.5f) / 0.5f, 0.f, 1.f); }
	return bBoost ? 3.f : 1.f;
}

bool BayShouldShowUI(bool bCommandlet, const TCHAR* Cmd)
{
	if (bCommandlet) { return false; }
	const TCHAR* C = Cmd ? Cmd : TEXT("");
	if (FParse::Param(C, TEXT("noui"))) { return false; }
	// -sandwavesshot=경로 는 FParse::Param 이 못 잡는다 (뒤가 = 이므로) → 부분 문자열. -sandplay 는 -sandplayshot 도 덮는다
	if (FCString::Stristr(C, TEXT("-sandwavesshot")) || FCString::Stristr(C, TEXT("-sandplay"))) { return false; }
	// 규칙: 월드 서브시스템이 명령줄 플래그로 켜지는 개발 경로는 UI 없음 (새 플래그 서브시스템이 생기면 여기에 더한다).
	// -sandsurfacetest 는 -sandsim 과 함께 화면 시험 스크린샷을 찍는다 — 타이틀이 덮이면 안 됨
	if (FCString::Stristr(C, TEXT("-sandsurfacetest"))) { return false; }
	return true;
}

#undef LOCTEXT_NAMESPACE
