// ui-01a t1 — 도구 6 칸 모델 (설계 §5.2). "도구 = 주 · 보조 2 동작" 고정 슬롯.
#pragma once

#include "CoreMinimal.h"
#include "../Spike/SandSpike.h"   // ESandTool

enum class EBayTool : uint8 { Shovel, Form, Hand, Carver, Water, Finish, Count };
enum class EBayAction : uint8 { Primary, Secondary };

struct FBayToolSlot
{
	FText Name;
	FText ActionName[2];
	bool bAvailable[2] = { false, false };
};

/** 표: 설계 §5.2 그대로. 지금 쓸 수 있는 것 = 삽 주 · 보조, 물 주 */
const FBayToolSlot& BayToolSlot(EBayTool T);

struct FBayToolState
{
	EBayTool Current = EBayTool::Shovel;
	void Select(EBayTool T);
	/** ±1, 6 칸 감김 (비활성 도구도 고를 수 있음) */
	void Cycle(int32 Dir);
};

/** 지금 시뮬 도구로 옮김. 비활성이면 false. 삽 주 → Dig · 삽 보조 → Pile · 물 주 → Pour */
bool BayToolToSim(EBayTool T, EBayAction A, ESandTool& Out);

/** 세기 배율 — 디지털 1 (Boost 3). 아날로그 트리거 깊이 d: 1 + 2·clamp((d − 0.5)/0.5, 0, 1) */
float BayStrengthMul(bool bAnalog, float Depth, bool bBoost);

/** UI 를 띄울지: 커맨드릿 아님 그리고 -noui 없음 그리고 -sandwavesshot · -sandplay (-sandplayshot 포함) 없음 */
bool BayShouldShowUI(bool bCommandlet, const TCHAR* Cmd);
