// T6 도구 (m3-plan) — 입력 → 스탬프. 좌 파기 · 우 쌓기 · F 물붓기 (ui-01a: ABayPlayerController 면 입력 묶음 — 도구 1–6, 물 = 5 + 좌).
//   파기 = 삽질 (날 모양 한 덩어리, 누르고 있으면 주기마다), 쌓기 · 물 = 연속 브러시. 손 재고 = 벌크 부피 m³ (판 만큼 쌓을 수 있음).
//   mp-01: 스탬프는 손 재고로 부피를 정하고 (ResolveStamp, 만든 사람만) 격자에 넣는다 (ApplyResolved, 어디서나 — 넷 명령도).
//   격자 바깥 일 (되돌리기 뜨기 · 넷 · 입자 쌓기 · 디버그 글자) 은 ISandToolHost 로 묻는다.
#pragma once

#include "CoreMinimal.h"

class APlayerController;
class FSandGridGpu;
class UWorld;
struct FSandToolStamp;
struct FSandResolvedStamp;

/** 손 재고 · 도구 누계 (저장 · 되돌리기가 이 값을 뜨고 되돌린다) */
struct FSandToolLedger
{
	float HandM3 = 0.f;          // 손에 든 모래 (m³)
	float HandCapM3 = 0.05f;     // 손 용량 (-handcap=)
	float ToolWaterM3 = 0.f;     // 부은 물 누계
	double DugM3 = 0.0, PiledM3 = 0.0;   // 파낸 · 쌓은 누계 (T6 줄)

	float HandFill01() const { return HandCapM3 > 0.f ? FMath::Clamp(HandM3 / HandCapM3, 0.f, 1.f) : 0.f; }
};

/** 도구가 바깥에 바라는 것 (USandWavesSubsystem 이 구현) */
class ISandToolHost
{
public:
	virtual ~ISandToolHost() = default;
	/** 이 프레임 스탬프를 넣기 전: 누르기 시작이면 되돌리기 칸 뜨기 → 지난 Tick 뒤 온 넷 명령 넣기. bHeld = 도구를 누름, bWillStamp = 땅을 겨눔 */
	virtual void BeforeToolStamps(bool bHeld, bool bWillStamp) = 0;
	/** 쌓기를 입자로 하나 (세기 단위가 다름: 입자 수 vs 격자 부피) */
	virtual bool PilesAsParticles() const = 0;
	/** 입자 쌓기 — 입자 모래가 맡았으면 true (손 재고 · 누계는 L 에서). 아니면 false → 격자 쌓기 */
	virtual bool TryPileParticles(const FSandToolStamp& T, FSandToolLedger& L) = 0;
	/** 넷 세션인가 — 그러면 스탬프는 격자로만 (입자 쌓기 없음) 정하고 넣은 뒤 SubmitStamp 로 중계 */
	virtual bool IsNetworked() const = 0;
	virtual void SubmitStamp(const FSandResolvedStamp& R) = 0;
	virtual bool ShowDevHud() const = 0;
};

/** 격자 모양 (도구가 커서 · 날 크기 · 시험 위치에 쓰는 값) */
struct FSandToolGrid
{
	FSandGridGpu* Grid = nullptr;
	const TArray<float>* BCorner = nullptr;   // 처음 바닥 꼭짓점 (m) — 커서 광선 교차
	int32 NX = 0, NY = 0;
	float Dx = 0.05f, Dy = 0.05f;
	FVector GridBase = FVector::ZeroVector;   // 격자 원점 (월드 cm)
	float TestX = 0.f;                        // -wavetooltest 위치 (물가 x, m)
};

class FSandToolController
{
public:
	/** 명령줄 (-handcap= · -wavetooltest) */
	void Configure(const TCHAR* Cmd);
	void BindGrid(const FSandToolGrid& G) { Geo = G; }

	/** 한 프레임 (시뮬이 도는 프레임만). Mul = Shift 세기 (입력 묶음이면 묶음 값이 이김), bAutoRun = 자동 스크린샷 실행 (마우스를 안 봄) */
	void Update(APlayerController* PC, UWorld* World, float SimTime, float Mul, bool bAutoRun, ISandToolHost& Host);
	/** 손 재고로 부피를 정함 (Ledger.HandM3 바뀜). 적용할 게 없으면 false */
	bool ResolveStamp(const FSandToolStamp& T, FSandResolvedStamp& Out);
	/** 정해진 부피를 격자에 + 누계 (넷 명령도 이 길) */
	void ApplyResolved(const FSandResolvedStamp& S);
	/** 누르던 도구 잊기 (상태를 바꿔 끼운 뒤) */
	void ResetStroke() { LastTool = -1; ScoopWait = 0.f; }

	FSandToolLedger Ledger;
	float BrushR = 0.2f;   // m (휠 · 십자)

private:
	bool PickBed(const FVector& O, const FVector& Dir, FVector2f& OutXY, float& OutZ) const;
	void Scoop(const FVector2f& XY, const FVector2f& Dir);
	void Stamp(const FSandToolStamp& T, ISandToolHost& Host);
	void DrawCursor(UWorld* World, const FVector2f& XY, float Z, int32 Tool) const;
	float ShovelHalfW() const { return FMath::Max(0.5f * BrushR, FMath::Max(Geo.Dx, Geo.Dy)); }   // 날 폭 최소 두 칸 (격자가 그릴 수 있게)

	FSandToolGrid Geo;
	bool bToolTest = false;
	FVector2f LastToolXY = FVector2f::ZeroVector;
	int32 LastTool = -1;
	float ScoopWait = 0.f;          // 다음 삽질까지 남은 시간 (s)
	FVector2f ShovelDir = FVector2f(1.f, 0.f);
};
