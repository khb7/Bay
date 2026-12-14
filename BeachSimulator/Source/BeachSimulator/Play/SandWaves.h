// M3 T3 — 파도 화면 (m3-plan.md). `-game -sandwaves` 로 띄우면 경사 해변 격자 (GPU 얕은 물) 에 이봉 스펙트럼 파도가 들어온다.
//   장면 (해변 단면 · 경계 · 스펙트럼) 과 명령줄 옵션은 WaveScene.h, 화면 없는 측정은 WaveMeasure.cpp

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/WorldSubsystem.h"
#include "SandGridGpu.h"   // TUniquePtr 소멸에 완전한 형 (generated.cpp 에서도)
#include "WaveScene.h"     // FSwashZone 멤버
#include "FreeCamera.h"
#include "WaveDiagnostics.h"
#include "SandToolController.h"
#include "SandUndoController.h"
#include "SandStateController.h"
#include "BeachSky.h"
#include "../Net/SandNetSession.h"   // TUniquePtr 소멸에 완전한 형 (mp-01)
#include "../UI/BaySimSource.h"
#include "../UI/BayBeachState.h"
#include "SandWaves.generated.h"

UCLASS()
class USandWavesSubsystem : public UWorldSubsystem, public IBaySimSource, public IBaySimHud, public IBaySimPause, public IBaySimSave, public IBaySimUndo,
	public ISandToolHost, public ISandUndoHost, public ISandStateHost
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	/** 도구 누계 (T6 줄과 같은 값, m³) — ui-01a -uiscript 시험이 읽음 */
	void GetToolTotals(double& OutDug, double& OutPiled, float& OutWater) const { OutDug = Tools.Ledger.DugM3; OutPiled = Tools.Ledger.PiledM3; OutWater = Tools.Ledger.ToolWaterM3; }
	/** ui-02 t3 -uiscript=undo 시험용: 손 재고 (m³) · 안쪽 바닥 동기 내려받기 (꼭짓점 m) */
	float GetHandM3() const { return Tools.Ledger.HandM3; }
	void TestDownloadBed(TArray<float>& Out) const { if (Grid.IsValid()) { Grid->DownloadBed(Out); } }
	// IBaySimSource — 역할 꺼내기 (solid-01 후속 4: UI 쪽은 필요한 역할만 받음)
	virtual IBaySimHud* GetHud() override { return this; }
	virtual IBaySimPause* GetPause() override { return this; }
	virtual IBaySimSave* GetSave() override { return this; }
	virtual IBaySimUndo* GetUndo() override { return this; }
	// IBaySimHud · IBaySimPause
	virtual void GetHudData(FBayHudData& Out) const override;
	virtual void SetSimPaused(bool b) override { bSimPaused = b; }
	virtual bool IsSimPaused() const override { return bSimPaused; }
	// IBaySimSave (흐름은 Play/SandStateController)
	virtual bool CanSave(FText& WhyNot) const override;
	virtual void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done) override { StateCtl.BeginCapture(MoveTemp(Done)); }
	virtual bool ApplyState(const FBayBeachState& S, FText& Err) override { return StateCtl.Apply(S, Err); }
	// IBaySimUndo — 되돌리기 · 다시하기 (혼자일 때만). Undo · Redo 는 요청 — 다음 Tick 의 Advance 직후에 처리
	virtual bool CanUndo(FText& WhyNot) const override { return UndoCtl.CanUndo(WhyNot); }
	virtual bool CanRedo(FText& WhyNot) const override { return UndoCtl.CanRedo(WhyNot); }
	virtual void Undo() override { UndoCtl.RequestUndo(); }
	virtual void Redo() override { UndoCtl.RequestRedo(); }
	virtual int32 UndoDepth() const override { return UndoCtl.UndoDepth(); }
	virtual int32 RedoDepth() const override { return UndoCtl.RedoDepth(); }
	virtual int32 UndoMaxDepth() const override { return UndoCtl.MaxDepth(); }
	virtual bool IsToolHeld() const override { return UndoCtl.IsToolHeld() && !bSimPaused; }   // ui-02 t5 (멈추면 도구가 안 먹으니 누른 게 아님 — 마지막 UpdateTools 값이 남아 있을 뿐)
	/** ui-02 t4 시험용: 불러오기 기록 */
	const FBayLoadInfo& GetLoadInfo() const { return StateCtl.GetLoadInfo(); }

private:
	bool Tick(float DeltaTime);
	void UpdateSwash();
	void InitSand(const TCHAR* Cmd);
	void UpdateSand();
	float BedAt(const TArray<float>& Bc, float X, float Y) const;   // m, 꼭짓점 이선형
	// ISandToolHost — 도구 (Play/SandToolController.h) 가 바깥에 바라는 것
	virtual void BeforeToolStamps(bool bHeld, bool bWillStamp) override;
	virtual bool PilesAsParticles() const override { return bPileParticles; }
	virtual bool TryPileParticles(const struct FSandToolStamp& T, FSandToolLedger& L) override;   // M4 T1 입자 쌓기 (멀티에선 안 씀)
	virtual bool IsNetworked() const override { return Net.IsValid(); }
	virtual void SubmitStamp(const struct FSandResolvedStamp& R) override { Net->SubmitStamp(R); }
	virtual bool ShowDevHud() const override { return DevHudOn(); }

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
		FVector GridBase = FVector::ZeroVector;
	bool  bPileParticles = true; float PileW = 0.f;   // M4 T1 쌓기 = 입자
	TMap<FIntPoint, float> PileStackCm;
	TArray<FVector4f> PrevSandPos;
	bool bWakeDiag = false; int32 WakeFrame = 0, WakeFirstWet = -1, WakeLastAsleep = -1; TArray<FVector3f> WakePrev; void WakeDiag();
	TArray<int32> ScourCell; TArray<float> ScourColGap;   // 주저앉음 진단 — 입자별 지난 초 칸 · 칸별 기둥 간극 (cm)
	float SandHalfCm = 25.f;   // M4 세굴 로그 — 블록 발자국 반폭   // 바로 전 위치 리드백 — 움직이는 입자 거르기
	FSandToolController Tools;   // T6 도구 · 손 재고 (Play/SandToolController.h)
	float Xs1 = 0.f;             // 시작 물가 x (m) — 입자 블록 · 도구 시험 위치
	// M4 T1 (m4-plan): 입자 모래 — 좌표 = 격자 좌표 (cm), 지면 = 격자 바닥 버퍼
	TUniquePtr<class FSandSpike> Sand;
	UPROPERTY()
	TObjectPtr<class USandSurfaceComponent> SandComp = nullptr;
	TArray<FVector4f> SandPos;
	FVector2f SandC = FVector2f::ZeroVector;   // 블록 가운데 (m)
	float SandNextLog = 0.f, SandGpuSum = 0.f; int32 SandGpuN = 0;
	bool bSandTest = false, bSandPitDone = false, bSandNoMesh = false, bSandMeshAlways = false;
	double SecWall0 = 0.0; int32 LastGraveCount = -1, MeshQuietFrames = 0, MeshBuilds = 0, MeshFrames = 0;
	FFreeCamera FreeCam;   // 둘러보기 · 이동 (Play/FreeCamera.h)

	FWaveDiagnostics Diag;   // 측정 · 진단: 자동 스크린샷 실행 · 거품 · A/B cvar · 프레임 시간 (Play/WaveDiagnostics.h)
	int32 LastDiag = -1;
	float OutDx = 0.f; int32 OutNX = 0, OutNY = 0;   // 바깥 격자 크기 (-nest)
	FTSTicker::FDelegateHandle TickHandle;
	bool bSimPaused = false;
	bool bUIShown = false;   // BayShouldShowUI — Bay.DevHud 자동 (−1) 이면 UI 가 뜰 때 디버그 글자를 끔
	bool DevHudOn() const;
	void ApplyRemote(const struct FSandResolvedStamp& S);   // ui-02 t6: 손님 · 방장 명령 (넷) — HeldRemote 에 (다음 도는 Tick 의 Advance 직전에 적용)
	void FlushHeldRemote();      // UpdateTools: 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞 (시뮬이 도는 프레임)
	TArray<FSandResolvedStamp> HeldRemote;
	void AfterStateReplaced();   // 복원 · 적용 뒤 격자 시각에 묶인 CPU 값 (시각 · 수면 요청 · 진단 · 누르던 도구)
	// ui-02 t3 되돌리기 (Play/SandUndoController.h) — 슬롯 = 두 격자 같은 번호
	FSandUndoController UndoCtl;
	void InitUndo();             // OnWorldBeginPlay 끝 — UI 가 뜨고 손님 · 입자가 아닐 때만 슬롯 잡음 (측정 · 스크린샷 실행은 0)
	// ISandUndoHost
	virtual bool CanCaptureUndoCpu() const override;
	virtual void CaptureUndoCpu(FBayUndoCpu& C) const override;
	virtual void RestoreUndoCpu(const FBayUndoCpu& C) override;
	virtual bool IsParticleMode() const override { return Sand.IsValid(); }
	virtual const FSandNetSession* GetNetSession() const override { return Net.Get(); }
	virtual void PostUndoNote(const FText& T) override { UndoNoteText = T; ++UndoNoteSerial; }   // HUD 알림 (되돌리기 · 불러오기 실패)
	FText UndoNoteText; int32 UndoNoteSerial = 0;
	// ui-02 t2 · t4 상태 뜨기 · 적용 · 불러오기 (Play/SandStateController.h)
	FSandStateController StateCtl;
	// ISandStateHost
	virtual bool CanSaveState(FText& WhyNot) const override { return CanSave(WhyNot); }
	virtual void CaptureStateCpu(FBayBeachState& S) const override;
	virtual bool CheckStateCpu(const FBayBeachState& S, FText& Err) const override;
	virtual void ApplyStateCpu(const FBayBeachState& S) override;
	virtual void PostStateNote(const FText& T) override { PostUndoNote(T); }
	virtual int32 GetTickFrame() const override { return Diag.GetFrames(); }
	virtual float GetSimTime() const override { return SimTime; }
	virtual FString DescribeAfterLoad() const override;
	// ui-02 t5: OnWorldBeginPlay 끝 — 기대 지문 캐시 (이 장면의 격자 크기) 미리 채움 · 손님 퇴장 → 세션 자동 저장
	void InitSaveHooks();
	// mp-01 멀티 (-mploop · -mphost · -mpjoin 일 때만). 격자보다 뒤에 선언 → 먼저 사라진다
	TUniquePtr<FSandNetSession> Net;
};
