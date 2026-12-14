#include "SandStateController.h"
#include "SandWavesLog.h"

#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "SandGridGpu.h"
#include "EnvironmentClock.h"
#include "../UI/BaySession.h"
#include "../UI/BaySaveFiles.h"
#include "../UI/BayUndo.h"

#define LOCTEXT_NAMESPACE "Bay"

void FSandStateController::Init(UWorld* InWorld, FSandGridGpu& InInner, FSandGridGpu* InOuter, const FSandNetSession* InNet, const FString& Args)
{
	World = InWorld; Inner = &InInner; Outer = InOuter; Net = InNet; BeachArgs = Args;
}

void FSandStateController::Shutdown()
{
	FailAll();   // ui-02 t6 (R7-1): 맵이 바뀌어 이 시뮬이 사라짐
	Inner = nullptr; Outer = nullptr; Net = nullptr;
}

void FSandStateController::BeginCapture(TFunction<void(TSharedPtr<FBayBeachState>)> Done)
{
	FText Why;
	if (!Host || !Inner || !Host->CanSaveState(Why)) { if (Done) { Done(nullptr); } return; }
	Waiting.Add(MoveTemp(Done));   // 다음 Tick 의 Advance 직후에 요청 (진행 중인 뜨기가 있으면 그게 끝난 뒤 — 늘 부른 뒤의 상태)
}

void FSandStateController::Tick()
{
	if (!Inner) { return; }
	if (!Req.IsActive() && Waiting.Num() > 0)
	{
		UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
		if (!Env)
		{
			TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(Waiting);
			for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
		}
		else if (BayRequestBeachState(Req, BeachArgs, *Inner, Outer, Env->Clock()))
		{
			Host->CaptureStateCpu(*Req.State);   // CPU 필드도 요청 순간 (격자 CPU 상태 · 시계와 같은 순간)
			InFlight = MoveTemp(Waiting);
		}
		// 아니면 (아직 안 돈 스탬프 · 시간 맞춤 — 멈춤 중 멀티 메시지 등) 다음 Tick 에 다시
	}
	if (!Req.IsActive()) { return; }
	const ESandStatePoll P = BayPollBeachState(Req, *Inner, Outer);
	if (P == ESandStatePoll::Pending) { return; }
	if (P == ESandStatePoll::Failed) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변 상태 뜨기 실패 (격자 readback)")); }
	const TSharedPtr<FBayBeachState> Out = P == ESandStatePoll::Ready ? Req.State : nullptr;
	Req = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(InFlight);
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(Out); } }
}

void FSandStateController::FailAll()
{
	// 기다리던 · 받던 뜨기 콜백을 실패로 끝냄 (부른 쪽 — 세션 저장 — 이 '저장 중' 으로 남지 않게)
	Req = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(Waiting);
	Cbs.Append(MoveTemp(InFlight));
	Waiting.Reset(); InFlight.Reset();
	if (Cbs.Num() > 0) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변이 닫힘 — 상태 뜨기 %d 개 실패로 끝냄"), Cbs.Num()); }
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
}

bool FSandStateController::Apply(const FBayBeachState& S, FText& Err)
{
	FText Why;
	if (!Host || !Inner || !Host->CanSaveState(Why)) { Err = Why; return false; }
	if (!BayNetAllowsApply(Net, Why)) { Err = Why; return false; }   // ui-02 t3 (R4): 손님이 있는 방장도 적용 안 함 — 손님 화면이 뛰면 안 됨
	UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	if (!Env) { Err = LOCTEXT("ApplyNoClock", "환경 시계 없음"); return false; }
	if (!Host->CheckStateCpu(S, Err)) { return false; }
	FString E;
	if (!BayApplyBeachState(S, BeachArgs, *Inner, Outer, Env->Clock(), E)) { Err = FText::Format(LOCTEXT("ApplyFail", "이 해변 상태를 적용할 수 없음: {0}"), FText::FromString(E)); return false; }
	Host->ApplyStateCpu(S);
	return true;
}

void FSandStateController::BeginPendingLoad()
{
	UBaySession* Ses = UBaySession::Get(GetWorld());
	const FString Id = Ses ? Ses->TakePendingLoadId() : FString();
	if (Id.IsEmpty()) { return; }
	LoadInfo = FBayLoadInfo();
	LoadInfo.bTried = true; LoadInfo.Id = Id;
	const double T0 = FPlatformTime::Seconds();
	TSharedPtr<FBayBeachState> S = MakeShared<FBayBeachState>();
	FBaySaveHeader H;
	FString Err;
	const bool bOk = BaySaveFiles::Read(Id, H, *S, Err);
	LoadInfo.ReadMs = (FPlatformTime::Seconds() - T0) * 1e3;
	if (!bOk)
	{
		LoadInfo.Err = Err;
		Ses->OnLoadFailed(Id, Err);
		if (Host) { Host->PostStateNote(FText::Format(LOCTEXT("LoadFailNote", "불러오기 실패 — {0}"), FText::FromString(Err))); }
		return;
	}
	PendingLoad = S;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기: '%s' 읽음 (%.0f ms%s · 안쪽 %.1f MB · 바깥 %.1f MB) — 첫 Tick 에 적용"), *H.Name, LoadInfo.ReadMs, H.bFromBak ? TEXT(" · .bak") : TEXT(""), S->Inner.Num() / 1048576.0, S->Outer.Num() / 1048576.0);
}

void FSandStateController::ApplyPendingLoad()
{
	if (!PendingLoad.IsValid() || !Inner || !Host) { return; }
	const TSharedPtr<FBayBeachState> S = MoveTemp(PendingLoad);
	PendingLoad.Reset();
	const UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	LoadInfo.EnvBefore = Env ? Env->Clock().SimTime : -1.0;
	LoadInfo.GridBefore = Inner->LastSimTime();
	FText Err;
	if (!Apply(*S, Err))
	{
		LoadInfo.Err = Err.ToString();
		if (UBaySession* Ses = UBaySession::Get(GetWorld())) { Ses->OnLoadFailed(LoadInfo.Id, LoadInfo.Err); }
		Host->PostStateNote(FText::Format(LOCTEXT("LoadApplyFailNote", "불러오기 실패 — {0}"), Err));
		return;
	}
	LoadInfo.bApplied = true;
	LoadInfo.SimTimeAfter = Host->GetSimTime();
	LoadInfo.FrameApplied = Host->GetTickFrame();
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기 적용: Tick %d · 적용 전 시계 %.3f · 격자 %.3f s → 시뮬 %.3f s · %s"),
		LoadInfo.FrameApplied, LoadInfo.EnvBefore, LoadInfo.GridBefore, LoadInfo.SimTimeAfter, *Host->DescribeAfterLoad());
}

#undef LOCTEXT_NAMESPACE
