#include "SandUndoController.h"
#include "SandWavesLog.h"

#include "RHI.h"
#include "SandGridGpu.h"
#include "../Net/SandNetSession.h"

#define LOCTEXT_NAMESPACE "Bay"

FBayUndoGate FSandUndoController::Gate() const
{
	FBayUndoGate G;
	G.bReady = Ring.MaxDepth() > 0;
	G.bParticles = Host && Host->IsParticleMode();
	G.Net = Host ? Host->GetNetSession() : nullptr;
	return G;
}

void FSandUndoController::Init(FSandGridGpu& InGrid, FSandGridGpu* InGridOuter, FSandNetSession* InNet)
{
	check(Host);
	Grid = &InGrid; GridOuter = InGridOuter; Net = InNet;
	constexpr int32 Want = 11;   // 되돌리기 10 단계 + 되돌릴 때 지금 상태를 담을 칸 하나 (UI/BayUndo.h)
	const FSandGridSnapshotInfo Ii = Grid->SnapshotInfo(), Io = GridOuter ? GridOuter->SnapshotInfo() : FSandGridSnapshotInfo();
	int32 N = Grid->AllocSnapshotSlots(Want);
	if (GridOuter)
	{
		const int32 No = GridOuter->AllocSnapshotSlots(N);   // 두 격자 같은 칸 수
		if (No < N) { N = Grid->AllocSnapshotSlots(No); }
	}
	Ring.Init(N);
	if (Ring.NumSlots() == 0 && N > 0) { Grid->FreeSnapshotSlots(); if (GridOuter) { GridOuter->FreeSnapshotSlots(); } }
	FTextureMemoryStats Ms; RHIGetTextureMemoryStats(Ms);
	const double Mb = 1.0 / 1048576.0;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 되돌리기 고리: 슬롯 %d (되돌리기 %d 단계) · 한 칸 안쪽 %.1f MB + 바깥 %.1f MB → VRAM %.1f MB · 전용 VRAM %.0f MB"),
		Ring.NumSlots(), Ring.MaxDepth(), Ii.Bytes * Mb, Io.Bytes * Mb, Ring.NumSlots() * (Ii.Bytes + Io.Bytes) * Mb, Ms.DedicatedVideoMemory * Mb);
	if (Net) { ClientJoinedHandle = BayClearUndoOnJoin(*Net, Ring, [this]() { Host->PostUndoNote(LOCTEXT("UndoClearedGuest", "손님이 들어와 되돌리기 기록을 비움")); }); }   // 설계 §3.2 (Shutdown 에서 해제)
}

void FSandUndoController::Shutdown()
{
	if (Net) { Net->OnClientJoined.Remove(ClientJoinedHandle); Net = nullptr; }
	if (Ring.NumSlots() > 0) { Grid->FreeSnapshotSlots(); if (GridOuter) { GridOuter->FreeSnapshotSlots(); } Ring.Init(0); }   // 되돌리기 VRAM
	Grid = nullptr; GridOuter = nullptr;
}

bool FSandUndoController::CanUndo(FText& WhyNot) const
{
	if (!BayUndoAllowed(Gate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (Ring.UndoDepth() == 0) { WhyNot = LOCTEXT("UndoEmpty", "되돌릴 것 없음"); return false; }
	return true;
}

bool FSandUndoController::CanRedo(FText& WhyNot) const
{
	if (!BayUndoAllowed(Gate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (Ring.RedoDepth() == 0) { WhyNot = LOCTEXT("RedoEmpty", "다시 할 것 없음"); return false; }
	return true;
}

void FSandUndoController::StrokeEdge(bool bHeld, bool bWillStamp)
{
	bToolHeld = bHeld;
	if (!bHeld) { bStrokeCaptured = false; return; }
	if (bStrokeCaptured || !bWillStamp) { return; }   // 누른 동안 한 번 — 땅을 겨누지 않고 눌렀으면 처음 땅에 닿는 프레임에
	bStrokeCaptured = true;
	FText Why;
	if (!BayUndoAllowed(Gate(), Why)) { return; }
	const int32 Slot = Ring.PeekPush();
	if (Slot >= 0 && CaptureSlot(Slot)) { Ring.CommitPush(Slot); return; }
	// 최종 리뷰 M2: 뜨지 못한 획은 조용히 빠지지 않게 (누른 동안 다시 뜨면 획 중간 상태라 이 획은 되돌리기 없음)
	UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 누르기 시작에 칸 %d 를 뜨지 못함 — 이 동작은 되돌릴 수 없음"), Slot);
	Host->PostUndoNote(LOCTEXT("UndoStrokeCaptureFail", "이 동작은 되돌릴 수 없음"));
}

bool FSandUndoController::CaptureSlot(int32 Slot)
{
	if (!Host->CanCaptureUndoCpu() || !Ring.Cpu.IsValidIndex(Slot)) { return false; }
	if (!Grid->CaptureSlot(Slot)) { return false; }   // 스탬프는 안쪽에만 쌓인다 — 안쪽이 받으면 바깥도 받음
	if (GridOuter && !GridOuter->CaptureSlot(Slot))
	{
		// 안쪽만 덮인 칸 (꽉 찬 고리면 가장 오래된 칸이었을 수 있음) — 짝이 깨진 기록을 남기지 않는다
		UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 바깥 격자 뜨기 거부 — 고리 비움"));
		Ring.Clear();
		return false;
	}
	Host->CaptureUndoCpu(Ring.Cpu[Slot]);
	return true;
}

void FSandUndoController::RestoreSlot(int32 Slot)
{
	if (GridOuter) { GridOuter->RestoreSlot(Slot); }
	Grid->RestoreSlot(Slot);   // 격자 CPU 상태 (SeaLevel · FricX · …) 도 그 칸 값
	Host->RestoreUndoCpu(Ring.Cpu[Slot]);
}

void FSandUndoController::Tick(float SimTime)
{
	if (Queue.IsEmpty()) { return; }
	const TArray<bool> Q = MoveTemp(Queue);
	Queue.Reset();
	for (const bool bUndo : Q)
	{
		FText Why;
		if (!(bUndo ? CanUndo(Why) : CanRedo(Why)))
		{
			Host->PostUndoNote(FText::Format(bUndo ? LOCTEXT("UndoNo", "되돌리기 안 됨 — {0}") : LOCTEXT("RedoNo", "다시하기 안 됨 — {0}"), Why));
			continue;
		}
		int32 Cap = -1, Res = -1;
		if (!(bUndo ? Ring.PeekUndo(Cap, Res) : Ring.PeekRedo(Cap, Res))) { continue; }
		if (!CaptureSlot(Cap))   // 지금 상태 (다시하기 · 되돌리기 쪽으로) — 담지 못하면 복원도 안 함
		{
			Host->PostUndoNote(LOCTEXT("UndoCaptureFail", "지금 상태를 담지 못해 되돌리기 안 됨"));
			continue;
		}
		RestoreSlot(Res);
		if (bUndo) { Ring.CommitUndo(Cap); } else { Ring.CommitRedo(Cap); }
		Host->PostUndoNote(FText::Format(bUndo ? LOCTEXT("UndoDone", "되돌림 {0}/{1}") : LOCTEXT("RedoDone", "다시함 {0}/{1}"), FText::AsNumber(Ring.UndoDepth()), FText::AsNumber(Ring.MaxDepth())));
		UE_LOG(LogSandWaves, Display, TEXT("ui-02 %s: 칸 %d 복원 (지금 → 칸 %d) · 되돌리기 %d · 다시하기 %d · 시뮬 %.3f s"), bUndo ? TEXT("되돌리기") : TEXT("다시하기"), Res, Cap, Ring.UndoDepth(), Ring.RedoDepth(), SimTime);
	}
}

#undef LOCTEXT_NAMESPACE
