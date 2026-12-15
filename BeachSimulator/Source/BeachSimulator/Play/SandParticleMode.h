// M4 (m4-plan) 입자 모래 모드 `-wavesand` — SandWaves 에서 분리 (solid-01 후속 5).
//   물가 위 젖은 모래 블록 (FSandSpike, GPU 상주) · 표면 메시 · 입자 쌓기 도구 · M4 검증 로그 (-wavesandtest · -sandwakediag).
//   격자와 잇는 것: 바닥 · 물 · 하중 · 환원 버퍼 (입자 ← 격자), 장애물 마스크 (격자 ← 입자 지난 위치).
//   부르는 순서: OnWorldBeginPlay 에서 Init (격자 만든 뒤) · Tick 에서 격자 Advance 다음 Update · Deinitialize 에서 ReleaseSurface → (격자 async 작업 비움) → 소멸.
#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class FSandGridGpu;
class FSandSpike;
class USandSurfaceComponent;
class UWorld;
struct FSandToolStamp;
struct FSandToolLedger;

/** 입자 모드가 쓰는 격자 묶음 (안쪽 격자 · 처음 바닥 꼭짓점 m · 크기 · 메시 원점) */
struct FSandParticleGrid
{
	FSandGridGpu* Grid = nullptr;
	const TArray<float>* BCorner = nullptr;
	int32 NX = 0, NY = 0;
	float Dx = 0.f, Dy = 0.f;
	FVector GridBase = FVector::ZeroVector;
};

class FSandParticleMode
{
public:
	explicit FSandParticleMode(const FSandParticleGrid& G);   // G.Grid · G.BCorner 는 이 객체보다 오래 산다
	~FSandParticleMode();
	FSandParticleMode(const FSandParticleMode&) = delete;
	FSandParticleMode& operator=(const FSandParticleMode&) = delete;

	/** 블록 · 시뮬 · 표면 컴포넌트를 만든다. Xs1 = 시작 물가 x (m), HandCapM3 = 손 용량 (쌓기 입자 풀 크기) */
	void Init(UWorld& World, const TCHAR* Cmd, float Xs1, float HandCapM3);
	/** 격자 Advance 다음. SimTime 은 로그 · 시험 시각, HandM3 는 T5 부피 로그의 손 몫 */
	void Update(float SimTime, float HandM3);
	/** 소멸 전 — 표면 메시가 시뮬 버퍼를 놓게 */
	void ReleaseSurface();
	void SetCastShadow(bool b);

	// 도구 (ISandToolHost 가 넘김)
	bool PilesAsParticles() const { return bPileParticles; }
	void BeginToolFrame() { PileStackCm.Reset(); }   // 입자 쌓기 높이 — 프레임마다 새로
	bool TryPile(const FSandToolStamp& T, FSandToolLedger& L);   // M4 T1 쌓기 = 입자. false = 격자로 쌓음

private:
	float BedAt(const TArray<float>& Bc, float X, float Y) const;   // m, 꼭짓점 이선형
	void WakeDiag();

	FSandGridGpu* Grid;
	const TArray<float>& BCorner;
	const int32 NX, NY;
	const float Dx, Dy;
	const FVector GridBase;

	TUniquePtr<FSandSpike> Sand;
	TStrongObjectPtr<USandSurfaceComponent> SandComp;   // 예전 UPROPERTY 와 같이 GC 에서 붙잡음
	float SimTime = 0.f;
	TArray<FVector4f> SandPos;
	TArray<FVector4f> PrevSandPos;   // 바로 전 위치 리드백 — 움직이는 입자 거르기
	FVector2f SandC = FVector2f::ZeroVector;   // 블록 가운데 (m)
	float SandHalfCm = 25.f;   // M4 세굴 로그 — 블록 발자국 반폭
	bool bPileParticles = true; float PileW = 0.f;   // M4 T1 쌓기 = 입자
	TMap<FIntPoint, float> PileStackCm;
	float SandNextLog = 0.f, SandGpuSum = 0.f; int32 SandGpuN = 0;
	bool bSandTest = false, bSandPitDone = false, bSandNoMesh = false, bSandMeshAlways = false;
	double SecWall0 = 0.0; int32 LastGraveCount = -1, MeshQuietFrames = 0, MeshBuilds = 0, MeshFrames = 0;
	bool bWakeDiag = false; int32 WakeFrame = 0, WakeFirstWet = -1, WakeLastAsleep = -1; TArray<FVector3f> WakePrev;
	TArray<int32> ScourCell; TArray<float> ScourColGap;   // 주저앉음 진단 — 입자별 지난 초 칸 · 칸별 기둥 간극 (cm)
};
