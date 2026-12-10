// M3 T3 — 파도 화면 (m3-plan.md). `-game -sandwaves` 로 띄우면 경사 해변 격자 (GPU 얕은 물) 에 이봉 스펙트럼 파도가 들어온다.
//   해변 = Dean 평형 단면 h = A·x^(2/3) (A 0.1, 모래 0.2mm) + 물 위 1:15 (papers D-M3-6)
//   바다 쪽 경계 = 리만 불변량 입사 · 반사 흡수 (D-M3-5), 경계 유의파고 = 쇄파대 포화 H_rms 0.42·h (Thornton & Guza 1982)
//   스펙트럼 = 풍파 JONSWAP γ 3.3 + 너울 γ 20 (G-6c), 32 성분, 주파수를 칸 안에서 무작위 (반복 방지)
//   가운데 끌기 둘러보기 · WASD QE 이동 · -sandwavesshot= (자동: 스크린샷 몇 장 후 종료)
//   -swellfrac= (0.6) -swelltp= (12) -windtp= (5) -wavehs= (경계 포화값) -wavecells= (512) -manning= (0.025) -groundoff (지하수 · 침투 끔, m3-plan c6) -gwk= (5e-4)
//   -waveh0= (먼바다 H0 1m) -igcoef= (경계 IG 유의파고 / H0, 0.25) -igoff -beachslope= (15 → 1:15) -waveseed=
//   -nest (바깥 25cm 격자 → 안쪽 경계, m3-plan c4) -nestdepth= (3.3) -nestdx= (0.25)
//   -wavedir= (평균 방향 10°) -swellspread= (15°) -windspread= (40°) — 방향 분산 (G-6c), 해안선 방향은 주기 경계

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/WorldSubsystem.h"
#include "SandGridGpu.h"   // TUniquePtr 소멸에 완전한 형 (generated.cpp 에서도)
#include "BeachSky.h"
#include "../Net/SandNetSession.h"   // TUniquePtr 소멸에 완전한 형 (mp-01)
#include "../UI/BaySimSource.h"
#include "../UI/BayBeachState.h"
#include "../UI/BayUndo.h"
#include "SandWaves.generated.h"

/** 파도 장면 (화면 · 측정 커맨드릿이 같이 쓴다) — 명령줄 옵션은 위 주석 */
struct FWaveScene
{
	FSandGridGpuInit G;
	FSandGridGpuInit GO;            // -nest 바깥 격자 (m3-plan c4)
	bool bNest = false;
	TArray<float> BCorner, BCellV;
	int32 NX = 0, NY = 0;
	float Dx = 0.05f, Dy = 0.05f, H0 = 0.f, Hs = 0.f;   // Dy: 안쪽 해안 방향 칸 (`-indy=`, papers D-M7-54)
	double Xs = 0.0, Slope = 0.0, DeepH0 = 1.0, Tp = 12.0;
	FString Info;
};
void BuildWaveScene(const TCHAR* Cmd, FWaveScene& Out);

// swash 구역 경계 (papers D-M3-14 · m3-plan c7): 최근 Mem 초 안에 한 번이라도 마른 칸이 있는 열 중 가장 바다 쪽 — 되밀림 한계.
// 그 땅 쪽은 swash 마찰 (n 0.025), 바다 쪽은 쇄파대 마찰 (Strickler 낟알 n)
struct FSwashZone
{
	TArray<float> LastDry;
	float Mem = 120.f;
	float Update(const TArray<float>& W, const TArray<float>& BCellV, int32 NX, int32 NY, float Dx, float T);
};

/** ui-02 t4 불러오기 기록 (시험 · 로그) */
struct FBayLoadInfo
{
	bool bTried = false, bApplied = false;
	FString Id, Err;
	double EnvBefore = -1.0;     // 적용 직전 환경 시계 — 0 이면 기본 장면이 한 번도 안 흘렀다
	float GridBefore = -1.f;     // 적용 직전 격자 시각 (readback) — 0 이면 Advance 전
	float SimTimeAfter = -1.f;   // 적용 직후 HUD 시각 (= 파일 격자 시각)
	double ReadMs = 0.0;         // 파일 읽기 (OnWorldBeginPlay — 맵 불러오는 중)
	int32 FrameApplied = -1;     // 적용한 Tick 번호 (1 = 첫 Tick)
};

UCLASS()
class USandWavesSubsystem : public UWorldSubsystem, public IBaySimSource
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	/** 도구 누계 (T6 줄과 같은 값, m³) — ui-01a -uiscript 시험이 읽음 */
	void GetToolTotals(double& OutDug, double& OutPiled, float& OutWater) const { OutDug = DugM3; OutPiled = PiledM3; OutWater = ToolWaterM3; }
	/** ui-02 t3 -uiscript=undo 시험용: 손 재고 (m³) · 안쪽 바닥 동기 내려받기 (꼭짓점 m) */
	float GetHandM3() const { return HandM3; }
	void TestDownloadBed(TArray<float>& Out) const { if (Grid.IsValid()) { Grid->DownloadBed(Out); } }
	// ui-01a t3 IBaySimSource — HUD 값 · 멈춤 (멈춤은 지금 깃발만, Tick 이 따르는 건 Task 5)
	virtual void GetHudData(FBayHudData& Out) const override;
	virtual void SetSimPaused(bool b) override { bSimPaused = b; }
	virtual bool IsSimPaused() const override { return bSimPaused; }
	// ui-02 t2 IBaySimSource 저장 · 적용 (격자 · 시계 부분은 BayBeachState.cpp 자유 함수, 여기선 손 · 통계 · 카메라 · 물가)
	virtual bool CanSave(FText& WhyNot) const override;
	virtual void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done) override;
	virtual bool ApplyState(const FBayBeachState& S, FText& Err) override;
	// ui-02 t3 되돌리기 · 다시하기 (혼자일 때만). Undo · Redo 는 요청 — 다음 Tick 의 Advance 직후에 처리
	virtual bool CanUndo(FText& WhyNot) const override;
	virtual bool CanRedo(FText& WhyNot) const override;
	virtual void Undo() override { UndoQueue.Add(true); }
	virtual void Redo() override { UndoQueue.Add(false); }
	virtual int32 UndoDepth() const override { return UndoRing.UndoDepth(); }
	virtual int32 RedoDepth() const override { return UndoRing.RedoDepth(); }
	virtual int32 UndoMaxDepth() const override { return UndoRing.MaxDepth(); }
	virtual bool IsToolHeld() const override { return bToolHeld && !bSimPaused; }   // ui-02 t5 (멈추면 도구가 안 먹으니 누른 게 아님 — 마지막 UpdateTools 값이 남아 있을 뿐)
	/** ui-02 t4 시험용: 불러오기 기록 */
	const FBayLoadInfo& GetLoadInfo() const { return LoadInfo; }

private:
	bool Tick(float DeltaTime);
	void UpdateCamera(class APlayerController* PC, float Dt);
	void UpdateSwash();
	void InitSand(const TCHAR* Cmd);
	void UpdateSand();
	float BedAt(const TArray<float>& Bc, float X, float Y) const;   // m, 꼭짓점 이선형
	void UpdateTools(class APlayerController* PC, float Mul);
	void ApplyStamp(const struct FSandToolStamp& T);
	bool ResolveStamp(const struct FSandToolStamp& T, struct FSandResolvedStamp& Out);   // mp-01: 손 재고로 부피를 정함 (HandM3 바뀜). 적용할 게 없으면 false
	void ApplyResolved(const struct FSandResolvedStamp& S);                              // mp-01: 정해진 부피를 격자에 + DugM3 · PiledM3 · ToolWaterM3
	void ApplyPileParticles(const struct FSandToolStamp& T);                             // M4 T1 입자 쌓기 (멀티에선 안 씀)
	bool PickBed(const FVector& O, const FVector& Dir, FVector2f& OutXY, float& OutZ) const;

	TUniquePtr<class FSandGridGpu> Grid;
	TUniquePtr<class FSandGridGpu> GridOuter;   // -nest
	FBeachSky Sky;   // 배경 — 산 제거 · 바다 · 구름 (papers D-L1)
	UPROPERTY()
	TObjectPtr<class UProceduralMeshComponent> Mesh = nullptr;
	UPROPERTY()
	TArray<TObjectPtr<class UProceduralMeshComponent>> InnerMeshes;   // 안쪽 메시 조각 (넓은 안쪽은 해안 방향 조각, m3-log #105) — Mesh 가 첫 조각
	int32 TilesDef = 2;                    // -tiles 기본 (넓은 안쪽이면 0)
	UPROPERTY()
	TObjectPtr<class ACameraActor> Cam = nullptr;

	int32 NX = 0, NY = 0, Step = 1;       // 메시는 Step 칸마다 정점
	float Dx = 0.05f, Dy = 0.05f;           // Dy: 해안 방향 칸 (`-indy=`, m3-log #103 — 340 m 안쪽은 0.5)
	TArray<float> BCorner, BCellV;         // m
	FSwashZone Swash; bool bZone = false; float Xs0 = 0.f;
	TArray<float> LastW;                   // 비동기 수면 (1 s 마다, swash · 진단)
	float NextWReq = 0.f;
	UPROPERTY()
	TObjectPtr<class UTextureRenderTarget2D> GridRt = nullptr;   // T5: (w, h, b, 젖음)
	UPROPERTY()
	TObjectPtr<class UTextureRenderTarget2D> OuterRt = nullptr;   // 바깥 격자 렌더 (m3-log #64)
	UPROPERTY()
	TObjectPtr<class UProceduralMeshComponent> OuterMesh = nullptr;
	UPROPERTY()
	TObjectPtr<class UProceduralMeshComponent> BackMesh = nullptr;   // 후빈 고정 모래 (perf-01 v1 그림자 A/B 용)
	int32 ShadowMaskNow = -1;
	float SimTime = 0.f, Hs = 0.f, H0 = 0.f;
	// T6 도구 (m3-plan): 좌 파기 · 우 쌓기 · F 물붓기 (ui-01a: ABayPlayerController 면 입력 묶음 — 도구 1–6, 물 = 5 + 좌). 손 재고 = 벌크 부피 m³
	FVector GridBase = FVector::ZeroVector;
	bool  bPileParticles = true; float PileW = 0.f;   // M4 T1 쌓기 = 입자
	TMap<FIntPoint, float> PileStackCm;
	TArray<FVector4f> PrevSandPos;
	bool bWakeDiag = false; int32 WakeFrame = 0, WakeFirstWet = -1, WakeLastAsleep = -1; TArray<FVector3f> WakePrev; void WakeDiag();
	TArray<int32> ScourCell; TArray<float> ScourColGap;   // 주저앉음 진단 — 입자별 지난 초 칸 · 칸별 기둥 간극 (cm)
	float SandHalfCm = 25.f;   // M4 세굴 로그 — 블록 발자국 반폭   // 바로 전 위치 리드백 — 움직이는 입자 거르기
	float BrushR = 0.2f, HandM3 = 0.f, HandCapM3 = 0.05f, Xs1 = 0.f, ToolWaterM3 = 0.f;
	double DugM3 = 0.0, PiledM3 = 0.0;
	FVector2f LastToolXY = FVector2f::ZeroVector;
	int32 LastTool = -1;
	float ScoopWait = 0.f;          // 다음 삽질까지 남은 시간 (s) — 누르고 있으면 ScoopPeriod 마다 한 번
	FVector2f ShovelDir = FVector2f(1.f, 0.f);
	bool bToolTest = false;
	void Scoop(const FVector2f& XY, const FVector2f& Dir);
	float ShovelHalfW() const { return FMath::Max(0.5f * BrushR, FMath::Max(Dx, Dy)); }   // 날 폭 최소 두 칸 (격자가 그릴 수 있게)
	// M4 T1 (m4-plan): 입자 모래 — 좌표 = 격자 좌표 (cm), 지면 = 격자 바닥 버퍼
	TUniquePtr<class FSandSpike> Sand;
	UPROPERTY()
	TObjectPtr<class USandSurfaceComponent> SandComp = nullptr;
	TArray<FVector4f> SandPos;
	FVector2f SandC = FVector2f::ZeroVector;   // 블록 가운데 (m)
	float SandNextLog = 0.f, SandGpuSum = 0.f; int32 SandGpuN = 0;
	bool bSandTest = false, bSandPitDone = false, bSandNoMesh = false, bProfiled = false, bSandMeshAlways = false;
	double SecWall0 = 0.0; int32 LastGraveCount = -1, MeshQuietFrames = 0, MeshBuilds = 0, MeshFrames = 0;
	float Yaw = 0.f, Pitch = -20.f;
	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bLooking = false;

	FString ShotPath;
	int32 Frames = 0, WallN = 0;
	double LastWall = 0.0, WallSum = 0.0, GpuSumMs = 0.0, GameSumMs = 0.0, RenderSumMs = 0.0;
	int32 LastDiag = -1;
	TArray<float> ShotTimes;
	// 거품 진단 (-foamdiag, m3-log #74): x 별 (y 평균) 평균 F · F>0.9 · F>0.3 비율, 가운데 줄 시계열
	TArray<double> FdIn[3], FdOut[3]; int32 FdN = 0; TArray<float> FdRowIn, FdRowOut; float OutDx = 0.f; int32 OutNX = 0, OutNY = 0; double NextFd = 60.0;
	int32 NextShot = 0;
	// perf-01 A/B (-abcvar=이름): 한 실행 안에서 cvar 를 AbV[0] / AbV[1] 로 AbPeriod 초 (시뮬) 마다 번갈아 — 세션 간 흔들림 없이 비교.
	// 프레임마다 게임 스레드에 빈 CPU 스코프 SandAB0 · SandAB1 (바꾼 직후 AbGuard 초는 SandABX) 를 남겨 트레이스에서 구간을 가른다
	FString AbName, AbV[2] = { TEXT("0"), TEXT("1") };
	float AbStart = 25.f, AbPeriod = 2.f, AbGuard = 0.3f, AbFlipAt = -1.f;
	int32 AbArm = -1, AbN[2] = { 0, 0 };
	double AbWall[2] = { 0.0, 0.0 };
	FTSTicker::FDelegateHandle TickHandle;
	bool bSimPaused = false;
	bool bUIShown = false;   // BayShouldShowUI — Bay.DevHud 자동 (−1) 이면 UI 가 뜰 때 디버그 글자를 끔
	bool DevHudOn() const;
	// ui-02 t2 뜨기: BeginCaptureState 가 StateWaiting 에 넣고, Tick 이 Advance 직후 TickStateJobs 에서 요청 (StateInFlight) · 받기
	void TickStateJobs();
	FString BeachArgs;   // 이 해변의 실행 인자 (BayBeachCmd) — 상태 묶음 · 적용 검사
	FBayStateRequest StateReq;
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> StateWaiting, StateInFlight;
	void FailStateJobs();        // ui-02 t6: Deinitialize — 기다리던 · 받던 뜨기 콜백을 nullptr 로
	void ApplyRemote(const struct FSandResolvedStamp& S);   // ui-02 t6: 손님 · 방장 명령 (넷) — HeldRemote 에 (다음 도는 Tick 의 Advance 직전에 적용)
	void FlushHeldRemote();      // UpdateTools: 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞 (시뮬이 도는 프레임)
	TArray<FSandResolvedStamp> HeldRemote;
	void AfterStateReplaced();   // 복원 · 적용 뒤 격자 시각에 묶인 CPU 값 (시각 · 수면 요청 · 진단 · 누르던 도구)
	// ui-02 t3 되돌리기 고리 (UI/BayUndo.h): 슬롯 = 두 격자 같은 번호 + UndoRing.Cpu
	void InitUndo();             // OnWorldBeginPlay 끝 — UI 가 뜨고 손님 · 입자가 아닐 때만 슬롯 잡음 (측정 · 스크린샷 실행은 0)
	void UndoStrokeEdge(bool bHeld, bool bWillStamp);   // UpdateTools: 도구 누르기 시작 프레임에 한 번 뜨기 (스탬프 넣기 전)
	void TickUndo();             // Tick: Advance 직후 — 쌓인 되돌리기 · 다시하기 요청
	bool CaptureUndoSlot(int32 Slot);   // 두 격자 CaptureSlot + CPU
	void RestoreUndoSlot(int32 Slot);   // 두 격자 RestoreSlot + CPU + 시계 · 조석
	FBayUndoGate UndoGate() const;
	void UndoNote(const FText& T) { UndoNoteText = T; ++UndoNoteSerial; }
	FBayUndoRing UndoRing;
	TArray<bool> UndoQueue;      // true = 되돌리기
	bool bToolHeld = false, bStrokeCaptured = false;
	FText UndoNoteText; int32 UndoNoteSerial = 0;
	FDelegateHandle ClientJoinedHandle;
	// ui-02 t4 불러오기: OnWorldBeginPlay 끝에서 세션 PendingLoadId 파일을 읽어 두고 (맵 불러오는 중), 첫 Tick 의 Advance 전에 적용 (기본 장면은 한 프레임도 안 흐름)
	void BeginPendingLoad();
	void ApplyPendingLoad();
	TSharedPtr<FBayBeachState> PendingLoad;
	FBayLoadInfo LoadInfo;
	// ui-02 t5: OnWorldBeginPlay 끝 — 기대 지문 캐시 (이 장면의 격자 크기) 미리 채움 · 손님 퇴장 → 세션 자동 저장
	void InitSaveHooks();
	// mp-01 멀티 (-mploop · -mphost · -mpjoin 일 때만). 격자보다 뒤에 선언 → 먼저 사라진다
	TUniquePtr<FSandNetSession> Net;
};
