// M3 T1 — 얕은 물 격자 GPU 판 (m3-plan.md · Shaders/Private/SandGrid.usf). CPU 기준판은 BeachSimulator/Grid/SandGridCpu.
// 칸 크기 · 영역은 바꿀 수 있게 (m3-plan: 칸 5cm, 영역은 T5 비용으로).

#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"

struct FSandGridGpuInit
{
	int32 NX = 0, NY = 0;
	float Dx = 0.05f, Dy = 0.05f;
	float Gravity = 9.81f, Theta = 1.3f, Cfl = 0.25f, HDry = 1e-4f;
	float ThetaY = 0.f;             // y 재구성 θ (papers D-M7-56) — 0 이면 Theta. Theta 보다 크면 물가 (반쯤 젖은 칸 · h < ThetaYHMin) 에서 1
	float ThetaYHMin = 0.01f;       // ThetaY < 0 이면 y 기울기 무제한 중앙 차분 (진단용, m3-log #101)
	int32 TanUp = 0;                // 접선 운동량을 질량 flux 부호로 upwind (HLLC 식, m3-log #101): 0 끔 · 1 y 면만 · 2 x · y 면 모두
	float EpsDesing = 0.f;          // 0 이면 max(Dx, Dy)⁴
	bool  bWetDry = true;
	float Manning = 0.f;            // 바닥 마찰 n. 실험 유리 수조 0.01 (m3-log #4), 모래 0.02~0.03
	// T3 바다 쪽 경계 (+x) — 리만 불변량 입사 · 반사 흡수 (papers D-M3-5). 끄면 벽
	bool  bOpenEast = false;
	float SeaLevel = 0.f;
	float BoundaryDepth = 0.f;      // 경계 정지 수심
	float Tide = 0.f;               // M5 E1 처음 조석 수위 (m) — SeaLevel · BoundaryDepth 에 더함 (SetTide 와 같은 뜻). W 는 만든 쪽이 이 수위로 채운다
	TArray<FVector4f> Waves;        // (a, ω, φ, k_y) 성분 — 입사 η(y, t) = Σ a·cos(φ + k_y·y − ωt)
	bool  bPeriodicY = false;       // 해안선 방향 주기 경계 (끄면 벽)
	float IgGain = 0.f;             // T3b 장주기파: η_IG = IgGain·(A² − Σa²), A = 성분 포락선. 0 이면 끔
	bool  bDispersive = false;      // T3c Madsen & Sørensen 1992 Boussinesq (Celeris 방식). 줄 길이 ≤ 1024, 경계는 벽으로 (열린 · 주기 경계 근처 처리는 c4)
	float BreakStop = 0.3f;         // 쇄파 종료 ε — 켜진 칸은 ε < 이 값까지 NSW 유지 (Tonelli & Petti, papers D-M3-17). 0 이면 순간 판정
	float DispOffDepth = 0.f;      // 정지 수심 < 값 이면 분산 끔 (그 위 값의 2 배까지 선형으로 켬) — 쇄파대 안쪽 고정 NSWE (m3-log #90). 0 이면 끔
	float BreakEps = 0.f;           // BreakMode 3 시작 보조: |η|/h₀ > 값 이면 (η_t 조건과 OR) — FUNWAVE SWE_ETA_DEP · Tonelli-Petti 0.8 (papers D-M7-41). 0 이면 끔
	float BreakSlope = 0.f;         // BreakMode 2 기울기 조건 tan φ_c (Kazolea & Ricchiuto 2018: φ_c 30° → 0.577). 0 이면 끔
	float EddyDelta = 1.2f;
	bool  bBreakRoller = false;
	bool  bTke = false;             // TKE 쇄파 와점성 (Kazolea & Ricchiuto 2018, papers D-M7-3) — 분산 격자에서만
	float TkeKappa = 0.8f, TkeSigma = 0.4f;   // Hansen & Svendsen 평면 해변 · Nwogu 값     // 쇄파 칸 묶음 → roller 길이로 넓힘 (papers D-M3-22)
	float BreakTbrk = 12.f;         // BreakMode 3 (FUNWAVE 나이 · 번짐 와점성) 쇄파 지속 T_brk (s)         // BreakMode 2 Kennedy 와점성 δ_b (Kennedy et al. 2000 · FUNWAVE-TVD)
	int32 BreakMode = 1;            // 1: 시작 (∂η/∂t)/√(gh) > BreakRatio (SWASH · Kazolea, D-M3-18) · 0: |η|/h (Tonelli & Petti)
	float BreakRatio = 0.8f;        // 쇄파 전환 |η|/h (Tonelli & Petti 2009). 0 이면 끔
	int32 DispTaper = 8;            // T3c c4 열린 경계 쪽 분산 줄이는 칸 수 (d → 0)
	float IgFmax = 0.f;             // F4 (papers D-M7-49): 묶인 IG 쌍의 차주파수 상한 (Hz, 0 이면 없음). 같은 (Ω, k_y) 쌍은 칸 하나로 합침 (복소 η · u · v)
	float WaveTc = 0.f;             // F4 (papers D-M7-53): 성분 · IG 칸 주파수가 모두 1/WaveTc 의 정수배면 > 0 — 경계 입사파를 (줄 × 시간) 주기 표로 (역 FFT) 미리 만들어 보간. 0 이면 매 서브스텝 직접 합
	int32 IncTabM = 16384;          // 표 시간 샘플 수 (2 의 거듭제곱) — 간격 WaveTc / M
	bool  bBoundIg = false;         // T3c c4 경계에 묶인 장주기파 (성분 쌍, LHS 1962 방향 일반화 — m3-plan c4)
	class FSandGridGpu* NestOuter = nullptr;   // T3c c4 한 방향 nesting: 동쪽 입사를 이 바깥 격자에서 (바깥을 같은 프레임에 먼저 Advance). y 길이는 같게
	float NestX = 0.f;              // 바깥 격자 좌표에서 이 격자 동쪽 경계 x (m)
	float Ks = 0.f;                 // White-Colebrook k_s (m, papers D-M3-15): > 0 이면 Manning · 구역 대신 영역 전체 한 식
	float ManningSwash = 0.f, FricX = 0.f;   // 구역 마찰 (papers D-M3-13/14): x < FricX (swash 구역) 칸은 ManningSwash (FricX 0 이면 안 씀)
	bool  bGround = false;          // T3c c6 지하수 · 침투 (m3-plan c6 — Dupuit Darcy + Green–Ampt + 침출). 대수층 바닥 = 최저 바닥 − 1 m
	float GwK = 5e-4f;              // 투수 계수 m/s (중사, papers D-M3-12)
	float GwPsi = 0.05f;            // 습윤 전선 흡인 m (Rawls 1983 모래)
	float GwNe = 0.3f;              // 유효 공극률
	float GwZaqSet = NAN;           // M5 E2 대수층 바닥 z (m) 지정 — NaN 이면 최저 바닥 − 1 m
	float GwFixL = NAN, GwFixR = NAN;   // M5 E2 지하수면 고정 수두 (Dirichlet, m): x 첫 칸 · 끝 칸 — NaN 이면 무유량. 마른 (지표와 연결 안 된) 칸에만. 실행 중 SetGwFix
	// T4a 모래 (m3-plan T4, papers D-M3-23): MPM 소류사 + Exner (꼭짓점 바닥) + 사태. 서브스텝 끝 약결합
	bool  bMorph = false;
	float SedD50 = 2.5e-4f;         // m
	float SedS = 2.65f;             // 상대 밀도 (석영)
	float SedPor = 0.4f;            // 공극률 (XBeach por)
	float Morfac = 1.f;             // 지형 과장 배수 (XBeach morfac)
	bool  bSus = false;             // T4b 부유사 (papers D-M3-25)
	float SedD90 = 3e-4f;           // m — XBeach 예제 값 (근거 약함)
	float SusTsfac = 0.1f, SusTsmin = 0.5f, SusCmax = 0.1f;   // XBeach 기본
	float SusHdep = 0.f;   // T1d: h < 값이면 hC_eq ∝ h (C_eq 분모 max(h, 값)) — Pritchard & Hogg 2005 q = A h u³ 꼴, Li 2017 (papers D-M7-32)
	float SusBackRatio = 0.f;   // T1 A: swash (바닥 > 정지 수면) 내림 흐름에서 C_eq ÷ 값 — Masselink & Hughes 1998 오름/내림 수송 비 ≈ 2 (papers D-M7-33/43). 0 이면 끔
	float SusHmin = 0.f;   // T1c: h < 값이면 부유 연행 없음 (C_eq = 0) — sheet-flow 층 (Lanckriet 2014) · Delft3D SedThr (papers D-M7-27)
	bool  bSedClosed = false;
	bool  bSedKb = false;
	bool  bBoreKb = false;          // T1: 안쪽 NSWE 격자 bore 난류 k → 부유사 C_eq (papers D-M7-26)
	bool  bSedDiag = false;
	bool  bForceLongSolve = false;   // 검증용: x 줄 NX > 64 면 SolveLongCS · EddyLongCS 로 (m3-log #83)
	float SedCfUp = 0.f, SedCfBack = 0.f;   // > 0: 소류 c_f 오름 / 내림 상수 (τ = ρ c_f u²)
	float VrF25 = 0.f;              // > 0: van Rooijen 2012 소류사 (식 4–9), f_2.5 Swart         // 수송 분해 진단 누적 (-seddiag)           // 쇄파 난류 k_b 를 모래 수송에 (papers D-M6-3)       // 바다 경계 모래 플럭스 0 (시험용)
	float SedPhaseDeg = 0.f;        // Nielsen 전단 위상 앞섬 φτ (도, 0 = 끔 · Nielsen 2006 은 51) — papers D-M6-1
	float SedOmega = 0.f;
	float SedAccTauW = 0.1f;        // 가속도 저역 통과 τ·ω_p (임의)
	float SedAccHMin = 0.02f;       // 가속 항 최소 수심 m (임의)           // ω_p = 2π/T_p (rad/s)
	float AvalDry = 1.f, AvalWet = 0.3f;   // 사태 임계 기울기 (XBeach dryslp · wetslp)
	bool  bAvalDiag = false;        // 사태 이웃 8 (대각 포함) — 4 이웃은 판 구덩이가 사각뿔이 된다. 게임만 켬 (측정 경로는 예전 그대로)
	TArray<float> GwInit;           // 처음 지하수면 NX·NY (비면 min(B, SeaLevel)) — 시험용
	TArray<float> BCorner;          // (NX+1)·(NY+1)
	TArray<float> W, HU, HV;        // NX·NY
};

/** ui-02 t1 상태 묶음 크기 — 한 슬롯 (= 내려받는 버퍼 바이트 합) */
struct FSandGridSnapshotInfo { int32 NumBuffers = 0; int64 Bytes = 0; };
/** PollState 결과 — Failed: 그 요청은 끝 (Out 비움, 묶음 없음 — 다시 RequestState) */
enum class ESandStatePoll : uint8 { Pending, Ready, Failed };

class SANDGPU_API FSandGridGpu
{
public:
	FSandGridGpu();
	/** perf-01 a1: 장면 렌더 hook 등록 — r.SandGrid.Async 1 이면 격자 패스를 장면 graph 안 async compute 로 (게임에서만, 화면 1 프레임 늦음) */
	static void EnableSceneHook();
	~FSandGridGpu();
	/** 쌓인 async 격자 작업 · readback 을 지금 다 돌린다 (게임 스레드, 렌더 플러시). 작업이 날 포인터로 쥔 것 (입자 시뮬 위치 버퍼 · SetStructSource) 을 지우기 전에 */
	static void FlushPendingJobs();

	void Init(const FSandGridGpuInit& In);
	/** T6 도구: 다음 Advance / StepFixed 맨 앞에 반영. (X, Y) m · 반지름 m · 바닥 부피 m³ (+ 쌓기, − 파기) 또는 물 부피 m³ (+). 칸 합으로 정규화해 요청 부피가 격자에 정확히 들어간다 */
	void QueueBedStamp(float X, float Y, float Radius, float Volume);
	void QueueWaterStamp(float X, float Y, float Radius, float Volume);
	/** 삽 한 번: 날 모양 (반폭 HalfW · 반길이 HalfL, 방향 Dir = 날끝 쪽) 으로 가운데 깊이 Depth (m) 만큼 판다. 부피가 MaxVolume 을 넘으면 그만큼 얕게.
	 *  판 부피 m³ 를 돌려준다 (대수층 바닥에 잘리는 몫은 빼지 않음 — QueueBedStamp 와 같음) */
	float QueueBedShovel(float X, float Y, FVector2f Dir, float HalfW, float HalfL, float Depth, float MaxVolume = FLT_MAX);
	void SetFricX(float X) { Params.FricX = X; }   // swash 구역 경계 갱신 (FSwashZone)
	/** M5 E1 조석 (m5-plan E1, papers D-M5-2): 정지 수위 · 바다 경계 정지 수심을 Init 값 + Offset 으로 — 다음 Advance 부터.
	 *  흡수 경계 (리만) 의 기준 수위가 조석을 따라가고 입사파는 그 위에 얹힌다 (FUNWAVE TIDAL_BC_GEN_ABS 꼴). 쇄파 · 분산 · TKE 의 정지 수심도 같이 */
	void SetTide(float Offset) { Params.SeaLevel = TideBaseSea + Offset; Params.BoundaryDepth = TideBaseDepth + Offset; }
	float GetSeaLevel() const { return Params.SeaLevel; }
	/** M5 E2 지하수 고정 수두 (x 첫 칸 · 끝 칸, NaN = 무유량) — 다음 Advance / StepFixed 부터 */
	void SetGwFix(float L, float R) { Params.GwFixL = L; Params.GwFixR = R; }
	/** 고정 Δt 로 NumSteps 서브스텝 (CPU 대조용) */
	void StepFixed(float Dt, int32 NumSteps);
	/** 적응 Δt (CFL) 로 FrameTime 만큼, 최대 MaxSub 서브스텝. Δt 는 GPU 가 정한다 (기다리지 않음). 쓴 시간은 Download 의 SimTime */
	void Advance(float FrameTime, int32 MaxSub);
	/** 동기 내려받기 (시험용) */
	void Download(TArray<float>& OutW, TArray<float>& OutHU, TArray<float>& OutHV, float* OutSimTime = nullptr) const;
	/** 지하수 (η_gw, δ) 동기 내려받기 · 대수층 바닥 */
	void DownloadGround(TArray<FVector2f>& OutGw, float* OutZaq = nullptr) const;
	void DownloadNu(TArray<float>& OutNu) const;
	/** T5: 프레임마다 (w, h, b, 젖음) 를 쓸 RGBA32F 렌더 타깃 (UAV 가능, NX·NY). 렌더 스레드 자원을 넘긴다 */
	void SetExportTarget(class FTextureRenderTargetResource* Rt, float DryRatePerFrame);
	/** 비동기 수면 내려받기 — 요청하고 다음 Tick 들에서 Poll (기다리지 않음). swash 구역 · 진단용 */
	void RequestW();
	bool PollW(TArray<float>& OutW);
	/** mp-01: 비동기 꼭짓점 바닥 내려받기 (RequestW / PollW 와 같은 형식) — (NX+1)·(NY+1), b + b_struct */
	void RequestBed();
	bool PollBed(TArray<float>& OutBCorner);
	/** mp-01: 꼭짓점 바닥 타일 덮어쓰기 — Tiles (ty·NTX + tx, Tile×Tile 꼭짓점) 의 점을 BCorner 값으로. 다음 Run 맨 앞 (스탬프 앞) 에 반영,
	 *  스탬프와 같은 길 (DB → SedApply → SedCell: 물 깊이 유지 · BSort). 주기 y 면 줄 0 을 쓸 때 줄 NY 도 같은 값 */
	void UploadBedPatch(const TArray<float>& BCorner, const TArray<int32>& Tiles, int32 Tile);
	/** mp-01 t6: 다음 Advance 시작에 시뮬 시간 ([2]) 을 T 로 — 늦은 접속 클라이언트가 방장 시간으로 한 번 뛸 때만 */
	void SetSimTime(float T) { PendingSetTime = T; }
	float LastSimTime() const;
	void DownloadSus(TArray<float>& OutS) const;
	void DownloadFoam(TArray<float>& OutF) const;   // 칸 거품 F (0–1), 동기 — 거품 진단 (m3-log #74)   // 칸 S = hC (m), 동기
	void DownloadSedDiag(TArray<FVector4f>& Out0, TArray<FVector4f>& Out1, TArray<FVector4f>* Out2 = nullptr, TArray<FVector4f>* Out3 = nullptr, TArray<FVector4f>* Out4 = nullptr, TArray<FVector4f>* Out5 = nullptr, TArray<FVector4f>* Out6 = nullptr, TArray<FVector4f>* Out7 = nullptr) const;   // 칸 시간 적분 (SandGrid.usf SedDiag 주석)
	void DownloadBed(TArray<float>& OutBCorner, bool bStruct = false) const;   // 꼭짓점 바닥 (NX+1)·(NY+1), 동기. 물이 보는 유효 바닥 b + b_struct · bStruct 면 b_struct (M4 T2)
	void DownloadBreakDiag(TArray<FVector2f>& Out) const;
	void ResetBreakDiag();   // 칸별 (최대 |∇η|, 최대 η_t/√(gH)) — 시작부터 누적 (진단)   // 쇄파 와점성 ν (진단, D-M3-20)
	/** 마지막 Step 의 GPU 시간 (타임스탬프, ms) */
	void DownloadTime(float* OutSimTime) const;   // 시간 · 최대 파속만 (16 B) — 서브스텝 수 갱신용
	float LastGpuMs() const;   // 비동기 타임스탬프 (1~3 프레임 전 Run, ms)
	int32 GetLastSubsteps() const { return LastSubsteps; }

	/** M4 T1: 꼭짓점 바닥 버퍼 (m, (NX+1)·(NY+1)) — 입자 지면이 같은 GPU 버퍼를 읽는다. Init 뒤 고정 핸들 */
	TRefCountPtr<FRDGPooledBuffer> GetBedBuffer() const;
	/** M4 T3: 격자 상태 U0 (칸 float4, x = 수면 w m) — 입자 젖음이 읽는다 */
	TRefCountPtr<FRDGPooledBuffer> GetWaterBuffer() const;
	/** M4 T4 ①: 칸 벽 하중 (float2, N) — 마스크가 켜진 Run 끝에 갱신 */
	TRefCountPtr<FRDGPooledBuffer> GetLoadBuffer() const;
	/** M4 T5 파괴 환원: 꼭짓점 uint 누적 (1/65536 입자). Scale = 1/65536 입자의 바닥 높이 (m). 0 = 끔. 마스크 패스 (SetStructSource) 와 같이 돈다 */
	TRefCountPtr<FRDGPooledBuffer> GetReturnBuffer() const;
	void SetReturnScale(float S) { ReturnScale = S; }
	float GetReturnScale() const { return ReturnScale; }
	/** 진단: 환원 누적 (꼭짓점 uint, 1/65536 입자) — 처음부터 되돌린 양 */
	void DownloadReturnTot(TArray<uint32>& Out) const;
	void DownloadLoad(TArray<FVector2f>& Out) const;   // 동기 (시험용)
	void DownloadSortCnt(TArray<FUintVector2>& Out) const;   // 동기. 칸별 (SedCellCS 에서 Δb ≠ 0 이었던 횟수, BSort 재정렬 횟수) — -seddiag 일 때만 셈 (perf-01)
	/** M4 T2: 꼭짓점 b_struct 버퍼 (m) — 입자 지면은 Bed − Struct */
	TRefCountPtr<FRDGPooledBuffer> GetStructBuffer() const;
	/** M4 T2 장애물 마스크: 매 Advance 맨 앞에 입자 위치 (지난 프레임) → b_struct. Sim 은 SetStructSource(nullptr) 전까지 살아 있어야 한다.
	 *  Map: 입자 좌표 (cm) ↔ 격자 — 칸 (cm) · 꼭짓점 (0,0) 위치 · b = 0 높이 · 입자 반지름 */
	struct FStructMap { float CellCm = 5.f; FVector2f OriginCm = FVector2f::ZeroVector; float ZCm = 0.f; float RadiusCm = 2.5f; };
	void SetStructSource(const class FSandGpuSim* Sim, const FStructMap& Map);
	/** 시험용: 고정 위치 (xyz cm · w 역질량). 비우면 다음 Run 에 b_struct 가 0 으로 */
	void SetStructPositions(const TArray<FVector4f>& Pos, const FStructMap& Map);
	int32 GetNX() const { return Params.NX; }
	int32 GetNY() const { return Params.NY; }

	// ui-02 t1 상태 묶음 (ui-02-impl.md Global Constraints 버퍼 표) — 진짜 상태 버퍼 + 렌더 스칼라 + CPU 상태. 뜨기 · 되돌리기는 Run 뒤 같은 큐 (async 면 GSandJobs)
	FSandGridSnapshotInfo SnapshotInfo() const;
	/** GPU 슬롯 Count 칸 잡기 → 실제 잡은 칸 수 (VRAM 예산 r.SandGrid.SnapMB · 전용 VRAM 1/8 넘으면 적게). 다시 부르면 예전 슬롯은 버린다 */
	int32 AllocSnapshotSlots(int32 Count);
	void FreeSnapshotSlots();
	/** 지금까지 넣은 Run 끝 상태 → 슬롯 (GPU→GPU 복사). 뜨기는 Run 직후에만 — 아직 안 돈 스탬프 · 바닥 패치 · 시간 맞춤이 있거나 슬롯이 없으면 거부 (false, 로그) */
	[[nodiscard]] bool CaptureSlot(int32 Slot);
	/** 슬롯 → 상태 (다음 Run 부터). 쌓인 스탬프 · 바닥 패치 · 시간 맞춤은 버린다 */
	void RestoreSlot(int32 Slot);
	/** 상태 묶음 비동기 내려받기 — 요청 후 다음 Tick 들에서 Poll (게임 스레드 안 막음). 거부 (false, 로그): 진행 중 · 아직 안 돈 스탬프 · 패치 · 시간 맞춤 */
	[[nodiscard]] bool RequestState();
	/** ui-02 t2: RequestState 가 지금 받을까 (진행 중 아님 · 쌓인 스탬프 · 패치 · 시간 맞춤 없음) — 로그 없음. 두 격자를 같이 뜰 때 먼저 둘 다 본다 */
	bool CanRequestState() const;
	/** Ready 면 Out = 묶음. Failed (readback Lock 실패) 면 Out 비움 · 요청 끝 — 0 으로 채운 묶음은 절대 안 준다 */
	ESandStatePoll PollState(TArray<uint8>& Out);
	/** 상태 묶음 올리기 — 머리 (격자 크기 · 버퍼 이름 · 크기) 가 이 격자와 다르면 false + 이유, 상태 그대로. 다음 Run 부터 그 상태 */
	bool UploadState(const TArray<uint8>& In, FString& OutErr);
	/** ui-02 t2: UploadState 와 같은 검사만 (올리지 않음) — 두 격자를 다 검사한 뒤에 올리려고 */
	bool CheckState(const TArray<uint8>& In, FString& OutErr) const;
	/** 시험 · 진단용: 묶음 안 버퍼 하나의 바이트 (없으면 빈 view) */
	static TConstArrayView<uint8> StateBuffer(const TArray<uint8>& In, const TCHAR* Name);
	/** ui-02 t4 저장 지문: 묶음 판 + 버퍼 표 (이름 · 칸당 바이트, 조건 버퍼 모두 켠 1×1 격자) 해시 — 표가 바뀐 빌드의 저장 파일을 목록에서 거른다 */
	static uint32 StateLayoutHash();

private:
	void Run(bool bFixed, float DtOrFrame, int32 NumSub);
	void QueueStamp(float X, float Y, float Radius, float Volume, bool bWater);
	bool HasPendingInput(const TCHAR* Who) const;   // ui-02 t1: 뜨기 거부 판정 (로그)
	void StateReplaced(const float* SimT);          // ui-02 t2: 복원 · 올리기 — readback 세대 올림 · 시각 (알면) · 최대 파속
	TArray<FVector4f> PendingStamps;
	float PendingSetTime = -1.f;
	TMap<int32, float> PendingBedPatch;   // mp-01: 꼭짓점 번호 → 덮어쓸 바닥 (m)
	const class FSandGpuSim* StructSim = nullptr;
	FStructMap StructMap;
	float ReturnScale = 0.f;
	bool bStruct = false;          // 마스크 패스를 돈다 (위치를 비운 뒤 한 번 더 돌아 0 으로 만든다)
	TArray<FVector4f> StructUpload; bool bStructUpload = false;

	struct FState;
	FState* State = nullptr;
	FSandGridGpuInit Params;   // 배열은 Init 뒤 비운다
	float TideBaseSea = 0.f, TideBaseDepth = 0.f;   // 조석 0 일 때 SeaLevel · BoundaryDepth (M5 E1)
	float GpuMs = 0.f;
	float LastAMax = 0.f;      // 지난 Advance 의 최대 a/Δ (Download 때 받는다)
	int32 LastSubsteps = 0;
};
