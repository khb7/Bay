#include "SandWaves.h"
#include "SandWavesLog.h"

#include "RHI.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderCore.h"
#include "Camera/CameraActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "SandGridGpu.h"
#include "../Grid/SandGridCpu.h"
#include "../Net/SandNetCore.h"
#include "EnvironmentClock.h"
#include "DrawDebugHelpers.h"
#include "../UI/BayPlayerController.h"
#include "../UI/BayUISubsystem.h"
#include "../UI/BaySession.h"
#include "../UI/BaySaveFiles.h"
#include "../UI/BayAutosave.h"

DEFINE_LOG_CATEGORY(LogSandWaves);
// perf-01 v1: 그림자 드리우는 메시 고르기 (v2: 바깥 바닥이 VSM 래스터의 대부분 −0.91 ms) (비트 1 안쪽 조각·옆 장 · 2 바깥 · 4 후빈 · 8 모래 블록). WPO 메시는 VSM 캐시가 매 프레임 무효
// ui-01a t3: 화면 디버그 글자 (AddOnScreenDebugMessage). −1 = 자동 (UI 가 뜨면 0, 아니면 1 — 측정 · 스크린샷 실행은 그대로). 브러시 원 (DrawDebugCircle) 은 지금 유일한 커서 표시라 늘 그림
static TAutoConsoleVariable<int32> CVarBayDevHud(TEXT("Bay.DevHud"), -1, TEXT("ui-01a: SandWaves 디버그 글자. -1 자동 (UI 가 뜨면 0, 아니면 1) · 0 끔 · 1 켬"), ECVF_Default);
static TAutoConsoleVariable<int32> CVarSandWavesShadowMask(TEXT("r.SandWaves.ShadowMask"), 13, TEXT("perf-01 v1: 그림자 드리우는 메시 비트 (1 안쪽 · 2 바깥 · 4 후빈 · 8 모래 블록). 기본 13 = 바깥 (깊은 물 아래 바닥) 끔 — 장면 −0.9 ms, 화면 차 없음"), ECVF_Default);

bool USandWavesSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// ui-01a t6: 명령줄 -sandwaves, 또는 세션이 정한 해변 (타이틀 "새 해변"). 세션은 Outer 월드의 GameInstance 에서 —
	//   LoadMap 이 SetGameInstance 를 InitWorld (→ 서브시스템 만듦) 앞에서 부른다. 세션이 "타이틀로" 를 정했으면 명령줄 플래그가 있어도 안 만든다
	return BayWantsSandWaves(BayBeachCmd(UBaySession::Get(Outer), FCommandLine::Get()));
}

void USandWavesSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (!World.IsGameWorld()) { return; }
	UndoCtl.BindHost(*this);
	StateCtl.BindHost(*this);   // ui-02 t2 · t4: 뜨기 · 적용 · 불러오기 (격자는 Init)   // ui-02 t3: 켜짐 판정 · 알림 (슬롯은 InitUndo)
	const TCHAR* Cmd = BayBeachCmd(UBaySession::Get(&World), FCommandLine::Get());   // ui-01a t6: 세션이 정했으면 그 인자 (기본 해변), 아니면 명령줄. 개발 플래그 (t6profile 등) 는 계속 명령줄
	FWaveScene Sc;
	BuildWaveScene(Cmd, Sc);
	NX = Sc.NX; NY = Sc.NY; Dy = Sc.Dy; BCorner = Sc.BCorner; BCellV = Sc.BCellV; H0 = Sc.H0; Hs = Sc.Hs; bZone = Sc.G.FricX > 0.f; Xs0 = (float)Sc.Xs;
	FSandGridGpuInit& G = Sc.G;
	const double Xs = Sc.Xs;
	// T6: 게임은 모래 켬 — 판 구덩이가 사태로 무너져야 한다. 측정 경로 기본은 그대로 (BuildWaveScene). -nomorph 로 끔. mp-01 5-6: 클라이언트 (-mpjoin) 는 끔 — bed 는 방장 것
	if (!FParse::Param(Cmd, TEXT("nomorph")) && !FSandNetSession::IsClient(Cmd)) { G.bMorph = true; G.bSus = FParse::Param(Cmd, TEXT("sus")); }
	G.bAvalDiag = !FParse::Param(Cmd, TEXT("aval4"));   // 사태 8 이웃 — 판 구덩이가 사각뿔이 되지 않게. -aval4 로 예전 4 이웃
	Tools.Configure(Cmd);   // -handcap= · -wavetooltest
	Xs1 = (float)Xs;
	// 맵에 놓인 예전 입자 시험 액터는 끈다 (프레임마다 14ms — 이 화면과 무관)
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("SpikeActor"))) { It->SetActorTickEnabled(false); It->SetActorHiddenInGame(true); }
	}
	if (Sc.bNest) { GridOuter = MakeUnique<FSandGridGpu>(); GridOuter->Init(Sc.GO); G.NestOuter = GridOuter.Get(); }
	if (Sc.bNest) { OutDx = Sc.GO.Dx; OutNX = Sc.GO.NX; OutNY = Sc.GO.NY; }
	Grid = MakeUnique<FSandGridGpu>();
	Grid->Init(G);
	FSandGridGpu::EnableSceneHook();   // perf-01 a1: r.SandGrid.Async 1 이면 장면 graph 안 async compute
	UE_LOG(LogSandWaves, Display, TEXT("%s"), *Sc.Info);

	FWaveVisualsGrid VG; VG.Grid = Grid.Get(); VG.GridOuter = GridOuter.Get(); VG.BCorner = &BCorner; VG.NX = NX; VG.NY = NY; VG.Dx = Dx; VG.Dy = Dy; VG.H0 = H0;
	BuildWaveVisuals(World, this, Cmd, Sc, VG, Visuals);   // 메시 · 렌더 타깃 · 재질 · 먼 바다 · 후빈 · 해 (Play/WaveVisuals.h)
	GridBase = Visuals.GridBase;
	{ FSandToolGrid TG; TG.Grid = Grid.Get(); TG.BCorner = &BCorner; TG.NX = NX; TG.NY = NY; TG.Dx = Dx; TG.Dy = Dy; TG.GridBase = GridBase; TG.TestX = Xs1; Tools.BindGrid(TG); }
	Sky.Setup(World, Cmd, Visuals.SkyLayout, this);   // 배경 (papers D-L1)

	// 카메라: 땅 쪽 위에서 바다를 비스듬히
	const FVector Base = GridBase;
	const bool bLand = FParse::Param(Cmd, TEXT("camland"));   // 확인용: 바다에서 땅 (후빈) 쪽을 봄
	const bool bTop = FParse::Param(Cmd, TEXT("camtop"));   // 확인용: 바깥 격자 위에서 비스듬히 내려다봄 (m3-log #76)
	const FVector Eye = bTop ? Base + FVector(3000.0, NY * Dy * 50.0 - 6000.0, 3500.0) : Base + (bLand ? FVector(Xs * 100.0 + 600.0, NY * Dy * 50.0, 250.0) : FVector(Xs * 100.0 - 700.0, NY * Dy * 50.0, 300.0));
	const FVector Look = bTop ? Base + FVector(10000.0, NY * Dy * 50.0, -200.0) : Base + (bLand ? FVector(-1500.0, NY * Dy * 50.0, 100.0) : FVector(Xs * 100.0 + 500.0, NY * Dy * 50.0, 0.0));
	const FRotator Rot = (Look - Eye).Rotation();
	FreeCam.SetRotation(Rot);
	Cam = World.SpawnActor<ACameraActor>(Eye, Rot);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(&World, 0))
	{
		PC->SetViewTarget(Cam);
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	if (FParse::Param(Cmd, TEXT("wavesand")) && FSandNetSession::IsRequested(Cmd)) { UE_LOG(LogSandWaves, Warning, TEXT("mp-01: 멀티에선 입자 모래 (-wavesand) 를 켜지 않는다 — 입자 동기화 전 (설계 5-6)")); }
	else if (FParse::Param(Cmd, TEXT("wavesand")))
	{
		if (FMath::Abs(Dy - Dx) > 1e-4f) { UE_LOG(LogSandWaves, Warning, TEXT("-wavesand 는 dx = dy 격자만 (지금 dy %.2f m) — 입자 모래 끔"), Dy); }
		else
		{
			FSandParticleGrid PG; PG.Grid = Grid.Get(); PG.BCorner = &BCorner; PG.NX = NX; PG.NY = NY; PG.Dx = Dx; PG.Dy = Dy; PG.GridBase = GridBase;
			Particles = MakeUnique<FSandParticleMode>(PG);
			Particles->Init(World, Cmd, Xs1, Tools.Ledger.HandCapM3);
		}
	}
	Diag.Init(Cmd);   // 측정 · 진단 (Play/WaveDiagnostics.h)
	if (FSandNetSession::IsRequested(Cmd))   // mp-01 ④ — 플래그 없으면 null
	{
		const float Key[4] = { (float)NX, (float)NY, Dx, Dy };
		const uint32 SceneHash = FCrc::MemCrc32(Key, sizeof(Key), FCrc::StrCrc32(*Sc.Info));   // 방장 · 클라이언트 장면이 같은지 (5-4)
		Net = FSandNetSession::CreateFromCommandLine(Cmd, World, *Grid, Dx, Dy, G.bPeriodicY, SceneHash, [this](const FSandResolvedStamp& S) { ApplyRemote(S); });   // ui-02 t6: 다음 Advance 직전까지 잡아 둠
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USandWavesSubsystem::Tick));
	bUIShown = BayShouldShowUI(IsRunningCommandlet(), Cmd);
	StateCtl.Init(&World, *Grid, GridOuter.Get(), Net.Get(), BayNormalizeBeachArgs(Cmd));   // ui-02 t2 · t4 (R5): 장면 플래그만 — 플래그 실행의 저장도 보통 실행에서 열림
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(&World)) { UI->SetSimSource(this); }   // ui-01a t3: HUD 값
	InitUndo();   // ui-02 t3
	StateCtl.BeginPendingLoad();   // ui-02 t4
	InitSaveHooks();   // ui-02 t5
}

void USandWavesSubsystem::GetHudData(FBayHudData& Out) const
{
	Out.SimTime = SimTime;
	Out.HandFill01 = Tools.Ledger.HandFill01();
	Out.BrushRadiusM = Tools.BrushR;
	Out.bTideKnown = false;   // 조석 M5
	Out.UndoNote = UndoNoteText; Out.UndoNoteSerial = UndoNoteSerial;   // ui-02 t3
}

bool USandWavesSubsystem::DevHudOn() const
{
	const int32 V = CVarBayDevHud.GetValueOnGameThread();
	return V < 0 ? !bUIShown : V != 0;
}

void USandWavesSubsystem::Deinitialize()
{
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(GetWorld())) { if (UI->GetSimSource() == this) { UI->SetSimSource(nullptr); } }
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	if (Particles) { Particles->ReleaseSurface(); }
	if (Grid.IsValid()) { Grid->SetStructSource(nullptr, FSandGridGpu::FStructMap()); }
	UndoCtl.Shutdown();   // ui-02 t3: 손님 입장 연결 해제 · 되돌리기 VRAM
	StateCtl.Shutdown();   // ui-02 t6 (R7-1): 기다리던 · 받던 상태 뜨기 → 실패 (nullptr)
	FlushRenderingCommands();
	FSandGridGpu::FlushPendingJobs();   // 입자 모드: 쌓인 async 격자 작업이 입자 시뮬 (Sim) 을 날 포인터로 쥠 — 입자 모드를 지우기 전에 돌림 (격자 소멸자가 돌리면 지운 Sim 을 읽어 렌더 스레드 크래시)
	Particles.Reset();
	Tools.BindGrid(FSandToolGrid());   // 격자보다 먼저 놓음 (끊긴 포인터를 안 들게)
	Grid.Reset();
	GridOuter.Reset();
	Super::Deinitialize();
}

void USandWavesSubsystem::BeforeToolStamps(bool bHeld, bool bWillStamp)
{
	if (Particles) { Particles->BeginToolFrame(); }   // 입자 쌓기 높이 — 프레임마다 새로
	UndoCtl.StrokeEdge(bHeld, bWillStamp);  // ui-02 t3: 누르기 시작 프레임에 되돌리기 칸 뜨기 — 이 프레임 스탬프를 넣기 전
	FlushHeldRemote();                  // ui-02 t6: 지난 Tick 뒤 (멈춘 동안 포함) 온 넷 명령 — 이 프레임 Advance 가 넣음 (로컬 도구 앞). 최종 리뷰 M2: 뜨기 뒤 (쌓인 스탬프가 있으면 CaptureSlot 이 거부)
}

void USandWavesSubsystem::UpdateSwash()
{
	// T5: 렌더는 GPU 안에서 끝남 — CPU 는 swash 마찰 구역 · 진단용 수면만 1 s 마다 비동기로
	SimTime = Grid->LastSimTime();
	if (SimTime >= NextWReq) { Grid->RequestW(); NextWReq = SimTime + 1.f; }
	if (!Grid->PollW(LastW)) { return; }
	if (bZone) { Grid->SetFricX(Swash.Update(LastW, BCellV, NX, NY, Dx, SimTime)); }
	if (FMath::FloorToInt(SimTime / 5.f) != LastDiag)
	{
		LastDiag = FMath::FloorToInt(SimTime / 5.f);
		double V = 0, Lev = 0; int32 Nl = 0; int32 Shore = NX;
		for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i)
		{
			const int32 k = j * NX + i; const float h = LastW[k] - BCellV[k];
			V += FMath::Max(0.f, h);
			if (i > NX - 20) { Lev += LastW[k]; ++Nl; }
			if (h > 0.003f) { Shore = FMath::Min(Shore, i); }
		}
		UE_LOG(LogSandWaves, Display, TEXT("T3 진단 %.0fs: 물 부피 %.2f m³ · 경계 근처 평균 수위 %+.3f m · 물 닿은 땅 쪽 끝 x %.2f m (정지 물가 %.2f)"),
			SimTime, V * Dx * Dy, Lev / FMath::Max(1, Nl), Shore * Dx, Xs0);
	}
}

bool USandWavesSubsystem::Tick(float DeltaTime)
{
	Diag.BeginFrame(SimTime);   // Tick 번호 · A/B cvar · 프레임 시간 (일찍 돌아가는 프레임도)
	UWorld* World = GetWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!Grid.IsValid() || !PC || !Cam) { if (Grid.IsValid()) { StateCtl.Tick(); } return true; }   // ui-02 t3: 컨트롤러 · 카메라가 없어도 뜨기 대기 · 받기는 돈다 (Advance 없는 프레임 — 멈춤과 같음)
	StateCtl.ApplyPendingLoad();   // ui-02 t4: 불러온 해변 — 이 Tick 의 시계 · 격자 Advance 전에
	if (const int32 Sm = CVarSandWavesShadowMask.GetValueOnGameThread(); Sm != ShadowMaskNow)
	{
		ShadowMaskNow = Sm;
		Visuals.SetCastShadowMask(Sm);
		if (Particles) { Particles->SetCastShadow((Sm & 8) != 0); }
	}
	const bool bAuto = Diag.IsAutoRun();
	float Dt = bAuto ? 1.f / 60.f : FMath::Min(DeltaTime, 1.f / 30.f);   // 자동 시험은 고정 (프레임 속도와 무관하게 같은 장면)
	if (Net)   // mp-01 ③ — 클라이언트 시간 보정: 배율은 1/30 상한 뒤에 (5-4) · 접속 때 한 번 방장 시간으로
	{
		Dt *= Net->TimeScale();
		float J = 0.f;
		if (Net->TakeTimeJump(J)) { Grid->SetSimTime(J); if (GridOuter.IsValid()) { GridOuter->SetSimTime(J); } }
	}
	if (!bAuto) { FreeCam.Update(PC, Cam, Dt); }
	// ui-01a t5: 메뉴 · 확인창이 떠 있으면 시뮬 멈춤 (하늘 · 도구 · 격자 · 모래 · 물가 건너뜀, 화면은 마지막 그대로). UI 없는 실행은 늘 false
	const bool bRun = !bSimPaused;
	if (bRun)
	{
		Sky.Tick(*World, Dt);   // ui-02: 넷 명령 (FlushHeldRemote) 은 Tools.Update 안 — 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞
		Tools.Update(PC, World, SimTime, PC->IsInputKeyDown(EKeys::LeftShift) ? 3.f : 1.f, Diag.IsAutoRun(), *this);
		if (UEnvironmentClock* Env = World->GetSubsystem<UEnvironmentClock>())
		{
			// M5 E1: 시계가 조석 수위를 정하고 두 격자의 정지 수위 · 경계 기준 수위를 옮긴다 (m5-plan E1). 조석 끔이면 0 — 예전과 같음
			Env->Clock().Advance(Dt);
			const float Tide = (float)Env->Clock().TideOffset();
			if (GridOuter.IsValid()) { GridOuter->SetTide(Tide); }
			Grid->SetTide(Tide);
		}
		if (GridOuter.IsValid()) { GridOuter->Advance(Dt, 64); }   // 바깥 먼저 (안쪽 경계가 이 프레임 끝 값을 쓴다)
		Grid->Advance(Dt, 64);
	}
	UndoCtl.Tick(SimTime);   // ui-02 t3: 되돌리기 · 다시하기 — Advance 직후 (쌓인 스탬프 없음 · 시계와 격자가 같은 순간). 아래 뜨기 앞이라 같은 프레임 뜨기는 복원 뒤 상태
	StateCtl.Tick();   // ui-02 t2: 대기 중인 상태 뜨기 · 받기 — 두 격자 Advance 직후 (SetTide 와 Advance 사이 금지: CPU 상태는 요청 때 · 버퍼는 이 프레임 Run 뒤라 같은 순간). 멈춤 중에도
	if (Net) { Net->Tick(SimTime, Dt); }   // mp-01 ② (멈춘 동안에도 접속 · 메시지는 돈다)
	if (bRun)
	{
		if (Particles) { Particles->Update(SimTime, Tools.Ledger.HandM3); }   // M4 T1: 격자 다음 (이번 프레임 바닥 위에서)
		UpdateSwash();
	}
	if (GEngine && DevHudOn())
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(TEXT("파도 %.1fs · Hs %.2fm · 격자 GPU %.2f ms (서브스텝 %d) · 가운데 끌기 둘러보기 · WASDQE (Shift 빠르게)"), SimTime, Hs, Grid->LastGpuMs(), Grid->GetLastSubsteps()));
	}
	FWaveDiagGrids DG;
	DG.Inner = Grid.Get(); DG.Outer = GridOuter.Get(); DG.NX = NX; DG.NY = NY; DG.Dx = Dx; DG.OutNX = OutNX; DG.OutNY = OutNY; DG.OutDx = OutDx;
	FWaveToolTotals TT;
	TT.DugM3 = Tools.Ledger.DugM3; TT.PiledM3 = Tools.Ledger.PiledM3; TT.HandM3 = Tools.Ledger.HandM3; TT.WaterM3 = Tools.Ledger.ToolWaterM3;
	return Diag.EndFrame(World, SimTime, DG, TT);   // ProfileGPU · 스크린샷 · 거품 · 자동 실행 끝 (false = 종료 요청함)
}

// ------------------------------------------------------------------------------------------------
// ui-02 t2 — 해변 상태 저장 · 적용 (IBaySimSave). 순서 · 대기열 · 불러오기는 Play/SandStateController, 여기는 켜는 조건과 CPU 쪽 (손 · 통계 · 카메라 · 물가)
#define LOCTEXT_NAMESPACE "Bay"

bool USandWavesSubsystem::CanSave(FText& WhyNot) const
{
	if (!bUIShown) { WhyNot = LOCTEXT("SaveNoUI", "UI 없는 실행은 저장 안 됨"); return false; }   // 측정 · 스크린샷 실행은 그대로
	if (!Grid.IsValid()) { WhyNot = LOCTEXT("SaveNoBeach", "해변이 아직 없음"); return false; }
	if (Particles.IsValid()) { WhyNot = LOCTEXT("SaveParticles", "입자 모드는 저장 안 됨"); return false; }
	if (Net && Net->Mode() == ESandNetMode::Client) { WhyNot = LOCTEXT("SaveClient", "손님은 저장 · 불러오기 안 됨"); return false; }
	return true;
}

void USandWavesSubsystem::ApplyRemote(const FSandResolvedStamp& S)
{
	// ui-02 t6 (R7-4): 넷 명령 (방장: 손님 RPC · 손님: 방장 중계) 은 월드 틱 — SandWaves Tick 사이에 온다. 바로 격자에 넣으면 쌓인 스탬프가 되어
	//   시뮬이 안 도는 동안 (멈춤 메뉴 · 멈추는 그 프레임에 온 것) 상태 뜨기 (RequestState) 가 거부돼 자동 저장이 안 끝남 (hostsave 시험).
	//   격자가 받는 때는 어차피 다음 Advance 라 결과는 같다 — 시뮬이 도는 다음 Tick 의 Tools.Update (되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞, FlushHeldRemote) 까지 잡아 둔다 (통계도 그때)
	HeldRemote.Add(S);
}

void USandWavesSubsystem::FlushHeldRemote()
{
	if (HeldRemote.Num() == 0) { return; }
	TArray<FSandResolvedStamp> H = MoveTemp(HeldRemote);
	HeldRemote.Reset();
	for (const FSandResolvedStamp& S : H) { Tools.ApplyResolved(S); }
}

void USandWavesSubsystem::CaptureStateCpu(FBayBeachState& S) const
{
	S.HandM3 = Tools.Ledger.HandM3; S.BrushR = Tools.BrushR; S.ToolWaterM3 = Tools.Ledger.ToolWaterM3; S.DugM3 = (float)Tools.Ledger.DugM3; S.PiledM3 = (float)Tools.Ledger.PiledM3;
	S.CamPos = Cam ? Cam->GetActorLocation() : FVector::ZeroVector; S.Yaw = FreeCam.Yaw; S.Pitch = FreeCam.Pitch;
	S.SwashLastDry = Swash.LastDry;
}

bool USandWavesSubsystem::CheckStateCpu(const FBayBeachState& S, FText& Err) const
{
	if (S.SwashLastDry.Num() != 0 && S.SwashLastDry.Num() != NX) { Err = LOCTEXT("ApplySwash", "물가 기록 크기 다름"); return false; }
	return true;
}

void USandWavesSubsystem::ApplyStateCpu(const FBayBeachState& S)
{
	Tools.Ledger.HandM3 = S.HandM3; Tools.BrushR = S.BrushR; Tools.Ledger.ToolWaterM3 = S.ToolWaterM3; Tools.Ledger.DugM3 = S.DugM3; Tools.Ledger.PiledM3 = S.PiledM3;
	FreeCam.Yaw = S.Yaw; FreeCam.Pitch = S.Pitch;
	if (Cam) { Cam->SetActorLocationAndRotation(S.CamPos, FreeCam.Rotation()); }
	Swash.LastDry = S.SwashLastDry;
	AfterStateReplaced();
	UndoCtl.ClearHistory();   // ui-02 t4: 적용 (불러오기) 은 되돌리기 단계가 아님 — 고리의 예전 기록은 다른 흐름
}

FString USandWavesSubsystem::DescribeAfterLoad() const
{
	return FString::Printf(TEXT("파냄 %.3f L · 손 %.3f L · 되돌리기 %d/%d"), Tools.Ledger.DugM3 * 1e3, Tools.Ledger.HandM3 * 1e3f, UndoCtl.UndoDepth(), UndoCtl.RedoDepth());
}

void USandWavesSubsystem::AfterStateReplaced()
{
	// 격자 시각에 묶인 것: 시각 (UploadState 는 바로 · RestoreSlot 은 렌더 명령이 맞춤) · 다음 수면 요청 · 진단 · 누르던 도구
	SimTime = Grid->LastSimTime();
	NextWReq = SimTime; LastDiag = -1;
	Tools.ResetStroke();
}

// ------------------------------------------------------------------------------------------------
// ui-02 t3 — 되돌리기 (Play/SandUndoController). 여기는 CPU 쪽 (손 재고 · 물가 · 시계) 과 켜는 조건만

void USandWavesSubsystem::InitUndo()
{
	// UI 가 뜨는 실행 · 손님 아님 · 입자 아님 — 측정 · 스크린샷 · -wavetooltest 실행은 슬롯 0 (바뀌는 것 없음)
	if (!bUIShown || !Grid.IsValid() || Particles.IsValid() || (Net && Net->Mode() == ESandNetMode::Client)) { return; }
	UndoCtl.Init(*Grid, GridOuter.Get(), Net.Get());
}

bool USandWavesSubsystem::CanCaptureUndoCpu() const
{
	return GetWorld() && GetWorld()->GetSubsystem<UEnvironmentClock>();
}

void USandWavesSubsystem::CaptureUndoCpu(FBayUndoCpu& C) const
{
	GetWorld()->GetSubsystem<UEnvironmentClock>()->Clock().GetTimes(C.EnvSimTime, C.EnvRealTime);
	C.HandM3 = Tools.Ledger.HandM3; C.ToolWaterM3 = Tools.Ledger.ToolWaterM3; C.DugM3 = Tools.Ledger.DugM3; C.PiledM3 = Tools.Ledger.PiledM3;
	C.SwashLastDry = Swash.LastDry;
}

void USandWavesSubsystem::RestoreUndoCpu(const FBayUndoCpu& C)
{
	Tools.Ledger.HandM3 = C.HandM3; Tools.Ledger.ToolWaterM3 = C.ToolWaterM3; Tools.Ledger.DugM3 = C.DugM3; Tools.Ledger.PiledM3 = C.PiledM3;
	Swash.LastDry = C.SwashLastDry;
	// 시계 · 조석은 저장 적용과 같은 길 (BaySetBeachClock) — 다음 Advance 의 경계 · 조석 시각 = 복원한 격자 시각
	if (UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr) { BaySetBeachClock(Env->Clock(), C.EnvSimTime, C.EnvRealTime, *Grid, GridOuter.Get()); }
	FlushRenderingCommands();   // RestoreSlot 렌더 명령이 SimTimeSeen 을 칸의 시각으로 — 이 프레임부터 HUD · 물가 시각이 복원 값 (사용자 동작 한 번에 한 번)
	AfterStateReplaced();
}

// ------------------------------------------------------------------------------------------------
// ui-02 t4 · t5 — 불러오기 (흐름은 Play/SandStateController) · 저장 고리

// ui-02 t5 — 저장 고리: 이 장면은 방금 BeachArgs 로 만들었으니 그 격자 크기로 기대 지문을 미리 채운다 (게임 중 목록 · 불러오기 판정이 BuildWaveScene 88 ms 를 다시 돌리지 않게)
void USandWavesSubsystem::InitSaveHooks()
{
	BaySaveFiles::PrimeExpectedFingerprint(StateCtl.GetBeachArgs(), NX, NY, GridOuter.IsValid() ? OutNX : 0, GridOuter.IsValid() ? OutNY : 0);
	// 손님이 나가면 자동 저장 한 번 (설계 §3.1, 방장만 — BayAutosaveOnGuestLeave 가 방장 세션에만 연결). Net 은 이 서브시스템 멤버라 먼저 사라진다 — 월드는 약하게
	if (Net) { BayAutosaveOnGuestLeave(*Net, [W = TWeakObjectPtr<UWorld>(GetWorld())]() { if (UBaySession* Ses = UBaySession::Get(W.Get())) { Ses->RequestGuestLeaveSave(); } }); }
}

#undef LOCTEXT_NAMESPACE
