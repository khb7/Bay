#include "BayUndo.h"
#include "../Net/SandNetSession.h"

#define LOCTEXT_NAMESPACE "Bay"

void FBayUndoRing::Init(int32 NumSlots)
{
	Cpu.Reset();
	Cpu.SetNum(NumSlots >= 2 ? NumSlots : 0);
	Clear();
}

void FBayUndoRing::Clear()
{
	Undo.Reset();
	Redo.Reset();
}

int32 FBayUndoRing::FreeSlot() const
{
	for (int32 s = 0; s < NumSlots(); ++s)
	{
		if (!Undo.Contains(s) && !Redo.Contains(s)) { return s; }
	}
	return -1;
}

int32 FBayUndoRing::PeekPush() const
{
	if (MaxDepth() <= 0) { return -1; }
	if (Undo.Num() >= MaxDepth()) { return Undo[0]; }   // 꽉 참 — 가장 오래된 칸을 덮는다 (다시하기 칸은 Undo + Redo ≤ M − 1 이라 이때 비어 있음)
	if (Redo.Num() > 0) { return Redo[0]; }             // 새 도구 사용이 다시하기를 비우므로 그 칸을 쓴다
	return FreeSlot();
}

void FBayUndoRing::CommitPush(int32 Slot)
{
	Redo.Reset();
	Undo.Remove(Slot);
	Undo.Add(Slot);
}

bool FBayUndoRing::PeekUndo(int32& OutCap, int32& OutRes) const
{
	if (Undo.Num() == 0) { return false; }
	OutRes = Undo.Last();
	OutCap = FreeSlot();
	return OutCap >= 0;
}

void FBayUndoRing::CommitUndo(int32 Cap)
{
	Undo.Pop();
	Redo.Add(Cap);
}

bool FBayUndoRing::PeekRedo(int32& OutCap, int32& OutRes) const
{
	if (Redo.Num() == 0) { return false; }
	OutRes = Redo.Last();
	OutCap = FreeSlot();
	return OutCap >= 0;
}

void FBayUndoRing::CommitRedo(int32 Cap)
{
	Redo.Pop();
	Undo.Add(Cap);
}

bool BayNetAllowsApply(const FSandNetSession* Net, FText& WhyNot)
{
	if (!Net) { return true; }
	if (Net->Mode() == ESandNetMode::Client) { WhyNot = LOCTEXT("NetApplyClient", "손님은 되돌리기 · 불러오기 안 됨"); return false; }
	if (Net->Mode() == ESandNetMode::Host && Net->NumClients() > 0) { WhyNot = LOCTEXT("NetApplyGuests", "손님이 있는 동안은 되돌리기 · 불러오기 안 됨"); return false; }
	return true;
}

bool BayUndoAllowed(const FBayUndoGate& G, FText& WhyNot)
{
	if (G.bParticles) { WhyNot = LOCTEXT("UndoParticles", "입자 모드는 되돌리기 안 됨"); return false; }
	if (!BayNetAllowsApply(G.Net, WhyNot)) { return false; }
	if (!G.bReady) { WhyNot = LOCTEXT("UndoNotReady", "되돌리기 꺼짐 (UI 없는 실행 · VRAM 부족)"); return false; }
	return true;
}

FDelegateHandle BayClearUndoOnJoin(FSandNetSession& Net, FBayUndoRing& Ring, TFunction<void()> OnCleared)
{
	return Net.OnClientJoined.AddLambda([&Ring, OnCleared = MoveTemp(OnCleared)]()
	{
		if (Ring.UndoDepth() + Ring.RedoDepth() == 0) { return; }
		Ring.Clear();
		if (OnCleared) { OnCleared(); }
	});
}

#undef LOCTEXT_NAMESPACE
