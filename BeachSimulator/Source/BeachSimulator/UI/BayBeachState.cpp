#include "BayBeachState.h"

#include "../Play/EnvironmentClock.h"

FArchive& operator<<(FArchive& Ar, FBayBeachState& S)
{
	Ar << S.Version;
	if (Ar.IsLoading() && S.Version != FBayBeachState::CurrentVersion) { Ar.SetError(); return Ar; }   // 다른 판은 읽지 않는다 (필드가 다를 수 있음)
	Ar << S.Args << S.NX << S.NY << S.OuterNX << S.OuterNY;
	Ar << S.EnvSimTime << S.EnvRealTime;
	Ar << S.HandM3 << S.BrushR << S.ToolWaterM3 << S.DugM3 << S.PiledM3;
	Ar << S.CamPos << S.Yaw << S.Pitch;
	Ar << S.SwashLastDry << S.Inner << S.Outer;
	return Ar;
}

bool BayRequestBeachState(FBayStateRequest& R, const FString& Args, FSandGridGpu& Inner, FSandGridGpu* Outer, const FEnvClock& Clock)
{
	if (R.IsActive()) { return false; }
	// 둘 다 받을 수 있을 때만 — 한쪽만 걸리면 두 묶음의 시각이 어긋난다
	if (!Inner.CanRequestState() || (Outer && !Outer->CanRequestState())) { return false; }
	R = FBayStateRequest();
	R.State = MakeShared<FBayBeachState>();
	FBayBeachState& S = *R.State;
	S.Args = Args;
	S.NX = Inner.GetNX(); S.NY = Inner.GetNY();
	S.OuterNX = Outer ? Outer->GetNX() : 0; S.OuterNY = Outer ? Outer->GetNY() : 0;
	Clock.GetTimes(S.EnvSimTime, S.EnvRealTime);   // 격자 CPU 상태 (RequestState 안) 와 같은 순간
	R.bOutDone = Outer == nullptr;
	// 위 검사 뒤라 거부될 수 없다 — 그래도 거부되면 걸린 쪽이 끝날 때까지 Poll 이 Pending, 끝나면 Failed
	if (Outer && !ensure(Outer->RequestState())) { R.bOutDone = true; R.bFailed = true; }
	if (!ensure(Inner.RequestState())) { R.bInDone = true; R.bFailed = true; }
	return true;
}

ESandStatePoll BayPollBeachState(FBayStateRequest& R, FSandGridGpu& Inner, FSandGridGpu* Outer)
{
	if (!R.IsActive()) { return ESandStatePoll::Failed; }
	auto One = [&R](FSandGridGpu& G, TArray<uint8>& Out, bool& bDone)
	{
		if (bDone) { return; }
		const ESandStatePoll P = G.PollState(Out);
		if (P == ESandStatePoll::Pending) { return; }
		bDone = true;
		R.bFailed |= P == ESandStatePoll::Failed;
	};
	if (Outer) { One(*Outer, R.State->Outer, R.bOutDone); }
	One(Inner, R.State->Inner, R.bInDone);
	if (!R.bInDone || !R.bOutDone) { return ESandStatePoll::Pending; }
	return R.bFailed ? ESandStatePoll::Failed : ESandStatePoll::Ready;
}

bool BayApplyBeachState(const FBayBeachState& S, const FString& Args, FSandGridGpu& Inner, FSandGridGpu* Outer, FEnvClock& Clock, FString& OutErr)
{
	// 검사를 다 하고 나서 올린다 — 반만 적용된 해변은 없다
	if (S.Version != FBayBeachState::CurrentVersion) { OutErr = FString::Printf(TEXT("해변 상태 판 %u (이 빌드 %u)"), S.Version, FBayBeachState::CurrentVersion); return false; }
	if (S.Args != Args) { OutErr = FString::Printf(TEXT("실행 인자 다름 (저장 '%s' · 지금 '%s')"), *S.Args, *Args); return false; }
	if (S.NX != Inner.GetNX() || S.NY != Inner.GetNY()) { OutErr = FString::Printf(TEXT("안쪽 격자 크기 다름 (저장 %d×%d · 지금 %d×%d)"), S.NX, S.NY, Inner.GetNX(), Inner.GetNY()); return false; }
	const int32 ONX = Outer ? Outer->GetNX() : 0, ONY = Outer ? Outer->GetNY() : 0;
	if (S.OuterNX != ONX || S.OuterNY != ONY) { OutErr = FString::Printf(TEXT("바깥 격자 크기 다름 (저장 %d×%d · 지금 %d×%d)"), S.OuterNX, S.OuterNY, ONX, ONY); return false; }
	FString E;
	if (!Inner.CheckState(S.Inner, E)) { OutErr = TEXT("안쪽 격자: ") + E; return false; }
	if (Outer && !Outer->CheckState(S.Outer, E)) { OutErr = TEXT("바깥 격자: ") + E; return false; }
	if (Outer && !Outer->UploadState(S.Outer, E)) { OutErr = TEXT("바깥 격자: ") + E; return false; }   // 검사 통과 뒤 — 안 일어남
	if (!Inner.UploadState(S.Inner, E)) { OutErr = TEXT("안쪽 격자: ") + E; return false; }
	// 시계 → 조석. 묶음의 SeaLevel 도 그 순간 SetTide 값이라 같은 값 (같은 시계 · 같은 TideBase)
	BaySetBeachClock(Clock, S.EnvSimTime, S.EnvRealTime, Inner, Outer);
	return true;
}

void BaySetBeachClock(FEnvClock& Clock, double EnvSimTime, double EnvRealTime, FSandGridGpu& Inner, FSandGridGpu* Outer)
{
	Clock.SetTimes(EnvSimTime, EnvRealTime);
	const float Tide = (float)Clock.TideOffset();
	if (Outer) { Outer->SetTide(Tide); }
	Inner.SetTide(Tide);
}
