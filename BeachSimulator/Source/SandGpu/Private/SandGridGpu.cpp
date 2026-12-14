#include "SandGridGpu.h"
#include "SandGpuSolver.h"
#include <atomic>
#include <algorithm>

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "RHICommandList.h"
#include "RHIGPUReadback.h"
#include "SceneViewExtension.h"
#include "SceneView.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Async/ParallelFor.h"
#include "RenderingThread.h"
#include "ShaderParameterStruct.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

BEGIN_SHADER_PARAMETER_STRUCT(FSandGridParams, )
	SHADER_PARAMETER(uint32, NX)
	SHADER_PARAMETER(uint32, NumStamps)
	SHADER_PARAMETER(float, StampFloor)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, StampsRO)
	SHADER_PARAMETER(uint32, NumPatch)                                      // mp-01 바닥 패치
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FVector2f>, PatchRO)
	SHADER_PARAMETER(uint32, NY)
	SHADER_PARAMETER(float, Dx)
	SHADER_PARAMETER(float, Dy)
	SHADER_PARAMETER(float, Gravity)
	SHADER_PARAMETER(float, Theta)
	SHADER_PARAMETER(float, ThetaY)
	SHADER_PARAMETER(float, ThetaYHMin)
	SHADER_PARAMETER(uint32, TanUp)
	SHADER_PARAMETER(float, Cfl)
	SHADER_PARAMETER(float, CflSum)
	SHADER_PARAMETER(float, FrameAdd)
	SHADER_PARAMETER(float, CarryMax)
	SHADER_PARAMETER(uint32, SubGate)
	SHADER_PARAMETER(float, HDry)
	SHADER_PARAMETER(float, EpsDesing)
	SHADER_PARAMETER(uint32, bWetDry)
	SHADER_PARAMETER(uint32, Stage)
	SHADER_PARAMETER(uint32, bFixedDt)
	SHADER_PARAMETER(float, FixedDt)
	SHADER_PARAMETER(float, Manning)
	SHADER_PARAMETER(float, ManningSwash)
	SHADER_PARAMETER(float, FricX)
	SHADER_PARAMETER(float, Ks)
	SHADER_PARAMETER(uint32, bOpenEast)
	SHADER_PARAMETER(float, SeaLevel)
	SHADER_PARAMETER(float, BoundaryDepth)
	SHADER_PARAMETER(uint32, NumWaves)
	SHADER_PARAMETER(uint32, bPeriodicY)
	SHADER_PARAMETER(float, IgGain)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Waves)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, BCorner)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, SCorner)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, SCornerRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, OccRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, StructPosRO)
	SHADER_PARAMETER(uint32, StructN)
	SHADER_PARAMETER(float, StructCell)
	SHADER_PARAMETER(FVector2f, StructOrigin)
	SHADER_PARAMETER(float, StructZ)
	SHADER_PARAMETER(float, StructR)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector2f>, LoadRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ReturnAccRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ReturnTotRW)
	SHADER_PARAMETER(float, ReturnScale)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, BSort)
	SHADER_PARAMETER(uint32, bMorph)
	SHADER_PARAMETER(float, SedThc)
	SHADER_PARAMETER(float, SedS)
	SHADER_PARAMETER(float, SedD)
	SHADER_PARAMETER(float, SedPor)
	SHADER_PARAMETER(float, Morfac)
	SHADER_PARAMETER(float, AvalDry)
	SHADER_PARAMETER(float, AvalWet)
	SHADER_PARAMETER(uint32, AvalDiag)
	SHADER_PARAMETER(uint32, bSedClosed)
	SHADER_PARAMETER(float, SedKbOn)
	SHADER_PARAMETER(uint32, bBoreKb)
	SHADER_PARAMETER(uint32, bTke)
	SHADER_PARAMETER(float, TkeKappa)
	SHADER_PARAMETER(float, TkeSigma)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, TkeRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, TkeRW)
	SHADER_PARAMETER(float, SedCfUp)
	SHADER_PARAMETER(float, SedCfBack)
	SHADER_PARAMETER(uint32, bVrBed)
	SHADER_PARAMETER(float, VrF25)
	SHADER_PARAMETER(uint32, bSedDiag)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag0RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag1RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag2RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag3RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag4RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag5RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag6RW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedDiag7RW)
	SHADER_PARAMETER(float, SedPhiCos)
	SHADER_PARAMETER(float, SedPhiSinW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FVector4f>, SedVPrevRW)
	SHADER_PARAMETER(float, SedAccTau)
	SHADER_PARAMETER(float, SedAccHMin)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, SedAccRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint32>, SortListRW)   // perf-01 c3: 재정렬할 칸 목록 · 개수 → SortRankCS (간접)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint32>, SortNumRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint32>, SortListRO)
	RDG_BUFFER_ACCESS(SortArgs, ERHIAccess::IndirectArgs)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FUintVector2>, SortCntRW)   // perf-01: SedCellCS 칸별 (Δb ≠ 0 호출 수, BSort 재정렬 수) — bSedDiag 일 때만 셈
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, ExportRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, WetRW)
	SHADER_PARAMETER(float, ExportDryRate)
	SHADER_PARAMETER(float, ExportDt)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, FoamRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, FoamRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, WPrevRW)
	SHADER_PARAMETER(uint32, bSus)
	SHADER_PARAMETER(float, SusAss)
	SHADER_PARAMETER(float, SusWs)
	SHADER_PARAMETER(float, SusD90)
	SHADER_PARAMETER(float, SusTsfac)
	SHADER_PARAMETER(float, SusTsmin)
	SHADER_PARAMETER(float, SusHmin)
	SHADER_PARAMETER(float, SusBackRatio)
	SHADER_PARAMETER(float, SusHdep)
	SHADER_PARAMETER(float, SusCmax)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, SusCRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, SusCRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, SusERO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, SusERW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, SedQRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, SedQRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, DBRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, DBRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, BCornerRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, B0RO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, BDelRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, BSortRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, URO)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, U0RO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, UOutRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, LevelRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, LevelRO)
	SHADER_PARAMETER(uint32, ColSel)      // perf-01 c11 마른 열 건너뛰기
	SHADER_PARAMETER(uint32, UpdProbe)    // perf-01 n20 측정 전용 (UPD_PROBE)
	SHADER_PARAMETER(uint32, SedInt)      // perf-01 b1 바닥 갱신 간격 (누적)
	SHADER_PARAMETER(uint32, bColScan)
	SHADER_PARAMETER(float, ColEps)
	SHADER_PARAMETER(uint32, ColMargin)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, ColRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ColRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, ColMinRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<uint>, ArgsRW)
	RDG_BUFFER_ACCESS(IndirectArgs, ERHIAccess::IndirectArgs)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, FaceXRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, IncRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, IncRO)
	SHADER_PARAMETER(uint32, bIncCached)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint2>, IncTab)
	SHADER_PARAMETER(uint32, IncTabM)
	SHADER_PARAMETER(float, IncTabDt)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, FaceYRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, FaceXRO)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, FaceYRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, DrainRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, DrainRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, AMaxRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, AMaxRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, TimeRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, TimeRO)
	SHADER_PARAMETER(uint32, bDispersive)
	SHADER_PARAMETER(float, BreakRatio)
	SHADER_PARAMETER(float, BreakStop)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, BrkRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, BrkRO)
	SHADER_PARAMETER(uint32, BreakMode)
	SHADER_PARAMETER(float, EddyDelta)
	SHADER_PARAMETER(float, BreakSlope)
	SHADER_PARAMETER(float, BreakEps)
	SHADER_PARAMETER(float, DispOffDepth)
	SHADER_PARAMETER(float, BreakTbrk)
	SHADER_PARAMETER(uint32, BreakRoller)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, BrkDiagRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, NuRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, NuRO)
	SHADER_PARAMETER(uint32, DispMode)
	SHADER_PARAMETER(uint32, LineAxis)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, DstRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, DstRO)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, UVRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, UVRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, FsPrevRW)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, FsTRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, FsTRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, DispRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, DispRO)
	SHADER_PARAMETER(uint32, NumIg)
	SHADER_PARAMETER(uint32, bNest)
	SHADER_PARAMETER(uint32, NestNY)
	SHADER_PARAMETER(float, NestDy)
	SHADER_PARAMETER(float, NestX)
	SHADER_PARAMETER(uint32, DispTaper)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, NestARO)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, NestBRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float4>, NestOutRW)
	SHADER_PARAMETER(uint32, bGround)
	SHADER_PARAMETER(float, GwK)
	SHADER_PARAMETER(float, GwPsi)
	SHADER_PARAMETER(float, GwNe)
	SHADER_PARAMETER(float, GwZaq)
	SHADER_PARAMETER(uint32, GwFixMask)
	SHADER_PARAMETER(float, GwFixL)
	SHADER_PARAMETER(float, GwFixR)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float2>, GwRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float2>, GwRW)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, GwQRO)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, GwQRW)
END_SHADER_PARAMETER_STRUCT()

// perf-01 c4: FaceX · FaceY 를 한 패스로 (1 = 합침, 0 = 예전 두 패스 — 같은 빌드에서 A/B 비교용)
static TAutoConsoleVariable<float> CVarSandGridSubMul(TEXT("r.SandGrid.SubMul"), 1.f, TEXT("SandGrid 서브스텝 수 K = ceil(프레임·A/Cfl·SubMul) + SubAdd (perf-01 k1, 기본 1 · 1). 1.25 · 1 = 예전 — 시간 다 쓴 뒤 Δt = 0 서브스텝이 패스를 다 돎. 1 · 0 은 모자란 프레임에 안쪽 · 바깥 시각이 어긋나 900 s 통계가 2 % 움직임"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSubAdd(TEXT("r.SandGrid.SubAdd"), 1, TEXT("SandGrid 서브스텝 K 의 더하는 수 (perf-01 k1)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<float> CVarSandGridCarry(TEXT("r.SandGrid.Carry"), 0.05f, TEXT("SandGrid 남은 시간을 다음 프레임으로 넘김 — 넘기는 상한 (s, 기본 0.05). 0 = 예전 (매 프레임 버림) (perf-01 k1)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSubSkip(TEXT("r.SandGrid.SubSkip"), 1, TEXT("SandGrid (perf-01 s1, 기본 1): 1 이면 시간 다 쓴 서브스텝 (Δt = 0) 에서 흐름 · 분산 · 지하수 패스가 바로 끝남. 상태를 번갈아 쓰는 Break · Tke · 퇴적 · Sus 는 그대로. 0 = 예전"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<float> CVarSandGridCflSumOuter(TEXT("r.SandGrid.CflSumOuter"), 0.f, TEXT("SandGrid 분산 (바깥) 격자의 CflSum (perf-01 o1, papers D-P9). 0 = 예전 min 꼴 Cfl 0.25"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<float> CVarSandGridCflSum(TEXT("r.SandGrid.CflSum"), 0.5f, TEXT("SandGrid (perf-01 f1, 기본 0.5): >0 이면 Δt = 값/(a_x/Δx + a_y/Δy) — KP07 Thm 3.1 증명을 축 가중 볼록 결합으로 (λa+μb ≤ 1/2). 0 = 예전 Cfl·min(Δx/a, Δy/b)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridFaceFuse(TEXT("r.SandGrid.FaceFuse"), 1, TEXT("SandGrid: FaceX/FaceY 를 한 패스로 (1) / 두 패스 (0)"), ECVF_RenderThreadSafe);
// perf-01 c8: x 줄 분산 풀이 (64 < NX <= 1024) 를 Thomas-PCR 혼합 (SolveHybCS) 으로. 0 = 예전 PCR · 1 = 혼합 (기본, O.SolveX 60 → 18 µs) · 2 = 둘 다 돌려 비교 (다르면 NaN, 결과는 예전 값)
// perf-01 c9: Drain 패스를 Update 안으로 (상류 칸 배수 Δt 를 그 자리에서) + 2 단계 Update 를 U0 제자리로 (UTmp · 복사 없음). 결과 비트까지 같음 (60 s 8 파일). 1 = 기본 (넓은 안쪽 서브스텝당 Update+Drain+복사 234 → 143 µs) · 0 = 예전
static TAutoConsoleVariable<int32> CVarSandGridUpdateFuse(TEXT("r.SandGrid.UpdateFuse"), 1, TEXT("SandGrid: Drain 을 Update 에 합침 + 2 단계 제자리 (1) / 예전 (0)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridLevelInU(TEXT("r.SandGrid.LevelInU"), 1, TEXT("SandGrid: Level 을 U.w 에 (1, FaceFuse · UpdateFuse 켜져 있을 때만 — 결과 같음) / 따로 버퍼 (0)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridColSkip(TEXT("r.SandGrid.ColSkip"), 1, TEXT("SandGrid: 얕은 물 격자 (안쪽) 마른 땅 쪽 열 건너뛰기 (1) / 끔 (0) — LevelInU 필요. 900 s 통계 · 지형 같은 범위 (perf-01 c11)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<float> CVarSandGridColEps(TEXT("r.SandGrid.ColEps"), 1e-6f, TEXT("SandGrid ColSkip: 젖음 문턱 h (m) — 0 이면 비트까지 같지만 ±1 ulp 땅 칸 때문에 거의 안 건너뜀. 1e-6 은 1 µm 막 차이로 반올림 수준만 달라짐"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridColMargin(TEXT("r.SandGrid.ColMargin"), 8, TEXT("SandGrid ColSkip: 젖은 칸 앞 여유 칸 수"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridFaceIn(TEXT("r.SandGrid.FaceIn"), 1, TEXT("SandGrid FaceXY: 격자 안쪽 그룹은 거울 · 유령 칸 · clamp 없는 경로 (1) / 모든 그룹 같은 경로 (0) — LevelInU 일 때 (perf-01 c18)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridUpdateIn(TEXT("r.SandGrid.UpdateIn"), 1, TEXT("SandGrid Update: 격자 안쪽 그룹은 Reconstruct 를 거울 · 유령 칸 · clamp 없는 경로로 (1) / 예전 (0) — LevelInU 일 때 (perf-01 c19)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridUpdProbe(TEXT("r.SandGrid.UpdProbe"), 0, TEXT("측정 전용 (perf-01 n20): 1 이면 1 단계 Update 뒤에 부분을 뺀 탐침 Update 5 개 (뺀 것 없음 · 원천 · 배수 · 마찰 · 셋 다) 를 더미 버퍼로 — 물리 그대로, 시간만"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSedBedTile(TEXT("r.SandGrid.SedBedTile"), 1, TEXT("SandGrid SedBed: groupshared 타일 (1) / 꼭짓점마다 직접 읽기 (0) — 결과 같음 (perf-01 c16)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridAsync(TEXT("r.SandGrid.Async"), 1, TEXT("SandGrid 패스를 장면 graph 안 async compute 로 (1) — 장면과 겹침, 화면 1 프레임 늦음. hook (EnableSceneHook) 없으면 (커맨드릿) 예전처럼 (perf-01 a1)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSedEvery(TEXT("r.SandGrid.SedEvery"), 4, TEXT("SandGrid 바닥 갱신 (SedBed · SedApply · SedCell) 을 서브스텝 N 번에 한 번 (프레임 마지막 서브스텝은 늘). q·Δt · 순 침식은 매 서브스텝 누적 → 모래 보존 (perf-01 b1, 900 s 같은 물리 · −0.18 ms). 1 = 예전"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridColSkipSed(TEXT("r.SandGrid.ColSkipSed"), 1, TEXT("SandGrid ColSkip: BoreTke · SedQ · Sus 도 마른 열 건너뛰기 (1) / 격자 전체 (0) — 결과 같음 (perf-01 c12)"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSolveHybY(TEXT("r.SandGrid.SolveHybY"), 1, TEXT("SandGrid: 주기 y 줄 풀이 PCR (0) / Thomas-PCR 혼합 · 이웃 줄 8 개 묶음 (1) / 비교 검사 (2) — perf-01 c13"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridEddyHybY(TEXT("r.SandGrid.EddyHybY"), 1, TEXT("SandGrid: y 줄 와점성 PCR (0) / Thomas-PCR 혼합 · 이웃 줄 8 개 묶음 (1) / 비교 검사 (2) — perf-01 c14"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridEddyHybX(TEXT("r.SandGrid.EddyHybX"), 1, TEXT("SandGrid: x 줄 와점성 PCR (0) / Thomas-PCR 혼합 (1) / 비교 검사 (2) — perf-01 c15"), ECVF_RenderThreadSafe);
static TAutoConsoleVariable<int32> CVarSandGridSolveHyb(TEXT("r.SandGrid.SolveHyb"), 1, TEXT("SandGrid: x 줄 풀이 PCR (0) / Thomas-PCR 혼합 (1) / 비교 검사 (2)"), ECVF_RenderThreadSafe);

#define GRID_SHADER(ClassName, EntryPoint) \
	class ClassName : public FGlobalShader \
	{ \
	public: \
		using FParameters = FSandGridParams; \
		DECLARE_GLOBAL_SHADER(ClassName); \
		SHADER_USE_PARAMETER_STRUCT(ClassName, FGlobalShader); \
		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) \
		{ \
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); \
		} \
	}; \
	IMPLEMENT_GLOBAL_SHADER(ClassName, "/Project/Private/SandGrid.usf", EntryPoint, SF_Compute);

// 줄 풀이 (SolveCS · EddyCS) 의 작은 그룹 변형 — 줄 하나 = 그룹 하나라 그룹 크기 ≥ 줄 길이. 64: 줄 ≤ 64 (바깥 y 줄 51 칸) · 512: 줄 ≤ 512 (바깥 340 m y 줄 340 칸, perf-01 p4 — 1024 그룹은 스레드 2/3 가 PCR 루프를 헛돔)
#define GRID_SHADER_LM(ClassName, EntryPoint, LineMax) 	class ClassName : public FGlobalShader 	{ 	public: 		using FParameters = FSandGridParams; 		DECLARE_GLOBAL_SHADER(ClassName); 		SHADER_USE_PARAMETER_STRUCT(ClassName, FGlobalShader); 		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) 		{ 			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); 		} 		static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env) 		{ 			FGlobalShader::ModifyCompilationEnvironment(Parameters, Env); 			Env.SetDefine(TEXT("LINE_MAX"), LineMax); 		} 	}; 	IMPLEMENT_GLOBAL_SHADER(ClassName, "/Project/Private/SandGrid.usf", EntryPoint, SF_Compute);

GRID_SHADER(FSandGridLevelCS,  "LevelCS")
GRID_SHADER(FSandGridFaceXCS,  "FaceXCS")
GRID_SHADER(FSandGridIncCS,    "IncCS")
GRID_SHADER(FSandGridFaceYCS,  "FaceYCS")
GRID_SHADER(FSandGridFaceXYCS, "FaceXYCS")
GRID_SHADER(FSandGridDtCS,     "DtCS")
GRID_SHADER(FSandGridTimeAddCS, "TimeAddCS")
GRID_SHADER(FSandGridSubLiveCS, "SubLiveCS")
GRID_SHADER(FSandGridDrainCS,  "DrainCS")
GRID_SHADER(FSandGridColArgsCS, "ColArgsCS")
GRID_SHADER(FSandGridUpdateCS, "UpdateCS")
class FSandGridUpdateFuseCS : public FGlobalShader   // perf-01 c9
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridUpdateFuseCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridUpdateFuseCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("UPDATE_FUSE"), 1);
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridUpdateFuseCS, "/Project/Private/SandGrid.usf", "UpdateCS", SF_Compute);
// perf-01 c10: Level 을 U.w 에 (LEVEL_IN_U) — Level · FaceXY · 합친 Update 셋이 같이 바뀐다
#define GRID_SHADER_LU(ClassName, EntryPoint) \
	class ClassName : public FGlobalShader \
	{ \
	public: \
		using FParameters = FSandGridParams; \
		DECLARE_GLOBAL_SHADER(ClassName); \
		SHADER_USE_PARAMETER_STRUCT(ClassName, FGlobalShader); \
		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); } \
		static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env) \
		{ \
			FGlobalShader::ModifyCompilationEnvironment(Parameters, Env); \
			Env.SetDefine(TEXT("LEVEL_IN_U"), 1); \
			Env.SetDefine(TEXT("UPDATE_FUSE"), 1); \
		} \
	}; \
	IMPLEMENT_GLOBAL_SHADER(ClassName, "/Project/Private/SandGrid.usf", EntryPoint, SF_Compute);
GRID_SHADER_LU(FSandGridLevelUCS,      "LevelCS")
GRID_SHADER_LU(FSandGridFaceXYUCS,     "FaceXYCS")
GRID_SHADER_LU(FSandGridUpdateFuseUCS, "UpdateCS")
// perf-01 c18 · c19: 안쪽 그룹 경로 (FACE_IN) — LU 와 같은 정의 + FACE_IN
#define GRID_SHADER_LUIN(ClassName, EntryPoint) 	class ClassName : public FGlobalShader 	{ 	public: 		using FParameters = FSandGridParams; 		DECLARE_GLOBAL_SHADER(ClassName); 		SHADER_USE_PARAMETER_STRUCT(ClassName, FGlobalShader); 		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); } 		static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env) 		{ 			FGlobalShader::ModifyCompilationEnvironment(Parameters, Env); 			Env.SetDefine(TEXT("LEVEL_IN_U"), 1); 			Env.SetDefine(TEXT("UPDATE_FUSE"), 1); 			Env.SetDefine(TEXT("FACE_IN"), 1); 		} 	}; 	IMPLEMENT_GLOBAL_SHADER(ClassName, "/Project/Private/SandGrid.usf", EntryPoint, SF_Compute);
GRID_SHADER_LUIN(FSandGridFaceXYInUCS,     "FaceXYCS")
GRID_SHADER_LUIN(FSandGridUpdateFuseInUCS, "UpdateCS")
// perf-01 n20 측정 전용: 부분을 뺀 Update 탐침 (UPD_PROBE) — 결과는 더미 버퍼로, 물리에 영향 없음
class FSandGridUpdateProbeCS : public FGlobalShader
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridUpdateProbeCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridUpdateProbeCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("LEVEL_IN_U"), 1);
		Env.SetDefine(TEXT("UPDATE_FUSE"), 1);
		Env.SetDefine(TEXT("FACE_IN"), 1);
		Env.SetDefine(TEXT("UPD_PROBE"), 1);
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridUpdateProbeCS, "/Project/Private/SandGrid.usf", "UpdateCS", SF_Compute);
GRID_SHADER(FSandGridBreakCS,  "BreakCS")
GRID_SHADER(FSandGridEddyCS,   "EddyCS")
GRID_SHADER(FSandGridRollerCS, "RollerCS")
GRID_SHADER(FSandGridTkeCS,    "TkeCS")
GRID_SHADER(FSandGridBoreTkeCS, "BoreTkeCS")
GRID_SHADER(FSandGridToUCS,    "ToUCS")
GRID_SHADER(FSandGridDispCS,   "DispCS")
GRID_SHADER(FSandGridSolveCS,  "SolveCS")
GRID_SHADER(FSandGridSortRankCS, "SortRankCS")
GRID_SHADER_LM(FSandGridSolve64CS, "SolveCS", 64)
GRID_SHADER_LM(FSandGridEddy64CS, "EddyCS", 64)
GRID_SHADER_LM(FSandGridSolve512CS, "SolveCS", 512)
GRID_SHADER_LM(FSandGridEddy512CS, "EddyCS", 512)
GRID_SHADER(FSandGridSolveLongCS, "SolveLongCS")   // x 줄 1024 < NX <= 2048 (CR 한 단계 + PCR, m3-log #83)
GRID_SHADER(FSandGridEddyLongCS, "EddyLongCS")
GRID_SHADER(FSandGridFixCS,    "FixCS")
GRID_SHADER(FSandGridSolveHybCS, "SolveHybCS")   // perf-01 c8 (HYB_T 128 · HYB_M 8 → x 줄 <= 1024)
class FSandGridSolveHybCheckCS : public FGlobalShader
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridSolveHybCheckCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridSolveHybCheckCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("HYB_CHECK"), 1);   // 1: 두 fp32 풀이 비교 · 2 · 3: 혼합 · 예전 PCR 을 배정도 Thomas 와 (HYB_TOLD × 줄 최대)
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridSolveHybCheckCS, "/Project/Private/SandGrid.usf", "SolveHybCS", SF_Compute);
GRID_SHADER(FSandGridSolveHybYCS, "SolveHybYCS")   // perf-01 c13 (주기 y 줄 <= 384, 이웃 x 줄 8 개 × 조각 48)
class FSandGridSolveHybYCheckCS : public FGlobalShader
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridSolveHybYCheckCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridSolveHybYCheckCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("HYBY_CHECK"), 1);
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridSolveHybYCheckCS, "/Project/Private/SandGrid.usf", "SolveHybYCS", SF_Compute);
GRID_SHADER(FSandGridEddyHybYCS, "EddyHybYCS")   // perf-01 c14
class FSandGridEddyHybYCheckCS : public FGlobalShader
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridEddyHybYCheckCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridEddyHybYCheckCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("HYBY_CHECK"), 1);
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridEddyHybYCheckCS, "/Project/Private/SandGrid.usf", "EddyHybYCS", SF_Compute);
GRID_SHADER(FSandGridEddyHybXCS, "EddyHybXCS")   // perf-01 c15
class FSandGridEddyHybXCheckCS : public FGlobalShader
{
public:
	using FParameters = FSandGridParams;
	DECLARE_GLOBAL_SHADER(FSandGridEddyHybXCheckCS);
	SHADER_USE_PARAMETER_STRUCT(FSandGridEddyHybXCheckCS, FGlobalShader);
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) { return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5); }
	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& Env)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, Env);
		Env.SetDefine(TEXT("HYB_CHECK"), 1);
	}
};
IMPLEMENT_GLOBAL_SHADER(FSandGridEddyHybXCheckCS, "/Project/Private/SandGrid.usf", "EddyHybXCS", SF_Compute);
GRID_SHADER(FSandGridNestCS,   "NestCS")
GRID_SHADER(FSandGridGwFluxCS, "GwFluxCS")
GRID_SHADER(FSandGridGwApplyCS, "GwApplyCS")
GRID_SHADER(FSandGridSedQCS,     "SedQCS")
GRID_SHADER(FSandGridExportCS,    "ExportCS")
GRID_SHADER(FSandGridSusCS,       "SusCS")
GRID_SHADER(FSandGridSedBedCS,   "SedBedCS")
GRID_SHADER(FSandGridSedBedTileCS, "SedBedTileCS")
GRID_SHADER(FSandGridSedApplyCS, "SedApplyCS")
GRID_SHADER(FSandGridSedClearCS, "SedClearCS")   // perf-01 b1
GRID_SHADER(FSandGridSortArgsCS, "SortArgsCS")   // perf-01 a1
GRID_SHADER(FSandGridSedCellCS,  "SedCellCS")
GRID_SHADER(FSandGridStampBedCS, "StampBedCS")
GRID_SHADER(FSandGridBedSetCS,   "BedSetCS")     // mp-01
GRID_SHADER(FSandGridReturnCS,   "ReturnCS")
GRID_SHADER(FSandGridStampWaterCS, "StampWaterCS")
GRID_SHADER(FSandGridOccCS, "OccCS")
GRID_SHADER(FSandGridStructCS, "StructCS")
GRID_SHADER(FSandGridLoadCS, "LoadCS")

struct FSandGridGpu::FState
{
	TRefCountPtr<FRDGPooledBuffer> SusC, SusC2, SusE, SedAcc, Wet, SortCnt;
	bool bSedIntPrev = false;   // perf-01 b1: 지난 서브스텝이 누적 모드였나 (켜는 순간 버퍼 비움)
	TRefCountPtr<FRDGPooledBuffer> SCorner, Occ, StructPos, Load, ReturnAcc, ReturnTot;   // M4 T2 — b_struct · 점유 비트 · 시험용 고정 위치
	FTextureRenderTargetResource* ExportRt = nullptr; float ExportDry = 0.f;   // T5
	TUniquePtr<FRHIGPUBufferReadback> RbW; bool bRbWBusy = false;              // 비동기 수면 (렌더 스레드)
	std::atomic<bool> bWantW{ false };
	FCriticalSection WLock; TArray<float> WReady; bool bWReady = false;
	TUniquePtr<FRHIGPUBufferReadback> RbBed; bool bRbBedBusy = false;        // mp-01 비동기 바닥
	std::atomic<bool> bWantBed{ false };
	FCriticalSection BedLock; TArray<float> BedReady; bool bBedReady = false;
	TRefCountPtr<FRDGPooledBuffer> BCorner, BSort, SedQ, SedVPrev, SedDiag0, SedDiag1, SedDiag2, SedDiag3, SedDiag4, SedDiag5, SedDiag6, SedDiag7, SedDB, SedB0, SedDel, U0, U1, Level, FX, FY, Drain, AMax, Time, Waves;
	TRefCountPtr<FRDGPooledBuffer> Dst, UV0, UV1, FsPrev, FsT, Disp;   // T3c 분산
	TRefCountPtr<FRDGPooledBuffer> Nu, BrkDiag, Tke, Tke2, Foam, Foam2, WPrev;                                // Kennedy 와점성 (D-M3-19)
	TRefCountPtr<FRDGPooledBuffer> Brk, BrkB;                         // 쇄파 상태 (지속, D-M3-17/18) — 핑퐁
	TRefCountPtr<FRDGPooledBuffer> IncTab;   // F4 경계 입사파 주기 표 (줄 j × 샘플 s → half η · u · v, j·M + s)
	uint32 IncTabM = 0; float IncTabDt = 0.f;
	TRefCountPtr<FRDGPooledBuffer> NestA, NestB, Inc;   // Inc: 바다 쪽 입사파 캐시 (줄마다, m3-plan p2)                      // T3c c4 nesting 스냅샷 (앞 · 뒤)
	TRefCountPtr<FRDGPooledBuffer> ColMin, Col, ColArgs;   // perf-01 c11 마른 열 건너뛰기
	TRefCountPtr<FRDGPooledBuffer> Gw, GwQ;                           // T3c c6 지하수 (η_gw, δ) · Darcy 순유입
	float GwZaq = 0.f;
	FRHIGPUBufferReadback DlGw{ TEXT("SandGrid.DlGw") };
	FRHIGPUBufferReadback DlNu{ TEXT("SandGrid.DlNu") };
	FRHIGPUBufferReadback DlDiag{ TEXT("SandGrid.DlDiag") };
	uint32 NumIg = 0;
	bool bNestPrimed = false;
	FRHIGPUBufferReadback DlU{ TEXT("SandGrid.DlU") }, DlTime{ TEXT("SandGrid.DlTime") };
	FRenderQueryRHIRef Ts[2];
	// 비동기 readback 링 (m3-plan p1): 매 Run 끝에 시간 버퍼 (16 B) 복사 · 타임스탬프 — 다음 Run 시작에 준비된 것만 읽는다 (기다리지 않음)
	static constexpr int32 NumRb = 3;
	TUniquePtr<FRHIGPUBufferReadback> Rb[NumRb];
	FRenderQueryRHIRef RbTs[NumRb][2];
	bool RbTsUsed[NumRb] = {};   // 그 칸의 Run 이 타임스탬프를 기록했나 — 비동기 (bAsync) 는 안 씀. 안 쓴 쿼리를 읽으면 D3D12 ensure (Query->SyncPoint)
	int32 RbHead = 0, RbCount = 0;   // 가장 오래된 진행 중 칸 · 진행 중 개수 (렌더 스레드만)
	std::atomic<float> AMaxSeen{ 0.f }, GpuMsSeen{ 0.f }, SimTimeSeen{ 0.f };   // 게임 스레드가 읽음
	// ui-02 t1 상태 묶음 (ui-02-impl.md Global Constraints 표) — 버퍼 표는 SnapList 한곳, 슬롯 · 내려받기 · 올리기가 같은 표를 돈다
	//   ⚠ 병합 점검 (ui-02-log.md "M5 병합 점검표"): 위에 새 지속 버퍼 (프레임을 넘어 값을 들고 가는 것) 또는 격자 CPU 상태를 더하면
	//   → SnapList 에 한 줄 (CPU 상태면 SnapCpuIO · GStCpuNames · GStNumCpu) + GStVersion 올림 → -savetest · -uiscript=undo,save 로 확인
	enum class ESnapN : uint8 { Cell, Cell64, Corner, Corner2, NestY, Time };
	enum class ESnapIf : uint8 { Always, Disp, Tke, Sus, Nest, Ground, WetDry };
	struct FSnapDesc { const TCHAR* Name; TRefCountPtr<FRDGPooledBuffer> FState::* Ptr; uint32 Stride; ESnapN Count; ESnapIf Cond; };
	struct FSnapEntry { const FSnapDesc* D; uint32 Bytes; };
	struct FSnapScalars { bool bNestPrimed = false, bSedIntPrev = false; float GwZaq = 0.f; };
	struct FSnapSlot { TArray<TRefCountPtr<FRDGPooledBuffer>> Bufs; FSnapScalars Sc; TUniquePtr<FRHIGPUBufferReadback> TimeRb; bool bTimeRb = false; };   // TimeRb: 뜬 순간 Time (복원 때 SimTimeSeen)
	struct FSnapCpu { float V[8] = {}; };
	static void SnapList(const FSandGridGpuInit& P, TArray<FSnapEntry>& Out);
	TArray<FSnapSlot> Snap;                                   // 렌더 스레드
	TArray<FSnapCpu> SnapCpu;                                 // 게임 스레드 (슬롯마다 CPU 상태)
	// ui-02 t5 받기 (렌더 스레드): 요청 순간 버퍼를 VRAM 에 얼려 두고 (DlStFrozen — 같은 순간), Poll 마다 8 MB 조각씩 readback (PCIe 로 77 MB 를 한 프레임에 옮기면 GPU +6 ms 끊김)
	struct FDlChunk { TUniquePtr<FRHIGPUBufferReadback> Rb; uint32 Bytes = 0; };
	TArray<TRefCountPtr<FRDGPooledBuffer>> DlStFrozen; TArray<uint32> DlStBytes; TArray<uint8> DlStBuf; TArray<FDlChunk> DlStChunks;
	int32 DlStIssue = 0; uint32 DlStIssueOff = 0; bool bDlStBusy = false, bDlStFail = false;
	bool bDlStWanted = false;                                 // 게임 스레드 (요청 ~ 받기)
	FCriticalSection StLock; TArray<uint8> StReady; bool bStReady = false, bStFailed = false;
	// ui-02 t2 상태 세대: 복원 · 올리기 때 게임 스레드가 올린다. Run 은 넣을 때 (게임 스레드) 값을 readback 에 붙이고, 지금 세대와 다른 결과 (복원 전 상태) 는 버린다
	std::atomic<uint32> StGen{ 0 };
	uint32 RbGen[NumRb] = {}; uint32 RbWGen = 0, RbBedGen = 0;   // 렌더 스레드
};

namespace
{
	// perf-01 a1: 격자 패스 큐 (render thread). async 모드에서 서브스텝 동안 AsyncCompute
	ERDGPassFlags GSandPass = ERDGPassFlags::Compute;
	struct FSandJob { uint64 Frame; TFunction<void(FRDGBuilder&)> Fn; };
	TArray<FSandJob> GSandJobs;                          // 장면 hook 이 장면 graph 에 넣을 프레임 작업
	TArray<TFunction<void(FRDGBuilder&)>> GSandPost;     // 장면 끝에 넣을 readback (graphics — 앞에 두면 그 자리에서 async 를 기다림)
	std::atomic<bool> GSandHooked{ false };
	void RunSandJobs(FRDGBuilder& G, uint64 Below)
	{
		int32 n = 0;
		while (n < GSandJobs.Num() && GSandJobs[n].Frame < Below) { GSandJobs[n].Fn(G); ++n; }
		GSandJobs.RemoveAt(0, n);
	}
	void RunSandPost(FRDGBuilder& G) { for (TFunction<void(FRDGBuilder&)>& F : GSandPost) { F(G); } GSandPost.Reset(); }

	class FSandGridSVE final : public FSceneViewExtensionBase
	{
	public:
		FSandGridSVE(const FAutoRegister& R) : FSceneViewExtensionBase(R) {}
		virtual void PreRenderViewFamily_RenderThread(FRDGBuilder& G, FSceneViewFamily& F) override
		{
			if (GSandJobs.IsEmpty() || F.Views.Num() == 0 || F.Views[0]->bIsSceneCapture || F.Views[0]->bIsReflectionCapture) { return; }
			RDG_EVENT_SCOPE(G, "SandGridAsync");
			RunSandJobs(G, MAX_uint64);
		}
		virtual void PostRenderViewFamily_RenderThread(FRDGBuilder& G, FSceneViewFamily& F) override
		{
			if (GSandPost.IsEmpty()) { return; }
			RDG_EVENT_SCOPE(G, "SandGridAsyncPost");
			RunSandPost(G);
		}
	};
	TSharedPtr<FSandGridSVE, ESPMode::ThreadSafe> GSandSVE;

	template <typename TShader>
	void AddGridPass(FRDGBuilder& GraphBuilder, FRDGEventName&& Name, const FGlobalShaderMap* ShaderMap, const FSandGridParams& Template, FIntVector Groups)
	{
		FSandGridParams* P = GraphBuilder.AllocParameters<FSandGridParams>();
		*P = Template;
		TShaderMapRef<TShader> Shader(ShaderMap);
		FComputeShaderUtils::AddPass(GraphBuilder, MoveTemp(Name), GSandPass, Shader, P, Groups);
	}
	// perf-01 c11: 간접 dispatch (Args 의 ArgOff 바이트부터 그룹 수)
	template <typename TShader>
	void AddGridPassInd(FRDGBuilder& GraphBuilder, FRDGEventName&& Name, const FGlobalShaderMap* ShaderMap, const FSandGridParams& Template, FRDGBufferRef Args, uint32 ArgOff)
	{
		FSandGridParams* P = GraphBuilder.AllocParameters<FSandGridParams>();
		*P = Template;
		P->IndirectArgs = Args;
		TShaderMapRef<TShader> Shader(ShaderMap);
		FComputeShaderUtils::AddPass(GraphBuilder, MoveTemp(Name), GSandPass, Shader, P, Args, ArgOff);
	}

	TRefCountPtr<FRDGPooledBuffer> MakeBuffer(FRDGBuilder& GraphBuilder, uint32 Stride, int32 Num, const TCHAR* Name, const void* Data = nullptr)
	{
		FRDGBufferRef B = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(Stride, FMath::Max(1, Num)), Name);
		if (Data) { GraphBuilder.QueueBufferUpload(B, Data, Stride * Num, ERDGInitialDataFlags::None); }
		else { AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(B), 0u); }
		return GraphBuilder.ConvertToExternalBuffer(B);
	}
}

FSandGridGpu::FSandGridGpu() : State(new FState) {}

namespace
{
	/** 장면 hook 이 아직 못 가져간 async 작업 · readback 을 지금 돌린다 (렌더 스레드) */
	void RunPendingSandJobs(FRHICommandListImmediate& RHICmdList)
	{
		if (GSandJobs.IsEmpty() && GSandPost.IsEmpty()) { return; }
		FRDGBuilder G(RHICmdList, RDG_EVENT_NAME("SandGridRunBeforeFree"));
		RunSandJobs(G, MAX_uint64); RunSandPost(G);
		G.Execute();
	}
}

void FSandGridGpu::FlushPendingJobs()
{
	ENQUEUE_RENDER_COMMAND(SandGridFlushJobs)([](FRHICommandListImmediate& RHICmdList) { RunPendingSandJobs(RHICmdList); });
	FlushRenderingCommands();
}

FSandGridGpu::~FSandGridGpu()
{
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridFree)([S](FRHICommandListImmediate& RHICmdList)
	{
		// ui-02 최종 리뷰 M1: 장면 hook 이 아직 못 가져간 async 작업 (장면을 안 그린 프레임 뒤 맵 바뀜) 은 S 를 날 포인터로 쥔다 — 지우기 전에 돌린다 (SandGridRunLate 와 같은 길)
		RunPendingSandJobs(RHICmdList);
		delete S;
	});
	FlushRenderingCommands();
}

void FSandGridGpu::Init(const FSandGridGpuInit& In)
{
	Params = In;
	TideBaseSea = In.SeaLevel; TideBaseDepth = In.BoundaryDepth;
	Params.SeaLevel += In.Tide; Params.BoundaryDepth += In.Tide;   // M5 E1
	if (Params.EpsDesing <= 0.f) { Params.EpsDesing = FMath::Pow(FMath::Min(In.Dx, In.Dy), 4.f); }   // KP 2007 은 max(Δx, Δy)⁴ — 비등방 (dy ≫ dx) 이면 h < dy 전부를 감쇠시키므로 작은 쪽 (papers D-M7-54)
	if (Params.bDispersive && (In.NX > 2048 || In.NY > 1024)) { UE_LOG(LogTemp, Error, TEXT("SandGrid: 분산은 x 줄 2048 · y 줄 1024 까지 (SolveCS · SolveLongCS) — 끔 (NX %d NY %d)"), In.NX, In.NY); Params.bDispersive = false; }
	const int32 N = In.NX * In.NY;
	TArray<FVector4f> U; U.SetNum(N);
	for (int32 k = 0; k < N; ++k) { U[k] = FVector4f(In.W[k], In.HU[k], In.HV[k], 0.f); }
	TArray<float> BC = In.BCorner;
	// 물가 칸 수면 표 (m3-plan p4): 칸마다 LevelCS 와 같은 8×8 이선형 바닥 표본을 정렬 — 바닥은 Init 뒤 고정
	TArray<float> BS;
	if (Params.bWetDry)
	{
		BS.SetNumUninitialized(N * 64);
		for (int32 j = 0; j < In.NY; ++j)
		for (int32 i = 0; i < In.NX; ++i)
		{
			const float b00 = BC[j * (In.NX + 1) + i], b10 = BC[j * (In.NX + 1) + i + 1], b01 = BC[(j + 1) * (In.NX + 1) + i], b11 = BC[(j + 1) * (In.NX + 1) + i + 1];
			float* Q = &BS[(j * In.NX + i) * 64];
			for (int32 b = 0; b < 8; ++b)
			for (int32 a = 0; a < 8; ++a)
			{
				const float u = (a + 0.5f) / 8.f, v = (b + 0.5f) / 8.f;
				Q[b * 8 + a] = (1 - u) * (1 - v) * b00 + u * (1 - v) * b10 + (1 - u) * v * b01 + u * v * b11;
			}
			std::sort(Q, Q + 64);
		}
	}
	else { BS.Init(0.f, 1); }
	// 입사 성분 표 — 성분마다 (a, ω, φ, k_y) · (u_n/η, v/η) (m3-plan c4). 위상속도: 분산이면 ω/k (Vasarmidis 2021), 아니면 √(gh₀)
	TArray<FVector4f> Wv;
	uint32 NumIg = 0;
	{
		const double G = In.Gravity, H0 = FMath::Max(1e-3, (double)In.BoundaryDepth);
		auto Kof = [&](double Om)
		{
			double K = Om / FMath::Sqrt(G * H0);
			if (Params.bDispersive) { for (int32 It = 0; It < 60; ++It) { K = Om * Om / (G * FMath::Tanh(K * H0)); } }
			return K;
		};
		struct FC { double A, Om, Ph, Kx, Ky, K, N; };
		TArray<FC> C;
		for (const FVector4f& W : In.Waves)
		{
			const double K = Kof(W.Y), S = FMath::Clamp(W.W / K, -1.0, 1.0), Cs = FMath::Sqrt(1.0 - S * S), Cp = W.Y / K;
			Wv.Add(W); Wv.Add(FVector4f((float)(Cp / H0 * Cs), (float)(Cp / H0 * S), 0.f, 0.f));
			C.Add({ W.X, W.Y, W.Z, -K * Cs, K * S, K, 0.5 * (1.0 + 2.0 * K * H0 / FMath::Sinh(2.0 * K * H0)) });
		}
		if (In.bBoundIg)
		{
			// 묶인 장주기파 쌍: η₃ = D·a₁a₂·cos(Δφ + Δk_y·y − Ωt), D = −g[n(K·k̂₁)(K·k̂₂) + (n − ½)K²]/(ghK² − Ω²) (LHS 1962 방향 일반화), u⃗₃ = η₃ΩK⃗/(hK²)
			struct FIgBin { double Om = 0, Ky = 0, Er = 0, Ei = 0, Ur = 0, Ui = 0, Vr = 0, Vi = 0; int32 Pairs = 0; };
			TMap<TPair<int64, int64>, FIgBin> Bins;
			for (int32 a = 0; a < C.Num(); ++a)
			for (int32 b = 0; b < C.Num(); ++b)
			{
				const FC& P1 = C[a]; const FC& P2 = C[b];
				if (P1.Om <= P2.Om) { continue; }
				const double Kx = P1.Kx - P2.Kx, Ky = P1.Ky - P2.Ky, K2 = Kx * Kx + Ky * Ky, Om = P1.Om - P2.Om;
				const double Den = G * H0 * K2 - Om * Om;
				if (K2 <= 0.0 || Den < 0.05 * G * H0 * K2) { continue; }   // 공명 (Ω/K → √(gh)) 근처는 뺀다
				if (Om < 2.0 * PI * 0.004) { continue; }   // IG 대역 하한 0.004 Hz (Bertin et al. 2018 ✓) — 더 느린 쌍은 기록 안에서 평균 수위 이동처럼 보인다 (m3-log #68, 등에너지에서 가까운 성분 쌍)
				if (In.IgFmax > 0.f && Om > 2.0 * PI * In.IgFmax) { continue; }
				const double Nm = 0.5 * (P1.N + P2.N);
				const double D = -G * (Nm * (Kx * P1.Kx + Ky * P1.Ky) / P1.K * (Kx * P2.Kx + Ky * P2.Ky) / P2.K + (Nm - 0.5) * K2) / Den;
				// 칸 (Ω, k_y) 에 복소수로 합침 — 주파수 격자 합성 (MakeWaves2) 이면 많은 쌍이 같은 칸, 이전 합성은 칸마다 쌍 하나 (결과 같음)
				const double Ph = P1.Ph - P2.Ph, Ar = D * P1.A * P2.A * FMath::Cos(Ph), Ai = D * P1.A * P2.A * FMath::Sin(Ph);
				const double Fu = Om * -Kx / (H0 * K2), Fv = Om * Ky / (H0 * K2);
				const TPair<int64, int64> Key(FMath::RoundToInt64(Om * 1e6), FMath::RoundToInt64(Ky * 1e6));
				FIgBin& Bn = Bins.FindOrAdd(Key);
				Bn.Om = Om; Bn.Ky = Ky; Bn.Er += Ar; Bn.Ei += Ai; Bn.Ur += Fu * Ar; Bn.Ui += Fu * Ai; Bn.Vr += Fv * Ar; Bn.Vi += Fv * Ai; ++Bn.Pairs;
			}
			// 셰이더 형식 (IG 항): (η_r, Ω, η_i, k_y) · (u_r, u_i, v_r, v_i), 위상 k_y·y − Ω t 에서 η = η_r cos − η_i sin (u · v 도 같은 꼴)
			int32 NPairs = 0;
			for (const auto& KV : Bins)
			{
				const FIgBin& Bn = KV.Value; NPairs += Bn.Pairs;
				Wv.Add(FVector4f((float)Bn.Er, (float)Bn.Om, (float)Bn.Ei, (float)Bn.Ky));
				Wv.Add(FVector4f((float)Bn.Ur, (float)Bn.Ui, (float)Bn.Vr, (float)Bn.Vi));
				++NumIg;
			}
			UE_LOG(LogTemp, Display, TEXT("SandGrid 묶인 IG: 성분 %d · 쌍 %d → 칸 %u (Ω 상한 %.3f Hz)"), C.Num(), NPairs, NumIg, In.IgFmax);
		}
	}
	if (Wv.Num() == 0) { Wv.Add(FVector4f(0, 0, 0, 0)); Wv.Add(FVector4f(0, 0, 0, 0)); }
	// F4 경계 입사파 주기 표 (papers D-M7-53): 주파수가 모두 m/T_c 면 신호는 T_c 주기 — 줄마다 복소 스펙트럼 C_m (η · u · v) 을 만들고
	// 길이 M FFT 로 X_s = Σ C_m e^{−i2πms/M} (= 시각 s·T_c/M 의 값). 셰이더는 Catmull-Rom 보간만
	TArray<FUintVector2> Tab; uint32 TabM = 0; float TabDt = 0.f;
	if (In.WaveTc > 0.f && In.bOpenEast && In.IgGain == 0.f && In.Waves.Num() > 0 && FMath::IsPowerOfTwo(In.IncTabM))
	{
		const double Tc = In.WaveTc, W0 = UE_TWO_PI / Tc; const int32 M = In.IncTabM, NYt = In.NY;
		struct FT { int32 m; double Ky, Er, Ei, Ur, Ui, Vr, Vi; };
		TArray<FT> Ts; double MaxOff = 0; int32 MaxM = 0;
		const int32 NT = Wv.Num() / 2;
		for (int32 n = 0; n < NT; ++n)
		{
			const FVector4f W = Wv[2 * n], F = Wv[2 * n + 1];
			const double m = W.Y / W0; const int32 mi = FMath::RoundToInt(m);
			MaxOff = FMath::Max(MaxOff, FMath::Abs(m - mi)); MaxM = FMath::Max(MaxM, mi);
			if (n < In.Waves.Num()) { const double c = FMath::Cos(W.Z), s = FMath::Sin(W.Z); Ts.Add({ mi, W.W, W.X * c, W.X * s, W.X * F.X * c, W.X * F.X * s, W.X * F.Y * c, W.X * F.Y * s }); }   // a·e^{iφ}
			else { Ts.Add({ mi, W.W, W.X, W.Z, F.X, F.Y, F.Z, F.W }); }   // IG 칸: η = Re[(η_r + iη_i) e^{i(k_y y − Ωt)}]
		}
		if (MaxOff > 1e-3 || 2 * MaxM >= M)
		{
			UE_LOG(LogTemp, Warning, TEXT("SandGrid 입사파 표: 주파수가 1/T_c 격자에서 벗어남 (최대 %.4f) 또는 M %d ≤ 2·%d — 직접 합으로"), MaxOff, M, MaxM);
		}
		else
		{
			const double T0 = FPlatformTime::Seconds();
			Tab.SetNumUninitialized(NYt * M); TabM = (uint32)M; TabDt = (float)(Tc / M);
			TArray<double> Tw; Tw.SetNum(M); for (int32 k = 0; k < M / 2; ++k) { Tw[2 * k] = FMath::Cos(UE_TWO_PI * k / M); Tw[2 * k + 1] = -FMath::Sin(UE_TWO_PI * k / M); }   // e^{−i2πk/M}
			std::atomic<int64> QErr{ 0 };
			const double Dyt = In.Dy;
			ParallelFor(NYt, [&](int32 j)
			{
				const double y = (j + 0.5) * Dyt;
				TArray<double> X[3]; for (TArray<double>& A : X) { A.Init(0.0, 2 * M); }
				for (const FT& T : Ts)
				{
					const double c = FMath::Cos(T.Ky * y), s = FMath::Sin(T.Ky * y);
					X[0][2 * T.m] += T.Er * c - T.Ei * s; X[0][2 * T.m + 1] += T.Er * s + T.Ei * c;
					X[1][2 * T.m] += T.Ur * c - T.Ui * s; X[1][2 * T.m + 1] += T.Ur * s + T.Ui * c;
					X[2][2 * T.m] += T.Vr * c - T.Vi * s; X[2][2 * T.m + 1] += T.Vr * s + T.Vi * c;
				}
				for (TArray<double>& A : X)
				{
					// 반복 radix-2 FFT (forward, e^{−i}) — 비트 뒤집기 후 나비
					for (int32 i = 1, r = 0; i < M; ++i) { int32 b = M >> 1; for (; r & b; b >>= 1) { r ^= b; } r ^= b; if (i < r) { Swap(A[2 * i], A[2 * r]); Swap(A[2 * i + 1], A[2 * r + 1]); } }
					for (int32 L = 2; L <= M; L <<= 1)
					{
						const int32 H = L >> 1, St = M / L;
						for (int32 i = 0; i < M; i += L)
						for (int32 k = 0; k < H; ++k)
						{
							const double wr = Tw[2 * k * St], wi = Tw[2 * k * St + 1];
							double* a = &A[2 * (i + k)]; double* b = &A[2 * (i + k + H)];
							const double tr = b[0] * wr - b[1] * wi, ti = b[0] * wi + b[1] * wr;
							b[0] = a[0] - tr; b[1] = a[1] - ti; a[0] += tr; a[1] += ti;
						}
					}
				}
				int64 Qe = 0;
				for (int32 s = 0; s < M; ++s)
				{
					const FFloat16 h0((float)X[0][2 * s]), h1((float)X[1][2 * s]), h2((float)X[2][2 * s]);
					Tab[j * M + s] = FUintVector2((uint32)h0.Encoded | ((uint32)h1.Encoded << 16), (uint32)h2.Encoded);
					Qe = FMath::Max(Qe, (int64)(FMath::Abs((double)h0.GetFloat() - X[0][2 * s]) * 1e7));
				}
				int64 Cur = QErr.load(); while (Qe > Cur && !QErr.compare_exchange_weak(Cur, Qe)) {}
			});
			UE_LOG(LogTemp, Display, TEXT("SandGrid 입사파 표: 줄 %d × 샘플 %d (T_c %.0f s · Δt %.3f s · 최고 m %d) · %.1f MB · half 최대 오차 η %.2f mm · %.2f s"),
				NYt, M, Tc, TabDt, MaxM, NYt * M * 8.0 / 1048576.0, QErr.load() * 1e-4, FPlatformTime::Seconds() - T0);
		}
	}
	if (Tab.Num() == 0) { Tab.Add(FUintVector2(0, 0)); }
	const int32 NestNY = In.NestOuter ? In.NestOuter->GetNY() : 1;
	FState* S = State;
	const int32 NX = In.NX, NY = In.NY;
	S->NumIg = NumIg; S->bNestPrimed = false; S->IncTabM = TabM; S->IncTabDt = TabDt;
	// c6 지하수: 처음 지하수면 = min(B, SeaLevel) (물 밑은 바닥에 닿아 연결), 대수층 바닥 = 최저 꼭짓점 − 1 m (m3-plan c6)
	TArray<FVector2f> Gw; Gw.SetNum(N);
	{
		float Bmin = BC.Num() ? BC[0] : 0.f;
		for (float V : BC) { Bmin = FMath::Min(Bmin, V); }
		S->GwZaq = FMath::IsNaN(In.GwZaqSet) ? Bmin - 1.f : In.GwZaqSet;
		for (int32 j = 0; j < NY; ++j)
		for (int32 i = 0; i < NX; ++i)
		{
			const float Bm = 0.25f * (BC[j * (NX + 1) + i] + BC[j * (NX + 1) + i + 1] + BC[(j + 1) * (NX + 1) + i] + BC[(j + 1) * (NX + 1) + i + 1]);
			Gw[j * NX + i] = FVector2f(In.GwInit.Num() == N ? In.GwInit[j * NX + i] : FMath::Min(Bm, Params.SeaLevel), 0.f);
		}
	}
	ENQUEUE_RENDER_COMMAND(SandGridInit)([S, U = MoveTemp(U), BC = MoveTemp(BC), BS = MoveTemp(BS), Wv = MoveTemp(Wv), Tab = MoveTemp(Tab), Gw = MoveTemp(Gw), N, NX, NY, NestNY](FRHICommandListImmediate& RHICmdList)
	{
		FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridInit"));
		S->BCorner = MakeBuffer(GraphBuilder, sizeof(float), BC.Num(), TEXT("SandGrid.BCorner"), BC.GetData());
		S->BSort = MakeBuffer(GraphBuilder, sizeof(float), BS.Num(), TEXT("SandGrid.BSort"), BS.GetData());
		S->SedQ = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.SedQ"));
		{ TArray<FVector4f> Vp; Vp.Init(FVector4f(3.4e38f, 0.f, 0.f, 0.f), N); S->SedVPrev = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedVPrev"), Vp.GetData()); Vp.Init(FVector4f(0.f, 0.f, 0.f, 0.f), N); S->SedDiag0 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag0"), Vp.GetData()); S->SedDiag1 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag1"), Vp.GetData()); S->SedDiag2 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag2"), Vp.GetData()); S->SedDiag3 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag3"), Vp.GetData()); S->SedDiag4 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag4"), Vp.GetData()); S->SedDiag5 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag5"), Vp.GetData()); S->SedDiag6 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag6"), Vp.GetData()); S->SedDiag7 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.SedDiag7"), Vp.GetData()); }
		{ TArray<float> Z; Z.Init(0.f, N); S->SusC = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.SusC"), Z.GetData()); S->SusC2 = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.SusC2"), Z.GetData()); S->SusE = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.SusE"), Z.GetData()); S->SedAcc = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.SedAcc"), Z.GetData()); S->Wet = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Wet"), Z.GetData()); }
		S->SedDB = MakeBuffer(GraphBuilder, sizeof(float), BC.Num(), TEXT("SandGrid.SedDB"));
		S->SedB0 = MakeBuffer(GraphBuilder, sizeof(float), BC.Num(), TEXT("SandGrid.SedB0"), BC.GetData());
		{ TArray<float> Z; Z.Init(0.f, BC.Num()); S->SedDel = MakeBuffer(GraphBuilder, sizeof(float), BC.Num(), TEXT("SandGrid.SedDel"), Z.GetData()); S->SCorner = MakeBuffer(GraphBuilder, sizeof(float), BC.Num(), TEXT("SandGrid.SCorner"), Z.GetData()); }
		{ TArray<FVector2f> Z; Z.Init(FVector2f::ZeroVector, N); S->Load = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.Load"), Z.GetData()); }
		{ TArray<FUintVector2> Z; Z.Init(FUintVector2(0, 0), N); S->SortCnt = MakeBuffer(GraphBuilder, sizeof(FUintVector2), N, TEXT("SandGrid.SortCnt"), Z.GetData()); }
		{ TArray<uint32> Z; Z.Init(0u, BC.Num()); S->ReturnAcc = MakeBuffer(GraphBuilder, sizeof(uint32), Z.Num(), TEXT("SandGrid.ReturnAcc"), Z.GetData()); S->ReturnTot = MakeBuffer(GraphBuilder, sizeof(uint32), Z.Num(), TEXT("SandGrid.ReturnTot"), Z.GetData()); }
		{ TArray<uint32> Z; Z.Init(0u, 2 * BC.Num()); S->Occ = MakeBuffer(GraphBuilder, sizeof(uint32), Z.Num(), TEXT("SandGrid.Occ"), Z.GetData()); }
		S->U0 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.U0"), U.GetData());
		S->U1 = MakeBuffer(GraphBuilder, sizeof(FVector4f), N, TEXT("SandGrid.U1"));
		S->Level = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.Level"));
		S->FX = MakeBuffer(GraphBuilder, sizeof(FVector4f), (NX + 1) * NY, TEXT("SandGrid.FaceX"));
		S->FY = MakeBuffer(GraphBuilder, sizeof(FVector4f), NX * (NY + 1), TEXT("SandGrid.FaceY"));
		S->Drain = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Drain"));
		S->AMax = MakeBuffer(GraphBuilder, sizeof(uint32), 2, TEXT("SandGrid.AMax"));
		{ const uint32 C0[3] = { 0xFFFFFFFFu, 0u, 0u }; S->ColMin = MakeBuffer(GraphBuilder, sizeof(uint32), 1, TEXT("SandGrid.ColMin"), C0); S->Col = MakeBuffer(GraphBuilder, sizeof(uint32), 3, TEXT("SandGrid.Col")); }
		{ FRDGBufferRef A = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateIndirectDesc<FRHIDispatchIndirectParameters>(3), TEXT("SandGrid.ColArgs")); AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(A, PF_R32_UINT), 0u); S->ColArgs = GraphBuilder.ConvertToExternalBuffer(A); }
		S->Time = MakeBuffer(GraphBuilder, sizeof(float), 6, TEXT("SandGrid.Time"));
		S->Dst = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Dst"));
		{ TArray<FVector2f> Z; Z.SetNum(N); for (int32 k = 0; k < N; ++k) { Z[k] = FVector2f(0.f, U[k].X); } S->Brk = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.Brk"), Z.GetData()); S->BrkB = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.BrkB"), Z.GetData()); }
		{ TArray<FVector2f> Zd; Zd.Init(FVector2f::ZeroVector, N); S->BrkDiag = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.BrkDiag"), Zd.GetData()); }
		S->Nu = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Nu"));
		{ TArray<float> Z0; Z0.Init(0.f, N); S->Tke = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Tke"), Z0.GetData()); S->Tke2 = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Tke2"), Z0.GetData()); S->Foam = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Foam"), Z0.GetData()); S->Foam2 = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.Foam2"), Z0.GetData()); TArray<float> Wn; Wn.Init(-1e9f, N); S->WPrev = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.WPrev"), Wn.GetData()); }
		S->UV0 = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.UV0"));
		S->UV1 = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.UV1"));
		S->FsPrev = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.FsPrev"));
		S->FsT = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.FsT"));
		S->Disp = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.Disp"));
		S->Waves = MakeBuffer(GraphBuilder, sizeof(FVector4f), Wv.Num(), TEXT("SandGrid.Waves"), Wv.GetData());
		S->NestA = MakeBuffer(GraphBuilder, sizeof(FVector4f), NestNY, TEXT("SandGrid.NestA"));
		S->NestB = MakeBuffer(GraphBuilder, sizeof(FVector4f), NestNY, TEXT("SandGrid.NestB"));
		S->Inc = MakeBuffer(GraphBuilder, sizeof(FVector4f), NY, TEXT("SandGrid.Inc"));
		S->IncTab = MakeBuffer(GraphBuilder, sizeof(FUintVector2), Tab.Num(), TEXT("SandGrid.IncTab"), Tab.GetData());
		S->Gw = MakeBuffer(GraphBuilder, sizeof(FVector2f), N, TEXT("SandGrid.Gw"), Gw.GetData());
		S->GwQ = MakeBuffer(GraphBuilder, sizeof(float), N, TEXT("SandGrid.GwQ"));
		GraphBuilder.Execute();
		if (!S->Ts[0].IsValid()) { for (FRenderQueryRHIRef& Q : S->Ts) { Q = RHICreateRenderQuery(RQT_AbsoluteTime); } }
		for (int32 r = 0; r < FState::NumRb; ++r)
		{
			if (!S->Rb[r].IsValid()) { S->Rb[r] = MakeUnique<FRHIGPUBufferReadback>(TEXT("SandGrid.RbTime")); }
			for (FRenderQueryRHIRef& Q : S->RbTs[r]) { if (!Q.IsValid()) { Q = RHICreateRenderQuery(RQT_AbsoluteTime); } }
		}
	});
	FlushRenderingCommands();
	Params.BCorner.Empty(); Params.W.Empty(); Params.HU.Empty(); Params.HV.Empty(); Params.GwInit.Empty();   // Waves 는 둔다 (NumWaves)
}

void FSandGridGpu::SetExportTarget(FTextureRenderTargetResource* Rt, float DryRatePerFrame)
{
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridSetExport)([S, Rt, DryRatePerFrame](FRHICommandListImmediate&) { S->ExportRt = Rt; S->ExportDry = DryRatePerFrame; });
}
void FSandGridGpu::RequestW() { State->bWantW.store(true, std::memory_order_relaxed); }
bool FSandGridGpu::PollW(TArray<float>& OutW)
{
	FScopeLock L(&State->WLock);
	if (!State->bWReady) { return false; }
	OutW = MoveTemp(State->WReady); State->WReady.Reset(); State->bWReady = false;
	return true;
}
void FSandGridGpu::RequestBed() { State->bWantBed.store(true, std::memory_order_relaxed); }
bool FSandGridGpu::PollBed(TArray<float>& OutBCorner)
{
	FScopeLock L(&State->BedLock);
	if (!State->bBedReady) { return false; }
	OutBCorner = MoveTemp(State->BedReady); State->BedReady.Reset(); State->bBedReady = false;
	return true;
}
void FSandGridGpu::UploadBedPatch(const TArray<float>& BCorner, const TArray<int32>& Tiles, int32 Tile)
{
	const int32 NXc = Params.NX + 1, NYc = Params.NY + 1, NTX = FMath::DivideAndRoundUp(NXc, Tile);
	check(BCorner.Num() == NXc * NYc);
	for (const int32 T : Tiles)
	{
		const int32 tx = T % NTX, ty = T / NTX;
		for (int32 j = ty * Tile; j < FMath::Min((ty + 1) * Tile, NYc); ++j)
		for (int32 i = tx * Tile; i < FMath::Min((tx + 1) * Tile, NXc); ++i)
		{
			PendingBedPatch.Add(j * NXc + i, BCorner[j * NXc + i]);
			if (Params.bPeriodicY && j == 0) { PendingBedPatch.Add(Params.NY * NXc + i, BCorner[i]); }   // 줄 NY = 줄 0
		}
	}
}
TRefCountPtr<FRDGPooledBuffer> FSandGridGpu::GetBedBuffer() const { return State->BCorner; }
TRefCountPtr<FRDGPooledBuffer> FSandGridGpu::GetStructBuffer() const { return State->SCorner; }
TRefCountPtr<FRDGPooledBuffer> FSandGridGpu::GetWaterBuffer() const { return State->U0; }
TRefCountPtr<FRDGPooledBuffer> FSandGridGpu::GetLoadBuffer() const { return State->Load; }
TRefCountPtr<FRDGPooledBuffer> FSandGridGpu::GetReturnBuffer() const { return State->ReturnAcc; }
void FSandGridGpu::DownloadReturnTot(TArray<uint32>& Out) const
{
	const int32 N = (Params.NX + 1) * (Params.NY + 1);
	Out.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadRet)([S, N, &Out](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlRet"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadRet"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(S->ReturnTot), N * sizeof(uint32));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(uint32))) { FMemory::Memcpy(Out.GetData(), Src, N * sizeof(uint32)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}
void FSandGridGpu::DownloadSortCnt(TArray<FUintVector2>& Out) const
{
	const int32 N = Params.NX * Params.NY;
	Out.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadSortCnt)([S, N, &Out](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlSortCnt"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadSortCnt"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(S->SortCnt), N * sizeof(FUintVector2));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(FUintVector2))) { FMemory::Memcpy(Out.GetData(), Src, N * sizeof(FUintVector2)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}
void FSandGridGpu::DownloadLoad(TArray<FVector2f>& Out) const
{
	const int32 N = Params.NX * Params.NY;
	Out.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadLoad)([S, N, &Out](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlLoad"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadLoad"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(S->Load), N * sizeof(FVector2f));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(FVector2f))) { FMemory::Memcpy(Out.GetData(), Src, N * sizeof(FVector2f)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}
void FSandGridGpu::SetStructSource(const FSandGpuSim* Sim, const FStructMap& Map)
{
	StructSim = Sim; StructMap = Map;
	bStruct = true;   // nullptr 이면 다음 Run 에서 b_struct 를 0 으로 한 번 더 돈다
	StructUpload.Reset(); bStructUpload = false;
}
void FSandGridGpu::SetStructPositions(const TArray<FVector4f>& Pos, const FStructMap& Map)
{
	StructSim = nullptr; StructMap = Map; bStruct = true;
	StructUpload = Pos; bStructUpload = true;
}
float FSandGridGpu::LastSimTime() const { return State->SimTimeSeen.load(std::memory_order_relaxed); }
float FSandGridGpu::LastGpuMs() const { return State ? State->GpuMsSeen.load(std::memory_order_relaxed) : 0.f; }

void FSandGridGpu::QueueStamp(float X, float Y, float Radius, float Volume, bool bWater)
{
	// 정규화: 셰이더와 같은 표본 (바닥 = 꼭짓점, 물 = 칸 중심) 의 √(R² − r²) 합. 주기 y 면 꼭짓점 줄 NY 는 줄 0 과 같아 뺀다
	const float Off = bWater ? 0.5f : 0.f;
	const int32 Imax = bWater ? Params.NX - 1 : Params.NX, Jmax = (bWater || Params.bPeriodicY) ? Params.NY - 1 : Params.NY;
	const float Ly = Params.NY * Params.Dy;
	double Sum = 0.0;
	for (int32 j = 0; j <= Jmax; ++j)
	{
		float Ry = FMath::Abs((j + Off) * Params.Dy - Y);
		if (Params.bPeriodicY) { Ry = FMath::Min(Ry, Ly - Ry); }
		if (Ry >= Radius) { continue; }
		const int32 I0 = FMath::Max(0, FMath::FloorToInt((X - Radius) / Params.Dx - Off)), I1 = FMath::Min(Imax, FMath::CeilToInt((X + Radius) / Params.Dx - Off));
		for (int32 i = I0; i <= I1; ++i)
		{
			const float Rx = (i + Off) * Params.Dx - X, Q = Radius * Radius - Rx * Rx - Ry * Ry;
			if (Q > 0.f) { Sum += FMath::Sqrt(Q); }
		}
	}
	if (Sum <= 0.0) { return; }
	PendingStamps.Add(FVector4f(X, Y, Radius, bWater ? 1.f : 0.f));
	PendingStamps.Add(FVector4f((float)(Volume / (Sum * Params.Dx * Params.Dy)), 0.f, 0.f, 0.f));
}
void FSandGridGpu::QueueBedStamp(float X, float Y, float Radius, float Volume) { QueueStamp(X, Y, Radius, Volume, false); }

// SandGrid.usf ShovelShape 와 같은 식
static float ShovelShape(float U, float V, float A, float B)
{
	const float S = U / B, T = V / A;
	const float Q = 1.f - T * T - (S > 0.f ? S * S : FMath::Pow(S, 6.f));
	return Q > 0.f ? FMath::Sqrt(Q) : 0.f;
}

float FSandGridGpu::QueueBedShovel(float X, float Y, FVector2f Dir, float HalfW, float HalfL, float Depth, float MaxVolume)
{
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero() || Depth <= 0.f || HalfW <= 0.f || HalfL <= 0.f) { return 0.f; }
	// 판 부피 = 깊이 × 꼭짓점 표본 합 × 칸 넓이 (셰이더와 같은 표본 · 주기 y 줄 NY 는 줄 0 과 같아 뺀다)
	const int32 Jmax = Params.bPeriodicY ? Params.NY - 1 : Params.NY;
	const float Ly = Params.NY * Params.Dy, Ext = FMath::Max(HalfW, HalfL);
	double Sum = 0.0;
	for (int32 j = 0; j <= Jmax; ++j)
	{
		float Ry = j * Params.Dy - Y;
		if (Params.bPeriodicY) { Ry -= Ly * FMath::RoundToFloat(Ry / Ly); }
		if (FMath::Abs(Ry) >= Ext) { continue; }
		const int32 I0 = FMath::Max(0, FMath::FloorToInt((X - Ext) / Params.Dx)), I1 = FMath::Min(Params.NX, FMath::CeilToInt((X + Ext) / Params.Dx));
		for (int32 i = I0; i <= I1; ++i)
		{
			const FVector2f R(i * Params.Dx - X, Ry);
			Sum += ShovelShape(FVector2f::DotProduct(R, Dir), FVector2f::DotProduct(R, FVector2f(-Dir.Y, Dir.X)), HalfW, HalfL);
		}
	}
	if (Sum <= 0.0) { return 0.f; }
	Depth = FMath::Min(Depth, (float)(MaxVolume / (Sum * Params.Dx * Params.Dy)));   // 손에 남은 자리만큼만 — 얕게 뜬다
	if (Depth <= 0.f) { return 0.f; }
	PendingStamps.Add(FVector4f(X, Y, HalfW, 2.f));
	PendingStamps.Add(FVector4f(-Depth, Dir.X, Dir.Y, HalfL));
	return (float)(Depth * Sum * Params.Dx * Params.Dy);
}
void FSandGridGpu::QueueWaterStamp(float X, float Y, float Radius, float Volume) { QueueStamp(X, Y, Radius, Volume, true); }

void FSandGridGpu::EnableSceneHook()
{
	if (!GSandSVE.IsValid()) { GSandSVE = FSceneViewExtensions::NewExtension<FSandGridSVE>(); }
	GSandHooked = true;
}

void FSandGridGpu::StepFixed(float Dt, int32 NumSteps) { Run(true, Dt, NumSteps); }
void FSandGridGpu::Advance(float FrameTime, int32 MaxSub)
{
	// 서브스텝 수 = 지난 Advance 의 최대 파속으로 CFL 에 맞춰 (+25% · +1). 모자라면 시뮬 시간이 프레임보다 조금 늦을 뿐 (GPU 가 Δt 를 CFL 로 자른다)
	int32 K = MaxSub;
	const float AMax = State->AMaxSeen.load(std::memory_order_relaxed);   // 비동기 readback (1~3 프레임 전) 또는 동기 Download
	if (AMax > 0.f) { LastAMax = AMax; }
	if (LastAMax > 0.f) { K = FMath::Clamp(FMath::CeilToInt(FrameTime * LastAMax / Params.Cfl * CVarSandGridSubMul.GetValueOnGameThread()) + CVarSandGridSubAdd.GetValueOnGameThread(), 1, MaxSub); }
	LastSubsteps = K;
	Run(false, FrameTime, K);
}

void FSandGridGpu::Run(bool bFixed, float DtOrFrame, int32 NumSub)
{
	FState* S = State;
	const FSandGridGpuInit P = Params;
	FState* OS = P.NestOuter ? P.NestOuter->State : nullptr;
	const FSandGridGpuInit OP = P.NestOuter ? P.NestOuter->Params : FSandGridGpuInit();
	// M4 T2 마스크 — 위치 출처 (시뮬 / 시험 고정 배열). 출처가 비면 이번 한 번 돌아 0 으로 만들고 끈다
	const bool bDoStruct = bStruct;
	const FSandGpuSim* Sim = StructSim;
	const FStructMap Sm = StructMap;
	const int32 StructN = Sim ? Sim->NumParticles() : StructUpload.Num();
	TArray<FVector4f> SUp; const bool bSUp = bStructUpload;
	if (bStructUpload) { SUp = StructUpload; bStructUpload = false; }
	if (StructN == 0) { bStruct = false; }
	const float RetScale = ReturnScale;
	const uint64 Frame = GFrameCounter;
	TArray<FVector2f> PatchArr;   // mp-01 바닥 패치 (꼭짓점 번호 · 값) — 번호는 float 로 (< 2^24 이라 정확)
	for (const TPair<int32, float>& E : PendingBedPatch) { PatchArr.Add(FVector2f((float)E.Key, E.Value)); }
	PendingBedPatch.Reset();
	const float SetT = PendingSetTime; PendingSetTime = -1.f;   // mp-01 t6: 늦은 접속 시간 맞춤 (한 번)
	const uint32 Gen = S->StGen.load(std::memory_order_relaxed);   // ui-02 t2: 이 Run 의 readback 세대
	ENQUEUE_RENDER_COMMAND(SandGridRun)([S, P, OS, OP, bFixed, DtOrFrame, NumSub, SetT, Gen, Stamps = MoveTemp(PendingStamps), Patch = MoveTemp(PatchArr), bDoStruct, RetScale, Sim, Sm, StructN, SUp = MoveTemp(SUp), bSUp, Frame](FRHICommandListImmediate& RHICmdList)
	{
		const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
		// 지난 Run 들의 readback 중 준비된 것 (오래된 순) 만 읽는다 — GPU 를 기다리지 않음 (m3-plan p1).
		// 다만 링이 차면 (GPU 가 NumRb 프레임 뒤처짐) 가장 오래된 것이 끝날 때까지 기다린다 — 프레임 속도 제한. 안 그러면 CPU 가
		// 수백 프레임 앞서 나가 임시 버퍼가 쌓여 GPU 메모리가 바닥난다 (p8, E_OUTOFMEMORY)
		if (S->RbCount == FState::NumRb) { TRACE_CPUPROFILER_EVENT_SCOPE(SandGridWaitRb); RHICmdList.SubmitCommandsHint(); while (!S->Rb[S->RbHead]->IsReady()) { FPlatformProcess::SleepNoStats(0.f); } }
		while (S->RbCount > 0 && S->Rb[S->RbHead]->IsReady())
		{
			const int32 h = S->RbHead;
			float Tv[4] = {};
			if (const void* Src = S->Rb[h]->Lock(4 * sizeof(float))) { FMemory::Memcpy(Tv, Src, 4 * sizeof(float)); }
			S->Rb[h]->Unlock();
			if (S->RbGen[h] == S->StGen.load(std::memory_order_relaxed)) { S->AMaxSeen.store(Tv[3], std::memory_order_relaxed); S->SimTimeSeen.store(Tv[2], std::memory_order_relaxed); }   // ui-02 t2: 복원 전 세대는 버림
			uint64 A = 0, Bt = 0;
			if (S->RbTsUsed[h] && RHIGetRenderQueryResult(S->RbTs[h][0].GetReference(), A, false) && RHIGetRenderQueryResult(S->RbTs[h][1].GetReference(), Bt, false)) { S->GpuMsSeen.store((float)(Bt - A) * 0.001f, std::memory_order_relaxed); }
			S->RbHead = (h + 1) % FState::NumRb; --S->RbCount;
		}
		if (S->bRbBedBusy && S->RbBed->IsReady())
		{
			const int32 Nc = (P.NX + 1) * (P.NY + 1);
			const bool bBedGen = S->RbBedGen == S->StGen.load(std::memory_order_relaxed);   // ui-02 t2: 복원 전 바닥이면 버리고 다시 요청
			if (!bBedGen) { S->bWantBed.store(true, std::memory_order_relaxed); }
			if (const float* Src = (const float*)S->RbBed->Lock(Nc * sizeof(float)); Src && bBedGen)
			{
				FScopeLock L(&S->BedLock);
				S->BedReady.SetNumUninitialized(Nc);
				FMemory::Memcpy(S->BedReady.GetData(), Src, Nc * sizeof(float));
				S->bBedReady = true;
			}
			S->RbBed->Unlock();
			S->bRbBedBusy = false;
		}
		if (S->bRbWBusy && S->RbW->IsReady())
		{
			const int32 Nw = P.NX * P.NY;
			const bool bWGen = S->RbWGen == S->StGen.load(std::memory_order_relaxed);   // ui-02 t2: 복원 전 수면이면 버리고 다시 요청
			if (!bWGen) { S->bWantW.store(true, std::memory_order_relaxed); }
			if (const FVector4f* Src = (const FVector4f*)S->RbW->Lock(Nw * sizeof(FVector4f)); Src && bWGen)
			{
				FScopeLock L(&S->WLock);
				S->WReady.SetNumUninitialized(Nw);
				for (int32 k = 0; k < Nw; ++k) { S->WReady[k] = Src[k].X; }
				S->bWReady = true;
			}
			S->RbW->Unlock();
			S->bRbWBusy = false;
		}
		const int32 Wr = S->RbCount < FState::NumRb ? (S->RbHead + S->RbCount) % FState::NumRb : -1;   // 링이 차면 이번엔 readback 안 함
		// perf-01 a1: async — 지난 프레임에 장면 hook 이 못 가져간 작업 (장면을 안 그린 프레임) 은 여기서 따로 실행
		const bool bAsync = CVarSandGridAsync.GetValueOnRenderThread() != 0 && GSandHooked.load();
		if (!GSandJobs.IsEmpty() && GSandJobs[0].Frame < Frame)
		{
			FRDGBuilder G(RHICmdList, RDG_EVENT_NAME("SandGridRunLate"));
			RunSandJobs(G, Frame); RunSandPost(G);
			G.Execute();
		}
		auto Build = [=](FRDGBuilder& GraphBuilder)
		{
			FRDGBufferRef BC = GraphBuilder.RegisterExternalBuffer(S->BCorner);
			FRDGBufferRef U0 = GraphBuilder.RegisterExternalBuffer(S->U0), U1 = GraphBuilder.RegisterExternalBuffer(S->U1);
			FRDGBufferRef Lv = GraphBuilder.RegisterExternalBuffer(S->Level);
			FRDGBufferRef FX = GraphBuilder.RegisterExternalBuffer(S->FX), FY = GraphBuilder.RegisterExternalBuffer(S->FY);
			FRDGBufferRef Dr = GraphBuilder.RegisterExternalBuffer(S->Drain);
			FRDGBufferRef AM = GraphBuilder.RegisterExternalBuffer(S->AMax);
			FRDGBufferRef Tm = GraphBuilder.RegisterExternalBuffer(S->Time);
			FRDGBufferRef CMin = GraphBuilder.RegisterExternalBuffer(S->ColMin), Col = GraphBuilder.RegisterExternalBuffer(S->Col), CArgs = GraphBuilder.RegisterExternalBuffer(S->ColArgs);
			{
				// 남은 시간 = 이번 프레임 (적응) — [0][1] 만 바꾸고 [2] 누적은 둔다
				const float Init2[4] = { 0.f, bFixed ? 0.f : DtOrFrame, -1.f, 0.f };   // [2] 은 아래 복사에서 빼고 [3] 최대 파속은 0 으로
				FRDGBufferRef T2 = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(float), 4), TEXT("SandGrid.TimeInit"));
				GraphBuilder.QueueBufferUpload(T2, Init2, sizeof(Init2), ERDGInitialDataFlags::None);
				const float Carry = bFixed ? 0.f : CVarSandGridCarry.GetValueOnRenderThread();
				if (Carry > 0.f)
				{
					// perf-01 k1: 남은 시간 넘김 — K 를 딱 맞게 잡아도 시간을 잃지 않는다
					FSandGridParams Ta; Ta.TimeRW = GraphBuilder.CreateUAV(Tm);
					Ta.FrameAdd = DtOrFrame;
					Ta.CarryMax = Carry;
					AddGridPass<FSandGridTimeAddCS>(GraphBuilder, RDG_EVENT_NAME("SandGridTimeAdd"), ShaderMap, Ta, FIntVector(1, 1, 1));
				}
				else
				{
				AddCopyBufferPass(GraphBuilder, Tm, 0, T2, 0, 2 * sizeof(float));
				AddCopyBufferPass(GraphBuilder, Tm, 3 * sizeof(float), T2, 3 * sizeof(float), sizeof(float));
				}
				if (SetT >= 0.f)   // mp-01 t6: 늦은 접속 시간 — [2] 만 덮음, 넘김 (TimeAddCS) 경로와 무관
				{
					FRDGBufferRef T3 = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(float), 1), TEXT("SandGrid.SetTime"));
					GraphBuilder.QueueBufferUpload(T3, &SetT, sizeof(float), ERDGInitialDataFlags::None);
					AddCopyBufferPass(GraphBuilder, Tm, 2 * sizeof(float), T3, 0, sizeof(float));
				}
			}
			FRDGBufferRef NA = GraphBuilder.RegisterExternalBuffer(S->NestA), NB = GraphBuilder.RegisterExternalBuffer(S->NestB);
			if (OS)
			{
				// nesting — 바깥 격자는 이 프레임을 먼저 진행했다. 뒤 스냅샷 → 앞, 바깥 지금 상태 → 뒤 (처음엔 둘 다)
				if (S->bNestPrimed) { AddCopyBufferPass(GraphBuilder, NA, NB); }
				FSandGridParams X;
				X.NX = OP.NX; X.NY = OP.NY; X.Dx = OP.Dx; X.Dy = OP.Dy; X.HDry = OP.HDry; X.SeaLevel = OP.SeaLevel; X.NestX = P.NestX;
				X.BCorner = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(OS->BCorner));
				X.URO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(OS->U0));
				X.TimeRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(OS->Time));
				X.NestOutRW = GraphBuilder.CreateUAV(NB);
				if (bAsync) { GSandPass = ERDGPassFlags::AsyncCompute; }   // perf-01 a1: 바깥 U0 (async 가 씀) 을 읽음 — graphics 에 두면 바깥 전체를 기다려 장면이 늦게 시작 (a2: 3.3 ms)
				AddGridPass<FSandGridNestCS>(GraphBuilder, RDG_EVENT_NAME("SandGridNest"), ShaderMap, X, FIntVector(FMath::DivideAndRoundUp(OP.NY, 64), 1, 1));
				GSandPass = ERDGPassFlags::Compute;
				if (!S->bNestPrimed) { AddCopyBufferPass(GraphBuilder, NA, NB); S->bNestPrimed = true; }
			}
			if (!bAsync) GraphBuilder.AddPass(RDG_EVENT_NAME("SandGridTs0"), ERDGPassFlags::NeverCull, [Q = (Wr >= 0 ? S->RbTs[Wr][0] : S->Ts[0]).GetReference()](FRHICommandListImmediate& Cmd) { Cmd.EndRenderQuery(Q); });

			FSandGridParams B;
			B.NX = P.NX; B.NY = P.NY; B.Dx = P.Dx; B.Dy = P.Dy; B.Gravity = P.Gravity; B.Theta = P.Theta; B.ThetaY = P.ThetaY != 0.f ? P.ThetaY : P.Theta; B.ThetaYHMin = P.ThetaYHMin; B.TanUp = (uint32)P.TanUp; B.Cfl = P.Cfl; B.HDry = P.HDry;
			B.CflSum = P.bDispersive ? CVarSandGridCflSumOuter.GetValueOnRenderThread() : CVarSandGridCflSum.GetValueOnRenderThread();   // perf-01 f1 · o1 — 분산 (바깥) 격자는 따로
			B.TimeRO = GraphBuilder.CreateSRV(Tm);   // perf-01 s1: SUB_GATE 패스가 [5] 를 읽음 (DtCS 는 TimeRW 라 뺀다)
			B.SubGate = 0u;
			B.EpsDesing = P.EpsDesing; B.bWetDry = P.bWetDry ? 1u : 0u; B.bFixedDt = bFixed ? 1u : 0u; B.FixedDt = bFixed ? DtOrFrame : 0.f; B.Manning = P.Manning; B.ManningSwash = P.ManningSwash; B.FricX = P.FricX; B.Ks = P.Ks;
			FRDGBufferRef Sc = GraphBuilder.RegisterExternalBuffer(S->SCorner);
			B.SCorner = GraphBuilder.CreateSRV(Sc);
			B.BCorner = GraphBuilder.CreateSRV(BC); B.BSort = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->BSort));
			B.bOpenEast = P.bOpenEast ? 1u : 0u; B.SeaLevel = P.SeaLevel; B.BoundaryDepth = P.BoundaryDepth; B.NumWaves = P.Waves.Num(); B.bPeriodicY = P.bPeriodicY ? 1u : 0u; B.IgGain = P.IgGain;
			B.Waves = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Waves));
			B.IncRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Inc)); B.bIncCached = 0u; B.IncTab = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->IncTab)); B.IncTabM = S->IncTabM; B.IncTabDt = S->IncTabDt;   // 캐시는 FaceX 에서만 켬 (그 단계 시각으로 채운 직후)
			B.bDispersive = P.bDispersive ? 1u : 0u; B.BreakRatio = P.BreakRatio; B.BreakStop = P.BreakStop; B.BreakMode = P.BreakMode; B.EddyDelta = P.EddyDelta; B.BreakSlope = P.BreakSlope; B.BreakEps = P.BreakEps; B.DispOffDepth = P.DispOffDepth; B.BreakTbrk = P.BreakTbrk; B.BreakRoller = P.bBreakRoller ? 1u : 0u; B.DispTaper = (uint32)FMath::Max(0, P.DispTaper);
			B.NumIg = S->NumIg;
			B.bSus = P.bSus ? 1u : 0u; B.SusD90 = P.SedD90; B.SusTsfac = P.SusTsfac; B.SusTsmin = P.SusTsmin; B.SusCmax = P.SusCmax; B.SusHmin = P.SusHmin; B.SusBackRatio = P.SusBackRatio; B.SusHdep = P.SusHdep;
			{
				// A_ss (XBeach 식 101) · w_s (Soulsby 1997), ν = 1e-6
				const float Dg = (P.SedS - 1.f) * P.Gravity * P.SedD50, Ds = FMath::Pow(P.Gravity * (P.SedS - 1.f) / 1e-12f, 1.f / 3.f) * P.SedD50;
				B.SusAss = 0.012f * P.SedD50 * FMath::Pow(Ds, -0.6f) / FMath::Pow(Dg, 1.2f);
				B.SusWs = 1e-6f / P.SedD50 * (FMath::Sqrt(10.36f * 10.36f + 1.049f * Ds * Ds * Ds) - 10.36f);
			}
			B.bMorph = P.bMorph ? 1u : 0u; B.SedS = P.SedS; B.SedD = P.SedD50; B.SedPor = P.SedPor; B.Morfac = P.Morfac; B.AvalDry = P.AvalDry; B.AvalWet = P.AvalWet; B.AvalDiag = P.bAvalDiag ? 1u : 0u;
			B.bSedClosed = P.bSedClosed ? 1u : 0u; B.SedKbOn = P.bSedKb ? 1.f : 0.f; B.bBoreKb = (P.bBoreKb && P.bSus && !P.bDispersive) ? 1u : 0u; B.bTke = P.bTke ? 1u : 0u; B.TkeKappa = P.TkeKappa; B.TkeSigma = P.TkeSigma; B.bSedDiag = P.bSedDiag ? 1u : 0u; B.bVrBed = P.VrF25 > 0.f ? 1u : 0u; B.SedCfUp = P.SedCfUp; B.SedCfBack = P.SedCfBack; B.VrF25 = P.VrF25;
			{ const float Ph = FMath::DegreesToRadians(P.SedPhaseDeg); B.SedPhiCos = FMath::Cos(Ph); B.SedPhiSinW = P.SedOmega > 0.f ? FMath::Sin(Ph) / P.SedOmega : 0.f; B.SedAccTau = P.SedOmega > 0.f ? P.SedAccTauW / P.SedOmega : 0.f; B.SedAccHMin = P.SedAccHMin; }
			{
				// θc — Soulsby & Whitehouse (1997): 0.30/(1 + 1.2D*) + 0.055[1 − exp(−0.020D*)], D* = (g(s−1)/ν²)^⅓·D (ν = 1e-6)
				const float Ds = FMath::Pow(P.Gravity * (P.SedS - 1.f) / 1e-12f, 1.f / 3.f) * P.SedD50;
				B.SedThc = 0.30f / (1.f + 1.2f * Ds) + 0.055f * (1.f - FMath::Exp(-0.020f * Ds));
			}
			B.bGround = P.bGround ? 1u : 0u; B.GwK = P.GwK; B.GwPsi = P.GwPsi; B.GwNe = P.GwNe; B.GwZaq = S->GwZaq;
			B.GwFixMask = (FMath::IsNaN(P.GwFixL) ? 0u : 1u) | (FMath::IsNaN(P.GwFixR) ? 0u : 2u); B.GwFixL = FMath::IsNaN(P.GwFixL) ? 0.f : P.GwFixL; B.GwFixR = FMath::IsNaN(P.GwFixR) ? 0.f : P.GwFixR;
			FRDGBufferRef GwB = GraphBuilder.RegisterExternalBuffer(S->Gw), GwQB = GraphBuilder.RegisterExternalBuffer(S->GwQ);
			B.bNest = OS ? 1u : 0u; B.NestNY = OS ? OP.NY : 1u; B.NestDy = OS ? OP.Dy : 1.f;
			B.NestARO = GraphBuilder.CreateSRV(NA); B.NestBRO = GraphBuilder.CreateSRV(NB);
			FRDGBufferRef Ds = GraphBuilder.RegisterExternalBuffer(S->Dst);
			FRDGBufferRef UV0 = GraphBuilder.RegisterExternalBuffer(S->UV0), UV1 = GraphBuilder.RegisterExternalBuffer(S->UV1);
			FRDGBufferRef FsP = GraphBuilder.RegisterExternalBuffer(S->FsPrev), FsT = GraphBuilder.RegisterExternalBuffer(S->FsT);
			FRDGBufferRef Dp = GraphBuilder.RegisterExternalBuffer(S->Disp);
			// 분산 패스 (CPU StepBoussinesq 순서). In = (w, P, Q) 상태
			auto AddDisp = [&](FRDGBufferRef In, uint32 Mode)
			{
				FSandGridParams X = B; X.DispMode = Mode;
				X.URO = GraphBuilder.CreateSRV(In); X.DstRO = GraphBuilder.CreateSRV(Ds); X.DispRW = GraphBuilder.CreateUAV(Dp);
				X.TimeRO = GraphBuilder.CreateSRV(Tm); X.FsPrevRW = GraphBuilder.CreateUAV(FsP); X.FsTRW = GraphBuilder.CreateUAV(FsT);
				AddGridPass<FSandGridDispCS>(GraphBuilder, RDG_EVENT_NAME("SandGridDisp"), ShaderMap, X, FIntVector(FMath::DivideAndRoundUp(P.NX, 8), FMath::DivideAndRoundUp(P.NY, 8), 1));
			};
			auto AddSolve = [&](FRDGBufferRef UV, FRDGBufferRef Target)   // UV → Target.yz (행 · 열 삼중대각)
			{
				for (uint32 Ax = 0; Ax < 2; ++Ax)
				{
					FSandGridParams X = B; X.LineAxis = Ax;
					X.DstRO = GraphBuilder.CreateSRV(Ds); X.UVRO = GraphBuilder.CreateSRV(UV); X.UOutRW = GraphBuilder.CreateUAV(Target);
					const FIntVector G(Ax == 0 ? P.NY : P.NX, 1, 1);
					const int32 Hyb = CVarSandGridSolveHyb.GetValueOnRenderThread();
					if (Ax == 0 && Hyb != 0 && P.NX > 64 && P.NX <= 1024 && !P.bForceLongSolve)   // perf-01 c8
					{
						if (Hyb == 2) { AddGridPass<FSandGridSolveCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolve"), ShaderMap, X, G); AddGridPass<FSandGridSolveHybCheckCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolveHybCheck"), ShaderMap, X, G); }
						else { AddGridPass<FSandGridSolveHybCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolveHyb"), ShaderMap, X, G); }
					}
					else if (Ax == 1 && P.bPeriodicY && P.NY > 64 && P.NY <= 384 && CVarSandGridSolveHybY.GetValueOnRenderThread() != 0)   // perf-01 c13
					{
						const FIntVector GYb(FMath::DivideAndRoundUp(P.NX, 8), 1, 1);
						if (CVarSandGridSolveHybY.GetValueOnRenderThread() == 2) { AddGridPass<FSandGridSolve512CS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolve"), ShaderMap, X, G); AddGridPass<FSandGridSolveHybYCheckCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolveHybYCheck"), ShaderMap, X, GYb); }
						else { AddGridPass<FSandGridSolveHybYCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolveHybY"), ShaderMap, X, GYb); }
					}
					else if ((Ax == 0 ? P.NX : P.NY) <= 64) { AddGridPass<FSandGridSolve64CS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolve"), ShaderMap, X, G); }
					else if (Ax == 0 && (P.NX > 1024 || P.bForceLongSolve)) { AddGridPass<FSandGridSolveLongCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolveLong"), ShaderMap, X, G); }
					else if ((Ax == 0 ? P.NX : P.NY) <= 512) { AddGridPass<FSandGridSolve512CS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolve"), ShaderMap, X, G); }   // perf-01 p4
					else { AddGridPass<FSandGridSolveCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSolve"), ShaderMap, X, G); }
				}
			};
			const FIntVector GC(FMath::DivideAndRoundUp(P.NX, 8), FMath::DivideAndRoundUp(P.NY, 8), 1);
			const FIntVector GX(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY, 8), 1);
			const FIntVector GY(FMath::DivideAndRoundUp(P.NX, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1);
			// 바닥 적용 · BSort 재정렬 (perf-01 c3): SedCellCS 가 재정렬할 칸을 목록에 올리고 → 간접 인자 → SortRankCS (칸 하나 = 64 스레드)
			auto AddSedCell = [&](FSandGridParams C, FRDGEventName&& Name)
			{
				FRDGBufferRef Num = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(uint32), 1), TEXT("SandGrid.SortNum"));
				FRDGBufferRef List = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(uint32), P.NX * P.NY), TEXT("SandGrid.SortList"));
				AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(Num), 0u, GSandPass);
				C.SortNumRW = GraphBuilder.CreateUAV(Num); C.SortListRW = GraphBuilder.CreateUAV(List);
				AddGridPass<FSandGridSedCellCS>(GraphBuilder, MoveTemp(Name), ShaderMap, C, GC);
				FRDGBufferRef Args = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateIndirectDesc<FRHIDispatchIndirectParameters>(1), TEXT("SandGrid.SortArgs"));
				{ FSandGridParams A = B; A.SortNumRW = GraphBuilder.CreateUAV(Num); A.ArgsRW = GraphBuilder.CreateUAV(Args, PF_R32_UINT); AddGridPass<FSandGridSortArgsCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSortArgs"), ShaderMap, A, FIntVector(1, 1, 1)); }   // perf-01 a1
				FSandGridParams* R = GraphBuilder.AllocParameters<FSandGridParams>();
				*R = B; R->BSort = nullptr; R->SortListRO = GraphBuilder.CreateSRV(List); R->SortArgs = Args;
				R->BSortRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->BSort));
				FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("SandGridSortRank"), GSandPass, TShaderMapRef<FSandGridSortRankCS>(ShaderMap), R, Args, 0);
			};
			auto AddExport = [&]()
			{
				if (!S->ExportRt || !S->ExportRt->GetRenderTargetTexture()) { return; }
				// T5 — 렌더 텍스처로 내보내기 (m3-plan T5)
				FRDGTextureRef Tx = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(S->ExportRt->GetRenderTargetTexture(), TEXT("SandGrid.Export")));
				FSandGridParams X = B; X.URO = GraphBuilder.CreateSRV(U0); X.ExportRW = GraphBuilder.CreateUAV(Tx); X.WetRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Wet)); X.ExportDryRate = S->ExportDry; X.GwRO = GraphBuilder.CreateSRV(GwB);
				X.ExportDt = 1.f / 60.f; X.FoamRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Foam)); X.FoamRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Foam2)); X.WPrevRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->WPrev)); X.BrkRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Brk));   // 거품 (papers D-M7-5) — 내보내기는 프레임마다 (1/60 s)
				AddGridPass<FSandGridExportCS>(GraphBuilder, RDG_EVENT_NAME("SandGridExport"), ShaderMap, X, GC);
				Swap(S->Foam, S->Foam2);
				GraphBuilder.SetTextureAccessFinal(Tx, ERHIAccess::SRVMask);
			};
			// perf-01 a1: async — 재질이 이 텍스처를 base pass 에서 읽으므로 graphics 에서 지난 프레임 끝 상태로 먼저 내보냄 (화면 1 프레임 늦음). 그 뒤 패스는 async compute
			if (bAsync) { AddExport(); GSandPass = ERDGPassFlags::AsyncCompute; }
			if (Patch.Num() > 0)
			{
				// mp-01 바닥 패치 (스탬프 앞): DB = 0 → 패치 점만 DB = 목표 − 지금 → 스탬프와 같은 적용 (SedApply · SedCell)
				FRDGBufferRef Pb = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector2f), Patch.Num()), TEXT("SandGrid.BedPatch"));
				GraphBuilder.QueueBufferUpload(Pb, Patch.GetData(), Patch.Num() * sizeof(FVector2f), ERDGInitialDataFlags::None);
				FRDGBufferRef Db = GraphBuilder.RegisterExternalBuffer(S->SedDB), Bs = GraphBuilder.RegisterExternalBuffer(S->BSort);
				const FIntVector GK(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1);
				AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(Db), 0u);
				FSandGridParams X = B; X.NumPatch = Patch.Num(); X.PatchRO = GraphBuilder.CreateSRV(Pb); X.DBRW = GraphBuilder.CreateUAV(Db);
				AddGridPass<FSandGridBedSetCS>(GraphBuilder, RDG_EVENT_NAME("SandGridBedSet"), ShaderMap, X, FIntVector(FMath::DivideAndRoundUp(Patch.Num(), 64), 1, 1));
				FSandGridParams Z = B; Z.BCorner = nullptr; Z.DBRO = GraphBuilder.CreateSRV(Db); Z.BCornerRW = GraphBuilder.CreateUAV(BC); Z.B0RO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->SedB0)); Z.BDelRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDel));
				AddGridPass<FSandGridSedApplyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridPatchApply"), ShaderMap, Z, GK);
				FSandGridParams C = Z; C.B0RO = nullptr; C.BDelRW = nullptr; C.BSort = nullptr; C.UOutRW = GraphBuilder.CreateUAV(U0); C.BSortRW = GraphBuilder.CreateUAV(Bs); C.SedAccRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedAcc)); C.SortCntRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SortCnt));
				AddSedCell(C, RDG_EVENT_NAME("SandGridPatchCell"));
			}
			if (Stamps.Num() > 0)
			{
				// T6 도구 (패스 0): 바닥 = 스탬프 → DB → 모래 패스와 같은 적용 · 물 = 칸 w
				FRDGBufferRef Sb = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector4f), Stamps.Num()), TEXT("SandGrid.Stamps"));
				GraphBuilder.QueueBufferUpload(Sb, Stamps.GetData(), Stamps.Num() * sizeof(FVector4f), ERDGInitialDataFlags::None);
				FRDGBufferRef Db = GraphBuilder.RegisterExternalBuffer(S->SedDB), Bs = GraphBuilder.RegisterExternalBuffer(S->BSort);
				const FIntVector GK(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1);
				FSandGridParams X = B; X.NumStamps = Stamps.Num() / 2; X.StampFloor = S->GwZaq + 0.1f; X.StampsRO = GraphBuilder.CreateSRV(Sb); X.DBRW = GraphBuilder.CreateUAV(Db);
				AddGridPass<FSandGridStampBedCS>(GraphBuilder, RDG_EVENT_NAME("SandGridStampBed"), ShaderMap, X, GK);
				FSandGridParams Z = B; Z.BCorner = nullptr; Z.DBRO = GraphBuilder.CreateSRV(Db); Z.BCornerRW = GraphBuilder.CreateUAV(BC); Z.B0RO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->SedB0)); Z.BDelRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDel));
				AddGridPass<FSandGridSedApplyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridStampApply"), ShaderMap, Z, GK);
				FSandGridParams C = Z; C.B0RO = nullptr; C.BDelRW = nullptr; C.BSort = nullptr; C.UOutRW = GraphBuilder.CreateUAV(U0); C.BSortRW = GraphBuilder.CreateUAV(Bs); C.SedAccRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedAcc)); C.SortCntRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SortCnt));
				AddSedCell(C, RDG_EVENT_NAME("SandGridStampCell"));
				FSandGridParams W = B; W.NumStamps = Stamps.Num() / 2; W.StampsRO = GraphBuilder.CreateSRV(Sb); W.UOutRW = GraphBuilder.CreateUAV(U0);
				AddGridPass<FSandGridStampWaterCS>(GraphBuilder, RDG_EVENT_NAME("SandGridStampWater"), ShaderMap, W, GC);
			}
			if (bDoStruct)
			{
				// M4 T2 장애물 마스크 (m4-plan T2): 점유 비트 → 바닥부터 연속 높이 → Δb_struct 를 DB 로, 스탬프와 같은 적용 (물 깊이 유지 · BSort)
				if (bSUp) { S->StructPos = SUp.Num() > 0 ? MakeBuffer(GraphBuilder, sizeof(FVector4f), SUp.Num(), TEXT("SandGrid.StructPos"), SUp.GetData()) : nullptr; }
				TRefCountPtr<FRDGPooledBuffer> PosB = Sim ? Sim->GetPositionBufferRT() : S->StructPos;
				FRDGBufferRef Oc = GraphBuilder.RegisterExternalBuffer(S->Occ);
				FRDGBufferRef Db = GraphBuilder.RegisterExternalBuffer(S->SedDB), Bs = GraphBuilder.RegisterExternalBuffer(S->BSort);
				const FIntVector GK(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1);
				if (StructN > 0 && PosB.IsValid())
				{
					FSandGridParams X = B; X.StructN = (uint32)StructN; X.StructCell = Sm.CellCm; X.StructOrigin = Sm.OriginCm; X.StructZ = Sm.ZCm; X.StructR = Sm.RadiusCm;
					X.StructPosRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(PosB)); X.OccRW = GraphBuilder.CreateUAV(Oc);
					AddGridPass<FSandGridOccCS>(GraphBuilder, RDG_EVENT_NAME("SandGridOcc"), ShaderMap, X, FIntVector(FMath::DivideAndRoundUp(StructN, 64), 1, 1));
				}
				FSandGridParams Y = B; Y.SCorner = nullptr; Y.StructR = Sm.RadiusCm; Y.OccRW = GraphBuilder.CreateUAV(Oc); Y.DBRW = GraphBuilder.CreateUAV(Db); Y.SCornerRW = GraphBuilder.CreateUAV(Sc);
				AddGridPass<FSandGridStructCS>(GraphBuilder, RDG_EVENT_NAME("SandGridStruct"), ShaderMap, Y, GK);
				if (RetScale > 0.f)
				{
					// M4 T5 파괴 환원 — 입자가 모은 부피 → DB (b 증가, b_struct 아님)
					FSandGridParams R = B; R.DBRW = GraphBuilder.CreateUAV(Db); R.ReturnAccRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->ReturnAcc)); R.ReturnTotRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->ReturnTot)); R.ReturnScale = RetScale;
					AddGridPass<FSandGridReturnCS>(GraphBuilder, RDG_EVENT_NAME("SandGridReturn"), ShaderMap, R, GK);
				}
				FSandGridParams Z = B; Z.BCorner = nullptr; Z.DBRO = GraphBuilder.CreateSRV(Db); Z.BCornerRW = GraphBuilder.CreateUAV(BC); Z.B0RO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->SedB0)); Z.BDelRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDel));
				AddGridPass<FSandGridSedApplyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridStructApply"), ShaderMap, Z, GK);
				FSandGridParams C = Z; C.B0RO = nullptr; C.BDelRW = nullptr; C.BSort = nullptr; C.UOutRW = GraphBuilder.CreateUAV(U0); C.BSortRW = GraphBuilder.CreateUAV(Bs); C.SedAccRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedAcc)); C.SortCntRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SortCnt));
				AddSedCell(C, RDG_EVENT_NAME("SandGridStructCell"));
			}
			for (int32 n = 0; n < NumSub; ++n)
			{
				if (CVarSandGridSubSkip.GetValueOnRenderThread() != 0)
				{
					// perf-01 s1: 이 서브스텝이 살아 있는지 [5] 에 — 시간 다 쓴 (+1 여유) 서브스텝은 흐름 · 분산 패스가 바로 끝난다
					FSandGridParams Sl; Sl.TimeRW = GraphBuilder.CreateUAV(Tm);
					Sl.bFixedDt = B.bFixedDt;
					AddGridPass<FSandGridSubLiveCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSubLive"), ShaderMap, Sl, FIntVector(1, 1, 1));
					B.SubGate = 1u;
				}
				if (P.bDispersive)
				{
					// 쇄파 판정 → d · U = P − … (ToU) · 분산 항 + F*_t (지난 Δt 로 외삽). 1 단계 P, Q 는 U0 의 것 그대로 (CPU 는 SolveP(ToU(P)) = P)
					FSandGridParams X = B; X.URO = GraphBuilder.CreateSRV(U0); X.DstRW = GraphBuilder.CreateUAV(Ds); X.BrkRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Brk)); X.BrkRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->BrkB)); X.TimeRO = GraphBuilder.CreateSRV(Tm);
					X.NuRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Nu)); X.BrkDiagRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->BrkDiag));
					Swap(S->Brk, S->BrkB);   // 다음 판정은 이번 결과를 읽는다
					AddGridPass<FSandGridBreakCS>(GraphBuilder, RDG_EVENT_NAME("SandGridBreak"), ShaderMap, X, GC);
					if (P.bBreakRoller && P.BreakMode >= 2)
					{
						FSandGridParams Rl = B; Rl.URO = GraphBuilder.CreateSRV(U0); Rl.NuRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Nu)); Rl.TimeRO = GraphBuilder.CreateSRV(Tm); Rl.BrkDiagRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->BrkDiag));
						AddGridPass<FSandGridRollerCS>(GraphBuilder, RDG_EVENT_NAME("SandGridRoller"), ShaderMap, Rl, FIntVector(FMath::DivideAndRoundUp(P.NY, 64), 1, 1));
					}
					if (P.bTke)
					{
						// TKE 쇄파 와점성 (papers D-M7-3): 판정 영역 → k 생성 · 이류 · 확산 · 소멸 → ν_t 를 Nu 에 덮어씀 (EddyCS 가 씀)
						FSandGridParams Tk = B; Tk.URO = GraphBuilder.CreateSRV(U0); Tk.TimeRO = GraphBuilder.CreateSRV(Tm); Tk.NuRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Nu));
						Tk.TkeRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Tke)); Tk.TkeRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Tke2));
						AddGridPass<FSandGridTkeCS>(GraphBuilder, RDG_EVENT_NAME("SandGridTke"), ShaderMap, Tk, GC);
						Swap(S->Tke, S->Tke2);
					}
					FSandGridParams Y = B; Y.URO = GraphBuilder.CreateSRV(U0); Y.DstRO = GraphBuilder.CreateSRV(Ds); Y.UVRW = GraphBuilder.CreateUAV(UV0);
					AddGridPass<FSandGridToUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridToU"), ShaderMap, Y, GC);
					AddDisp(U0, 1);
				}
				// perf-01 c11: 얕은 물 격자 (분산 없음) 의 마른 땅 쪽 열 건너뛰기 — 1 단계 Level 이 젖은 최소 열을 구하고 그 뒤 패스는 간접 dispatch
				const bool bColSkip = !P.bDispersive && CVarSandGridColSkip.GetValueOnRenderThread() != 0 && CVarSandGridLevelInU.GetValueOnRenderThread() != 0 && CVarSandGridFaceFuse.GetValueOnRenderThread() != 0 && CVarSandGridUpdateFuse.GetValueOnRenderThread() != 0;
				B.ColRO = GraphBuilder.CreateSRV(Col); B.ColSel = 0u; B.bColScan = 0u;
				for (uint32 Stage = 1; Stage <= 2; ++Stage)
				{
					FRDGBufferRef In = Stage == 1 ? U0 : U1;
					FRDGBufferRef Out = Stage == 1 ? U1 : U0;
					if (P.bDispersive && Stage == 2) { AddSolve(UV1, U1); AddDisp(U1, 2); }
					// perf-01 c10: Level 을 U.w 에 — 합친 FaceXY · Update 일 때만 (셋이 같은 꼴을 읽는다)
					const bool bLvU = CVarSandGridLevelInU.GetValueOnRenderThread() != 0 && CVarSandGridFaceFuse.GetValueOnRenderThread() != 0 && CVarSandGridUpdateFuse.GetValueOnRenderThread() != 0;
					FSandGridParams L = B; L.Stage = Stage;
					L.ColMinRW = GraphBuilder.CreateUAV(CMin);
					if (bLvU && bColSkip)
					{
						L.UOutRW = GraphBuilder.CreateUAV(In);
						if (Stage == 1)
						{
							L.bColScan = 1u; L.ColEps = CVarSandGridColEps.GetValueOnRenderThread();
							AddGridPass<FSandGridLevelUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridLevel"), ShaderMap, L, GC);
							FSandGridParams A; A.SubGate = B.SubGate; A.TimeRO = GraphBuilder.CreateSRV(Tm); A.NX = P.NX; A.NY = P.NY; A.ColMargin = (uint32)FMath::Max(0, CVarSandGridColMargin.GetValueOnRenderThread());
							A.ColMinRW = GraphBuilder.CreateUAV(CMin); A.ColRW = GraphBuilder.CreateUAV(Col); A.ArgsRW = GraphBuilder.CreateUAV(CArgs, PF_R32_UINT);
							AddGridPass<FSandGridColArgsCS>(GraphBuilder, RDG_EVENT_NAME("SandGridColArgs"), ShaderMap, A, FIntVector(1, 1, 1));
						}
						else
						{
							L.ColSel = 2u;
							AddGridPassInd<FSandGridLevelUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridLevel"), ShaderMap, L, CArgs, 6u * sizeof(uint32));
						}
					}
					else if (bLvU)
					{
						L.UOutRW = GraphBuilder.CreateUAV(In);
						AddGridPass<FSandGridLevelUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridLevel"), ShaderMap, L, GC);
					}
					else
					{
						L.URO = GraphBuilder.CreateSRV(In);
						L.LevelRW = GraphBuilder.CreateUAV(Lv);
						AddGridPass<FSandGridLevelCS>(GraphBuilder, RDG_EVENT_NAME("SandGridLevel"), ShaderMap, L, GC);
					}
					if (Stage == 1) { AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(AM), 0u, GSandPass); }
					FSandGridParams F = B; F.Stage = Stage;
					F.URO = GraphBuilder.CreateSRV(In);
					if (!bLvU) { F.LevelRO = GraphBuilder.CreateSRV(Lv); }
					F.AMaxRW = GraphBuilder.CreateUAV(AM);
					F.TimeRO = GraphBuilder.CreateSRV(Tm);   // 유령 칸 입사파 시각
					F.FaceXRW = GraphBuilder.CreateUAV(FX);
					if (P.bOpenEast && !OS)
					{
						// 입사파 캐시 — 이 단계의 시각으로 줄마다 한 번 (m3-plan p2)
						FSandGridParams Ic = B; Ic.IncRO = nullptr; Ic.TimeRO = GraphBuilder.CreateSRV(Tm); Ic.IncRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Inc));
						AddGridPass<FSandGridIncCS>(GraphBuilder, RDG_EVENT_NAME("SandGridInc"), ShaderMap, Ic, FIntVector(P.NY, 1, 1));
						F.bIncCached = 1u;
					}
					if (CVarSandGridFaceFuse.GetValueOnRenderThread() != 0)
					{
						// perf-01 c4: x · y 경계를 한 패스로 (결과 같음). r.SandGrid.FaceFuse 0 이면 예전 두 패스
						FSandGridParams FXY = F; FXY.FaceYRW = GraphBuilder.CreateUAV(FY);
						const bool bFIn = CVarSandGridFaceIn.GetValueOnRenderThread() != 0;   // perf-01 c18
						if (bColSkip && bFIn) { FXY.ColSel = 1u; AddGridPassInd<FSandGridFaceXYInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceXY"), ShaderMap, FXY, CArgs, 3u * sizeof(uint32)); }
						else if (bColSkip) { FXY.ColSel = 1u; AddGridPassInd<FSandGridFaceXYUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceXY"), ShaderMap, FXY, CArgs, 3u * sizeof(uint32)); }
						else if (bLvU && bFIn) { AddGridPass<FSandGridFaceXYInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceXY"), ShaderMap, FXY, FIntVector(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1)); }
						else if (bLvU) { AddGridPass<FSandGridFaceXYUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceXY"), ShaderMap, FXY, FIntVector(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1)); }
						else AddGridPass<FSandGridFaceXYCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceXY"), ShaderMap, FXY, FIntVector(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1));
					}
					else
					{
						AddGridPass<FSandGridFaceXCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceX"), ShaderMap, F, GX);
						FSandGridParams FYp = F; FYp.FaceXRW = nullptr; FYp.FaceYRW = GraphBuilder.CreateUAV(FY);
						AddGridPass<FSandGridFaceYCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFaceY"), ShaderMap, FYp, GY);
					}
					if (Stage == 1)
					{
						FSandGridParams T = B; T.TimeRO = nullptr; T.AMaxRO = GraphBuilder.CreateSRV(AM); T.TimeRW = GraphBuilder.CreateUAV(Tm);
						AddGridPass<FSandGridDtCS>(GraphBuilder, RDG_EVENT_NAME("SandGridDt"), ShaderMap, T, FIntVector(1, 1, 1));
					}
					const bool bUpFuse = CVarSandGridUpdateFuse.GetValueOnRenderThread() != 0;   // perf-01 c9
					if (!bUpFuse)
					{
						FSandGridParams D = B;
						D.URO = GraphBuilder.CreateSRV(In);
						D.FaceXRO = GraphBuilder.CreateSRV(FX); D.FaceYRO = GraphBuilder.CreateSRV(FY);
						D.TimeRO = GraphBuilder.CreateSRV(Tm);
						D.DrainRW = GraphBuilder.CreateUAV(Dr);
						AddGridPass<FSandGridDrainCS>(GraphBuilder, RDG_EVENT_NAME("SandGridDrain"), ShaderMap, D, GC);
					}
					FSandGridParams Up = B; Up.Stage = Stage;
					Up.URO = GraphBuilder.CreateSRV(In);
					if (!bUpFuse) { Up.U0RO = GraphBuilder.CreateSRV(U0); }   // 2 단계만 읽는다 (1 단계는 URO 와 같은 U0 — 출력 U1 과 겹치지 않게). c9 는 UOutRW (= U0) 로 읽음
					if (!bLvU) { Up.LevelRO = GraphBuilder.CreateSRV(Lv); }
					Up.FaceXRO = GraphBuilder.CreateSRV(FX); Up.FaceYRO = GraphBuilder.CreateSRV(FY);
					if (!bUpFuse) { Up.DrainRO = GraphBuilder.CreateSRV(Dr); }
					Up.TimeRO = GraphBuilder.CreateSRV(Tm);
					// 분산 버퍼 — 얕은 물만일 때도 묶는다 (셰이더가 분기 안에서 참조)
					Up.DispRO = GraphBuilder.CreateSRV(Dp); Up.FsTRO = GraphBuilder.CreateSRV(FsT);
					Up.UVRO = GraphBuilder.CreateSRV(Stage == 1 ? UV0 : UV1); Up.UVRW = GraphBuilder.CreateUAV(Stage == 1 ? UV1 : UV0);
					if (Stage == 2)
					{
						// 2 단계: U0 = ½(U0 + U1 + Δt·L(U1)) — U0 를 읽으며 쓴다 → 임시에 쓰고 복사 (c9: U0 는 자기 칸만 읽으므로 제자리)
						if (bUpFuse)
						{
							Up.UOutRW = GraphBuilder.CreateUAV(U0);
							const bool bUIn = CVarSandGridUpdateIn.GetValueOnRenderThread() != 0;   // perf-01 c19
							if (bColSkip && bUIn) { Up.ColSel = 1u; AddGridPassInd<FSandGridUpdateFuseInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, CArgs, 0u); }
							else if (bColSkip) { Up.ColSel = 1u; AddGridPassInd<FSandGridUpdateFuseUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, CArgs, 0u); }
							else if (bLvU && bUIn) { AddGridPass<FSandGridUpdateFuseInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, GC); }
							else if (bLvU) { AddGridPass<FSandGridUpdateFuseUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, GC); } else { AddGridPass<FSandGridUpdateFuseCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, GC); }
						}
						else
						{
							FRDGBufferRef Tmp = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector4f), P.NX * P.NY), TEXT("SandGrid.UTmp"));
							Up.UOutRW = GraphBuilder.CreateUAV(Tmp);
							AddGridPass<FSandGridUpdateCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate2"), ShaderMap, Up, GC);
							AddCopyBufferPass(GraphBuilder, U0, Tmp);
						}
						if (P.bDispersive)
						{
							AddSolve(UV0, U0);
							FSandGridParams X = B; X.TimeRO = GraphBuilder.CreateSRV(Tm); X.UOutRW = GraphBuilder.CreateUAV(U0);
							AddGridPass<FSandGridFixCS>(GraphBuilder, RDG_EVENT_NAME("SandGridFix"), ShaderMap, X, GC);
						}
					}
					else
					{
						Up.UOutRW = GraphBuilder.CreateUAV(Out);
						const bool bUIn1 = CVarSandGridUpdateIn.GetValueOnRenderThread() != 0;   // perf-01 c19
						if (bColSkip && bUIn1) { Up.ColSel = 2u; AddGridPassInd<FSandGridUpdateFuseInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, CArgs, 6u * sizeof(uint32)); }
						else if (bColSkip) { Up.ColSel = 2u; AddGridPassInd<FSandGridUpdateFuseUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, CArgs, 6u * sizeof(uint32)); }
						else if (bLvU && bUIn1) { AddGridPass<FSandGridUpdateFuseInUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, GC); }
						else if (bLvU) { AddGridPass<FSandGridUpdateFuseUCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, GC); }
						else if (bUpFuse) { AddGridPass<FSandGridUpdateFuseCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, GC); }
						else { AddGridPass<FSandGridUpdateCS>(GraphBuilder, RDG_EVENT_NAME("SandGridUpdate1"), ShaderMap, Up, GC); }
						if (CVarSandGridUpdProbe.GetValueOnRenderThread() != 0 && bLvU && bUIn1)   // perf-01 n20 탐침 — 같은 입력, 출력은 더미
						{
							FSandGridParams Pr = Up;
							Pr.UOutRW = GraphBuilder.CreateUAV(GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector4f), P.NX * P.NY), TEXT("SandGrid.ProbeU")));
							if (P.bDispersive) { Pr.UVRW = GraphBuilder.CreateUAV(GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector2f), P.NX * P.NY), TEXT("SandGrid.ProbeUV"))); }
							for (const uint32 Mk : { 0u, 1u, 2u, 4u, 7u, 8u, 16u })
							{
								Pr.UpdProbe = Mk;
								if (bColSkip) { AddGridPassInd<FSandGridUpdateProbeCS>(GraphBuilder, RDG_EVENT_NAME("SandGridProbe%u", Mk), ShaderMap, Pr, CArgs, 6u * sizeof(uint32)); }
								else { AddGridPass<FSandGridUpdateProbeCS>(GraphBuilder, RDG_EVENT_NAME("SandGridProbe%u", Mk), ShaderMap, Pr, GC); }
							}
						}
					}
				}
				if (P.bDispersive && P.BreakMode >= 2)
				{
					// Kennedy 와점성 (서브스텝 끝, 연산자 분리) — x 줄 · y 줄 암시적
					for (uint32 Ax = 0; Ax < 2; ++Ax)
					{
						FSandGridParams E = B; E.LineAxis = Ax; E.TimeRO = GraphBuilder.CreateSRV(Tm); E.UOutRW = GraphBuilder.CreateUAV(U0);
						E.NuRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Nu));
						const FIntVector G(Ax == 0 ? P.NY : P.NX, 1, 1);   // 줄 하나 = 그룹 하나 (PCR)
						const int32 EHy = CVarSandGridEddyHybY.GetValueOnRenderThread(), EHx = CVarSandGridEddyHybX.GetValueOnRenderThread();
						if (Ax == 0 && EHx != 0 && P.NX > 64 && P.NX <= 1024 && !P.bForceLongSolve)   // perf-01 c15
						{
							if (EHx == 2)
							{
								FRDGBufferRef Cp = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector4f), P.NX * P.NY), TEXT("SandGrid.EddyChkIn"));
								AddCopyBufferPass(GraphBuilder, Cp, U0);
								if (P.NX <= 512) { AddGridPass<FSandGridEddy512CS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G); } else { AddGridPass<FSandGridEddyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G); }
								FSandGridParams Ec = E; Ec.URO = GraphBuilder.CreateSRV(Cp);
								AddGridPass<FSandGridEddyHybXCheckCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddyHybXCheck"), ShaderMap, Ec, G);
							}
							else { AddGridPass<FSandGridEddyHybXCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddyHybX"), ShaderMap, E, G); }
						}
						else if (Ax == 1 && EHy != 0 && P.NY > 64 && P.NY <= 384)   // perf-01 c14
						{
							const FIntVector GYb(FMath::DivideAndRoundUp(P.NX, 8), 1, 1);
							if (EHy == 2)
							{
								FRDGBufferRef Cp = GraphBuilder.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(sizeof(FVector4f), P.NX * P.NY), TEXT("SandGrid.EddyChkIn"));
								AddCopyBufferPass(GraphBuilder, Cp, U0);
								AddGridPass<FSandGridEddy512CS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G);
								FSandGridParams Ec = E; Ec.URO = GraphBuilder.CreateSRV(Cp);
								AddGridPass<FSandGridEddyHybYCheckCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddyHybYCheck"), ShaderMap, Ec, GYb);
							}
							else { AddGridPass<FSandGridEddyHybYCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddyHybY"), ShaderMap, E, GYb); }
						}
						else if ((Ax == 0 ? P.NX : P.NY) <= 64) { AddGridPass<FSandGridEddy64CS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G); }
						else if (Ax == 0 && (P.NX > 1024 || P.bForceLongSolve)) { AddGridPass<FSandGridEddyLongCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddyLong"), ShaderMap, E, G); }
						else if ((Ax == 0 ? P.NX : P.NY) <= 512) { AddGridPass<FSandGridEddy512CS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G); }   // perf-01 p4
						else { AddGridPass<FSandGridEddyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridEddy"), ShaderMap, E, G); }
					}
				}
				if (P.bMorph)
				{
					// T4a 모래 — 서브스텝 끝 U0 에서 (약결합, m3-plan T4)
					FRDGBufferRef Sq = GraphBuilder.RegisterExternalBuffer(S->SedQ), Db = GraphBuilder.RegisterExternalBuffer(S->SedDB), Bs = GraphBuilder.RegisterExternalBuffer(S->BSort);
					const FIntVector GK(FMath::DivideAndRoundUp(P.NX + 1, 8), FMath::DivideAndRoundUp(P.NY + 1, 8), 1);
					FSandGridParams X = B; X.URO = GraphBuilder.CreateSRV(U0); X.SedQRW = GraphBuilder.CreateUAV(Sq); X.TimeRO = GraphBuilder.CreateSRV(Tm); X.SedVPrevRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedVPrev)); X.NuRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Nu)); X.SedDiag0RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag0)); X.SedDiag1RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag1)); X.SedDiag2RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag2)); X.SedDiag4RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag4)); X.SedDiag5RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag5)); X.SedDiag6RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag6)); X.SedDiag7RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag7));
					const bool bSedSkip = bColSkip && CVarSandGridColSkipSed.GetValueOnRenderThread() != 0;   // perf-01 c12
					// perf-01 b1: 바닥 갱신 간격 — q·Δt · 순 침식은 매 서브스텝 누적, 바닥은 N 번째 · 프레임 마지막 서브스텝에만
					const int32 SedN = FMath::Max(1, CVarSandGridSedEvery.GetValueOnRenderThread());
					const bool bSedInt = SedN > 1, bBedNow = !bSedInt || (n + 1) % SedN == 0 || n == NumSub - 1;
					FRDGBufferRef Se = GraphBuilder.RegisterExternalBuffer(S->SusE);
					auto AddSedClear = [&]()
					{
						FSandGridParams Cl = B; Cl.SedQRW = GraphBuilder.CreateUAV(Sq); Cl.SusERW = GraphBuilder.CreateUAV(Se);
						AddGridPass<FSandGridSedClearCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedClear"), ShaderMap, Cl, GC);
					};
					if (bSedInt && !S->bSedIntPrev) { AddSedClear(); }
					S->bSedIntPrev = bSedInt;
					X.SedInt = bSedInt ? 1u : 0u;
					if (B.bBoreKb)
					{
						// T1 bore 난류 k (안쪽 NSWE 격자 · 모래 전용, papers D-M7-26) — Tke 버퍼는 분산 격자에서만 쓰므로 여기선 빈 버퍼
						FSandGridParams Bk = B; Bk.URO = GraphBuilder.CreateSRV(U0); Bk.TimeRO = GraphBuilder.CreateSRV(Tm);
						Bk.TkeRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Tke)); Bk.TkeRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Tke2));
						if (bSedSkip) { Bk.ColSel = 1u; AddGridPassInd<FSandGridBoreTkeCS>(GraphBuilder, RDG_EVENT_NAME("SandGridBoreTke"), ShaderMap, Bk, CArgs, 0u); }
						else { AddGridPass<FSandGridBoreTkeCS>(GraphBuilder, RDG_EVENT_NAME("SandGridBoreTke"), ShaderMap, Bk, GC); }
						Swap(S->Tke, S->Tke2);
					}
					X.TkeRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Tke));   // SedKbRaw 가 bBoreKb 분기로 읽음 — 꺼져 있어도 바인딩 필요 (셰이더 검증)
					if (bSedSkip) { X.ColSel = 1u; AddGridPassInd<FSandGridSedQCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedQ"), ShaderMap, X, CArgs, 0u); }
					else { AddGridPass<FSandGridSedQCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedQ"), ShaderMap, X, GC); }
					if (P.bSus)
					{
						FSandGridParams Su = B; Su.SedInt = X.SedInt; Su.URO = GraphBuilder.CreateSRV(U0); Su.TimeRO = GraphBuilder.CreateSRV(Tm); Su.SusCRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->SusC)); Su.SusCRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SusC2)); Su.SusERW = GraphBuilder.CreateUAV(Se); Su.NuRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Nu)); Su.SedDiag0RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag0));
							Su.TkeRO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->Tke));
						if (bSedSkip) { Su.ColSel = 1u; AddGridPassInd<FSandGridSusCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSus"), ShaderMap, Su, CArgs, 0u); }
						else { AddGridPass<FSandGridSusCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSus"), ShaderMap, Su, GC); }
						Swap(S->SusC, S->SusC2);
					}
					if (bBedNow)
					{
					FSandGridParams Y = B; Y.SedInt = X.SedInt; Y.SusERO = GraphBuilder.CreateSRV(Se); Y.URO = GraphBuilder.CreateSRV(U0); Y.SedQRO = GraphBuilder.CreateSRV(Sq); Y.TimeRO = GraphBuilder.CreateSRV(Tm); Y.DBRW = GraphBuilder.CreateUAV(Db);
					if (CVarSandGridSedBedTile.GetValueOnRenderThread() != 0) { AddGridPass<FSandGridSedBedTileCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedBed"), ShaderMap, Y, GK); }   // perf-01 c16
					else { AddGridPass<FSandGridSedBedCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedBed"), ShaderMap, Y, GK); }
					FSandGridParams Z = B; Z.BCorner = nullptr; Z.DBRO = GraphBuilder.CreateSRV(Db); Z.BCornerRW = GraphBuilder.CreateUAV(BC); Z.B0RO = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(S->SedB0)); Z.BDelRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDel));
					AddGridPass<FSandGridSedApplyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridSedApply"), ShaderMap, Z, GK);
					FSandGridParams C = Z; C.B0RO = nullptr; C.BDelRW = nullptr; C.BSort = nullptr; C.UOutRW = GraphBuilder.CreateUAV(U0); C.BSortRW = GraphBuilder.CreateUAV(Bs); C.SedAccRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedAcc)); C.SortCntRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SortCnt));
					AddSedCell(C, RDG_EVENT_NAME("SandGridSedCell"));
					if (bSedInt) { AddSedClear(); }
					}
				}
				if (P.bGround)
				{
					// c6 지하수 — 서브스텝 끝 U0 에서 (연산자 분리)
					FSandGridParams X = B; X.URO = GraphBuilder.CreateSRV(U0); X.GwRO = GraphBuilder.CreateSRV(GwB); X.GwQRW = GraphBuilder.CreateUAV(GwQB);
					AddGridPass<FSandGridGwFluxCS>(GraphBuilder, RDG_EVENT_NAME("SandGridGwFlux"), ShaderMap, X, GC);
					FSandGridParams Y = B; Y.TimeRO = GraphBuilder.CreateSRV(Tm); Y.GwQRO = GraphBuilder.CreateSRV(GwQB); Y.GwRW = GraphBuilder.CreateUAV(GwB); Y.UOutRW = GraphBuilder.CreateUAV(U0); if (S->SedDiag3.IsValid()) { Y.SedDiag3RW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->SedDiag3)); }
					AddGridPass<FSandGridGwApplyCS>(GraphBuilder, RDG_EVENT_NAME("SandGridGwApply"), ShaderMap, Y, GC);
				}
			}
			B.SubGate = 0u;   // perf-01 s1: 서브스텝 밖 패스는 늘 돈다
			if (bDoStruct)
			{
				// M4 T4 ① 벽 하중 — 프레임 끝 상태로 (입자는 다음 Step 에서 받는다)
				FSandGridParams X = B; X.URO = GraphBuilder.CreateSRV(U0); X.LoadRW = GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->Load));
				AddGridPass<FSandGridLoadCS>(GraphBuilder, RDG_EVENT_NAME("SandGridLoad"), ShaderMap, X, GC);
			}
			GSandPass = ERDGPassFlags::Compute;
			if (!bAsync) { AddExport(); }
			auto AddReadbacks = [S, P, U0, BC, Tm, Wr, bAsync, Gen](FRDGBuilder& GraphBuilder)
			{
				if (!S->bRbBedBusy && S->bWantBed.exchange(false, std::memory_order_relaxed))
				{
					if (!S->RbBed.IsValid()) { S->RbBed = MakeUnique<FRHIGPUBufferReadback>(TEXT("SandGrid.RbBed")); }
					AddEnqueueCopyPass(GraphBuilder, S->RbBed.Get(), BC, (P.NX + 1) * (P.NY + 1) * sizeof(float));
					S->bRbBedBusy = true; S->RbBedGen = Gen;
				}
				if (!S->bRbWBusy && S->bWantW.exchange(false, std::memory_order_relaxed))
				{
					if (!S->RbW.IsValid()) { S->RbW = MakeUnique<FRHIGPUBufferReadback>(TEXT("SandGrid.RbW")); }
					AddEnqueueCopyPass(GraphBuilder, S->RbW.Get(), U0, P.NX * P.NY * sizeof(FVector4f));
					S->bRbWBusy = true; S->RbWGen = Gen;
				}
				if (!bAsync) GraphBuilder.AddPass(RDG_EVENT_NAME("SandGridTs1"), ERDGPassFlags::NeverCull, [Q = (Wr >= 0 ? S->RbTs[Wr][1] : S->Ts[1]).GetReference()](FRHICommandListImmediate& Cmd) { Cmd.EndRenderQuery(Q); });
				if (Wr >= 0) { AddEnqueueCopyPass(GraphBuilder, S->Rb[Wr].Get(), Tm, 4 * sizeof(float)); }
			};
			if (bAsync) { GSandPost.Add(AddReadbacks); } else { AddReadbacks(GraphBuilder); }
		};
		if (bAsync) { GSandJobs.Add({ Frame, MoveTemp(Build) }); }
		else
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridRun"));
			Build(GraphBuilder);
			GraphBuilder.Execute();
		}
		if (Wr >= 0) { S->RbGen[Wr] = Gen; S->RbTsUsed[Wr] = !bAsync; ++S->RbCount; }
		if (!bAsync) { FRDGBuilder::TickPoolElements(); RHICmdList.EndFrame(); }
	});
}

void FSandGridGpu::ResetBreakDiag()
{
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridResetDiag)([S](FRHICommandListImmediate& RHICmdList)
	{
		FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridResetDiag"));
		AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(GraphBuilder.RegisterExternalBuffer(S->BrkDiag)), 0u);
		GraphBuilder.Execute();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadBreakDiag(TArray<FVector2f>& Out) const
{
	const int32 N = Params.NX * Params.NY;
	Out.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadDiag)([S, N, &Out](FRHICommandListImmediate& RHICmdList)
	{
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadDiag"));
			AddEnqueueCopyPass(GraphBuilder, &S->DlDiag, GraphBuilder.RegisterExternalBuffer(S->BrkDiag), N * sizeof(FVector2f));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = S->DlDiag.Lock(N * sizeof(FVector2f))) { FMemory::Memcpy(Out.GetData(), Src, N * sizeof(FVector2f)); }
		S->DlDiag.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadNu(TArray<float>& OutNu) const
{
	const int32 N = Params.NX * Params.NY;
	OutNu.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadNu)([S, N, &OutNu](FRHICommandListImmediate& RHICmdList)
	{
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadNu"));
			AddEnqueueCopyPass(GraphBuilder, &S->DlNu, GraphBuilder.RegisterExternalBuffer(S->Nu), N * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = S->DlNu.Lock(N * sizeof(float))) { FMemory::Memcpy(OutNu.GetData(), Src, N * sizeof(float)); }
		S->DlNu.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadSus(TArray<float>& OutS) const
{
	const int32 N = Params.NX * Params.NY;
	OutS.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadSus)([S, N, &OutS](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlSus"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadSus"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(S->SusC), N * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(float))) { FMemory::Memcpy(OutS.GetData(), Src, N * sizeof(float)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadFoam(TArray<float>& OutF) const
{
	const int32 N = Params.NX * Params.NY;
	OutF.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadFoam)([S, N, &OutF](FRHICommandListImmediate& RHICmdList)
	{
		if (!S->Foam.IsValid()) { return; }
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlFoam"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadFoam"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(S->Foam), N * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(float))) { FMemory::Memcpy(OutF.GetData(), Src, N * sizeof(float)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadSedDiag(TArray<FVector4f>& Out0, TArray<FVector4f>& Out1, TArray<FVector4f>* Out2, TArray<FVector4f>* Out3, TArray<FVector4f>* Out4, TArray<FVector4f>* Out5, TArray<FVector4f>* Out6, TArray<FVector4f>* Out7) const
{
	const int32 N = Params.NX * Params.NY;
	Out0.SetNum(N); Out1.SetNum(N); if (Out2) { Out2->SetNum(N); } if (Out3) { Out3->SetNum(N); } if (Out4) { Out4->SetNum(N); } if (Out5) { Out5->SetNum(N); } if (Out6) { Out6->SetNum(N); } if (Out7) { Out7->SetNum(N); }
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadSedDiag)([S, N, &Out0, &Out1, Out2, Out3, Out4, Out5, Out6, Out7](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback R0(TEXT("SandGrid.DlSedDiag0")), R1(TEXT("SandGrid.DlSedDiag1")), R2(TEXT("SandGrid.DlSedDiag2")), R3(TEXT("SandGrid.DlSedDiag3")), R4(TEXT("SandGrid.DlSedDiag4")), R5(TEXT("SandGrid.DlSedDiag5")), R6(TEXT("SandGrid.DlSedDiag6")), R7(TEXT("SandGrid.DlSedDiag7"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadSedDiag"));
			AddEnqueueCopyPass(GraphBuilder, &R0, GraphBuilder.RegisterExternalBuffer(S->SedDiag0), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R1, GraphBuilder.RegisterExternalBuffer(S->SedDiag1), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R2, GraphBuilder.RegisterExternalBuffer(S->SedDiag2), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R3, GraphBuilder.RegisterExternalBuffer(S->SedDiag3), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R4, GraphBuilder.RegisterExternalBuffer(S->SedDiag4), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R5, GraphBuilder.RegisterExternalBuffer(S->SedDiag5), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R6, GraphBuilder.RegisterExternalBuffer(S->SedDiag6), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &R7, GraphBuilder.RegisterExternalBuffer(S->SedDiag7), N * sizeof(FVector4f));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = R0.Lock(N * sizeof(FVector4f))) { FMemory::Memcpy(Out0.GetData(), Src, N * sizeof(FVector4f)); } R0.Unlock();
		if (const void* Src = R1.Lock(N * sizeof(FVector4f))) { FMemory::Memcpy(Out1.GetData(), Src, N * sizeof(FVector4f)); } R1.Unlock();
		if (const void* Src = R2.Lock(N * sizeof(FVector4f))) { if (Out2) { FMemory::Memcpy(Out2->GetData(), Src, N * sizeof(FVector4f)); } } R2.Unlock();
		if (const void* Src = R3.Lock(N * sizeof(FVector4f))) { if (Out3) { FMemory::Memcpy(Out3->GetData(), Src, N * sizeof(FVector4f)); } } R3.Unlock();
		if (const void* Src = R4.Lock(N * sizeof(FVector4f))) { if (Out4) { FMemory::Memcpy(Out4->GetData(), Src, N * sizeof(FVector4f)); } } R4.Unlock();
		if (const void* Src = R5.Lock(N * sizeof(FVector4f))) { if (Out5) { FMemory::Memcpy(Out5->GetData(), Src, N * sizeof(FVector4f)); } } R5.Unlock();
		if (const void* Src = R6.Lock(N * sizeof(FVector4f))) { if (Out6) { FMemory::Memcpy(Out6->GetData(), Src, N * sizeof(FVector4f)); } } R6.Unlock();
		if (const void* Src = R7.Lock(N * sizeof(FVector4f))) { if (Out7) { FMemory::Memcpy(Out7->GetData(), Src, N * sizeof(FVector4f)); } } R7.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadBed(TArray<float>& OutB, bool bWantStruct) const
{
	const int32 N = (Params.NX + 1) * (Params.NY + 1);
	OutB.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadBed)([S, N, &OutB, bWantStruct](FRHICommandListImmediate& RHICmdList)
	{
		FRHIGPUBufferReadback Rb(TEXT("SandGrid.DlBed"));
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadBed"));
			AddEnqueueCopyPass(GraphBuilder, &Rb, GraphBuilder.RegisterExternalBuffer(bWantStruct ? S->SCorner : S->BCorner), N * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = Rb.Lock(N * sizeof(float))) { FMemory::Memcpy(OutB.GetData(), Src, N * sizeof(float)); }
		Rb.Unlock();
	});
	FlushRenderingCommands();
}

void FSandGridGpu::DownloadGround(TArray<FVector2f>& OutGw, float* OutZaq) const
{
	const int32 N = Params.NX * Params.NY;
	OutGw.SetNum(N);
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadGw)([S, N, &OutGw](FRHICommandListImmediate& RHICmdList)
	{
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadGw"));
			AddEnqueueCopyPass(GraphBuilder, &S->DlGw, GraphBuilder.RegisterExternalBuffer(S->Gw), N * sizeof(FVector2f));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = S->DlGw.Lock(N * sizeof(FVector2f))) { FMemory::Memcpy(OutGw.GetData(), Src, N * sizeof(FVector2f)); }
		S->DlGw.Unlock();
	});
	FlushRenderingCommands();
	if (OutZaq) { *OutZaq = State->GwZaq; }
}

void FSandGridGpu::DownloadTime(float* OutSimTime) const
{
	float T[4] = {};
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownloadTime)([S, &T](FRHICommandListImmediate& RHICmdList)
	{
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownloadTime"));
			AddEnqueueCopyPass(GraphBuilder, &S->DlTime, GraphBuilder.RegisterExternalBuffer(S->Time), 4 * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = S->DlTime.Lock(4 * sizeof(float))) { FMemory::Memcpy(T, Src, 4 * sizeof(float)); }
		S->DlTime.Unlock();
	});
	FlushRenderingCommands();
	if (OutSimTime) { *OutSimTime = T[2]; }
	const_cast<FSandGridGpu*>(this)->LastAMax = T[3];
	S->AMaxSeen.store(T[3], std::memory_order_relaxed);
}

void FSandGridGpu::Download(TArray<float>& OutW, TArray<float>& OutHU, TArray<float>& OutHV, float* OutSimTime) const
{
	const int32 N = Params.NX * Params.NY;
	TArray<FVector4f> U; U.SetNum(N);
	float T[4] = {};
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridDownload)([S, N, &U, &T](FRHICommandListImmediate& RHICmdList)
	{
		{
			FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SandGridDownload"));
			AddEnqueueCopyPass(GraphBuilder, &S->DlU, GraphBuilder.RegisterExternalBuffer(S->U0), N * sizeof(FVector4f));
			AddEnqueueCopyPass(GraphBuilder, &S->DlTime, GraphBuilder.RegisterExternalBuffer(S->Time), 4 * sizeof(float));
			GraphBuilder.Execute();
		}
		RHICmdList.SubmitAndBlockUntilGPUIdle();
		if (const void* Src = S->DlU.Lock(N * sizeof(FVector4f))) { FMemory::Memcpy(U.GetData(), Src, N * sizeof(FVector4f)); }
		S->DlU.Unlock();
		if (const void* Src = S->DlTime.Lock(4 * sizeof(float))) { FMemory::Memcpy(T, Src, 4 * sizeof(float)); }
		S->DlTime.Unlock();
	});
	FlushRenderingCommands();
	OutW.SetNum(N); OutHU.SetNum(N); OutHV.SetNum(N);
	for (int32 k = 0; k < N; ++k) { OutW[k] = U[k].X; OutHU[k] = U[k].Y; OutHV[k] = U[k].Z; }
	if (OutSimTime) { *OutSimTime = T[2]; }
	const_cast<FSandGridGpu*>(this)->LastAMax = T[3];
	S->AMaxSeen.store(T[3], std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------------------------
// ui-02 t1 상태 묶음 (ui-02-impl.md Task 1) — 슬롯 복사 · 복원 · 비동기 내려받기 · 올리기.
// 버퍼 표 = Global Constraints 표 + 핑퐁 (Brk · Tke · Foam · SusC) 의 반대쪽: 마른 열 건너뛰기 (간접 dispatch, ColSkip) 로 SusCS · BoreTkeCS 는
// 젖은 열만 쓰므로 건너뛴 열의 두 버퍼가 서로 다른 값을 들고 다닐 수 있다 — 현재 쪽만 뜨면 그 열이 다시 젖을 때 결과가 달라질 수 있어 둘 다 (칸당 ≤ 20 B, 코드 근거 · 측정 안 함, ui-02-log.md).
// BSort 는 넣는다: SedCellCS 는 |Δb| 누적 ≥ 1e-4 m 에서만 재정렬 (게으름) 이라 BCorner 의 함수가 아니다 (-savetest BSortCheck, ui-02-log.md)

void FSandGridGpu::FState::SnapList(const FSandGridGpuInit& P, TArray<FSnapEntry>& Out)
{
	using S = FSandGridGpu::FState;
	// ⚠ 손으로 쓴 표 — FState 에 새 지속 버퍼가 생기면 여기 (조건 포함) + GStVersion 올림. 빠지면 저장 · 되돌리기가 그 버퍼를 조용히 놓친다 (병합 점검표 ui-02-log.md)
	static const FSnapDesc T[] =
	{
		{ TEXT("U0"),        &S::U0,        16, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("BCorner"),   &S::BCorner,    4, ESnapN::Corner,  ESnapIf::Always },
		{ TEXT("SedDel"),    &S::SedDel,     4, ESnapN::Corner,  ESnapIf::Always },
		{ TEXT("SCorner"),   &S::SCorner,    4, ESnapN::Corner,  ESnapIf::Always },
		{ TEXT("Occ"),       &S::Occ,        4, ESnapN::Corner2, ESnapIf::Always },
		{ TEXT("Gw"),        &S::Gw,         8, ESnapN::Cell,    ESnapIf::Ground },
		{ TEXT("Brk"),       &S::Brk,        8, ESnapN::Cell,    ESnapIf::Disp },
		{ TEXT("BrkB"),      &S::BrkB,       8, ESnapN::Cell,    ESnapIf::Disp },
		{ TEXT("Tke"),       &S::Tke,        4, ESnapN::Cell,    ESnapIf::Tke },
		{ TEXT("Tke2"),      &S::Tke2,       4, ESnapN::Cell,    ESnapIf::Tke },
		{ TEXT("Foam"),      &S::Foam,       4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("Foam2"),     &S::Foam2,      4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("WPrev"),     &S::WPrev,      4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("Wet"),       &S::Wet,        4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("SusC"),      &S::SusC,       4, ESnapN::Cell,    ESnapIf::Sus },
		{ TEXT("SusC2"),     &S::SusC2,      4, ESnapN::Cell,    ESnapIf::Sus },
		{ TEXT("SedVPrev"),  &S::SedVPrev,  16, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("SedAcc"),    &S::SedAcc,     4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("FsPrev"),    &S::FsPrev,     8, ESnapN::Cell,    ESnapIf::Disp },
		{ TEXT("FsT"),       &S::FsT,        8, ESnapN::Cell,    ESnapIf::Disp },
		{ TEXT("NestA"),     &S::NestA,     16, ESnapN::NestY,   ESnapIf::Nest },
		{ TEXT("NestB"),     &S::NestB,     16, ESnapN::NestY,   ESnapIf::Nest },
		{ TEXT("Time"),      &S::Time,       4, ESnapN::Time,    ESnapIf::Always },
		{ TEXT("ReturnAcc"), &S::ReturnAcc,  4, ESnapN::Corner,  ESnapIf::Always },
		{ TEXT("ReturnTot"), &S::ReturnTot,  4, ESnapN::Corner,  ESnapIf::Always },
		{ TEXT("Load"),      &S::Load,       8, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("SortCnt"),   &S::SortCnt,    8, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("SusE"),      &S::SusE,       4, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("SedQ"),      &S::SedQ,       8, ESnapN::Cell,    ESnapIf::Always },
		{ TEXT("BSort"),     &S::BSort,      4, ESnapN::Cell64,  ESnapIf::WetDry },
	};
	const int64 N = (int64)P.NX * P.NY, C = (int64)(P.NX + 1) * (P.NY + 1), NestNY = P.NestOuter ? P.NestOuter->GetNY() : 1;
	Out.Reset();
	for (const FSnapDesc& D : T)
	{
		bool bOn = true;
		switch (D.Cond)
		{
		case ESnapIf::Disp:   bOn = P.bDispersive; break;
		case ESnapIf::Tke:    bOn = P.bTke || (P.bBoreKb && P.bSus && !P.bDispersive); break;   // Run: B.bBoreKb 와 같은 조건
		case ESnapIf::Sus:    bOn = P.bSus; break;
		case ESnapIf::Nest:   bOn = P.NestOuter != nullptr; break;
		case ESnapIf::Ground: bOn = P.bGround; break;
		case ESnapIf::WetDry: bOn = P.bWetDry; break;
		default: break;
		}
		if (!bOn) { continue; }
		const int64 Num = D.Count == ESnapN::Cell ? N : D.Count == ESnapN::Cell64 ? N * 64 : D.Count == ESnapN::Corner ? C : D.Count == ESnapN::Corner2 ? 2 * C : D.Count == ESnapN::NestY ? NestNY : 6;
		Out.Add({ &D, (uint32)(Num * D.Stride) });
	}
}

namespace
{
	TAutoConsoleVariable<int32> CVarSandGridSnapMB(TEXT("r.SandGrid.SnapMB"), 2048, TEXT("ui-02: 격자 하나의 스냅숏 슬롯 VRAM 예산 (MB) — 전용 VRAM 1/8 과 작은 쪽"), ECVF_Default);
	TAutoConsoleVariable<int32> CVarSandGridStateFailTest(TEXT("r.SandGrid.StateFailTest"), 0, TEXT("ui-02 시험용: 1 이면 PollState 가 readback Lock 실패처럼 끝낸다 (-savetest PollFailNoBundle)"), ECVF_RenderThreadSafe);
	constexpr uint32 GStMagic = 0x54534753u;   // "SGST"
	constexpr int32 GStVersion = 1, GStNumCpu = 8;

	// Run 과 같은 큐 (render thread): async (장면 hook) 면 이 프레임 격자 작업 뒤 (GSandJobs) · bPost 면 장면 끝 readback 자리 (GSandPost), 아니면 바로 그래프
	void RunAfterGrid(FRHICommandListImmediate& RHICmdList, uint64 Frame, bool bPost, TFunction<void(FRDGBuilder&)>&& Fn)
	{
		if (CVarSandGridAsync.GetValueOnRenderThread() != 0 && GSandHooked.load())
		{
			if (bPost) { GSandPost.Add(MoveTemp(Fn)); } else { GSandJobs.Add({ Frame, MoveTemp(Fn) }); }
			return;
		}
		FRDGBuilder G(RHICmdList, RDG_EVENT_NAME("SandGridSnap"));
		Fn(G);
		G.Execute();
		RHICmdList.ImmediateFlush(EImmediateFlushType::DispatchToRHIThread);
	}

	// CPU 상태 (Global Constraints): SeaLevel · BoundaryDepth · FricX · GwFixL/R · TideBaseSea/Depth · LastAMax
	//   ⚠ 새 CPU 상태 (Run 이 다음 프레임에 읽는 격자 멤버) → 여기 F[] · GStCpuNames · GStNumCpu (· FState::FSnapCpu::V) 를 같이 + GStVersion 올림. StateLayoutHash 가 이름 표를 본다
	const TCHAR* const GStCpuNames[GStNumCpu] = { TEXT("SeaLevel"), TEXT("BoundaryDepth"), TEXT("FricX"), TEXT("GwFixL"), TEXT("GwFixR"), TEXT("TideBaseSea"), TEXT("TideBaseDepth"), TEXT("LastAMax") };
	void SnapCpuIO(FSandGridGpuInit& P, float& TbS, float& TbD, float& LastA, float* V, bool bSet)
	{
		float* F[GStNumCpu] = { &P.SeaLevel, &P.BoundaryDepth, &P.FricX, &P.GwFixL, &P.GwFixR, &TbS, &TbD, &LastA };   // 순서 = GStCpuNames
		for (int32 k = 0; k < GStNumCpu; ++k) { if (bSet) { *F[k] = V[k]; } else { V[k] = *F[k]; } }
	}

	// 묶음 = 머리 (매직 · 판 · NX · NY · 버퍼 (이름, 바이트) 순서표 · 렌더 스칼라 · CPU 상태) + 버퍼 바이트 (표 순서)
	struct FStHead { int32 NX = 0, NY = 0; TArray<FString> Names; TArray<uint32> Bytes; uint8 bNestPrimed = 0, bSedIntPrev = 0; float GwZaq = 0.f; float Cpu[GStNumCpu] = {}; int64 DataOff = 0; };
	bool ReadStHead(const TArray<uint8>& In, FStHead& H, FString& Err)
	{
		FMemoryReader Ar(In);
		Ar.GetArchiveState().ArMaxSerializeSize = 256;   // ui-02 t4: 깨진 묶음 (파일) 의 이름 길이로 큰 할당을 하지 않게 — 버퍼 이름은 짧다
		uint32 Magic = 0; int32 Ver = 0, NumBuf = 0, NumCpu = 0;
		Ar << Magic << Ver;
		if (Ar.IsError() || Magic != GStMagic) { Err = TEXT("격자 상태 묶음이 아님"); return false; }
		if (Ver != GStVersion) { Err = FString::Printf(TEXT("묶음 판 %d (이 빌드 %d)"), Ver, GStVersion); return false; }
		Ar << H.NX << H.NY << NumBuf;
		if (Ar.IsError() || NumBuf < 0 || NumBuf > 256) { Err = TEXT("머리 깨짐 (버퍼 수)"); return false; }
		H.Names.SetNum(NumBuf); H.Bytes.SetNum(NumBuf);
		for (int32 k = 0; k < NumBuf && !Ar.IsError(); ++k) { Ar << H.Names[k] << H.Bytes[k]; }
		Ar << H.bNestPrimed << H.bSedIntPrev << H.GwZaq << NumCpu;
		if (Ar.IsError() || NumCpu != GStNumCpu) { Err = TEXT("머리 깨짐"); return false; }
		for (float& V : H.Cpu) { Ar << V; }
		if (Ar.IsError()) { Err = TEXT("머리 잘림"); return false; }
		H.DataOff = Ar.Tell();
		int64 Sum = H.DataOff; for (const uint32 B : H.Bytes) { Sum += B; }
		if (Sum != In.Num()) { Err = FString::Printf(TEXT("크기 다름 (%d B, 머리 기준 %lld B)"), In.Num(), Sum); return false; }
		return true;
	}
}

bool FSandGridGpu::HasPendingInput(const TCHAR* Who) const
{
	// Global Constraints: 뜨기는 Run 직후에만 — 아직 안 돈 스탬프 · 바닥 패치 · 시간 맞춤이 있으면 그 상태는 묶음 · 슬롯에 안 맞는다
	if (PendingStamps.Num() == 0 && PendingBedPatch.Num() == 0 && PendingSetTime < 0.f) { return false; }
	UE_LOG(LogTemp, Warning, TEXT("SandGrid %s 거부: 아직 안 돈 스탬프 %d · 바닥 패치 %d · 시간 맞춤 %d — Run 뒤에 다시"), Who, PendingStamps.Num() / 2, PendingBedPatch.Num(), PendingSetTime >= 0.f ? 1 : 0);
	return true;
}

FSandGridSnapshotInfo FSandGridGpu::SnapshotInfo() const
{
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	FSandGridSnapshotInfo I; I.NumBuffers = L.Num();
	for (const FState::FSnapEntry& E : L) { I.Bytes += E.Bytes; }
	return I;
}

int32 FSandGridGpu::AllocSnapshotSlots(int32 Count)
{
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	int64 Bytes = 0; for (const FState::FSnapEntry& E : L) { Bytes += E.Bytes; }
	int64 Budget = (int64)FMath::Max(0, CVarSandGridSnapMB.GetValueOnGameThread()) << 20;
	FTextureMemoryStats Ms; RHIGetTextureMemoryStats(Ms);
	if (Ms.DedicatedVideoMemory > 0) { Budget = FMath::Min(Budget, Ms.DedicatedVideoMemory / 8); }
	const int32 N = Bytes > 0 ? (int32)FMath::Clamp<int64>(Budget / Bytes, 0, FMath::Max(0, Count)) : 0;
	if (N < Count) { UE_LOG(LogTemp, Warning, TEXT("SandGrid 스냅숏 슬롯: %d 칸 요청 → %d 칸 (한 칸 %.1f MB · 예산 %.0f MB)"), Count, N, Bytes / 1048576.0, Budget / 1048576.0); }
	FState* S = State;
	ENQUEUE_RENDER_COMMAND(SandGridSnapAlloc)([S, L, N](FRHICommandListImmediate& RHICmdList)
	{
		S->Snap.Reset(); S->Snap.SetNum(N);
		FRDGBuilder G(RHICmdList, RDG_EVENT_NAME("SandGridSnapAlloc"));
		for (FState::FSnapSlot& Sl : S->Snap) { for (const FState::FSnapEntry& E : L) { Sl.Bufs.Add(MakeBuffer(G, E.D->Stride, (int32)(E.Bytes / E.D->Stride), E.D->Name)); } }
		G.Execute();
	});
	FlushRenderingCommands();
	S->SnapCpu.Reset(); S->SnapCpu.SetNum(N);
	return N;
}

void FSandGridGpu::FreeSnapshotSlots()
{
	FState* S = State;
	S->SnapCpu.Empty();
	ENQUEUE_RENDER_COMMAND(SandGridSnapFree)([S](FRHICommandListImmediate&) { S->Snap.Empty(); });
}

bool FSandGridGpu::CaptureSlot(int32 Slot)
{
	FState* S = State;
	if (!S->SnapCpu.IsValidIndex(Slot)) { UE_LOG(LogTemp, Warning, TEXT("SandGrid CaptureSlot %d 거부: 슬롯 없음 (%d 칸)"), Slot, S->SnapCpu.Num()); return false; }
	if (HasPendingInput(TEXT("CaptureSlot"))) { return false; }
	SnapCpuIO(Params, TideBaseSea, TideBaseDepth, LastAMax, S->SnapCpu[Slot].V, false);
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	const uint64 Frame = GFrameCounter;
	ENQUEUE_RENDER_COMMAND(SandGridCapture)([S, L, Slot, Frame](FRHICommandListImmediate& RHICmdList)
	{
		if (S->Snap.IsValidIndex(Slot)) { S->Snap[Slot].bTimeRb = false; }   // 아래 작업이 돌기 전 (async 같은 프레임) 복원은 시각을 모른다
		RunAfterGrid(RHICmdList, Frame, false, [S, L, Slot](FRDGBuilder& G)
		{
			// 그래프를 만드는 이 순간 (= 이 프레임 Run 의 Build 뒤) 의 핑퐁 포인터 · 스칼라
			if (!S->Snap.IsValidIndex(Slot)) { return; }
			FState::FSnapSlot& Sl = S->Snap[Slot];
			for (int32 e = 0; e < L.Num(); ++e) { AddCopyBufferPass(G, G.RegisterExternalBuffer(Sl.Bufs[e]), G.RegisterExternalBuffer(S->*(L[e].D->Ptr))); }
			Sl.Sc.bNestPrimed = S->bNestPrimed; Sl.Sc.bSedIntPrev = S->bSedIntPrev; Sl.Sc.GwZaq = S->GwZaq;
			if (!Sl.TimeRb.IsValid()) { Sl.TimeRb = MakeUnique<FRHIGPUBufferReadback>(TEXT("SandGrid.SnapTime")); }   // ui-02 t2: 복원 때 SimTimeSeen
			AddEnqueueCopyPass(G, Sl.TimeRb.Get(), G.RegisterExternalBuffer(S->Time), 4 * sizeof(float));
			Sl.bTimeRb = true;
		});
	});
	return true;
}

void FSandGridGpu::RestoreSlot(int32 Slot)
{
	FState* S = State;
	if (!S->SnapCpu.IsValidIndex(Slot)) { UE_LOG(LogTemp, Warning, TEXT("SandGrid RestoreSlot %d: 슬롯 없음 (%d 칸)"), Slot, S->SnapCpu.Num()); return; }
	SnapCpuIO(Params, TideBaseSea, TideBaseDepth, LastAMax, S->SnapCpu[Slot].V, true);
	PendingStamps.Reset(); PendingBedPatch.Reset(); PendingSetTime = -1.f;   // 복원 전 상태에 쌓인 것
	StateReplaced(nullptr);   // 시각은 렌더 스레드가 슬롯의 TimeRb 로 (아래)
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	const uint64 Frame = GFrameCounter;
	ENQUEUE_RENDER_COMMAND(SandGridRestore)([S, L, Slot, Frame](FRHICommandListImmediate& RHICmdList)
	{
		// ui-02 t2: 뜬 순간의 Time — 보통 이미 준비됨 (뜨기는 앞 프레임들). 뜨기 작업이 아직 안 돈 같은 프레임 복원이면 건너뜀 (다음 세대 readback 까지 이전 값)
		if (S->Snap.IsValidIndex(Slot) && S->Snap[Slot].bTimeRb)
		{
			FRHIGPUBufferReadback* R = S->Snap[Slot].TimeRb.Get();
			while (!R->IsReady()) { RHICmdList.ImmediateFlush(EImmediateFlushType::DispatchToRHIThread); FPlatformProcess::SleepNoStats(0.f); }
			float Tv[4] = {};
			if (const void* Src = R->Lock(4 * sizeof(float))) { FMemory::Memcpy(Tv, Src, 4 * sizeof(float)); }
			R->Unlock();
			S->SimTimeSeen.store(Tv[2], std::memory_order_relaxed);
		}
		RunAfterGrid(RHICmdList, Frame, false, [S, L, Slot](FRDGBuilder& G)
		{
			if (!S->Snap.IsValidIndex(Slot)) { return; }
			const FState::FSnapSlot& Sl = S->Snap[Slot];
			for (int32 e = 0; e < L.Num(); ++e) { AddCopyBufferPass(G, G.RegisterExternalBuffer(S->*(L[e].D->Ptr)), G.RegisterExternalBuffer(Sl.Bufs[e])); }
			S->bNestPrimed = Sl.Sc.bNestPrimed; S->bSedIntPrev = Sl.Sc.bSedIntPrev; S->GwZaq = Sl.Sc.GwZaq;
		});
	});
}

bool FSandGridGpu::RequestState()
{
	FState* S = State;
	if (S->bDlStWanted) { UE_LOG(LogTemp, Warning, TEXT("SandGrid RequestState 거부: 이전 요청 진행 중")); return false; }
	if (HasPendingInput(TEXT("RequestState"))) { return false; }
	S->bDlStWanted = true;
	float Cpu[GStNumCpu]; SnapCpuIO(Params, TideBaseSea, TideBaseDepth, LastAMax, Cpu, false);
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	const int32 NX = Params.NX, NY = Params.NY;
	const uint64 Frame = GFrameCounter;
	ENQUEUE_RENDER_COMMAND(SandGridRequestState)([S, L, NX, NY, Frame, Cpu0 = TArray<float>(Cpu, GStNumCpu)](FRHICommandListImmediate& RHICmdList)
	{
		RunAfterGrid(RHICmdList, Frame, true, [S, L, NX, NY, Cpu0](FRDGBuilder& G)
		{
			S->DlStFrozen.Reset(); S->DlStBytes.Reset(); S->DlStBuf.Reset(); S->DlStChunks.Reset();
			{
				FMemoryWriter Ar(S->DlStBuf);
				uint32 Magic = GStMagic; int32 Ver = GStVersion, X = NX, Y = NY, NumBuf = L.Num(), NumCpu = GStNumCpu;
				Ar << Magic << Ver << X << Y << NumBuf;
				for (const FState::FSnapEntry& E : L) { FString Nm(E.D->Name); uint32 B = E.Bytes; Ar << Nm << B; }
				uint8 b0 = S->bNestPrimed ? 1 : 0, b1 = S->bSedIntPrev ? 1 : 0; float Z = S->GwZaq;
				Ar << b0 << b1 << Z << NumCpu;
				for (float V : Cpu0) { Ar << V; }
			}
			int64 Sum = S->DlStBuf.Num();
			for (const FState::FSnapEntry& E : L)
			{
				// 이 순간을 VRAM 에 얼림 (GPU→GPU — 빠름). readback 은 PollState 가 조각으로
				FRDGBufferRef F = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(E.D->Stride, FMath::Max(1, (int32)(E.Bytes / E.D->Stride))), TEXT("SandGrid.DlStFrozen"));
				AddCopyBufferPass(G, F, G.RegisterExternalBuffer(S->*(E.D->Ptr)));
				S->DlStFrozen.Add(G.ConvertToExternalBuffer(F));
				S->DlStBytes.Add(E.Bytes);
				Sum += E.Bytes;
			}
			S->DlStBuf.Reserve((int32)Sum);   // ui-02 t4: 한 번에 잡음 (버퍼마다 다시 잡고 옮기지 않게)
			S->DlStIssue = 0; S->DlStIssueOff = 0; S->bDlStFail = false;
			S->bDlStBusy = true;
		});
	});
	return true;
}

ESandStatePoll FSandGridGpu::PollState(TArray<uint8>& Out)
{
	FState* S = State;
	{
		FScopeLock Lk(&S->StLock);
		if (S->bStReady)
		{
			const bool bFail = S->bStFailed;
			if (bFail) { Out.Reset(); } else { Out = MoveTemp(S->StReady); }
			S->StReady.Reset(); S->bStReady = false; S->bStFailed = false; S->bDlStWanted = false;
			return bFail ? ESandStatePoll::Failed : ESandStatePoll::Ready;
		}
	}
	if (!S->bDlStWanted) { return ESandStatePoll::Pending; }
	ENQUEUE_RENDER_COMMAND(SandGridPollState)([S](FRHICommandListImmediate& RHICmdList)
	{
		if (!S->bDlStBusy) { return; }
		const bool bForceFail = CVarSandGridStateFailTest.GetValueOnRenderThread() != 0;   // 시험용: Lock 실패 경로
		// 1. 준비된 조각을 순서대로 붙임 (기다리지 않음 — 안 됐으면 다음 Poll)
		while (S->DlStChunks.Num() > 0 && !S->bDlStFail && S->DlStChunks[0].Rb->IsReady())
		{
			FState::FDlChunk& C = S->DlStChunks[0];
			const void* Src = C.Rb->Lock(C.Bytes);
			if (Src && !bForceFail) { const int32 At = S->DlStBuf.AddUninitialized(C.Bytes); FMemory::Memcpy(S->DlStBuf.GetData() + At, Src, C.Bytes); }
			else
			{
				S->bDlStFail = true;
				if (bForceFail) { UE_LOG(LogTemp, Warning, TEXT("SandGrid PollState: r.SandGrid.StateFailTest — 이 요청은 실패 (묶음 안 줌)")); }   // 시험은 Error 로 커맨드릿 종료 코드를 바꾸지 않게
				else { UE_LOG(LogTemp, Error, TEXT("SandGrid PollState: 조각 Lock 실패 — 이 요청은 실패 (묶음 안 줌)")); }
			}
			C.Rb->Unlock();
			S->DlStChunks.RemoveAt(0);
		}
		// 2. 다음 조각 하나 (≤ 8 MB) — 얼린 버퍼 구간을 작은 버퍼로 복사해 readback (한 번에 둘까지 걸어 둠)
		constexpr uint32 ChunkBytes = 8u << 20;
		if (!S->bDlStFail && S->DlStIssue < S->DlStFrozen.Num() && S->DlStChunks.Num() < 2)
		{
			const int32 e = S->DlStIssue;
			const uint32 N = FMath::Min(S->DlStBytes[e] - S->DlStIssueOff, ChunkBytes);
			FRDGBuilder G(RHICmdList, RDG_EVENT_NAME("SandGridStateChunk"));
			FRDGBufferRef Tmp = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4, FMath::Max(1u, N / 4)), TEXT("SandGrid.DlStChunk"));
			AddCopyBufferPass(G, Tmp, 0, G.RegisterExternalBuffer(S->DlStFrozen[e]), S->DlStIssueOff, N);
			FState::FDlChunk& C = S->DlStChunks.AddDefaulted_GetRef();
			C.Rb = MakeUnique<FRHIGPUBufferReadback>(TEXT("SandGrid.DlState"));
			C.Bytes = N;
			AddEnqueueCopyPass(G, C.Rb.Get(), Tmp, N);
			G.Execute();
			S->DlStIssueOff += N;
			if (S->DlStIssueOff >= S->DlStBytes[e]) { S->DlStFrozen[e].SafeRelease(); ++S->DlStIssue; S->DlStIssueOff = 0; }   // 다 건 버퍼는 VRAM 놓음
		}
		if (!S->bDlStFail && (S->DlStIssue < S->DlStFrozen.Num() || S->DlStChunks.Num() > 0)) { return; }   // 남은 것은 다음 Poll 에서
		const bool bFail = S->bDlStFail;
		TArray<uint8> Buf = MoveTemp(S->DlStBuf);
		S->DlStFrozen.Reset(); S->DlStBytes.Reset(); S->DlStBuf.Reset(); S->DlStChunks.Reset(); S->DlStIssue = 0; S->DlStIssueOff = 0; S->bDlStFail = false; S->bDlStBusy = false;
		FScopeLock Lk(&S->StLock);
		if (bFail) { Buf.Reset(); }
		S->StReady = MoveTemp(Buf); S->bStReady = true; S->bStFailed = bFail;
	});
	return ESandStatePoll::Pending;
}

void FSandGridGpu::StateReplaced(const float* SimT)
{
	// ui-02 t2: 복원 · 올리기 — 진행 중인 readback (시각 · 최대 파속 링 · 수면 · 바닥) 은 바뀌기 전 상태라 세대를 올려 버린다.
	// 시각 · 최대 파속은 새 상태 값으로 바로 (게임 스레드가 다음 프레임에 읽는 값이 복원 전 것이 아니게). 이미 받아 둔 수면 · 바닥도 버리고 다시 요청
	FState* S = State;
	S->StGen.fetch_add(1, std::memory_order_relaxed);
	S->AMaxSeen.store(LastAMax, std::memory_order_relaxed);
	if (SimT) { S->SimTimeSeen.store(*SimT, std::memory_order_relaxed); }
	{ FScopeLock Lk(&S->WLock); if (S->bWReady) { S->WReady.Reset(); S->bWReady = false; S->bWantW.store(true, std::memory_order_relaxed); } }
	{ FScopeLock Lk(&S->BedLock); if (S->bBedReady) { S->BedReady.Reset(); S->bBedReady = false; S->bWantBed.store(true, std::memory_order_relaxed); } }
}

bool FSandGridGpu::CanRequestState() const
{
	return !State->bDlStWanted && PendingStamps.Num() == 0 && PendingBedPatch.Num() == 0 && PendingSetTime < 0.f;
}

bool FSandGridGpu::CheckState(const TArray<uint8>& In, FString& OutErr) const
{
	FStHead H;
	if (!ReadStHead(In, H, OutErr)) { return false; }
	if (H.NX != Params.NX || H.NY != Params.NY) { OutErr = FString::Printf(TEXT("격자 크기 다름 (묶음 %d×%d · 이 격자 %d×%d)"), H.NX, H.NY, Params.NX, Params.NY); return false; }
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	if (H.Names.Num() != L.Num()) { OutErr = FString::Printf(TEXT("버퍼 수 다름 (묶음 %d · 이 격자 %d)"), H.Names.Num(), L.Num()); return false; }
	for (int32 e = 0; e < L.Num(); ++e)
	{
		if (H.Names[e] != L[e].D->Name || H.Bytes[e] != L[e].Bytes) { OutErr = FString::Printf(TEXT("버퍼 %d 다름 (묶음 %s %u B · 이 격자 %s %u B)"), e, *H.Names[e], H.Bytes[e], L[e].D->Name, L[e].Bytes); return false; }
	}
	return true;
}

bool FSandGridGpu::UploadState(const TArray<uint8>& In, FString& OutErr)
{
	if (!CheckState(In, OutErr)) { return false; }
	FStHead H; ReadStHead(In, H, OutErr);
	TArray<FState::FSnapEntry> L; FState::SnapList(Params, L);
	int64 TimeOff = -1, Off = H.DataOff;
	for (int32 e = 0; e < L.Num(); ++e)
	{
		if (L[e].D->Ptr == &FState::Time) { TimeOff = Off; }
		Off += L[e].Bytes;
	}
	SnapCpuIO(Params, TideBaseSea, TideBaseDepth, LastAMax, H.Cpu, true);
	PendingStamps.Reset(); PendingBedPatch.Reset(); PendingSetTime = -1.f;
	float SimT = 0.f; if (TimeOff >= 0) { FMemory::Memcpy(&SimT, In.GetData() + TimeOff + 2 * sizeof(float), sizeof(float)); }
	FState* S = State;
	TSharedRef<TArray<uint8>> D = MakeShared<TArray<uint8>>(In);
	FState::FSnapScalars Sc; Sc.bNestPrimed = H.bNestPrimed != 0; Sc.bSedIntPrev = H.bSedIntPrev != 0; Sc.GwZaq = H.GwZaq;
	const int64 Off0 = H.DataOff; const float AMax = LastAMax;
	const uint64 Frame = GFrameCounter;
	StateReplaced(&SimT);
	ENQUEUE_RENDER_COMMAND(SandGridUploadState)([S, L, D, Off0, Sc, SimT, AMax, Frame](FRHICommandListImmediate& RHICmdList)
	{
		// ui-02 t2: 렌더 순서에서도 한 번 더 — 게임 스레드가 세대를 올리기 직전에 세대 검사를 통과한 앞 Run 의 readback 이 덮었을 수 있다
		S->SimTimeSeen.store(SimT, std::memory_order_relaxed); S->AMaxSeen.store(AMax, std::memory_order_relaxed);
		RunAfterGrid(RHICmdList, Frame, false, [S, L, D, Off0, Sc](FRDGBuilder& G)
		{
			// 임시 버퍼에 올리고 복사 패스 — QueueBufferUpload 는 그래프 맨 앞에서 돌아 같은 그래프의 Run 패스보다 먼저 쓰일 수 있다 (async)
			int64 Off = Off0;
			for (const FState::FSnapEntry& E : L)
			{
				FRDGBufferRef Tmp = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(E.D->Stride, E.Bytes / E.D->Stride), TEXT("SandGrid.StUpload"));
				G.QueueBufferUpload(Tmp, D->GetData() + Off, E.Bytes, ERDGInitialDataFlags::None);
				AddCopyBufferPass(G, G.RegisterExternalBuffer(S->*(E.D->Ptr)), Tmp);
				Off += E.Bytes;
			}
			S->bNestPrimed = Sc.bNestPrimed; S->bSedIntPrev = Sc.bSedIntPrev; S->GwZaq = Sc.GwZaq;
		});
	});
	return true;
}

TConstArrayView<uint8> FSandGridGpu::StateBuffer(const TArray<uint8>& In, const TCHAR* Name)
{
	FStHead H; FString Err;
	if (!ReadStHead(In, H, Err)) { return {}; }
	int64 Off = H.DataOff;
	for (int32 e = 0; e < H.Names.Num(); ++e)
	{
		if (H.Names[e] == Name) { return TConstArrayView<uint8>(In.GetData() + Off, (int32)H.Bytes[e]); }
		Off += H.Bytes[e];
	}
	return {};
}

uint32 FSandGridGpu::StateLayoutHash()
{
	// ui-02 t4: 조건 버퍼를 다 켠 1×1 격자의 표 (이름 · 바이트) — 칸 수는 지문의 격자 크기가 따로 본다
	FSandGridGpuInit P; P.NX = 1; P.NY = 1; P.bDispersive = true; P.bTke = true; P.bSus = true; P.bGround = true; P.bWetDry = true;
	TArray<FState::FSnapEntry> L; FState::SnapList(P, L);
	uint32 H = FCrc::MemCrc32(&GStVersion, sizeof(GStVersion));
	for (const FState::FSnapEntry& E : L) { H = FCrc::StrCrc32(E.D->Name, H); H = FCrc::MemCrc32(&E.Bytes, sizeof(E.Bytes), H); }
	// 최종 리뷰 I3: CPU 상태 표 (개수 · 이름) 도 — CPU 칸이 바뀐 빌드의 저장 파일도 거른다
	static_assert(sizeof(FState::FSnapCpu::V) / sizeof(float) == GStNumCpu, "FSnapCpu::V 크기 = GStNumCpu");
	H = FCrc::MemCrc32(&GStNumCpu, sizeof(GStNumCpu), H);
	for (const TCHAR* N : GStCpuNames) { H = FCrc::StrCrc32(N, H); }
	return H;
}
