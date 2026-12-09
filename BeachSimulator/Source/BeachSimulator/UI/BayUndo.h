// ui-02 t3 — 되돌리기 고리 (설계 §3.2 · ui-02-impl Task 3). GPU 슬롯 (FSandGridGpu CaptureSlot / RestoreSlot) 번호만 다루는 장부 + 켜짐 판정.
//   격자 호출은 SandWaves 가 한다 (이 파일은 월드 · GPU 없이 -nettest 가 시험한다).
//   고리 = 슬롯 M 칸. 되돌리기 칸 (Undo, 오래된 것 먼저) + 다시하기 칸 (Redo) ≤ M − 1 — 되돌리기 · 다시하기 때 지금 상태를 담을 빈 칸이 늘 하나 있다.
//   그래서 되돌리기 깊이 = M − 1 (M = 11 이면 10 단계).
#pragma once

#include "CoreMinimal.h"

class FSandNetSession;

/** 슬롯마다 CPU 쪽 (격자 CPU 상태는 FSandGridGpu 슬롯 안). 카메라 · 브러시 크기는 안 되돌린다 (보는 자리 · 손 설정은 세계가 아님) */
struct FBayUndoCpu
{
	double EnvSimTime = 0.0, EnvRealTime = 0.0;   // FEnvClock (조석 수위는 이 시각에서 SetTide)
	float HandM3 = 0.f, ToolWaterM3 = 0.f;
	double DugM3 = 0.0, PiledM3 = 0.0;
	TArray<float> SwashLastDry;
};

class FBayUndoRing
{
public:
	/** 슬롯 M 칸 (M < 2 면 꺼짐). 비운다 */
	void Init(int32 NumSlots);
	void Clear();
	int32 NumSlots() const { return Cpu.Num(); }
	int32 MaxDepth() const { return FMath::Max(0, NumSlots() - 1); }
	int32 UndoDepth() const { return Undo.Num(); }
	int32 RedoDepth() const { return Redo.Num(); }

	/** 새 도구 사용: 뜰 슬롯 (빈 칸, 꽉 찼으면 가장 오래된 되돌리기 칸). 꺼짐이면 −1. 바꾸지 않음 — 뜨기가 성공하면 CommitPush */
	int32 PeekPush() const;
	/** 다시하기 칸 비움 · Slot 을 되돌리기 맨 위로 (가장 오래된 칸이었으면 빠짐) */
	void CommitPush(int32 Slot);
	/** 되돌리기: Cap = 지금 상태를 담을 빈 칸 (다시하기용) · Res = 복원할 칸. 없으면 false. 바꾸지 않음 */
	bool PeekUndo(int32& OutCap, int32& OutRes) const;
	void CommitUndo(int32 Cap);
	/** 다시하기: Cap = 지금 상태를 담을 빈 칸 (되돌리기용) · Res = 복원할 칸 */
	bool PeekRedo(int32& OutCap, int32& OutRes) const;
	void CommitRedo(int32 Cap);

	TArray<FBayUndoCpu> Cpu;   // 슬롯 번호와 같은 인덱스

private:
	int32 FreeSlot() const;   // 어느 칸에도 안 쓰인 칸 (없으면 −1)
	TArray<int32> Undo, Redo;  // Undo: 오래된 것 먼저 · Redo: 맨 끝이 다음 다시하기
};

/** 되돌리기 켜짐 판정 (고리 비었음 · 누르는 중 제외). 이유는 HUD 힌트 */
struct FBayUndoGate
{
	bool bReady = false;                  // UI 가 뜨는 실행 · 고리 잡힘
	bool bParticles = false;              // -wavesand 입자 모드
	const FSandNetSession* Net = nullptr; // 없음 = 혼자
};
bool BayUndoAllowed(const FBayUndoGate& G, FText& WhyNot);
/** 해변 상태 적용 (불러오기 · 되돌리기 복원) 이 멀티에서 되나 — 손님이면 안 됨, 방장은 손님이 1 명 이상이면 안 됨 (손님 화면이 뛰면 안 됨, 설계 §3.2) */
bool BayNetAllowsApply(const FSandNetSession* Net, FText& WhyNot);
/** 설계 §3.2: 손님이 들어오는 순간 고리를 비운다 (그 전 시점으로 돌아가면 손님 세계와 어긋남). 비울 게 있었으면 OnCleared. 해제는 Net.OnClientJoined.Remove */
FDelegateHandle BayClearUndoOnJoin(FSandNetSession& Net, FBayUndoRing& Ring, TFunction<void()> OnCleared);
