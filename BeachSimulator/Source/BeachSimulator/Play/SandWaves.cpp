#include "SandWaves.h"

#include "RHI.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderCore.h"
#include "Camera/CameraActor.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SandGridGpu.h"
#include "../Grid/SandGridCpu.h"
#include "../Mesh/SandMaterialBuilder.h"
#include "../Spike/SandSpike.h"
#include "../Net/SandNetCore.h"
#include "../Mesh/SandSurfaceComponent.h"
#include "EnvironmentClock.h"
#include "DrawDebugHelpers.h"
#include "../UI/BayPlayerController.h"
#include "../UI/BayUISubsystem.h"
#include "../UI/BaySession.h"
#include "../UI/BaySaveFiles.h"
#include "../UI/BayAutosave.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandWaves, Log, All);
// perf-01 v1: 그림자 드리우는 메시 고르기 (v2: 바깥 바닥이 VSM 래스터의 대부분 −0.91 ms) (비트 1 안쪽 조각·옆 장 · 2 바깥 · 4 후빈 · 8 모래 블록). WPO 메시는 VSM 캐시가 매 프레임 무효
// ui-01a t3: 화면 디버그 글자 (AddOnScreenDebugMessage). −1 = 자동 (UI 가 뜨면 0, 아니면 1 — 측정 · 스크린샷 실행은 그대로). 브러시 원 (DrawDebugCircle) 은 지금 유일한 커서 표시라 늘 그림
static TAutoConsoleVariable<int32> CVarBayDevHud(TEXT("Bay.DevHud"), -1, TEXT("ui-01a: SandWaves 디버그 글자. -1 자동 (UI 가 뜨면 0, 아니면 1) · 0 끔 · 1 켬"), ECVF_Default);
static TAutoConsoleVariable<int32> CVarSandWavesShadowMask(TEXT("r.SandWaves.ShadowMask"), 13, TEXT("perf-01 v1: 그림자 드리우는 메시 비트 (1 안쪽 · 2 바깥 · 4 후빈 · 8 모래 블록). 기본 13 = 바깥 (깊은 물 아래 바닥) 끔 — 장면 −0.9 ms, 화면 차 없음"), ECVF_Default);

namespace
{
	const double Gm = 9.81;

	// JONSWAP 모양 (α 무시 — Hs 로 정규화, papers G-7)
	double Jonswap(double f, double Tp, double Gamma)
	{
		const double fp = 1.0 / Tp;
		const double Sig = f <= fp ? 0.07 : 0.09;
		const double R = FMath::Exp(-FMath::Square(f - fp) / (2.0 * Sig * Sig * fp * fp));
		return FMath::Pow(f, -5.0) * FMath::Exp(-1.25 * FMath::Pow(fp / f, 4.0)) * FMath::Pow(Gamma, R);
	}

	// 이봉 스펙트럼 (G-6c): 풍파 γ 3.3 + 너울 γ 20, 에너지 비율 SwellFrac. 32 성분 — 주파수를 칸 안에서 무작위로 (공약수가 없어 반복 주기가 사라진다)
	// 방향 분산 (G-6c): 너울 10~20° · 풍파 30~60° — 성분마다 그 주파수에서 너울/풍파 몫으로 섞은 폭 σ 의 정규분포에서 θ.
	// 해안선 방향 파수 k_y = k·sinθ (경계 수심 얕은 물 k = ω/√(gh₀)) 를 주기 경계에 맞게 2π m / L_y 로 반올림
	// F4 새 합성 (papers D-M7-47 · 49 · 50, -wavesyn=1): single summation · 주파수 격자 f = m/T_c (반복 주기 T_c = N/(F1−F0), 묶인 IG 를 (Ω, Δk_y) 칸으로 합칠 수 있게) ·
	// 방향 분산 Mitsuyasu (1975) s(f) = s_max (f/fp)^5 (f ≤ fp) · s_max (f/fp)^−2.5 — 첨두 σ (Kuik) = 입력 SpreadDeg → s_max = 2/σ² − 1, 너울/풍파 몫으로 r1 = s/(s+1) 보간, σ ≤ 40° ·
	// k_y 는 주기 경계가 허용하는 n (|n Δk| < k sin70°) 에서 P(n) ∝ D(θ_n)·Δθ_n 의 CDF 를 층화 배정 (황금비 수열, 짝수/홀수 주파수가 q · 1−q 로 ± 짝)
	TArray<FVector4f> MakeWaves2(double Hs, double SwellFrac, double SwellTp, double WindTp, int32 Seed, double H0, double Ly, double MeanDeg, double SwellSpreadDeg, double WindSpreadDeg, bool bDisp, int32 N, FString* Info)
	{
		const double F0 = 0.04, F1 = 0.40, Df = (F1 - F0) / N, Tc = 1.0 / Df;
		const int32 M0i = FMath::RoundToInt(F0 / Df);
		FRandomStream Rng(Seed);
		TArray<double> F, Jw, Js; double Mw = 0, Ms = 0;
		for (int32 n = 0; n < N; ++n) { const double f = (M0i + n) * Df; F.Add(f); Jw.Add(Jonswap(f, WindTp, 3.3)); Js.Add(Jonswap(f, SwellTp, 20.0)); Mw += Jw[n] * Df; Ms += Js[n] * Df; }
		const double M0 = FMath::Square(Hs / 4.0);
		auto SmaxOf = [](double Deg) { const double S = FMath::DegreesToRadians(FMath::Max(Deg, 1.0)); return FMath::Max(0.5, 2.0 / (S * S) - 1.0); };
		const double SmS = SmaxOf(SwellSpreadDeg), SmW = SmaxOf(WindSpreadDeg);
		auto Mitsu = [](double f, double Tp, double Sm) { const double x = f * Tp; return x <= 1.0 ? Sm * FMath::Pow(x, 5.0) : Sm * FMath::Pow(x, -2.5); };
		const double Dk = UE_TWO_PI / Ly, U0 = Rng.FRand(), Phi = 0.6180339887498949;
		const double Mean = FMath::DegreesToRadians(MeanDeg);
		TArray<FVector4f> W;
		double Cx = 0, Sx = 0, Ew = 0, Rp = 0, Ep = 0; int32 NMaxAll = 0;
		for (int32 n = 0; n < N; ++n)
		{
			const double Sw = (1.0 - SwellFrac) * Jw[n] / Mw, Ss = SwellFrac * Js[n] / Ms;
			const double A = FMath::Sqrt(2.0 * M0 * (Sw + Ss) * Df);
			const double Om = UE_TWO_PI * F[n];
			const double sW = Mitsu(F[n], WindTp, SmW), sS = Mitsu(F[n], SwellTp, SmS);
			const double R1 = (Sw * sW / (sW + 1.0) + Ss * sS / (sS + 1.0)) / FMath::Max(1e-30, Sw + Ss);
			const double Sig = FMath::Min(FMath::Sqrt(FMath::Max(1e-8, 2.0 * (1.0 - R1))), FMath::DegreesToRadians(40.0));
			double K = Om / FMath::Sqrt(Gm * H0);
			if (bDisp) { for (int32 It = 0; It < 60; ++It) { K = Om * Om / (Gm * FMath::Tanh(K * H0)); } }
			const int32 NMax = FMath::FloorToInt(K * FMath::Sin(FMath::DegreesToRadians(70.0)) / Dk);
			NMaxAll = FMath::Max(NMaxAll, NMax);
			int32 Pick = 0;
			if (NMax > 0)
			{
				TArray<double> Cdf; Cdf.Add(0.0);
				for (int32 m = -NMax; m <= NMax; ++m)
				{
					const double Sn = m * Dk / K, Th = FMath::Asin(Sn), Dth = Dk / (K * FMath::Sqrt(FMath::Max(1e-6, 1.0 - Sn * Sn)));
					Cdf.Add(Cdf.Last() + FMath::Exp(-0.5 * FMath::Square((Th - Mean) / Sig)) * Dth);
				}
				const int32 Pr = n / 2; double Q = FMath::Frac(U0 + Pr * Phi); if (n & 1) { Q = 1.0 - Q; }
				Q *= Cdf.Last();
				int32 c = 0; while (c < Cdf.Num() - 2 && Cdf[c + 1] < Q) { ++c; }
				Pick = c - NMax;
			}
			const double Ky = Pick * Dk, Th = FMath::Asin(FMath::Clamp(Ky / K, -1.0, 1.0));
			W.Add(FVector4f((float)A, (float)Om, (float)(Rng.FRand() * UE_TWO_PI), (float)Ky));
			Cx += A * A * FMath::Cos(Th); Sx += A * A * FMath::Sin(Th); Ew += A * A;
			const double Tp = SwellFrac >= 0.5 ? SwellTp : WindTp;
			if (FMath::Abs(F[n] * Tp - 1.0) < 0.1) { Rp += A * A * FMath::Cos(Th - Mean); Ep += A * A; }
		}
		if (Info)
		{
			const double R1b = FMath::Sqrt(Cx * Cx + Sx * Sx) / FMath::Max(Ew, 1e-30);
			const double R1p = Rp / FMath::Max(Ep, 1e-30);   // 첨두 ±10 % 칸의 평균 방향 기준 r1 (이산 · 표본 근사)
			*Info = FString::Printf(TEXT("합성 2: N %d · T_c %.0f s · W %.1f m (Δk_y %.4f, n 최대 %d) · s_max 너울 %.1f 풍파 %.1f · 평균 방향 %.1f° (목표 %.1f°) · σ 첨두 %.1f° · σ bulk %.1f°"),
				N, Tc, Ly, Dk, NMaxAll, SmS, SmW, FMath::RadiansToDegrees(FMath::Atan2(Sx, Cx)), MeanDeg,
				FMath::RadiansToDegrees(FMath::Sqrt(FMath::Max(0.0, 2.0 * (1.0 - FMath::Min(1.0, R1p))))), FMath::RadiansToDegrees(FMath::Sqrt(FMath::Max(0.0, 2.0 * (1.0 - R1b)))));
		}
		return W;
	}

	TArray<FVector4f> MakeWaves(double Hs, double SwellFrac, double SwellTp, double WindTp, int32 Seed, double H0, double Ly, double MeanDeg, double SwellSpreadDeg, double WindSpreadDeg, bool bDisp = false, bool bEqEnergy = false)
	{
		const int32 N = 32;
		const double F0 = 0.04, F1 = 0.40, Df = (F1 - F0) / N;
		FRandomStream Rng(Seed);
		TArray<double> F, S;
		double Mw = 0, Ms = 0;
		for (int32 n = 0; n < N; ++n) { const double f = F0 + (n + Rng.FRand()) * Df; F.Add(f); Mw += Jonswap(f, WindTp, 3.3) * Df; Ms += Jonswap(f, SwellTp, 20.0) * Df; }
		// 등에너지 칸 (papers D-M7-6, -eqenergy): 고른 간격이면 좁은 너울 봉우리에 성분 2–3 개만 걸려 규칙적 맥놀이 → 에너지가 같은 N 칸, 칸 안 무작위 주파수
		TArray<double> DfN; DfN.Init(Df, N);
		if (bEqEnergy)
		{
			const int32 M = 4000; const double dF = (F1 - F0) / M;
			double Mw2 = 0, Ms2 = 0; for (int32 m = 0; m < M; ++m) { const double f = F0 + (m + 0.5) * dF; Mw2 += Jonswap(f, WindTp, 3.3) * dF; Ms2 += Jonswap(f, SwellTp, 20.0) * dF; }
			TArray<double> C; C.Init(0.0, M + 1);
			for (int32 m = 0; m < M; ++m) { const double f = F0 + (m + 0.5) * dF; C[m + 1] = C[m] + ((1.0 - SwellFrac) * Jonswap(f, WindTp, 3.3) / Mw2 + SwellFrac * Jonswap(f, SwellTp, 20.0) / Ms2) * dF; }
			auto Inv = [&](double q) { q *= C[M]; int32 m = 0; while (m < M - 1 && C[m + 1] < q) { ++m; } const double t = (q - C[m]) / FMath::Max(C[m + 1] - C[m], 1e-15); return F0 + (m + t) * dF; };
			for (int32 n = 0; n < N; ++n) { const double fa = Inv((double)n / N), fb = Inv((double)(n + 1) / N); F[n] = Inv((n + Rng.FRand()) / N); DfN[n] = FMath::Max(fb - fa, 1e-6); }
			Mw = Mw2; Ms = Ms2;
		}
		const double M0 = FMath::Square(Hs / 4.0);   // Hs = 4√m0
		TArray<FVector4f> W;
		for (int32 n = 0; n < N; ++n)
		{
			const double Sw = (1.0 - SwellFrac) * Jonswap(F[n], WindTp, 3.3) / Mw, Ss = SwellFrac * Jonswap(F[n], SwellTp, 20.0) / Ms;
			const double Sf = M0 * (Sw + Ss);
			const double A = bEqEnergy ? FMath::Sqrt(2.0 * M0 / N) : FMath::Sqrt(2.0 * Sf * Df);   // 등에너지: 성분마다 m0/N
			const double Om = UE_TWO_PI * F[n];
			const double Sig = FMath::Lerp(WindSpreadDeg, SwellSpreadDeg, Ss / FMath::Max(1e-12, Sw + Ss));
			const double G1 = FMath::Sqrt(-2.0 * FMath::Loge(FMath::Max(1e-9, (double)Rng.FRand()))) * FMath::Cos(UE_TWO_PI * Rng.FRand());   // Box–Muller
			const double Th = FMath::DegreesToRadians(FMath::Clamp(MeanDeg + Sig * G1, -70.0, 70.0));
			double K = Om / FMath::Sqrt(Gm * H0);
			if (bDisp) { for (int32 It = 0; It < 60; ++It) { K = Om * Om / (Gm * FMath::Tanh(K * H0)); } }   // 분산 k (바깥 격자)
			const double Dk = UE_TWO_PI / Ly;
			const double Ky = FMath::RoundToDouble(K * FMath::Sin(Th) / Dk) * Dk;
			W.Add(FVector4f((float)A, (float)Om, (float)(Rng.FRand() * UE_TWO_PI), (float)Ky));
		}
		return W;
	}
}

float FSwashZone::Update(const TArray<float>& W, const TArray<float>& BCellV, int32 NX, int32 NY, float Dx, float T)
{
	if (LastDry.Num() != NX) { LastDry.Init(-1e9f, NX); }
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY; ++j) { const int32 k = j * NX + i; if (W[k] - BCellV[k] <= 0.001f) { LastDry[i] = T; break; } }   // 젖음 문턱 = 단면 측정과 같은 1 mm
	}
	for (int32 i = NX - 1; i >= 0; --i) { if (T - LastDry[i] <= Mem) { return (i + 1) * Dx; } }
	return 0.f;
}

void BuildWaveScene(const TCHAR* Cmd, FWaveScene& Out)
{
	const float Dx = 0.05f;
	int32 NX = 512; FParse::Value(Cmd, TEXT("wavecells="), NX);
	// 안쪽 해안 방향 폭 · 칸 (papers D-M7-54 수렴 시험): `-inwidth=` (m, 기본 NX/2 · 5 cm = 12.8 m) · `-indy=` (m, 기본 5 cm). 커맨드릿 · 게임 둘 다 (게임 메시 · 재질 · 도구 dx ≠ dy 지원, m3-log #103 — `-wavesand` 입자는 dx = dy 만)
	double InW = (NX / 2) * Dx, DyIn = Dx; FParse::Value(Cmd, TEXT("inwidth="), InW); FParse::Value(Cmd, TEXT("indy="), DyIn);
	const int32 NY = FMath::Max(4, FMath::RoundToInt(InW / DyIn));
	const float Dy = (float)(InW / NY);
	const bool bNoBump = FParse::Param(Cmd, TEXT("nobump"));
	// 땅 쪽 추가 폭 (m3-log #16: 처오름 최대 ~1.06 m 가 뒷벽 바닥 0.77 m 를 넘음) — 기본 8 m → 뒷벽 1:15 에서 1.30 m. 바다 쪽 · NY 는 그대로
	float LandM = 8.f; FParse::Value(Cmd, TEXT("landm="), LandM);
	const int32 LandCells = FMath::Max(0, FMath::RoundToInt(LandM / Dx));
	const double XsBase = 0.45 * NX * Dx;
	NX += LandCells;
	// 해변 단면 (papers D-M3-6): 물가 x_s 에서 바다 쪽(+x) Dean h = A·(x − x_s)^(2/3), 땅 쪽 직선 (기본 1:15)
	double Slope = 1.0 / 11.0;   // Narrabeen 전면 tanβ 중앙 0.074–0.093 (월별 측량 1976–2019, D-M7-36). 이전 1:15 { double Inv = 0; if (FParse::Value(Cmd, TEXT("beachslope="), Inv) && Inv > 0) { Slope = 1.0 / Inv; } }   // -beachslope=10 → 1:10
	// 기준 해변 Narrabeen: 실측 단면 맞춤 A 중앙 0.19 (가운데 PF2–PF6 0.21–0.23, 해저 측량 2011–2015, papers D-M7-36). 입경식 0.13 (D-M7-35) 보다 가파름. -deana= 로 바꿈
	double A = 0.2; FParse::Value(Cmd, TEXT("deana="), A);
	const double Xs = XsBase + LandCells * Dx;   // 땅 45% + 추가 폭 — 처오름이 뒷벽에 닿지 않게 (m3-log #5 · #16)
	TArray<float>& BCorner = Out.BCorner;
	BCorner.SetNum((NX + 1) * (NY + 1));
	for (int32 j = 0; j <= NY; ++j)
	for (int32 i = 0; i <= NX; ++i)
	{
		const double x = i * Dx, y = j * Dy;
		double B = x >= Xs ? -A * FMath::Pow(x - Xs, 2.0 / 3.0) : (Xs - x) * Slope;
		const double Ky = UE_TWO_PI / (NY * Dy);   // 해안선 방향 주기 경계와 맞는 파수
		if (!bNoBump) { B += 0.01 * FMath::Sin(2.0 * Ky * y + 0.4 * x) + 0.006 * FMath::Sin(6.0 * Ky * y - 1.7 * x); }   // 1cm 남짓 굴곡 (`-nobump` 로 끔 — m3-log #99 T1 dy 치우침 시험)
		BCorner[j * (NX + 1) + i] = (float)B;
	}
	const float H0 = -BCorner[NX];   // 경계 정지 수심
	float Hs = (float)(1.416 * 0.42 * H0);   // 쇄파대 포화 H_rms = 0.42·h (Thornton & Guza 1982)
	FParse::Value(Cmd, TEXT("wavehs="), Hs);
	double SwellFrac = 0.6, SwellTp = 9.5, WindTp = 5.0;   // Narrabeen 10 m 지점 Tp 중앙 9.4 s (D-M7-36, 이전 12)
	FParse::Value(Cmd, TEXT("swellfrac="), SwellFrac);
	FParse::Value(Cmd, TEXT("swelltp="), SwellTp);
	FParse::Value(Cmd, TEXT("windtp="), WindTp);
	// 바닥 마찰 (papers D-M3-13/14 · m3-plan c7): 쇄파대 = Strickler 낟알 n = d50^⅙/21.1 (d50 0.3 mm → 0.0123), swash 구역 = 0.025 (현장 c_f 0.03)
	double D50 = 0.3e-3; { double Mm = 0; if (FParse::Value(Cmd, TEXT("d50="), Mm) && Mm > 0) { D50 = Mm * 1e-3; } }   // -d50= (mm)
	float Manning = (float)(FMath::Pow(D50, 1.0 / 6.0) / 21.1); FParse::Value(Cmd, TEXT("manning="), Manning);
	FSandGridGpuInit& G = Out.G;
	G.NX = NX; G.NY = NY; G.Dx = Dx; G.Dy = Dy; G.Manning = Manning;
	FParse::Value(Cmd, TEXT("thetay="), G.ThetaY); FParse::Value(Cmd, TEXT("thetayh="), G.ThetaYHMin); FParse::Value(Cmd, TEXT("tanup="), G.TanUp);   // 안쪽 y 재구성 θ (papers D-M7-56)
	G.ManningSwash = 0.025f; FParse::Value(Cmd, TEXT("manswash="), G.ManningSwash);
	G.FricX = (float)Xs;   // 시작 물가선 — 실행 중 FSwashZone 이 되밀림 한계로 옮긴다
	if (FParse::Param(Cmd, TEXT("onefric"))) { G.ManningSwash = Manning; G.FricX = 0.f; }   // 구역 없이 한 값
	// 기본: White-Colebrook 영역 전체, k_s = 3·D90 (XBeach-G · Howe 2019 원형 크기 측정과 맞음, D-M3-15 · m3-log #17), D90 ≈ 1.5·d50 가정.
	// -ks= (m) 직접 · -zonefric: c7 구역 Manning (진단용)
	if (!FParse::Param(Cmd, TEXT("zonefric"))) { G.Ks = (float)(3.0 * 1.5 * D50); }
	FParse::Value(Cmd, TEXT("ks="), G.Ks);
	if (G.Ks > 0.f) { G.FricX = 0.f; }
	// 쇄파 판정 (papers D-M3-18): 기본 Tonelli-Petti |η|/h 0.8. -breakdedt: SWASH HFA (∂η/∂t)/√(gh) > 0.6 · 지속 0.3 — 바깥 격자가 40~60 s 에 무너짐 (m3-log #20), 실험용
	// 기본: Kennedy et al. (2000) 와점성 (전환 없음, 900 s 안정) — 시작 η_t > 0.65√(gH), 종료 0.15√(gH), δ_b 1.2 (D-M3-19 · m3-plan c9 · m3-log #21).
	// -breakeps: Tonelli-Petti 전환 (정지 수심 ε 0.8 — 바깥 격자 ~375 s 붕괴, 실험용) · -breakdedt: SWASH 식 (붕괴, 실험용)
	G.BreakMode = 3; G.BreakRatio = 0.3f; G.BreakStop = 0.15f; G.BreakTbrk = (float)SwellTp;   // 시작 γ 0.3: MS92 는 덜 천수돼 앞면이 덜 섬 — 같은 MS92 의 Bacigaluppi 2019 · Kazolea 2018 막대 경우 값 (papers D-M3-21, m3-log #28). 기본 = FUNWAVE-TVD breaker.F 기본 (m3-log #23). -breakkennedy: 이전 칸별 Kennedy ν = δ²Hη_t
	if (FParse::Param(Cmd, TEXT("breakkennedy"))) { G.BreakMode = 2; }
	// -breakkr: Kazolea & Ricchiuto (2018) 판정 — γ 0.6 + 기울기 φ_c 30° (경사면 · reef 시험 값, D-M3-20). 종료는 Kennedy 0.15
	if (FParse::Param(Cmd, TEXT("breakkr"))) { G.BreakRatio = 0.6f; G.BreakSlope = FMath::Tan(FMath::DegreesToRadians(30.f)); }
	// -breakfw: FUNWAVE-TVD breaker.F 기본 (나이 · 위쪽 이웃 번짐, ν = H·C2·√(gH), T_brk = 너울 주기) — papers D-M3-21
	if (FParse::Param(Cmd, TEXT("breakfw"))) { G.BreakMode = 3; G.BreakRatio = 0.65f; G.BreakStop = 0.15f; G.BreakTbrk = (float)SwellTp; }
	if (FParse::Param(Cmd, TEXT("breakeps"))) { G.BreakMode = 0; G.BreakRatio = 0.8f; G.BreakStop = 0.3f; }
	if (FParse::Param(Cmd, TEXT("breakdedt"))) { G.BreakMode = 1; G.BreakRatio = 0.6f; G.BreakStop = 0.3f; }
	// -tke (papers D-M7-3): Kazolea & Ricchiuto 2018 TKE 와점성 — Hansen & Svendsen 평면 해변 값 γ 0.5 · κ 0.8 · σ 0.4, 영역 = roller 넓힘 + Fr 종료
	if (FParse::Param(Cmd, TEXT("tke"))) { G.bTke = true; G.BreakRatio = 0.5f; G.bBreakRoller = true; FParse::Value(Cmd, TEXT("tkekappa="), G.TkeKappa); FParse::Value(Cmd, TEXT("tkesigma="), G.TkeSigma); }
	FParse::Value(Cmd, TEXT("breakratio="), G.BreakRatio);
	FParse::Value(Cmd, TEXT("breakepsor="), G.BreakEps);   // BreakMode 3 시작 보조 |η|/h₀ (D-M7-41)
	FParse::Value(Cmd, TEXT("eddydelta="), G.EddyDelta);
	FParse::Value(Cmd, TEXT("breaktbrk="), G.BreakTbrk);
	if (FParse::Param(Cmd, TEXT("breakroller"))) { G.bBreakRoller = true; }   // papers D-M3-22   // T_brk (s). FUNWAVE-TVD init.F 기본 20 s
	FParse::Value(Cmd, TEXT("breakstop="), G.BreakStop);   // 쇄파 지속 종료 ε (0.3, D-M3-17 · m3-plan c8). 0 이면 이전 순간 판정
	G.bOpenEast = true; G.SeaLevel = 0.f; G.BoundaryDepth = H0;
	// M5 E1 조석 (-tide, EnvironmentClock.h): 처음 수위 = 시계 t = 0 의 조석. 두 격자 모두 SeaLevel · 경계 정지 수심에 더함 — 프레임마다 SetTide
	FEnvClock TideClock; TideClock.ParseCmd(Cmd);
	const double Tide0 = TideClock.TideOffsetAt(0.0);
	G.Tide = (float)Tide0;
	// T3c c6 지하수 · 침투 (m3-plan c6): -groundoff 로 끔 · -gwk= (5e-4 m/s)
	G.bGround = !FParse::Param(Cmd, TEXT("groundoff"));   // 기본 켬 (m3-log #14)
	FParse::Value(Cmd, TEXT("gwk="), G.GwK);
	// T4a 모래 (m3-plan T4): -morph 로 켬 · -morfac= (1) · -sedd= (D50 m, 2.5e-4)
	G.bMorph = FParse::Param(Cmd, TEXT("morph"));
	G.bSus = G.bMorph && FParse::Param(Cmd, TEXT("sus"));   // T4b 부유사
	FParse::Value(Cmd, TEXT("morfac="), G.Morfac);
	G.SedD50 = (float)D50;   // 모래 입경 = 마찰 입경 (-d50=, Narrabeen 0.3 mm). 이전 2.5e-4 고정
	FParse::Value(Cmd, TEXT("sedd="), G.SedD50);
	// T1 (fix-list, papers D-M7-26): 부유사 적응 시간 T_s = max(tsfac·h/w_s, tsmin) — 기본 XBeach 0.1 · 0.5 s. P&H 2005 침강 지연 시험용
	G.SusTsfac = 1.f;   // T1 기본 (m3-log #92-#93): A+C 통과 — XBeach 0.1 은 -tsfac=0.1
	FParse::Value(Cmd, TEXT("tsfac="), G.SusTsfac);
	FParse::Value(Cmd, TEXT("tsmin="), G.SusTsmin);
	FParse::Value(Cmd, TEXT("sushmin="), G.SusHmin);
	G.SusBackRatio = 2.f;   // T1 기본 (m3-log #92-#93). -susasym=0 이면 끔
	FParse::Value(Cmd, TEXT("susasym="), G.SusBackRatio);   // T1 A: swash 내림 C_eq ÷ 값 (Masselink & Hughes 1998 ≈ 2, D-M7-43)
	FParse::Value(Cmd, TEXT("susdepth="), G.SusHdep);
	G.bBoreKb = !FParse::Param(Cmd, TEXT("noborekb"));   // T1 기본 켬 (m3-log #92-#93). 이전 -borekb   // T1 안쪽 격자 bore 난류 k → 부유사 (Zhu & Dodd 2020)
	double MeanDeg = 10.0, SwellSpread = 17.0, WindSpread = 24.0;   // 방향 분산: Narrabeen · Collaroy 12–15 m 부이 첨두 분산 WPDS 중앙 — 평상 너울 16–19° · 풍파 24° (papers D-M7-46, tools_buoy.py). 이전 15 · 40
	FParse::Value(Cmd, TEXT("wavedir="), MeanDeg);
	FParse::Value(Cmd, TEXT("swellspread="), SwellSpread);
	FParse::Value(Cmd, TEXT("windspread="), WindSpread);
	G.bPeriodicY = true;
	int32 Seed = 1234; FParse::Value(Cmd, TEXT("waveseed="), Seed);
	const bool bEq = FParse::Param(Cmd, TEXT("eqenergy"));   // papers D-M7-6
	int32 WaveSyn = 1, WaveComp = 1296; FParse::Value(Cmd, TEXT("wavesyn="), WaveSyn);   // 기본 = MakeWaves2 · T_c 3600 s (m3-log #97, papers D-M7-53) — 이전 합성은 -wavesyn=0
	FParse::Value(Cmd, TEXT("wavecomp="), WaveComp);
	{ double WaveTcIn = 0; if (FParse::Value(Cmd, TEXT("wavetc="), WaveTcIn) && WaveTcIn > 0) { WaveComp = FMath::Max(8, FMath::RoundToInt(0.36 * WaveTcIn)); } }   // F4 (D-M7-53): 반복 주기 T_c → N = 0.36 Hz × T_c
	// F4: 1 = MakeWaves2 (D-M7-47 · 50), 0 = 이전 32 성분
	FString SynInfo, SynInfoO;
	G.Waves = WaveSyn == 1 && !bEq ? MakeWaves2(Hs, SwellFrac, SwellTp, WindTp, Seed, H0, NY * Dy, MeanDeg, SwellSpread, WindSpread, false, WaveComp, &SynInfo)
		: MakeWaves(Hs, SwellFrac, SwellTp, WindTp, Seed, H0, NY * Dy, MeanDeg, SwellSpread, WindSpread, false, bEq);
	if (!SynInfo.IsEmpty()) { UE_LOG(LogSandWaves, Display, TEXT("안쪽 %s"), *SynInfo); }
	// T3b 장주기파 (B 안, m3-plan): 경계 IG 유의파고 = IgCoef · H₀(먼바다). 이론 식(LH&S 1962)은 쇄파 수심에선 발산 · 깊은 곳 + Green 법칙은
	// 관측의 수십 분의 1 이라 (m3-log #7) 관측(Stockdon IG swash)에 맞춰 계수 하나를 정한다. 부호 = 파군 밑 수위 하강이 풀려 들어온다
	double DeepH0 = 1.0, IgCoef = 0.25;   // nesting 이면 바깥 경계 (10 m) Hs 그대로 (천수 안 함). Narrabeen 10 m 지점 Hs 중앙 0.97 · 평균 1.06 · 99 % 2.74 m (D-M7-36) — 심해 1.6 m 는 만 안쪽 굴절 · 차폐로 줄어듦
	FParse::Value(Cmd, TEXT("waveh0="), DeepH0);
	FParse::Value(Cmd, TEXT("igcoef="), IgCoef);
	{
		// A² − Σa² 의 표준편차 (y = 0, 1 시간 1 초 간격) → 이득
		double S2 = 0, Sum2 = 0; int32 Nn = 0;
		for (int32 t = 0; t < 3600; ++t)
		{
			double Re = 0, Im = 0, Am = 0;
			for (const FVector4f& W : G.Waves) { const double Ph = W.Z - W.Y * t; Re += W.X * FMath::Cos(Ph); Im += W.X * FMath::Sin(Ph); Am += W.X * W.X; }
			const double D = Re * Re + Im * Im - Am; S2 += D * D; Sum2 += D; ++Nn;
		}
		const double Sd = FMath::Sqrt(FMath::Max(1e-12, S2 / Nn - FMath::Square(Sum2 / Nn)));
		G.IgGain = FParse::Param(Cmd, TEXT("igoff")) ? 0.f : (float)(-IgCoef * DeepH0 / (4.0 * Sd));
	}
	// T3c c4 한 방향 nesting (m3-plan c4, -nest): 바깥 격자 = 같은 단면을 수심 -nestdepth= (5.5 m) + 1:10 → -nestext= (10 m) 까지 (Narrabeen, D-M7-35), 칸 -nestdx= (25 cm), 분산 · 묶인 IG.
	// 안쪽 동쪽 입사는 바깥 격자 x = NX·Dx 값으로 (B 안 IG 는 끔)
	Out.bNest = FParse::Param(Cmd, TEXT("nest"));
	if (Out.bNest)
	{
		double NestDepth = 5.5, NestDx = 0.25;   // Narrabeen 기준 (D-M7-35): Dean 5.5 m + 1:10 → 10 m 고정 (폭풍 Hs 3 m 에서 Hm0/d 0.3 · 자료 연안 파랑 지점). 이전 3.3 m 단독
		FParse::Value(Cmd, TEXT("nestdepth="), NestDepth);
		FParse::Value(Cmd, TEXT("nestdx="), NestDx);
		// T2 (papers D-M7-28, Deltares 2021 4.4): Dean 단면 끝 (NestDepth) 에서 인공 경사로 -nestext= 수심까지 — 경계 ≈ 3·Hs · n < 0.9. 경사 -nestextslope= (1:10, n > 0.9 · Hm0/d > 0.3 이면 1:50)
		double ExtDepth = 10.0, ExtSlope = 0.1; FParse::Value(Cmd, TEXT("nestext="), ExtDepth); FParse::Value(Cmd, TEXT("nestextslope="), ExtSlope);
		const double XDean = Xs + FMath::Pow(NestDepth / A, 1.5);
		const double Ly = NY * Dy, XEnd = XDean + (ExtDepth > NestDepth ? (ExtDepth - NestDepth) / ExtSlope : 0.0);
		// F4 (papers D-M7-47 · 48): 바깥 격자만 해안 방향으로 넓힘 -outly= (m, 기본 = 안쪽 폭) · 칸 -outdy= (m, 기본 = NestDx). 안쪽은 바깥의 y ∈ [0, 안쪽 폭) 를 읽음 (NestWave)
		double LyO = Ly, DyT = NestDx; FParse::Value(Cmd, TEXT("outly="), LyO); FParse::Value(Cmd, TEXT("outdy="), DyT); LyO = FMath::Max(LyO, Ly);
		const int32 NXo = FMath::CeilToInt(XEnd / NestDx), NYo = FMath::Max(8, FMath::RoundToInt(LyO / DyT));
		const double Dyo = LyO / NYo;
		FSandGridGpuInit& O = Out.GO;
		O.NX = NXo; O.NY = NYo; O.Dx = (float)NestDx; O.Dy = (float)Dyo; O.Manning = Manning; O.Ks = G.Ks; O.BreakStop = G.BreakStop; O.BreakMode = G.BreakMode; O.BreakRatio = G.BreakRatio; O.BreakSlope = G.BreakSlope; O.BreakEps = G.BreakEps;
		// 쇄파대 안쪽 고정 NSWE (m3-log #90, papers D-M7-42): 기본 = 경계 Hs / 0.45 — Raubenheimer et al. (2001) 쇄파대 바깥 끝 γs > 0.45. 그 아래 분산 끔, 2 배까지 선형. -dispoff=0 이면 끔 (이전 동작)
		O.DispOffDepth = (float)(DeepH0 / 0.45); FParse::Value(Cmd, TEXT("dispoff="), O.DispOffDepth); O.EddyDelta = G.EddyDelta; O.BreakTbrk = G.BreakTbrk; O.bBreakRoller = G.bBreakRoller; O.bTke = G.bTke; O.TkeKappa = G.TkeKappa; O.TkeSigma = G.TkeSigma;
		FParse::Value(Cmd, TEXT("otheta="), O.Theta);
		O.bForceLongSolve = FParse::Param(Cmd, TEXT("forcelong"));   // 검증: 긴 줄 솔버를 짧은 줄에도   // T3: 바깥 격자 KP07 minmod θ (기본 1.3, 1–2 허용 — 클수록 덜 소산, papers D-M7-31)
		O.bOpenEast = true; O.bPeriodicY = true; O.bDispersive = true; O.Tide = (float)Tide0; O.bBoundIg = !FParse::Param(Cmd, TEXT("igoff"));
		O.BCorner.SetNum((NXo + 1) * (NYo + 1));
		for (int32 j = 0; j <= NYo; ++j)
		for (int32 i = 0; i <= NXo; ++i)
		{
			const double x = i * NestDx, y = j * Dyo;
			double B = x >= Xs ? -A * FMath::Pow(x - Xs, 2.0 / 3.0) : (Xs - x) * Slope;
			if (ExtDepth > NestDepth && x > XDean) { B = -NestDepth - (x - XDean) * ExtSlope; }
			const double Ky = UE_TWO_PI / Ly;
			B += 0.01 * FMath::Sin(2.0 * Ky * y + 0.4 * x) + 0.006 * FMath::Sin(6.0 * Ky * y - 1.7 * x);
			O.BCorner[j * (NXo + 1) + i] = (float)B;
		}
		O.BoundaryDepth = -O.BCorner[NXo];
		O.Waves = WaveSyn == 1 && !bEq ? MakeWaves2(DeepH0, SwellFrac, SwellTp, WindTp, Seed, O.BoundaryDepth, LyO, MeanDeg, SwellSpread, WindSpread, true, WaveComp, &SynInfoO)
			: MakeWaves(DeepH0, SwellFrac, SwellTp, WindTp, Seed, O.BoundaryDepth, LyO, MeanDeg, SwellSpread, WindSpread, true, bEq);
		O.IgFmax = WaveSyn == 1 ? 0.05f : 0.f;
		O.WaveTc = WaveSyn == 1 && !bEq && !FParse::Param(Cmd, TEXT("noinctab")) ? (float)(WaveComp / 0.36) : 0.f;   // F4 (D-M7-53): 경계 입사파 주기 표 — 새 합성만 (주파수 격자)
		FParse::Value(Cmd, TEXT("inctabm="), O.IncTabM);   // F4 (D-M7-49): 새 합성은 쌍을 IG 대역 Ω ≤ 0.05 Hz 로 — 이전 합성은 제한 없음 (그대로)
		if (!SynInfoO.IsEmpty()) { UE_LOG(LogSandWaves, Display, TEXT("바깥 %s"), *SynInfoO); }
		O.W.SetNum(NXo * NYo); O.HU.Init(0.f, NXo * NYo); O.HV.Init(0.f, NXo * NYo);
		for (int32 j = 0; j < NYo; ++j)
		for (int32 i = 0; i < NXo; ++i)
		{
			const double Bc[4] = { O.BCorner[j * (NXo + 1) + i], O.BCorner[j * (NXo + 1) + i + 1], O.BCorner[(j + 1) * (NXo + 1) + i], O.BCorner[(j + 1) * (NXo + 1) + i + 1] };
			O.W[j * NXo + i] = (float)(0.25 * (Bc[0] + Bc[1] + Bc[2] + Bc[3]) + FSandGridCpu::CellVolume(Bc, Tide0));
		}
		G.Waves.Empty(); G.IgGain = 0.f; G.NestX = NX * Dx;   // NestOuter 는 만든 쪽이 넣는다
	}
	Out.BCellV.SetNum(NX * NY);
	G.W.SetNum(NX * NY); G.HU.Init(0.f, NX * NY); G.HV.Init(0.f, NX * NY);
	for (int32 j = 0; j < NY; ++j)
	for (int32 i = 0; i < NX; ++i)
	{
		const double Bc[4] = { BCorner[j * (NX + 1) + i], BCorner[j * (NX + 1) + i + 1], BCorner[(j + 1) * (NX + 1) + i], BCorner[(j + 1) * (NX + 1) + i + 1] };
		const double Bm = 0.25 * (Bc[0] + Bc[1] + Bc[2] + Bc[3]);
		Out.BCellV[j * NX + i] = (float)Bm;
		G.W[j * NX + i] = (float)(Bm + FSandGridCpu::CellVolume(Bc, Tide0));   // 정지 수면 0 + 처음 조석 (이산 평형)
	}
	G.BCorner = BCorner;
	Out.NX = NX; Out.NY = NY; Out.Dx = Dx; Out.Dy = Dy; Out.H0 = H0; Out.Hs = Hs; Out.Xs = Xs; Out.Slope = Slope; Out.DeepH0 = DeepH0;
	Out.Tp = SwellFrac >= 0.5 ? SwellTp : WindTp;
	// A ① (papers D-M6-1): -nielsen 이면 MPM 전단에 위상 앞섬 φτ 51° (Nielsen 2006) · ω_p = 2π/T_p. -nielsenphi= 로 각 바꿈
	G.bSedClosed = FParse::Param(Cmd, TEXT("sedclosed"));
	G.bSedKb = FParse::Param(Cmd, TEXT("kb"));
	G.bSedDiag = FParse::Param(Cmd, TEXT("seddiag"));
	// -cfasym (papers D-M6-11): 소류 c_f 를 오름 / 내림 상수로 — 오름 f_c 0.0037 (Conley & Griffin 2004 현장 평균, τ = ½ρf_c u²) · 내림 = 오름 / 2 (Barnes 2009 위상 평균 비). 우리 정의 c_f = f_c / 2
	if (!FParse::Param(Cmd, TEXT("nocfasym"))) {   // T1 기본 켬 (m3-log #92-#93 시험 조건). 이전 -cfasym
		 G.SedCfUp = 0.5f * 0.0037f; G.SedCfBack = 0.5f * G.SedCfUp; float R = 0.f; if (FParse::Value(Cmd, TEXT("cfratio="), R) && R > 0.f) { G.SedCfBack = G.SedCfUp / R; } }
	// -vrbed: van Rooijen et al. (2012) 소류사 통째 (papers D-M6-2/6) — φ 28° · T_a 0.5 s 도 함께 (-nielsenphi= 로 바꿈). f_2.5 = exp(5.5 (2.5 D50/S)^0.2 − 6.3) (Swart 1974, 식 7),
	// S = swash 수평 이동 거리 = Stockdon (2006) 수직 swash 높이 / 경사 [Stockdon 식 기억 — 미확인]: S_inc = 0.75 β √(H0 L0) · S_ig = 0.06 √(H0 L0)
	if (FParse::Param(Cmd, TEXT("vrbed")))
	{
		const double L0 = 9.81 * Out.Tp * Out.Tp / (2.0 * PI), HL = FMath::Sqrt(FMath::Max(DeepH0, 0.01) * L0);
		const double Sv = FMath::Sqrt(FMath::Square(0.75 * Slope * HL) + FMath::Square(0.06 * HL)), Sx = Sv / Slope;
		G.VrF25 = (float)FMath::Exp(5.5 * FMath::Pow(2.5 * G.SedD50 / Sx, 0.2) - 6.3);
		G.SedPhaseDeg = 28.f; FParse::Value(Cmd, TEXT("nielsenphi="), G.SedPhaseDeg); G.SedOmega = (float)(2.0 * PI / Out.Tp); G.SedAccTauW = 0.25f * G.SedOmega; G.SedAccHMin = 0.005f; FParse::Value(Cmd, TEXT("nielsenh="), G.SedAccHMin);   // 문턱 = XBeach eps 0.005 m (papers D-M6-4)
		UE_LOG(LogTemp, Display, TEXT("vrbed: swash 수직 %.2f m · 수평 S %.1f m · f_2.5 %.4f · φ %.0f°"), Sv, Sx, G.VrF25, G.SedPhaseDeg);
	}
	if (FParse::Param(Cmd, TEXT("nielsen"))) { G.SedPhaseDeg = 51.f; FParse::Value(Cmd, TEXT("nielsenphi="), G.SedPhaseDeg); G.SedOmega = (float)(2.0 * PI / Out.Tp); FParse::Value(Cmd, TEXT("nielsenh="), G.SedAccHMin); FParse::Value(Cmd, TEXT("nielsentau="), G.SedAccTauW); float Ta = 0.f; if (FParse::Value(Cmd, TEXT("nielsenta="), Ta) && Ta > 0.f) { G.SedAccTauW = 0.5f * Ta * G.SedOmega; } }   // -nielsenta= : 이동평균 T_a (s, van Rooijen 2012 0.5) ≈ 지수 τ = T_a/2 (같은 지연)
	const FString NestInfo = Out.bNest ? FString::Printf(TEXT(" · nesting 바깥 %d×%d (칸 %.0fcm, %.0fm, 경계 수심 %.2fm, Hs %.2fm, 묶인 IG %s)"),
		Out.GO.NX, Out.GO.NY, Out.GO.Dx * 100, Out.GO.NX * Out.GO.Dx, Out.GO.BoundaryDepth, DeepH0, Out.GO.bBoundIg ? TEXT("켬") : TEXT("끔")) : FString();
	Out.Info = FString::Printf(TEXT("T3 파도 — 격자 %d×%d (칸 %.0fcm, %.1f×%.1fm) · 해변 1:%.0f · 경계 수심 %.2fm · 경계 Hs %.2fm%s · 먼바다 H0 %.2fm · 너울 %.0f%% Tp %.0fs · 풍파 Tp %.0fs · Manning %.3f · IG 계수 %.2f (이득 %.2f)"),
		NX, NY, Dx * 100, NX * Dx, NY * Dy, 1.0 / Slope, H0, Hs, Out.bNest ? TEXT(" (포화 가정값 — nesting 이면 안 씀)") : TEXT(""), DeepH0, SwellFrac * 100, SwellTp, WindTp, Manning, IgCoef, G.IgGain) + NestInfo
		+ (G.bGround ? FString::Printf(TEXT(" · 지하수 K %.1e m/s"), G.GwK) : FString());
}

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
	const TCHAR* Cmd = BayBeachCmd(UBaySession::Get(&World), FCommandLine::Get());   // ui-01a t6: 세션이 정했으면 그 인자 (기본 해변), 아니면 명령줄. 개발 플래그 (t6profile 등) 는 계속 명령줄
	FWaveScene Sc;
	BuildWaveScene(Cmd, Sc);
	NX = Sc.NX; NY = Sc.NY; Dy = Sc.Dy; BCorner = Sc.BCorner; BCellV = Sc.BCellV; H0 = Sc.H0; Hs = Sc.Hs; bZone = Sc.G.FricX > 0.f; Xs0 = (float)Sc.Xs;
	FSandGridGpuInit& G = Sc.G;
	const double Xs = Sc.Xs;
	// T6: 게임은 모래 켬 — 판 구덩이가 사태로 무너져야 한다. 측정 경로 기본은 그대로 (BuildWaveScene). -nomorph 로 끔. mp-01 5-6: 클라이언트 (-mpjoin) 는 끔 — bed 는 방장 것
	if (!FParse::Param(Cmd, TEXT("nomorph")) && !FSandNetSession::IsClient(Cmd)) { G.bMorph = true; G.bSus = FParse::Param(Cmd, TEXT("sus")); }
	G.bAvalDiag = !FParse::Param(Cmd, TEXT("aval4"));   // 사태 8 이웃 — 판 구덩이가 사각뿔이 되지 않게. -aval4 로 예전 4 이웃
	FParse::Value(Cmd, TEXT("handcap="), HandCapM3);
	bToolTest = FParse::Param(Cmd, TEXT("wavetooltest"));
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

	// 메시: 지형(모래) · 물 — Step 칸마다 정점
	const int32 VX = NX / Step + 1, VY = NY / Step + 1;
	AActor* Actor = World.SpawnActor<AActor>();
	Mesh = NewObject<UProceduralMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	Actor->SetActorLocation(FVector(300.0, -NY * Dy * 50.0, (Sc.bNest ? FMath::Max(H0, Sc.GO.BoundaryDepth) : H0) * 100.0 + 2.0));   // nesting 이면 바깥 격자 최대 수심 기준 — 안 그러면 바깥 바닥 (최대 3.3 m) 이 맵 바닥판 아래에 묻혀 체크무늬가 보임 (m3-log #76)   // 가장 깊은 곳이 바닥판(z = 0) 위로
	GridBase = Actor->GetActorLocation();
	FBeachSkyLayout SkyL; SkyL.Base = GridBase;
	TArray<FVector> TV; TArray<int32> Tri; TArray<FVector> Nrm; TArray<FVector2D> UV; TArray<FProcMeshTangent> Tan;
	auto Corner = [&](int32 vi, int32 vj) { return BCorner[FMath::Min(vj * Step, NY) * (NX + 1) + FMath::Min(vi * Step, NX)]; };
	for (int32 vj = 0; vj < VY; ++vj)
	for (int32 vi = 0; vi < VX; ++vi)
	{
		TV.Add(FVector(vi * Step * Dx * 100.0, vj * Step * Dy * 100.0, Corner(vi, vj) * 100.0));
		const float zx = Corner(FMath::Min(vi + 1, VX - 1), vj) - Corner(FMath::Max(vi - 1, 0), vj);
		const float zy = Corner(vi, FMath::Min(vj + 1, VY - 1)) - Corner(vi, FMath::Max(vj - 1, 0));
		Nrm.Add(FVector(-zx / (2.0 * Step * Dx), -zy / (2.0 * Step * Dy), 1.0).GetSafeNormal());
		UV.Add(FVector2D(vi, vj));
	}
	for (int32 vj = 0; vj + 1 < VY; ++vj)
	for (int32 vi = 0; vi + 1 < VX; ++vi)
	{
		const int32 a = vj * VX + vi, b = a + 1, c = a + VX, d = c + 1;
		Tri.Append({ a, c, b, b, c, d });
	}
	// T5: 정점은 처음 바닥 (경계 상자용), 실제 높이 · 색은 재질이 GridRt 에서 읽는다 (WPO)
	for (int32 v = 0; v < TV.Num(); ++v) { UV[v] = FVector2D((double)(v % VX) * Step / NX, (double)(v / VX) * Step / NY); }
	TArray<FColor> NoCol;
	// 넓은 안쪽 (m3-log #105): 메시를 해안 방향 ChunkM 조각마다 컴포넌트로 → 화면 밖 조각은 컬링. 안쪽이 바깥 폭만큼 넓으면 옆 장도 기본 0 (#104: 장만 빼도 −1.8 ms)
	float ChunkM = NY * Dy >= 60.f ? 20.f : 0.f; FParse::Value(Cmd, TEXT("meshchunk="), ChunkM);
	TilesDef = ChunkM > 0.f ? 0 : 2;
	int32 TilesIn = TilesDef; FParse::Value(Cmd, TEXT("tiles="), TilesIn); TilesIn = FMath::Clamp(TilesIn, 0, 8);
	const int32 NMainV = TV.Num(), NMainT = Tri.Num();
	// 파도 모양 (m3-log #61): y 는 주기 경계라 같은 UV 의 판을 옆으로 이어 붙이면 이음매가 없다 — 영역 옆면 (수직 벽) 이 안 보이게. -tiles= (한쪽 장 수, 기본 2)
	{
		// 옆 장은 정점 4 칸 (20 cm) 간격 — 가운데 장만 촘촘히 (렌더 스레드 +3.6 ms → 줄임, m3-log #66)
		const int32 Sd = 4, SdY = FMath::Max(1, FMath::RoundToInt(Sd * Dx / Dy)), SX = NX / Sd + 1, SY = NY / SdY + 1;   // y 도 ~20 cm (dy 가 굵으면 칸마다)
		TArray<FVector> SV, SN; TArray<FVector2D> SU; TArray<int32> ST;
		for (int32 sj = 0; sj < SY; ++sj)
		for (int32 si = 0; si < SX; ++si)
		{
			const int32 ci = FMath::Min(si * Sd, NX), cj = FMath::Min(sj * SdY, NY);
			SV.Add(FVector(ci * Dx * 100.0, cj * Dy * 100.0, BCorner[cj * (NX + 1) + ci] * 100.0));
			SN.Add(FVector::UpVector);
			SU.Add(FVector2D((double)ci / NX, (double)cj / NY));
		}
		for (int32 sj = 0; sj + 1 < SY; ++sj)
		for (int32 si = 0; si + 1 < SX; ++si) { const int32 q = sj * SX + si; ST.Append({ q, q + SX, q + 1, q + 1, q + SX, q + SX + 1 }); }
		for (int32 t = -TilesIn; t <= TilesIn; ++t)
		{
			if (t == 0) { continue; }
			const int32 Off = TV.Num();
			for (int32 v = 0; v < SV.Num(); ++v) { TV.Add(SV[v] + FVector(0.0, t * NY * Dy * 100.0, 0.0)); Nrm.Add(SN[v]); UV.Add(SU[v]); }
			for (int32 q = 0; q < ST.Num(); ++q) { Tri.Add(ST[q] + Off); }
		}
	}
	InnerMeshes.Reset();
	if (ChunkM <= 0.f)
	{
		Mesh->CreateMeshSection(0, TV, Tri, Nrm, UV, NoCol, Tan, false);
		Mesh->CreateMeshSection(1, TV, Tri, Nrm, UV, NoCol, Tan, false);
		Mesh->SetBoundsScale(2.f);
		InnerMeshes.Add(Mesh);
	}
	else
	{
		// 조각 경계 줄은 양쪽에 같은 정점 (같은 UV · 위치) → WPO 뒤에도 틈 없음. 경계 상자는 BoundsScale (가로도 2 배 — 컬링이 둔해짐) 대신
		// 삼각형이 안 쓰는 정점 2 개로 z 만 넓힘 (물 · 처오름은 처음 바닥보다 높다)
		auto Build = [&](UProceduralMeshComponent* C, TArray<FVector>& V, TArray<int32>& T, TArray<FVector>& N, TArray<FVector2D>& U)
		{
			FBox Bx(V); const FVector Ce = Bx.GetCenter();
			V.Add(FVector(Ce.X, Ce.Y, Bx.Min.Z - 50.0)); V.Add(FVector(Ce.X, Ce.Y, Bx.Max.Z + 300.0));
			N.Add(FVector::UpVector); N.Add(FVector::UpVector); U.Add(FVector2D::ZeroVector); U.Add(FVector2D::ZeroVector);
			C->CreateMeshSection(0, V, T, N, U, NoCol, Tan, false);
			C->CreateMeshSection(1, V, T, N, U, NoCol, Tan, false);
			InnerMeshes.Add(C);
		};
		auto NewComp = [&]() { UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(Actor); C->SetupAttachment(Mesh); C->RegisterComponent(); return C; };
		const int32 Rc = FMath::Max(1, FMath::RoundToInt(ChunkM / (Step * Dy)));
		for (int32 r0 = 0; r0 + 1 < VY; r0 += Rc)
		{
			const int32 r1 = FMath::Min(r0 + Rc, VY - 1);
			TArray<FVector> V, N; TArray<FVector2D> U; TArray<int32> T;
			for (int32 vj = r0; vj <= r1; ++vj) for (int32 vi = 0; vi < VX; ++vi) { const int32 k = vj * VX + vi; V.Add(TV[k]); N.Add(Nrm[k]); U.Add(UV[k]); }
			for (int32 vj = 0; vj < r1 - r0; ++vj) for (int32 vi = 0; vi + 1 < VX; ++vi) { const int32 a = vj * VX + vi, b = a + 1, c = a + VX, d = c + 1; T.Append({ a, c, b, b, c, d }); }
			Build(r0 == 0 ? Mesh.Get() : NewComp(), V, T, N, U);
		}
		// 옆 장: 장마다 한 컴포넌트 (TV 의 NMainV 뒤, 장마다 같은 수)
		const int32 NTile = 2 * TilesIn;
		if (NTile > 0)
		{
			const int32 PerV = (TV.Num() - NMainV) / NTile, PerT = (Tri.Num() - NMainT) / NTile;
			for (int32 t = 0; t < NTile; ++t)
			{
				const int32 Ov = NMainV + t * PerV, Ot = NMainT + t * PerT;
				TArray<FVector> V(&TV[Ov], PerV), N(&Nrm[Ov], PerV); TArray<FVector2D> U(&UV[Ov], PerV); TArray<int32> T;
				for (int32 q = 0; q < PerT; ++q) { T.Add(Tri[Ot + q] - Ov); }
				Build(NewComp(), V, T, N, U);
			}
		}
		UE_LOG(LogSandWaves, Display, TEXT("안쪽 메시 조각 %d 개 (%.0f m, 옆 장 %d)"), InnerMeshes.Num(), Rc * Step * Dy, NTile);
	}
	GridRt = NewObject<UTextureRenderTarget2D>(this);
	GridRt->bCanCreateUAV = true;
	GridRt->AddressX = GridRt->AddressY = TA_Clamp;
	GridRt->ClearColor = FLinearColor::Black;
	GridRt->InitCustomFormat(NX, NY, PF_A32B32G32R32F, false);
	GridRt->UpdateResourceImmediate(true);
	Grid->SetExportTarget(GridRt->GameThread_GetRenderTargetResource(), 1.f / 60.f / 1800.f);   // 마름 이완 Δt/τ, τ 30 분 (papers D-M5-1 — 젖은 표면은 게임 몇 분 동안 거의 안 마른다)
	auto Mid = [&](const FString& Path, int32 Section, const TCHAR* Name)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name));
		if (!Base) { UE_LOG(LogSandWaves, Warning, TEXT("%s 없음 — 커맨드릿 -makewatermat 로 만들 것"), Name); return; }
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		D->SetTextureParameterValue(TEXT("GridTex"), GridRt);
		D->SetScalarParameterValue(TEXT("CellCm"), Dx * 100.f);
		D->SetScalarParameterValue(TEXT("CellYCm"), Dy * 100.f);   // 해안 방향 칸 (m3-log #103)
		for (UProceduralMeshComponent* C : InnerMeshes) { C->SetMaterial(Section, D); }
	};
	Mid(SandMaterial::SandGridPath(), 0, TEXT("M_SandGrid"));
	Mid(SandMaterial::WaterPath(), 1, TEXT("M_Water"));
	// 먼 바다 (m3-log #64): 바깥 격자 (nesting) 를 안쪽 끝 너머로 그려 수직 벽 · 바둑판 바닥을 가린다. 같은 액터 기준, x 원점 같음, y 주기라 좌우 타일도 같은 수
	if (GridOuter.IsValid() && Sc.bNest)
	{
		const FSandGridGpuInit& O = Sc.GO;
		const int32 I0 = FMath::Clamp(FMath::FloorToInt(NX * Dx / O.Dx) - 1, 0, O.NX - 1);   // 안쪽 끝 한 칸 앞부터 (겹쳐 틈 없게)
		const int32 Os = 2;   // 먼 바다 정점 간격 (칸) — 렌더 비용 (m3-log #66)
		const int32 OVX = (O.NX - I0) / Os + 1, OVY = O.NY + 1;
		AActor* OA = World.SpawnActor<AActor>();
		OuterMesh = NewObject<UProceduralMeshComponent>(OA);
		OA->SetRootComponent(OuterMesh);
		OuterMesh->RegisterComponent();
		OA->SetActorLocation(GridBase);
		TArray<FVector> OV, ON; TArray<FVector2D> OU; TArray<int32> OT; TArray<FProcMeshTangent> OTan; TArray<FColor> OC;
		const double OW = O.NY * O.Dy * 100.0;   // 바깥 폭 (cm) — F4 -outly= 로 넓으면 안쪽 폭과 다름 (이전엔 NY*Dx 간격이라 겹침)
		int32 Tiles = FMath::Max(1, FMath::CeilToInt(128.0 / (O.NY * O.Dy) - 1e-3)); FParse::Value(Cmd, TEXT("outertiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 20);   // 한쪽 ~128 m (기본 폭이면 이전과 같은 10 장)   // 먼 바다는 시야가 넓어 더 많이 (칸 25 cm 라 가벼움)
		for (int32 t = -Tiles; t <= Tiles; ++t)
		{
			const int32 Off = OV.Num();
			for (int32 vj = 0; vj < OVY; ++vj)
			for (int32 vi = 0; vi < OVX; ++vi)
			{
				const int32 i = FMath::Min(I0 + vi * Os, O.NX);
				OV.Add(FVector(i * O.Dx * 100.0, vj * O.Dy * 100.0 + t * OW, O.BCorner[vj * (O.NX + 1) + i] * 100.0));
				ON.Add(FVector::UpVector);
				OU.Add(FVector2D((double)i / O.NX, (double)vj / O.NY));
			}
			for (int32 vj = 0; vj + 1 < OVY; ++vj)
			for (int32 vi = 0; vi + 1 < OVX; ++vi)
			{
				const int32 a = Off + vj * OVX + vi, b = a + 1, c = a + OVX, d = c + 1;
				OT.Append({ a, c, b, b, c, d });
			}
		}
		OuterMesh->CreateMeshSection(0, OV, OT, ON, OU, OC, OTan, false);
		OuterMesh->CreateMeshSection(1, OV, OT, ON, OU, OC, OTan, false);
		OuterMesh->SetBoundsScale(4.f);
		SkyL.Outer = FBox2D(FVector2D(I0 * O.Dx * 100.0, -Tiles * OW), FVector2D(O.NX * O.Dx * 100.0, (Tiles + 1) * OW));
		OuterRt = NewObject<UTextureRenderTarget2D>(this);
		OuterRt->bCanCreateUAV = true;
		OuterRt->AddressX = OuterRt->AddressY = TA_Clamp;
		OuterRt->ClearColor = FLinearColor::Black;
		OuterRt->InitCustomFormat(O.NX, O.NY, PF_A32B32G32R32F, false);
		OuterRt->UpdateResourceImmediate(true);
		GridOuter->SetExportTarget(OuterRt->GameThread_GetRenderTargetResource(), 1.f / 60.f / 1800.f);
		auto OMid = [&](const FString& Path, int32 Section, const TCHAR* Name)
		{
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name));
			if (!Base) { return; }
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
			D->SetTextureParameterValue(TEXT("GridTex"), OuterRt);
			D->SetScalarParameterValue(TEXT("CellCm"), O.Dx * 100.f);
			D->SetScalarParameterValue(TEXT("CellYCm"), O.Dy * 100.f);
			OuterMesh->SetMaterial(Section, D);
		};
		OMid(SandMaterial::SandGridPath(), 0, TEXT("M_SandGrid"));
		OMid(SandMaterial::WaterPath(), 1, TEXT("M_Water"));
	}

	// 후빈 (m3-log #71 · papers D-M7-7): 계산 땅끝 (x 0, 1.30 m) 뒤로 고정 모래 — 사구 발치 z_t 2.53 m (USGS OFR 2015-1154 Table 2 평균) 까지
	//   경사 0.059 (같은 표 MHW ~ 발치 평균) → 약 21 m. 그 뒤는 사구 문헌 전까지 발치 높이 평지 (임시). 물리 계산 밖 — 평상 처오름 최고 1.15 m 는 땅끝을 안 넘음 (#70). -nobackshore 로 끔
	if (!FParse::Param(Cmd, TEXT("nobackshore")))
	{
		const float Z0 = BCorner[0], Zt = 2.53f, Mb = 0.059f, Flat = 30.f, Bs = 0.25f;
		const float Lb = FMath::Max(0.f, (Zt - Z0) / Mb), L = Lb + Flat;
		const int32 BX = FMath::CeilToInt(L / Bs) + 1;
		int32 Tiles = TilesDef; FParse::Value(Cmd, TEXT("tiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 8);
		const float Y0 = -Tiles * NY * Dy, Y1 = (Tiles + 1) * NY * Dy;
		const int32 BY = FMath::CeilToInt((Y1 - Y0) / 0.5f) + 1;
		AActor* BA = World.SpawnActor<AActor>();
		UProceduralMeshComponent* BM = NewObject<UProceduralMeshComponent>(BA);
		BA->SetRootComponent(BM); BM->RegisterComponent(); BA->SetActorLocation(GridBase);
		BackMesh = BM;
		TArray<FVector> BV, BN; TArray<FVector2D> BU; TArray<int32> BT; TArray<FColor> BC; TArray<FProcMeshTangent> BTan;
		for (int32 vj = 0; vj < BY; ++vj)
		for (int32 vi = 0; vi < BX; ++vi)
		{
			const float d = FMath::Min(vi * Bs, L);   // 땅끝에서 땅쪽 거리
			const float z = Z0 + Mb * FMath::Min(d, Lb);
			BV.Add(FVector(-d * 100.0, (Y0 + FMath::Min(vj * 0.5f, Y1 - Y0)) * 100.0, z * 100.0));
			BN.Add(FVector(d < Lb ? Mb : 0.f, 0.f, 1.f).GetSafeNormal());
			BU.Add(FVector2D::ZeroVector);   // M_Sand 는 UV 를 모션 벡터로 씀 — 0 = 정지
		}
		for (int32 vj = 0; vj + 1 < BY; ++vj)
		for (int32 vi = 0; vi + 1 < BX; ++vi) { const int32 a = vj * BX + vi, b = a + 1, c = a + BX, e = c + 1; BT.Append({ a, b, c, b, e, c }); }
		BM->CreateMeshSection(0, BV, BT, BN, BU, BC, BTan, false);
		if (UMaterialInterface* Sm = LoadObject<UMaterialInterface>(nullptr, *(FString(SandMaterial::DefaultPath()) + TEXT(".M_Sand")))) { BM->SetMaterial(0, Sm); }
		SkyL.LandBackX = -L * 100.0; SkyL.LandZ = Zt * 100.0;
	}
	{
		// 배경 (papers D-L1): 메시가 덮는 범위 밖을 바다 · 땅 평면으로, 템플릿 산 숨김, 구름 fair-weather cumulus. -keepterrain 이면 예전 그대로
		int32 Tiles = TilesDef; FParse::Value(Cmd, TEXT("tiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 8);
		if (SkyL.LandZ == 0.0) { SkyL.LandZ = BCorner[0] * 100.0; }
		SkyL.Inner = FBox2D(FVector2D(SkyL.LandBackX, -Tiles * NY * Dy * 100.0), FVector2D(NX * Dx * 100.0, (Tiles + 1) * NY * Dy * 100.0));
		SkyL.ShoreX = NX * Dx * 100.0;
		for (int32 i = 0; i < NX; ++i) { if (BCorner[i] > 0.f && BCorner[i + 1] <= 0.f) { SkyL.ShoreX = (i + BCorner[i] / (BCorner[i] - BCorner[i + 1])) * Dx * 100.0; break; } }
		Sky.Setup(World, Cmd, SkyL, this);
	}

	for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
	{
		It->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		It->SetActorRotation(FRotator(-40.0, 150.0, 0.0));
		break;
	}
	// 카메라: 땅 쪽 위에서 바다를 비스듬히
	const FVector Base = Actor->GetActorLocation();
	const bool bLand = FParse::Param(Cmd, TEXT("camland"));   // 확인용: 바다에서 땅 (후빈) 쪽을 봄
	const bool bTop = FParse::Param(Cmd, TEXT("camtop"));   // 확인용: 바깥 격자 위에서 비스듬히 내려다봄 (m3-log #76)
	const FVector Eye = bTop ? Base + FVector(3000.0, NY * Dy * 50.0 - 6000.0, 3500.0) : Base + (bLand ? FVector(Xs * 100.0 + 600.0, NY * Dy * 50.0, 250.0) : FVector(Xs * 100.0 - 700.0, NY * Dy * 50.0, 300.0));
	const FVector Look = bTop ? Base + FVector(10000.0, NY * Dy * 50.0, -200.0) : Base + (bLand ? FVector(-1500.0, NY * Dy * 50.0, 100.0) : FVector(Xs * 100.0 + 500.0, NY * Dy * 50.0, 0.0));
	const FRotator Rot = (Look - Eye).Rotation();
	Yaw = (float)Rot.Yaw; Pitch = (float)Rot.Pitch;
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
		else { InitSand(Cmd); }
	}
	FParse::Value(Cmd, TEXT("sandwavesshot="), ShotPath);
	ShotTimes = { 20.f, 35.f, 50.f };
	{ float End = 50.f; if (FParse::Value(Cmd, TEXT("sandwavesend="), End) && End > 50.f) { ShotTimes = { 20.f, 35.f, 50.f, End }; } }   // 세굴 — 처오름 여러 번
	if (FParse::Value(Cmd, TEXT("abcvar="), AbName))   // perf-01 A/B
	{
		FParse::Value(Cmd, TEXT("abv0="), AbV[0]); FParse::Value(Cmd, TEXT("abv1="), AbV[1]);
		FParse::Value(Cmd, TEXT("abstart="), AbStart); FParse::Value(Cmd, TEXT("abperiod="), AbPeriod); FParse::Value(Cmd, TEXT("abguard="), AbGuard);
		if (!IConsoleManager::Get().FindConsoleVariable(*AbName)) { UE_LOG(LogSandWaves, Error, TEXT("A/B: cvar %s 없음 — 끔"), *AbName); AbName.Empty(); }
		else { UE_LOG(LogSandWaves, Display, TEXT("A/B: %s = %s / %s, %.1f s 부터 %.1f s 마다 (바꾼 뒤 %.2f s 버림)"), *AbName, *AbV[0], *AbV[1], AbStart, AbPeriod, AbGuard); }
	}
	if (FSandNetSession::IsRequested(Cmd))   // mp-01 ④ — 플래그 없으면 null
	{
		const float Key[4] = { (float)NX, (float)NY, Dx, Dy };
		const uint32 SceneHash = FCrc::MemCrc32(Key, sizeof(Key), FCrc::StrCrc32(*Sc.Info));   // 방장 · 클라이언트 장면이 같은지 (5-4)
		Net = FSandNetSession::CreateFromCommandLine(Cmd, World, *Grid, Dx, Dy, G.bPeriodicY, SceneHash, [this](const FSandResolvedStamp& S) { ApplyRemote(S); });   // ui-02 t6: 다음 Advance 직전까지 잡아 둠
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USandWavesSubsystem::Tick));
	bUIShown = BayShouldShowUI(IsRunningCommandlet(), Cmd);
	BeachArgs = BayNormalizeBeachArgs(Cmd);   // ui-02 t2 · t4 (R5): 장면 플래그만 — 플래그 실행의 저장도 보통 실행에서 열림
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(&World)) { UI->SetSimSource(this); }   // ui-01a t3: HUD 값
	InitUndo();   // ui-02 t3
	BeginPendingLoad();   // ui-02 t4
	InitSaveHooks();   // ui-02 t5
}

void USandWavesSubsystem::GetHudData(FBayHudData& Out) const
{
	Out.SimTime = SimTime;
	Out.HandFill01 = HandCapM3 > 0.f ? FMath::Clamp(HandM3 / HandCapM3, 0.f, 1.f) : 0.f;
	Out.BrushRadiusM = BrushR;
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
	if (SandComp) { SandComp->SetParticles({}); }
	if (Grid.IsValid()) { Grid->SetStructSource(nullptr, FSandGridGpu::FStructMap()); }
	if (Net) { Net->OnClientJoined.Remove(ClientJoinedHandle); }   // ui-02 t3
	if (UndoRing.NumSlots() > 0) { Grid->FreeSnapshotSlots(); if (GridOuter.IsValid()) { GridOuter->FreeSnapshotSlots(); } UndoRing.Init(0); }   // ui-02 t3: 되돌리기 VRAM
	FailStateJobs();   // ui-02 t6 (R7-1): 기다리던 · 받던 상태 뜨기 → 실패 (nullptr)
	FlushRenderingCommands();
	Sand.Reset();
	Grid.Reset();
	GridOuter.Reset();
	Super::Deinitialize();
}

void USandWavesSubsystem::UpdateCamera(APlayerController* PC, float Dt)
{
	if (const ABayPlayerController* BPC = Cast<ABayPlayerController>(PC))   // ui-01a: 입력 묶음 (마우스 끌기 = 예전과 같은 0.25 °/px · 스틱 = 120 °/s)
	{
		const FBayInputFrame& F = BPC->GetFrame();
		const float K = F.bLookIsStick ? 120.f * Dt : 0.25f;
		Yaw += K * (float)F.Look.X;
		Pitch = FMath::Clamp(Pitch + (F.bLookIsStick ? K : -K) * (float)F.Look.Y, -89.f, 89.f);   // 스틱 위 = 위로 · 마우스 위 (−y) = 위로
		const FRotator Rot(Pitch, Yaw, 0.f);
		FVector Move = Rot.Vector() * F.Move.X + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * F.Move.Y + FVector::UpVector * F.Move.Z;
		if (Move.SizeSquared() > 1.0) { Move.Normalize(); }   // 키 = 예전 GetSafeNormal 과 같음, 스틱 = 기울인 만큼
		Cam->SetActorLocationAndRotation(Cam->GetActorLocation() + Move * (F.bBoost ? 600.f : 200.f) * Dt, Rot);
		return;
	}
	float Mx = 0.f, My = 0.f;
	PC->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	const bool bMid = PC->IsInputKeyDown(EKeys::MiddleMouseButton);
	if (bMid && bLooking)
	{
		const FVector2D Dm = Mouse - LastMouse;
		Yaw += 0.25f * (float)Dm.X;
		Pitch = FMath::Clamp(Pitch - 0.25f * (float)Dm.Y, -89.f, 89.f);
	}
	bLooking = bMid;
	LastMouse = Mouse;
	const FRotator Rot(Pitch, Yaw, 0.f);
	FVector Move = FVector::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W)) { Move += Rot.Vector(); }
	if (PC->IsInputKeyDown(EKeys::S)) { Move -= Rot.Vector(); }
	if (PC->IsInputKeyDown(EKeys::D)) { Move += FRotationMatrix(Rot).GetUnitAxis(EAxis::Y); }
	if (PC->IsInputKeyDown(EKeys::A)) { Move -= FRotationMatrix(Rot).GetUnitAxis(EAxis::Y); }
	if (PC->IsInputKeyDown(EKeys::E)) { Move += FVector::UpVector; }
	if (PC->IsInputKeyDown(EKeys::Q)) { Move -= FVector::UpVector; }
	const float Speed = PC->IsInputKeyDown(EKeys::LeftShift) ? 600.f : 200.f;
	Cam->SetActorLocationAndRotation(Cam->GetActorLocation() + Move.GetSafeNormal() * Speed * Dt, Rot);
}

bool USandWavesSubsystem::PickBed(const FVector& O, const FVector& Dir, FVector2f& OutXY, float& OutZ) const
{
	// 처음 바닥과 광선 교차 (칸 크기 행진). 스탬프는 (x, y) 만 쓰므로 그 뒤 바뀐 바닥 높이 차는 커서 위치의 작은 오차로만 남는다
	const FVector P0 = (O - GridBase) / 100.0;
	const double Step1 = Dx * 0.5;
	for (double T = 0.0; T < 200.0; T += Step1)
	{
		const FVector P = P0 + Dir * T;
		const int32 i = FMath::RoundToInt(P.X / Dx), j = FMath::RoundToInt(P.Y / Dy);
		if (i < 0 || j < 0 || i > NX || j > NY) { continue; }
		const float B = BCorner[j * (NX + 1) + i];
		if (P.Z <= B) { OutXY = FVector2f((float)P.X, (float)P.Y); OutZ = B; return true; }
	}
	return false;
}

void USandWavesSubsystem::ApplyStamp(const FSandToolStamp& T)
{
	// mp-01 t3: 손 재고로 부피를 정하기 (ResolveStamp, 만든 사람만) · 격자에 적용하기 (ApplyResolved, 어디서나) 로 나눔. 입자 쌓기는 그대로 여기
	if (T.Kind == ESandTool::Pile && Sand && bPileParticles) { ApplyPileParticles(T); return; }
	FSandResolvedStamp R;
	if (ResolveStamp(T, R)) { ApplyResolved(R); }
}

bool USandWavesSubsystem::ResolveStamp(const FSandToolStamp& T, FSandResolvedStamp& Out)
{
	// M2 스탬프와 같은 구조체 · 같은 뜻 (m3-plan T6), 단위 m. 파기 Strength = 구 아래 반쪽을 퍼 담는 비율 · 쌓기 Strength = 입자 수 · 물 WetAdd = 포화도 증가 × 공극
	const float Hemi = 2.f / 3.f * UE_PI * T.Radius * T.Radius * T.Radius;
	Out.Kind = T.Kind; Out.X = T.Center.X; Out.Y = T.Center.Y; Out.Radius = T.Radius;
	if (T.Kind == ESandTool::Dig)
	{
		const float V = FMath::Min(T.Strength * Hemi, HandCapM3 - HandM3);   // 손이 차면 더 못 판다 (M2 와 같음)
		if (V <= 0.f) { return false; }
		HandM3 += V; Out.Volume = -V;
	}
	else if (T.Kind == ESandTool::Pile)
	{
		const float V = FMath::Min(T.Strength * 4.19e-3f / 600.f, HandM3);   // 입자 하나 = 손 용량 600 입자 ≈ 반지름 10 cm 구 (m2-plan)
		if (V <= 0.f) { return false; }
		HandM3 -= V; Out.Volume = V;
	}
	else
	{
		Out.Volume = T.WetAdd * 0.4f * Hemi;
	}
	return true;
}

void USandWavesSubsystem::ApplyResolved(const FSandResolvedStamp& S)
{
	if (S.Kind == ESandTool::Pour) { Grid->QueueWaterStamp(S.X, S.Y, S.Radius, S.Volume); ToolWaterM3 += S.Volume; return; }
	Grid->QueueBedStamp(S.X, S.Y, S.Radius, S.Volume);
	if (S.Volume < 0.f) { DugM3 += -S.Volume; } else { PiledM3 += S.Volume; }
}

void USandWavesSubsystem::ApplyPileParticles(const FSandToolStamp& T)
{
	// M4 T1 — 쌓기 = 입자 (M2 경로). 판 모래 부피를 입자 D³ 단위로 꺼내 무덤 풀에서 놓는다 (T5 환원과 같은 부피 정의)
	const float Rcm = Sand->GetParams().Radius, PV = FMath::Cube(2.f * Rcm / 100.f);
	const int32 N = FMath::Min(FMath::RoundToInt(T.Strength), FMath::FloorToInt(HandM3 / PV));
	if (N <= 0) { return; }
	// 놓을 높이 = 처음 바닥과 반지름 안 입자 꼭대기 중 높은 쪽 (지난 위치 리드백 + 이번 프레임에 이미 놓은 몫). 낮으면 겹쳐 튀고, 높으면 떨어질 뿐
	const FVector2f Ccm(T.Center.X * 100.f, T.Center.Y * 100.f);
	const float Rr = T.Radius * 100.f;
	float Top = 100.f * BedAt(BCorner, T.Center.X, T.Center.Y);
	const bool bPrev = PrevSandPos.Num() == SandPos.Num();
	for (int32 i = 0; i < SandPos.Num(); ++i)
	{
		const FVector4f& X = SandPos[i];
		if (SandPool::IsGrave(FVector3f(X))) { continue; }
		if (bPrev && FMath::Abs(X.Z - PrevSandPos[i].Z) > 0.5f * Rcm) { continue; }   // 떨어지는 중인 입자는 바닥이 아니다 (방금 놓은 것 위에 또 놓아 공중 기둥이 선다)
		if (FVector2f::DistSquared(FVector2f(X.X, X.Y), Ccm) <= Rr * Rr) { Top = FMath::Max(Top, X.Z + Rcm); }
	}
	float& Extra = PileStackCm.FindOrAdd(FIntPoint(FMath::RoundToInt(Ccm.X / Rr), FMath::RoundToInt(Ccm.Y / Rr)));
	FSandToolStamp S = T;
	S.Center = FVector3f(Ccm.X, Ccm.Y, Top + Extra);
	S.Radius = Rr;
	S.Strength = (float)N;
	Sand->QueuePileOutside(S, PileW);
	Extra += 2.f * Rcm * N / FMath::Max(1.f, UE_PI * Rr * Rr / FMath::Square(2.f * Rcm));   // 같은 프레임 다음 스탬프는 그 위에
	HandM3 -= N * PV; PiledM3 += N * PV;
}

void USandWavesSubsystem::Scoop(const FVector2f& XY, const FVector2f& Dir)
{
	// 삽 한 번: 날 반폭 0.5R · 반길이 0.7R · 가운데 깊이 0.6R (R 기본 20 cm → 날 20 × 28 cm, 깊이 12 cm, ≈ 4 L — 손 50 L 에 열두 번쯤).
	// 날 크기는 손 삽 실물 (날 폭 ~20 cm) 에 맞춘 임시값 — 사용자 화면 판정
	const float Room = HandCapM3 - HandM3;
	if (Room <= 1e-6f) { return; }   // 손이 차면 더 못 판다 (M2 와 같음)
	const float V = Grid->QueueBedShovel(XY.X, XY.Y, Dir, ShovelHalfW(), 0.7f * BrushR, 0.6f * BrushR, Room);
	HandM3 += V; DugM3 += V;
}

void USandWavesSubsystem::UpdateTools(APlayerController* PC, float Mul)
{
	const ABayPlayerController* BPC = Cast<ABayPlayerController>(PC);   // ui-01a: 입력 묶음. 아니면 예전 키 폴링
	const int32 Steps = BPC ? BPC->GetFrame().BrushSteps : 0;
	const bool bUp = BPC ? Steps > 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollUp), bDown = BPC ? Steps < 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollDown);
	for (int32 k = 0; k < FMath::Max(1, FMath::Abs(Steps)); ++k)   // 휠 · 십자 누른 횟수만큼
	{
		if (bUp) { BrushR = FMath::Min(0.8f, BrushR * 1.15f); }
		if (bDown) { BrushR = FMath::Max(2.f * FMath::Max(Dx, Dy), BrushR / 1.15f); }   // 칸 두 개 아래는 격자가 못 그린다 (굵은 쪽 칸 기준)
	}
	int32 Tool = -1;
	FVector2f XY = FVector2f::ZeroVector;
	float Z = 0.f;
	bool bHit = false;
	if (bToolTest)
	{
		// 자동 시험: 물가 위 마른 땅 — 20~25 s 파기 · 25~30 s 옆에 쌓기 · 30~33 s 구덩이에 물
		XY = FVector2f(Xs1 - 2.5f, NY * Dy * (SimTime < 25.f || SimTime >= 30.f ? 0.5f : 0.56f));
		Tool = SimTime >= 20.f && SimTime < 25.f ? 0 : SimTime >= 25.f && SimTime < 30.f ? 1 : SimTime >= 30.f && SimTime < 33.f ? 2 : -1;
		Z = BCorner[FMath::RoundToInt(XY.Y / Dy) * (NX + 1) + FMath::RoundToInt(XY.X / Dx)];
		bHit = true;
	}
	else if (BPC && ShotPath.IsEmpty())   // ui-01a: 입력 묶음 — 주 / 보조 깊이 > 0.15 면 그 동작 (둘 다면 주), 지금 도구의 시뮬 도구로
	{
		const FBayInputFrame& F = BPC->GetFrame();
		FVector O, Dir;
		if (F.bAimValid && BPC->DeprojectScreenPositionToWorld((float)F.AimScreen.X, (float)F.AimScreen.Y, O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		const bool bP = F.PrimaryDepth > BayActionDepthMin, bS = F.SecondaryDepth > BayActionDepthMin;
		ESandTool Sim = ESandTool::Dig;
		if ((bP || bS) && BayToolToSim(BPC->Tools.Current, bP ? EBayAction::Primary : EBayAction::Secondary, Sim))
		{
			Tool = Sim == ESandTool::Dig ? 0 : Sim == ESandTool::Pile ? 1 : 2;
			Mul = BayStrengthMul(F.bAnalog, bP ? F.PrimaryDepth : F.SecondaryDepth, F.bBoost);
		}
	}
	else if (ShotPath.IsEmpty())   // 자동 측정 (스크린샷 실행) 은 마우스를 안 봄 — 커서 원 (CompositeDebugPrimitives ~0.2 ms) · 클릭이 측정을 흔들었다 (perf-01 p9)
	{
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		if (PC->IsInputKeyDown(EKeys::LeftMouseButton)) { Tool = 0; }
		else if (PC->IsInputKeyDown(EKeys::RightMouseButton)) { Tool = 1; }
		else if (PC->IsInputKeyDown(EKeys::F)) { Tool = 2; }
	}
	PileStackCm.Reset();
	if (bHit && !bToolTest && ShotPath.IsEmpty())
	{
		// 삽날은 시선 방향 (화면 안쪽) 으로 — 커서 광선의 수평 성분
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir) && FVector2D(Dir.X, Dir.Y).Size() > 1e-3) { ShovelDir = FVector2f((float)Dir.X, (float)Dir.Y).GetSafeNormal(); }
	}
	UndoStrokeEdge(Tool >= 0, bHit && Tool >= 0);   // ui-02 t3: 누르기 시작 프레임에 되돌리기 칸 뜨기 — 이 프레임 스탬프를 넣기 (아래) 전
	FlushHeldRemote();   // ui-02 t6: 지난 Tick 뒤 (멈춘 동안 포함) 온 넷 명령 — 이 프레임 Advance 가 넣음 (로컬 도구 앞). 최종 리뷰 M2: 뜨기 뒤 (쌓인 스탬프가 있으면 CaptureSlot 이 거부)
	if (bHit && Tool == 0)
	{
		// 파기 = 삽질. 누른 순간 한 번, 누르고 있으면 주기마다 한 번 (Shift ×3 빠르게). 한 번에 날 모양 한 덩어리를 뜬다
		ScoopWait -= GetWorld()->GetDeltaSeconds() * Mul;
		if (LastTool != 0 || ScoopWait <= 0.f)
		{
			Scoop(XY, ShovelDir);
			ScoopWait = 0.4f;
		}
	}
	else if (bHit && Tool >= 0)
	{
		// 연속 브러시 (M2 ApplyStroke): 같은 도구로 끌면 지난 점 → 지금 점을 반지름 0.4 배 간격으로. 한 프레임 양을 나눠 놓는다. 너무 먼 점프는 잇지 않는다
		const float Len = FVector2f::Distance(LastToolXY, XY), Gap = 0.4f * BrushR;
		const int32 K = (Tool == LastTool && Len > Gap && Len < 1.5f) ? FMath::Min(32, FMath::CeilToInt(Len / Gap)) : 1;
		for (int32 k = 1; k <= K; ++k)
		{
			FSandToolStamp T;
			const FVector2f C = K == 1 ? XY : FMath::Lerp(LastToolXY, XY, (float)k / K);
			T.Center = FVector3f(C.X, C.Y, 0.f);
			T.Radius = BrushR;
			// 세기는 격자 손맛 임시값 — 사용자 화면 판정 (M2 세기 0.15 는 5 cm 칸에서 프레임당 3 cm 로 너무 빠름)
			if (Tool == 0) { T.Kind = ESandTool::Dig; T.Strength = 0.02f * Mul / K; }
			else if (Tool == 1) { T.Kind = ESandTool::Pile; T.Radius = FMath::Max(2.f * FMath::Max(Dx, Dy), 0.4f * BrushR); T.Strength = (bPileParticles ? 4.f : 40.f) * Mul / K; }   // 입자 쌓기 = M2 놀이와 같은 프레임당 4 개 (한 번에 기둥이 서지 않게)
			else { T.Kind = ESandTool::Pour; T.WetAdd = 0.02f * Mul / K; }
			if (Net) { FSandResolvedStamp R; if (ResolveStamp(T, R)) { ApplyResolved(R); Net->SubmitStamp(R); } }   // mp-01 ① — 로컬 즉시 적용 + 중계
			else { ApplyStamp(T); }
		}
	}
	LastTool = bHit ? Tool : -1;
	LastToolXY = XY;
	if (bHit)
	{
		const FColor C = Tool == 0 ? FColor::Red : Tool == 1 ? FColor::Green : Tool == 2 ? FColor::Cyan : FColor::White;
		DrawDebugCircle(GetWorld(), GridBase + FVector(XY.X * 100.0, XY.Y * 100.0, Z * 100.0 + 1.0), BrushR * 100.f, 48, C, false, -1.f, SDPG_Foreground, 0.5f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		// 삽날 윤곽 (ShovelShape 의 0 등고선): 앞 = 둥근 날끝, 뒤 = 곧은 날 뿌리
		const float A = ShovelHalfW(), B = 0.7f * BrushR;
		const FVector2f Fw = ShovelDir, Sd(-ShovelDir.Y, ShovelDir.X);
		auto At = [&](float U, float V) { const FVector2f P = XY + Fw * U + Sd * V; return GridBase + FVector(P.X * 100.0, P.Y * 100.0, Z * 100.0 + 1.5); };
		const FColor Cs = Tool == 0 ? FColor::Red : FColor(255, 160, 120);
		constexpr int32 Ns = 16;
		for (int32 k = 0; k < Ns; ++k)
		{
			const float T0 = -1.f + 2.f * k / Ns, T1 = -1.f + 2.f * (k + 1) / Ns;
			DrawDebugLine(GetWorld(), At(B * FMath::Sqrt(1.f - T0 * T0), A * T0), At(B * FMath::Sqrt(1.f - T1 * T1), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
			DrawDebugLine(GetWorld(), At(-B * FMath::Pow(1.f - T0 * T0, 1.f / 6.f), A * T0), At(-B * FMath::Pow(1.f - T1 * T1, 1.f / 6.f), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
		}
	}
	if (GEngine && DevHudOn())
	{
		const int32 Fill = FMath::Clamp(FMath::RoundToInt(20.f * HandM3 / HandCapM3), 0, 20);
		const FBayToolSlot* Slot = BPC ? &BayToolSlot(BPC->Tools.Current) : nullptr;
		const FString Keys = Slot ? FString::Printf(TEXT("도구 %s (1–6) · 좌 %s · 우 %s"), *Slot->Name.ToString(), *Slot->ActionName[0].ToString(), *Slot->ActionName[1].ToString()) : FString(TEXT("좌 파기 · 우 쌓기 · F 물붓기"));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::Green, FString::Printf(TEXT("%s · 휠 반지름 %.0f cm · Shift ×3 · 손 [%s%s] %.1f L"), *Keys, BrushR * 100.f, *FString::ChrN(Fill, TEXT('#')), *FString::ChrN(20 - Fill, TEXT('.')), HandM3 * 1e3f));
	}
}

float USandWavesSubsystem::BedAt(const TArray<float>& Bc, float X, float Y) const
{
	const float Gx = FMath::Clamp(X / Dx, 0.f, (float)NX), Gy = FMath::Clamp(Y / Dy, 0.f, (float)NY);
	const int32 i = FMath::Min((int32)Gx, NX - 1), j = FMath::Min((int32)Gy, NY - 1);
	const float u = Gx - i, v = Gy - j; const int32 W1 = NX + 1;
	return FMath::Lerp(FMath::Lerp(Bc[j * W1 + i], Bc[j * W1 + i + 1], u), FMath::Lerp(Bc[(j + 1) * W1 + i], Bc[(j + 1) * W1 + i + 1], u), v);
}

void USandWavesSubsystem::InitSand(const TCHAR* Cmd)
{
	// 젖은 모래 블록 (기본 50 × 50 × 40 cm) 을 물가 위 마른 땅에 — 기둥마다 바닥은 그 자리 지면 위 (경사를 따른다). 결합을 맺어 선다
	float Half = 25.f, Tall = 40.f, Wet = 0.4f;
	FParse::Value(Cmd, TEXT("sandhalf="), Half); SandHalfCm = Half; FParse::Value(Cmd, TEXT("sandtall="), Tall); FParse::Value(Cmd, TEXT("sandwet="), Wet);
	float Back = 2.5f; FParse::Value(Cmd, TEXT("sandback="), Back);   // 정지 물가에서 땅 쪽으로 (m)
	const bool bTunnel = FParse::Param(Cmd, TEXT("sandtunnel"));      // M4 T2: 가운데 20 cm 폭 · 밑 5–20 cm 비운 터널 (x = 파도 방향)
	bSandTest = FParse::Param(Cmd, TEXT("wavesandtest"));
	bSandNoMesh = FParse::Param(Cmd, TEXT("nosandmesh"));
	bWakeDiag = FParse::Param(Cmd, TEXT("sandwakediag"));   // M4 검증: 깨우기 지연 · 1 프레임 지연 오차 (매 프레임 동기 읽기 — 느림)
	bSandMeshAlways = FParse::Param(Cmd, TEXT("sandmeshalways"));   // T6 비교: 매 프레임 메시   // T6 프로파일: 표면 메시 갱신 끔
	FSandParams SP;
	SP.Substeps = 1; SP.WarmStart = 1.f; SP.WarmGapTol = 0.05f; SP.bGpuResident = true;
	SP.bSleep = !FParse::Param(Cmd, TEXT("nosandsleep"));
	FParse::Value(Cmd, TEXT("-sandconv="), SP.ConvEvery);   // M4 T6 블록 조기 종료 (D-M4-9). 0 = 끔
	FParse::Value(Cmd, TEXT("-sandconvtol="), SP.ConvTol);
	FParse::Value(Cmd, TEXT("-sandskippass="), SP.DebugSkipMask);
	SP.bPassStamps = FParse::Param(Cmd, TEXT("sandpassts"));   // 진단 — 가운데 반복 패스별 GPU 시간   // 진단 전용 (물리 깨짐)
	SP.bRelMargin = !FParse::Param(Cmd, TEXT("absmargin"));   // M4 T6 깬 비용: 같이 떠밀리는 판의 쌍이 늘지 않게   // M4 T6: 입자 재우기 (C안, m0b-plan-sleep) — 파도 장면엔 꺼져 있었다
	ApplySandGpuProfile(TEXT("-gpu2"), SP);
	SP.bGatherApply = false; SP.bMassSplit = false;
	const float R = SP.Radius, D = 2.f * R;
	SandC = FVector2f(Xs1 - Back, NY * Dx * 0.5f);
	TArray<FVector3f> Pos; TArray<float> Inv;
	const int32 Nh = FMath::Max(1, FMath::RoundToInt(Half / D)), Nz = FMath::Max(1, FMath::RoundToInt(Tall / D));
	for (int32 a = -Nh; a < Nh; ++a)
	for (int32 c = -Nh; c < Nh; ++c)
	{
		const float X = SandC.X * 100.f + (a + 0.5f) * D, Y = SandC.Y * 100.f + (c + 0.5f) * D;
		const float Z0 = 100.f * BedAt(BCorner, X / 100.f, Y / 100.f) + R + 0.05f;
		for (int32 k = 0; k < Nz; ++k)
		{
			if (bTunnel && FMath::Abs(c + 0.5f) < 2.f && k >= 1 && k <= 3) { continue; }
			Pos.Add(FVector3f(X, Y, Z0 + k * D)); Inv.Add(1.f);
		}
	}
	Sand = MakeUnique<FSandSpike>();
	Sand->GroundSrc.GroundBed = Grid->GetBedBuffer(); Sand->GroundSrc.GroundStruct = Grid->GetStructBuffer(); Sand->GroundSrc.GroundNX = NX; Sand->GroundSrc.GroundNY = NY;
	Sand->GroundSrc.GroundCell = Dx * 100.f; Sand->GroundSrc.GroundOrigin = FVector2f::ZeroVector; Sand->GroundSrc.GroundZ = 0.f;
	if (!FParse::Param(Cmd, TEXT("noload")))
	{
		// M4 T4 ① 벽 하중 — 입자 한 개 = 지름 D 정육면체의 모래 (석영 2650 kg/m³ · 공극률은 격자 SedPor 와 같은 0.4)
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer(); Sand->GroundSrc.GroundLoad = Grid->GetLoadBuffer();
		Sand->GroundSrc.LoadMassKg = FMath::Cube(D / 100.f) * 2650.f * (1.f - 0.4f);
	}
	{
		// M4 T4 ② 잠긴 입자 부력 · 구 항력 — 질량은 T4 ① 과 같은 정의
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer();
		Sand->GroundSrc.SubMassKg = FMath::Cube(D / 100.f) * 2650.f * (1.f - 0.4f); Sand->GroundSrc.GrainDensity = 2650.f;
		Sand->GroundSrc.bBuoyancy = !FParse::Param(Cmd, TEXT("nobuoy"));
		Sand->GroundSrc.bDrag = !FParse::Param(Cmd, TEXT("nodrag"));
	}
	Sand->InitCustom(SP, Pos, Inv);
	// M4 T1 — 쌓기 입자 풀. 손 용량 (m³) 을 입자 D³ 로 나눈 수의 몇 배 — 쌓은 것이 T5 환원으로 무덤에 돌아오면 다시 쓴다
	bPileParticles = !FParse::Param(Cmd, TEXT("gridpile"));
	PileW = Wet;
	if (bPileParticles)
	{
		int32 Pool = 4 * FMath::CeilToInt(HandCapM3 / FMath::Cube(D / 100.f));
		FParse::Value(Cmd, TEXT("sandpool="), Pool);
		Sand->ReservePool(Pos.Num() + Pool);
	}
	if (FParse::Param(Cmd, TEXT("nowetting")))
	{
		Sand->SetWGlobal(Wet);
	}
	else
	{
		// M4 T3 젖음 — 입자별 W (물 닿으면 1) · 배수는 M2 놀이와 같은 임시 이완 (τ 10 s → WOptEnd)
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer(); Sand->GroundSrc.bWetting = true;
		Sand->SetWGlobal(Wet);
		Sand->SetWet([Wet](int32, const FVector3f&) { return Wet; });
		Sand->DrainTau = 10.f; FParse::Value(Cmd, TEXT("sanddrain="), Sand->DrainTau);
	}
	const int32 Bonds = Sand->FormBonds();
	Sand->bAsyncStats = !FParse::Param(Cmd, TEXT("sandsyncstats"));   // 동기 통계 = 입자 GPU ms 측정 (T6 프로파일)
	Sand->Step(1.f / 60.f);   // GPU 상주 시뮬은 첫 스텝에서 만들어진다 — 메셔에 넘기기 전에
	if (!FParse::Param(Cmd, TEXT("nostruct")))
	{
		// M4 T2 장애물 마스크 — 다음 Advance 부터 입자 위치 (지난 프레임) 가 격자 유효 바닥에 들어간다
		FSandGridGpu::FStructMap Map; Map.CellCm = Dx * 100.f; Map.RadiusCm = R;
		Grid->SetStructSource(Sand->GetGpuSim(), Map);
		if (!FParse::Param(Cmd, TEXT("noreturn")))
		{
			// M4 T5 파괴 환원 — 입자 하나 = 지름 D 정육면체 (격자 b 와 같은 공극 포함 부피). 1/65536 단위의 바닥 높이 (m)
			Sand->GroundSrc.GroundReturn = Grid->GetReturnBuffer();
			Sand->GroundSrc.bReturnNow = FParse::Param(Cmd, TEXT("returnnow"));
			Grid->SetReturnScale(FMath::Cube(D / 100.f) / (Dx * Dx) / 65536.f);
		}
	}
	AActor* Actor = GetWorld()->SpawnActor<AActor>();
	SandComp = NewObject<USandSurfaceComponent>(Actor);
	Actor->SetRootComponent(SandComp);
	SandComp->RegisterComponent();
	Actor->SetActorLocation(GridBase);
	const FVector3f C3(SandC.X * 100.f, SandC.Y * 100.f, 100.f * BedAt(BCorner, SandC.X, SandC.Y));
	SandComp->SetSimSource(Sand->GetGpuSim(), C3 - FVector3f(150.f, 150.f, 60.f), C3 + FVector3f(150.f, 150.f, Tall + 60.f));
	UE_LOG(LogSandWaves, Display, TEXT("M4 T1 모래 블록: 입자 %d · 반지름 %.2f cm · %d×%d×%d · 가운데 (%.2f, %.2f) m · W %.2f · 결합 %d"), Pos.Num(), R, 2 * Nh, 2 * Nh, Nz, SandC.X, SandC.Y, Wet, Bonds);
}

// M4 검증 (milestones "sleep/wake" · "1프레임 지연"): 매 프레임 동기 — 블록 둘레 (b_struct > 0 칸과 그 1 칸 이웃) 젖은 칸 수 · 잠든 입자 수 · 입자 프레임 이동 최대 / 99 %.
// 물이 처음 닿은 프레임부터 120 프레임, 그 뒤 잠든 수가 바뀌는 프레임만. 마스크 · 하중은 지난 프레임 위치를 쓰므로 프레임 이동 = 그 지연이 만드는 위치 오차
void USandWavesSubsystem::WakeDiag()
{
	TArray<float> Bc, Sc, Wd, Hu, Hv; Grid->DownloadBed(Bc); Grid->DownloadBed(Sc, true); Grid->Download(Wd, Hu, Hv);
	const int32 W1 = NX + 1;
	int32 NWet = 0;
	const int32 I0 = FMath::Max(1, (int32)((SandC.X - 2.f) / Dx)), I1 = FMath::Min(NX - 2, (int32)((SandC.X + 2.f) / Dx)), J0 = FMath::Max(1, (int32)((SandC.Y - 2.f) / Dx)), J1 = FMath::Min(NY - 2, (int32)((SandC.Y + 2.f) / Dx));
	for (int32 j = J0; j <= J1; ++j) for (int32 i = I0; i <= I1; ++i)
	{
		bool bNear = false;
		for (int32 dj = -1; dj <= 2 && !bNear; ++dj) for (int32 di = -1; di <= 2; ++di) { if (Sc[(j + dj) * W1 + i + di] > 0.f) { bNear = true; break; } }
		if (!bNear) { continue; }
		const int32 c = j * W1 + i;
		NWet += Wd[j * NX + i] - 0.25f * (Bc[c] + Bc[c + 1] + Bc[c + W1] + Bc[c + W1 + 1]) > 0.003f;
	}
	const TArray<FVector3f>& P = Sand->GetPositions();
	TArray<float> Dz; Dz.Reserve(P.Num());
	if (WakePrev.Num() == P.Num())
	{
		for (int32 i = 0; i < P.Num(); ++i) { if (!SandPool::IsGrave(P[i]) && !SandPool::IsGrave(WakePrev[i])) { Dz.Add(FVector3f::Dist(P[i], WakePrev[i])); } }
	}
	WakePrev = P;
	Dz.Sort();
	const float DMax = Dz.Num() ? Dz.Last() : 0.f, D99 = Dz.Num() ? Dz[(int32)(0.99f * (Dz.Num() - 1))] : 0.f;
	const int32 Asleep = Sand->LastNumAsleep();
	++WakeFrame;
	if (WakeFirstWet < 0 && NWet > 0) { WakeFirstWet = WakeFrame; }
	const bool bWindow = WakeFirstWet >= 0 && WakeFrame - WakeFirstWet < 120;
	if (bWindow || Asleep != WakeLastAsleep)
	{
		UE_LOG(LogSandWaves, Display, TEXT("M4 깨우기 f%d %.3fs: 둘레 젖은 칸 %d · 잠든 입자 %d · 깬 블록 %d · 프레임 이동 최대 %.2f / 99%% %.3f cm"), WakeFrame, SimTime, NWet, Asleep, Sand->LastNumAwakeBlocks(), DMax, D99);
	}
	WakeLastAsleep = Asleep;
}

void USandWavesSubsystem::UpdateSand()
{
	if (!Sand.IsValid()) { return; }
	if (bSandTest && !bSandPitDone && SimTime >= 3.f && !FParse::Param(FCommandLine::Get(), TEXT("nosandpit")))
	{
		// 블록 +y 가장자리에 구덩이 (반지름 30 cm, 40 L) — 밑동이 걸친 쪽이 무너져 들어가야 한다
		Grid->QueueBedStamp(SandC.X, SandC.Y + 0.30f, 0.3f, -0.04f);
		bSandPitDone = true;
		UE_LOG(LogSandWaves, Display, TEXT("M4 T1 %.1fs: 구덩이 (%.2f, %.2f) R 0.30 m · 40 L"), SimTime, SandC.X, SandC.Y + 0.30f);
	}
	Sand->Step(1.f / 60.f);
	SandGpuSum += Sand->LastGpuMs(); ++SandGpuN;
	Sand->GetGpuSim()->RequestPositionsAsync();
	TArray<FVector4f> Before = SandPos;
	const bool bGot = Sand->GetGpuSim()->TakePositionsAsync(SandPos);
	if (bGot) { PrevSandPos = MoveTemp(Before); }
	if (bGot)
	{
		// M4 T6 3단계 — 메시는 깬 입자 (w > 0) 가 있거나 무덤 수가 바뀔 때만 다시. 위치 읽기가 늦으니 조용해진 뒤 몇 프레임 더
		int32 NAwake = 0, NGrave = 0;
		for (const FVector4f& X : SandPos) { if (SandPool::IsGrave(FVector3f(X))) { ++NGrave; } else if (X.W > 0.f) { ++NAwake; } }
		if (NAwake > 0 || NGrave != LastGraveCount) { MeshQuietFrames = 0; } else { ++MeshQuietFrames; }
		LastGraveCount = NGrave;
	}
	if (bWakeDiag) { WakeDiag(); }
	const bool bMeshNeeded = MeshQuietFrames < 8 || bSandMeshAlways;
	if (!bSandNoMesh && bMeshNeeded) { SandComp->UpdateFromSim(); ++MeshBuilds; }
	++MeshFrames;
	if (bSandTest && bGot && SimTime >= SandNextLog)
	{
		SandNextLog = SimTime + 1.f;
		TArray<float> Bc, Sc, Wd, Hu, Hv; Grid->DownloadBed(Bc); Grid->DownloadBed(Sc, true); Grid->Download(Wd, Hu, Hv);
		// M4 T2: 블록 둘레 칸 — 벽 (네 꼭짓점 b_struct > 15 cm) · 터널 (0 < 모두 ≤ 10 cm) · 고리 (블록 밖 30 cm 안) 의 물 닿은 칸 수
		int32 NWall = 0, WetWall = 0, NTun = 0, WetTun = 0, NRing = 0, WetRing = 0; float SMax = 0.f;
		{
			const int32 W1 = NX + 1, I0 = FMath::Max(0, (int32)((SandC.X - 0.6f) / Dx)), I1 = FMath::Min(NX - 1, (int32)((SandC.X + 0.6f) / Dx)), J0 = FMath::Max(0, (int32)((SandC.Y - 0.6f) / Dx)), J1 = FMath::Min(NY - 1, (int32)((SandC.Y + 0.6f) / Dx));
			for (int32 j = J0; j <= J1; ++j) for (int32 i = I0; i <= I1; ++i)
			{
				const int32 c = j * W1 + i;
				const float s[4] = { Sc[c], Sc[c + 1], Sc[c + W1], Sc[c + W1 + 1] };
				const float Smin = FMath::Min(FMath::Min(s[0], s[1]), FMath::Min(s[2], s[3])), Smx = FMath::Max(FMath::Max(s[0], s[1]), FMath::Max(s[2], s[3]));
				SMax = FMath::Max(SMax, Smx);
				const bool bWet = Wd[j * NX + i] - 0.25f * (Bc[c] + Bc[c + 1] + Bc[c + W1] + Bc[c + W1 + 1]) > 0.003f;
				if (Smin > 0.15f) { ++NWall; WetWall += bWet; }
				else if (Smin > 0.f && Smx <= 0.10f) { ++NTun; WetTun += bWet; }
				else if (Smx == 0.f) { ++NRing; WetRing += bWet; }
			}
		}
		for (int32 c = 0; c < Bc.Num(); ++c) { Bc[c] -= Sc[c]; }   // 모래 b (입자 지면)
		double DbVol = 0.0;   // M4 T5: 격자 모래 부피 변화 (꼭짓점 Δb · 칸 넓이, 내부 꼭짓점 합 = 부피) + 부유사 (hC / (1 − p))
		for (int32 c = 0; c < Bc.Num(); ++c) { DbVol += ((double)Bc[c] - BCorner[c]) * Dx * Dy; }
		double SusVol = 0.0; { TArray<float> Ss; Grid->DownloadSus(Ss); for (float s : Ss) { SusVol += (double)s * Dx * Dy / (1.0 - 0.4); } }
		const float R = Sand->GetParams().Radius;
		float MinGap = 1e9f, Top = -1e9f; int32 Alive = 0, InPit = 0, Bad = 0;
		for (const FVector4f& X : SandPos)
		{
			if (SandPool::IsGrave(FVector3f(X))) { continue; }
			if (!FMath::IsFinite(X.X + X.Y + X.Z)) { ++Bad; continue; }
			++Alive;
			const float Gx = X.X / 100.f, Gy = X.Y / 100.f, H = 100.f * BedAt(Bc, Gx, Gy), Hb0 = 100.f * BedAt(BCorner, Gx, Gy);
			MinGap = FMath::Min(MinGap, X.Z - H - R);
			Top = FMath::Max(Top, X.Z + R - Hb0);
			if (X.Z - R < Hb0 - 1.f) { ++InPit; }   // 처음 지면보다 1 cm 넘게 아래 = 구덩이로 들어감
		}
		{
			const double PV = FMath::Cube((double)Sand->GetParams().Radius * 2.0 / 100.0);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T5 %.0fs: 입자 %d × D³ = %.5f m³ · 격자 Δb 부피 %.5f · 부유사 %.5f · 합 %.5f m³ (처음 %.5f)"), SimTime, Alive, Alive * PV, DbVol, SusVol, Alive * PV + DbVol + SusVol + HandM3, SandPos.Num() * PV);
		}
		UE_LOG(LogSandWaves, Display, TEXT("T6 메시 %.0fs: 지난 1 s 다시 만듦 %d / %d 프레임 · 프레임 평균 %.2f ms"), SimTime, MeshBuilds, MeshFrames, 1000.0 * (FPlatformTime::Seconds() - SecWall0) / FMath::Max(MeshFrames, 1)); MeshBuilds = MeshFrames = 0; SecWall0 = FPlatformTime::Seconds();
		UE_LOG(LogSandWaves, Display, TEXT("T6 입자 GPU 단계 %.0fs: 이웃·쌍 %.2f · 워밍·예측 %.2f · 반복 %.2f · 마무리 %.2f ms · 잠든 입자 %d · 깬 블록 %d · 배치 최대 %d 평균 %.1f · 쌍 %d · 조기종료 건너뜀 %d / 풂 %d"), SimTime, Sand->LastStageMs(0), Sand->LastStageMs(1), Sand->LastStageMs(2), Sand->LastStageMs(3), Sand->LastNumAsleep(), Sand->LastNumAwakeBlocks(), Sand->GetLastMaxBatch(), Sand->LastAvgBatch, Sand->LastPairs, Sand->LastConvSkipped, Sand->LastConvSolved);
		if (Sand->GetParams().bPassStamps)
		{
			const float* M = Sand->LastPassMs;
			UE_LOG(LogSandWaves, Display, TEXT("T6 반복 패스 %.0fs (가운데 반복, µs): 색 %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f · 결합 %.1f · 적용 %.1f · 합 %.1f"), SimTime,
				M[0]*1e3f, M[1]*1e3f, M[2]*1e3f, M[3]*1e3f, M[4]*1e3f, M[5]*1e3f, M[6]*1e3f, M[7]*1e3f, M[8]*1e3f, M[9]*1e3f,
				(M[0]+M[1]+M[2]+M[3]+M[4]+M[5]+M[6]+M[7]+M[8]+M[9])*1e3f);
		}
		{
			// M4 세굴 (milestones M4 검증): 블록 발자국 밖 30 cm 띠의 처음 대비 모래 바닥 변화 — 앞 (바다 +X) · 옆 (±Y) · 뒤 (−X) — 과 발자국 안 (기단). 평균 · 최저 cm
			const float Hm = SandHalfCm / 100.f, Ring = 0.3f;
			double Sum[4] = {}; float Min[4] = { 1e9f, 1e9f, 1e9f, 1e9f }; int32 Cnt[4] = {};
			double SumR[4] = {}, SumX[4] = {}; float MinX[4] = { 1e9f, 1e9f, 1e9f, 1e9f };   // 환원 몫 · 환원 뺀 변화 (= 흐름이 만든 변화)
			TArray<uint32> Rt; Grid->DownloadReturnTot(Rt); const float RtCm = 100.f * Grid->GetReturnScale();
			for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i)
			{
				const float dx = i * Dx - SandC.X, dy = j * Dx - SandC.Y;
				const float ax = FMath::Abs(dx), ay = FMath::Abs(dy);
				int32 k = -1;
				if (ax <= Hm && ay <= Hm) { k = 3; }
				else if (ax <= Hm + Ring && ay <= Hm + Ring) { k = ay > Hm && ax <= Hm ? 1 : (dx > 0.f ? 0 : 2); }
				if (k < 0) { continue; }
				const int32 c = j * (NX + 1) + i;
				const float d = 100.f * (Bc[c] - BCorner[c]);
				Sum[k] += d; Min[k] = FMath::Min(Min[k], d); ++Cnt[k];
				const float r = Rt.IsValidIndex(c) ? Rt[c] * RtCm : 0.f;
				SumR[k] += r; SumX[k] += d - r; MinX[k] = FMath::Min(MinX[k], d - r);
			}
			auto Avg = [&](int32 k) { return Cnt[k] ? (float)(Sum[k] / Cnt[k]) : 0.f; };
			UE_LOG(LogSandWaves, Display, TEXT("M4 세굴 %.0fs: 바닥 변화 cm (평균/최저) 앞 %.2f/%.2f · 옆 %.2f/%.2f · 뒤 %.2f/%.2f · 기단 %.2f/%.2f"), SimTime,
				Avg(0), Min[0], Avg(1), Min[1], Avg(2), Min[2], Avg(3), Min[3]);
			auto Av = [&](const double* S, int32 k) { return Cnt[k] ? (float)(S[k] / Cnt[k]) : 0.f; };
			UE_LOG(LogSandWaves, Display, TEXT("M4 세굴 환원 %.0fs: 환원 몫 cm 앞 %.2f · 옆 %.2f · 뒤 %.2f · 기단 %.2f | 환원 뺀 변화 (평균/최저) 앞 %.2f/%.2f · 옆 %.2f/%.2f · 뒤 %.2f/%.2f · 기단 %.2f/%.2f"), SimTime,
				Av(SumR, 0), Av(SumR, 1), Av(SumR, 2), Av(SumR, 3), Av(SumX, 0), MinX[0], Av(SumX, 1), MinX[1], Av(SumX, 2), MinX[2], Av(SumX, 3), MinX[3]);
			// 주저앉음 진단 ① 기단 안쪽 띠 (발자국 가장자리에서 안으로 0–10 · 10–30 · 30 cm+) 의 흐름 변화 (환원 뺀) 평균/최저
			double SI[3] = {}; float MI[3] = { 1e9f, 1e9f, 1e9f }; int32 CI[3] = {};
			for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i)
			{
				const float ax = FMath::Abs(i * Dx - SandC.X), ay = FMath::Abs(j * Dx - SandC.Y);
				if (ax > Hm || ay > Hm) { continue; }
				const float In = Hm - FMath::Max(ax, ay);
				const int32 k = In < 0.1f ? 0 : (In < 0.3f ? 1 : 2);
				const int32 c = j * (NX + 1) + i;
				const float x = 100.f * (Bc[c] - BCorner[c]) - (Rt.IsValidIndex(c) ? Rt[c] * RtCm : 0.f);
				SI[k] += x; MI[k] = FMath::Min(MI[k], x); ++CI[k];
			}
			// ② 기둥 (격자 칸) 마다 가장 낮은 산 입자의 간극 = 입자 바닥 (z − R) − 칸 가운데 모래 b. 매달린 기둥 = 간극 > R (밑이 파여 지지 잃음)
			// ③ 지난 1 s 에 무덤으로 간 입자: 그 칸의 지난 초 기둥 간극으로 분류 (매달린 칸 · 바닥에 닿은 칸)
			const float Rp = Sand->GetParams().Radius;
			const int32 NCell = NX * NY;
			TArray<float> ColZ; ColZ.Init(1e9f, NCell);
			TArray<float> ColTop; ColTop.Init(-1e9f, NCell);   // 기둥 꼭대기 (판 윗면) — 주저앉음 · 기울기
			auto CellOf = [&](const FVector3f& X) { const int32 i = FMath::Clamp((int32)(X.X / 100.f / Dx), 0, NX - 1), j = FMath::Clamp((int32)(X.Y / 100.f / Dx), 0, NY - 1); return j * NX + i; };
			int32 NAlive = 0, NRet = 0, NRetHang = 0, NRetLow = 0;
			if (ScourCell.Num() != SandPos.Num()) { ScourCell.Init(-1, SandPos.Num()); }
			for (int32 i = 0; i < SandPos.Num(); ++i)
			{
				const FVector3f X(SandPos[i]);
				if (SandPool::IsGrave(X))
				{
					const int32 pc = ScourCell[i];
					if (pc >= 0 && ScourColGap.IsValidIndex(pc)) { ++NRet; NRetHang += ScourColGap[pc] > Rp; NRetLow += ScourColGap[pc] <= 0.5f * Rp; }
					ScourCell[i] = -1; continue;
				}
				const int32 c = CellOf(X); ScourCell[i] = c; ++NAlive;
				ColZ[c] = FMath::Min(ColZ[c], X.Z); ColTop[c] = FMath::Max(ColTop[c], X.Z);
			}
			ScourColGap.Init(-1e9f, NCell);
			int32 NCol = 0, NHang = 0; float GapMax = 0.f;
			for (int32 c = 0; c < NCell; ++c)
			{
				if (ColZ[c] > 1e8f) { continue; }
				const float G = (ColZ[c] - Rp) - 100.f * BedAt(Bc, ((c % NX) + 0.5f) * Dx, ((c / NX) + 0.5f) * Dx);
				ScourColGap[c] = G; ++NCol;
				if (G > Rp) { ++NHang; GapMax = FMath::Max(GapMax, G); }
			}
			// ④ 내민 길이: 매달린 기둥에서 가장 가까운 받친 기둥 (간극 ≤ R) 까지 칸 거리 (4 이웃 BFS, 입자 있는 칸만 지남) × 칸 폭.
			//    사방이 받친 작은 구멍이면 1–2 칸, 내민 보면 길다. 문헌 L_max ≈ 12 cm (t 0.4 m, σ_t 2 kPa — D-M4-12)
			int32 OvMaxCells = 0, NOv10 = 0;
			{
				TArray<int32> Dist; Dist.Init(-1, NCell); TArray<int32> Q; Q.Reserve(NCell);
				for (int32 c = 0; c < NCell; ++c) { if (ScourColGap[c] > -1e8f && ScourColGap[c] <= Rp) { Dist[c] = 0; Q.Add(c); } }
				for (int32 h = 0; h < Q.Num(); ++h)
				{
					const int32 c = Q[h], ci = c % NX, cj = c / NX;
					const int32 Nb[4] = { ci > 0 ? c - 1 : -1, ci < NX - 1 ? c + 1 : -1, cj > 0 ? c - NX : -1, cj < NY - 1 ? c + NX : -1 };
					for (int32 n : Nb) { if (n >= 0 && Dist[n] < 0 && ScourColGap[n] > Rp) { Dist[n] = Dist[c] + 1; Q.Add(n); } }
				}
				for (int32 c = 0; c < NCell; ++c)
				{
					if (ScourColGap[c] <= Rp) { continue; }
					const int32 d = Dist[c] < 0 ? 999 : Dist[c];   // 999 = 받친 기둥과 이어지지 않음 (떨어진 덩어리)
					if (d < 999) { OvMaxCells = FMath::Max(OvMaxCells, d); }
					NOv10 += d < 999 && d * Dx * 100.f >= 10.f;
				}
			}
			{
				// 판 윗면: 발자국 안 기둥 꼭대기의 처음 바닥 대비 높이 — 가장자리 30 cm 띠를 앞 (+X) · 옆 · 뒤 로, 가운데. 평균 cm (기둥 수)
				double TS[4] = {}; int32 TN[4] = {};
				for (int32 c = 0; c < NCell; ++c)
				{
					if (ColTop[c] < -1e8f) { continue; }
					const float x = ((c % NX) + 0.5f) * Dx - SandC.X, y = ((c / NX) + 0.5f) * Dx - SandC.Y;
					const float ax = FMath::Abs(x), ay = FMath::Abs(y);
					if (ax > Hm || ay > Hm) { continue; }
					const float In = Hm - FMath::Max(ax, ay);
					const int32 k = In >= 0.3f ? 3 : (ay > ax ? 1 : (x > 0.f ? 0 : 2));
					TS[k] += ColTop[c] - 100.f * BedAt(BCorner, x + SandC.X, y + SandC.Y); ++TN[k];
				}
				UE_LOG(LogSandWaves, Display, TEXT("M4 판 윗면 %.0fs: 처음 바닥 위 cm (기둥) 앞 %.1f (%d) · 옆 %.1f (%d) · 뒤 %.1f (%d) · 가운데 %.1f (%d)"), SimTime,
					TN[0] ? TS[0] / TN[0] : 0.0, TN[0], TN[1] ? TS[1] / TN[1] : 0.0, TN[1], TN[2] ? TS[2] / TN[2] : 0.0, TN[2], TN[3] ? TS[3] / TN[3] : 0.0, TN[3]);
			}
			{
				// 진단: 메셔 SortCellsCS (해시 버킷마다 삽입 정렬) 와 같은 해시 — 가장 큰 버킷 · 무덤 수 · Σn² (정렬 일)
				const int32 N = SandPos.Num();
				const uint32 Table = FMath::RoundUpToPowerOfTwo((uint32)FMath::Max(64, 2 * N));
				TArray<int32> HC, CntG; HC.Init(0, Table); CntG.Init(0, Table);
				for (const FVector4f& X : SandPos)
				{
					const int32 cx = FMath::FloorToInt(X.X / 10.f), cy = FMath::FloorToInt(X.Y / 10.f), cz = FMath::FloorToInt(X.Z / 10.f);
					const uint32 H = ((uint32)(cx * 73856093)) ^ ((uint32)(cy * 19349663)) ^ ((uint32)(cz * 83492791));
					const uint32 K = H & (Table - 1u);
					++HC[K]; CntG[K] += SandPool::IsGrave(FVector3f(X));
				}
				int32 MaxB = 0, MaxG = 0; double Sum2 = 0;
				for (uint32 k = 0; k < Table; ++k) { Sum2 += (double)HC[k] * HC[k]; if (HC[k] > MaxB) { MaxB = HC[k]; MaxG = CntG[k]; } }
				UE_LOG(LogSandWaves, Display, TEXT("M4 메시 해시 %.0fs: 표 %u · 최대 버킷 %d (무덤 %d) · Σn² %.0f"), SimTime, Table, MaxB, MaxG, Sum2);
			}
			UE_LOG(LogSandWaves, Display, TEXT("M4 내민 길이 %.0fs: 매달린 기둥 중 받친 기둥까지 최대 %.0f cm · 10 cm 이상 %d 기둥"), SimTime, OvMaxCells * Dx * 100.f, NOv10);
			UE_LOG(LogSandWaves, Display, TEXT("M4 주저앉음 %.0fs: 기단 흐름 변화 (평균/최저) 가장자리 0–10 %.2f/%.2f · 10–30 %.2f/%.2f · 30+ %.2f/%.2f cm | 매달린 기둥 %d / %d (간극 최대 %.1f cm) · 산 %d | 지난 1 s 환원 %d (매달린 칸 %d · 바닥 닿은 칸 %d)"), SimTime,
				CI[0] ? SI[0] / CI[0] : 0.0, MI[0], CI[1] ? SI[1] / CI[1] : 0.0, MI[1], CI[2] ? SI[2] / CI[2] : 0.0, MI[2], NHang, NCol, GapMax, NAlive, NRet, NRetHang, NRetLow);
		}
		UE_LOG(LogSandWaves, Display, TEXT("M4 T1 %.0fs: 입자 %d (비유한 %d) · 처음 지면 위 최고 %.1f cm · 지면 최소 간극 %.2f cm · 구덩이 안 %d · 입자 GPU 평균 %.2f ms · 격자 GPU %.2f ms"),
			SimTime, Alive, Bad, Top, MinGap, InPit, SandGpuSum / FMath::Max(SandGpuN, 1), Grid->LastGpuMs());
		{
			// M4 T3: 입자 W — 포화 (≥ WSat, 결합 0) 수 · 밑 10 cm / 위 쪽 평균 W
			const TArray<float>& Wt = Sand->GetWet(); const TArray<FVector3f>& Ps = Sand->GetPositions();
			int32 NSat = 0, NLo = 0, NHi = 0; double WLo = 0, WHi = 0; FVector3d Cg(0); int32 NCg = 0;
			for (int32 i = 0; i < FMath::Min(Wt.Num(), Ps.Num()); ++i)
			{
				if (SandPool::IsGrave(Ps[i])) { continue; }
				NSat += Wt[i] >= Sand->GetParams().WSat; Cg += FVector3d(Ps[i]); ++NCg;
				const float Hb0 = 100.f * BedAt(BCorner, Ps[i].X / 100.f, Ps[i].Y / 100.f);
				if (Ps[i].Z - Hb0 < 10.f) { ++NLo; WLo += Wt[i]; } else { ++NHi; WHi += Wt[i]; }
			}
			TArray<FVector2f> Ld; Grid->DownloadLoad(Ld); FVector2d Fs(0); double Fa = 0; for (const FVector2f& F : Ld) { Fs += FVector2d(F); Fa += F.Size(); }
			Cg /= FMath::Max(NCg, 1);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T4 %.0fs: 벽 하중 합 (%.1f, %.1f) N · Σ|F| %.1f N · 입자 무게중심 (%.1f, %.1f, %.1f) cm"), SimTime, Fs.X, Fs.Y, Fa, Cg.X, Cg.Y, Cg.Z);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T3 %.0fs: 포화 입자 %d · 밑 10 cm 평균 W %.2f (%d) · 위 평균 W %.2f (%d)"), SimTime, NSat, WLo / FMath::Max(NLo, 1), NLo, WHi / FMath::Max(NHi, 1), NHi);
		}
		UE_LOG(LogSandWaves, Display, TEXT("M4 T2 %.0fs: b_struct 최대 %.2f m · 벽 칸 젖음 %d/%d · 터널 칸 젖음 %d/%d · 둘레 칸 젖음 %d/%d"), SimTime, SMax, WetWall, NWall, WetTun, NTun, WetRing, NRing);
		SandGpuSum = 0.f; SandGpuN = 0;
	}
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
	++Frames;
	// perf-01 A/B: 시뮬 시각으로 구간을 정해 cvar 를 바꾸고, 프레임마다 구간 표시 (빈 CPU 스코프). 바꾼 직후 AbGuard 초는 X (어느 쪽에도 안 셈)
	int32 AbMark = -1;
	if (!AbName.IsEmpty() && SimTime >= AbStart)
	{
		const int32 Arm = (int32)FMath::FloorToInt((SimTime - AbStart) / AbPeriod) & 1;
		if (Arm != AbArm)
		{
			AbArm = Arm; AbFlipAt = SimTime;
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(*AbName)) { V->Set(*AbV[Arm], ECVF_SetByConsole); }
		}
		AbMark = SimTime - AbFlipAt < AbGuard ? 2 : AbArm;
		if (AbMark == 0) { TRACE_CPUPROFILER_EVENT_SCOPE(SandAB0); } else if (AbMark == 1) { TRACE_CPUPROFILER_EVENT_SCOPE(SandAB1); } else { TRACE_CPUPROFILER_EVENT_SCOPE(SandABX); }
	}
	{ const double Now = FPlatformTime::Seconds(); if (AbMark == 0 || AbMark == 1) { if (LastWall > 0.0) { AbWall[AbMark] += Now - LastWall; ++AbN[AbMark]; } } if (SimTime > 10.f && LastWall > 0.0) { WallSum += Now - LastWall; ++WallN; GpuSumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); GameSumMs += FPlatformTime::ToMilliseconds(GGameThreadTime); RenderSumMs += FPlatformTime::ToMilliseconds(GRenderThreadTime); } LastWall = Now; }   // 프레임 시간 (T5 비용)
	UWorld* World = GetWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!Grid.IsValid() || !PC || !Cam) { if (Grid.IsValid()) { TickStateJobs(); } return true; }   // ui-02 t3: 컨트롤러 · 카메라가 없어도 뜨기 대기 · 받기는 돈다 (Advance 없는 프레임 — 멈춤과 같음)
	ApplyPendingLoad();   // ui-02 t4: 불러온 해변 — 이 Tick 의 시계 · 격자 Advance 전에
	if (const int32 Sm = CVarSandWavesShadowMask.GetValueOnGameThread(); Sm != ShadowMaskNow)
	{
		ShadowMaskNow = Sm;
		for (UProceduralMeshComponent* C : InnerMeshes) { if (C) { C->SetCastShadow((Sm & 1) != 0); } }
		if (OuterMesh) { OuterMesh->SetCastShadow((Sm & 2) != 0); }
		if (BackMesh) { BackMesh->SetCastShadow((Sm & 4) != 0); }
		if (SandComp) { SandComp->SetCastShadow((Sm & 8) != 0); }
	}
	const bool bAuto = !ShotPath.IsEmpty();
	float Dt = bAuto ? 1.f / 60.f : FMath::Min(DeltaTime, 1.f / 30.f);   // 자동 시험은 고정 (프레임 속도와 무관하게 같은 장면)
	if (Net)   // mp-01 ③ — 클라이언트 시간 보정: 배율은 1/30 상한 뒤에 (5-4) · 접속 때 한 번 방장 시간으로
	{
		Dt *= Net->TimeScale();
		float J = 0.f;
		if (Net->TakeTimeJump(J)) { Grid->SetSimTime(J); if (GridOuter.IsValid()) { GridOuter->SetSimTime(J); } }
	}
	if (!bAuto) { UpdateCamera(PC, Dt); }
	// ui-01a t5: 메뉴 · 확인창이 떠 있으면 시뮬 멈춤 (하늘 · 도구 · 격자 · 모래 · 물가 건너뜀, 화면은 마지막 그대로). UI 없는 실행은 늘 false
	const bool bRun = !bSimPaused;
	if (bRun)
	{
		Sky.Tick(*World, Dt);   // ui-02: 넷 명령 (FlushHeldRemote) 은 UpdateTools 안 — 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞
		UpdateTools(PC, PC->IsInputKeyDown(EKeys::LeftShift) ? 3.f : 1.f);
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
	TickUndo();        // ui-02 t3: 되돌리기 · 다시하기 — Advance 직후 (쌓인 스탬프 없음 · 시계와 격자가 같은 순간). 아래 뜨기 앞이라 같은 프레임 뜨기는 복원 뒤 상태
	TickStateJobs();   // ui-02 t2: 대기 중인 상태 뜨기 · 받기 — 두 격자 Advance 직후 (SetTide 와 Advance 사이 금지: CPU 상태는 요청 때 · 버퍼는 이 프레임 Run 뒤라 같은 순간). 멈춤 중에도
	if (Net) { Net->Tick(SimTime, Dt); }   // mp-01 ② (멈춘 동안에도 접속 · 메시지는 돈다)
	if (bRun)
	{
		UpdateSand();   // M4 T1: 격자 다음 (이번 프레임 바닥 위에서)
		UpdateSwash();
	}
	if (GEngine && DevHudOn())
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(TEXT("파도 %.1fs · Hs %.2fm · 격자 GPU %.2f ms (서브스텝 %d) · 가운데 끌기 둘러보기 · WASDQE (Shift 빠르게)"), SimTime, Hs, Grid->LastGpuMs(), Grid->GetLastSubsteps()));
	}
	if (!bProfiled && SimTime >= 30.f && FParse::Param(FCommandLine::Get(), TEXT("t6profile")))
	{
		bProfiled = true;   // M4 T6 1단계: 패스별 GPU 시간 (로그에 계층으로)
		GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
	}
	if (bAuto && NextShot < ShotTimes.Num() && SimTime >= ShotTimes[NextShot])
	{
		const FString Path = FString::Printf(TEXT("%s_%02.0fs.png"), *ShotPath.LeftChop(4), ShotTimes[NextShot]);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogSandWaves, Display, TEXT("T3 %.1fs: 스크린샷 %s · 격자 GPU %.2f ms · 서브스텝 %d"), SimTime, *Path, Grid->LastGpuMs(), Grid->GetLastSubsteps());
		++NextShot;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("foamdiag")) && SimTime >= NextFd)
	{
		NextFd += 0.1;
		auto Acc = [](const TArray<float>& F, int32 Nx, int32 Ny, TArray<double>* A, TArray<float>& Row)
		{
			for (int32 q = 0; q < 3; ++q) { if (A[q].Num() != Nx) { A[q].Init(0.0, Nx); } }
			for (int32 j = 0; j < Ny; ++j) for (int32 i = 0; i < Nx; ++i) { const float f = F[j * Nx + i]; A[0][i] += f; A[1][i] += f > 0.9f ? 1.0 : 0.0; A[2][i] += f > 0.3f ? 1.0 : 0.0; }
			for (int32 i = 0; i < Nx; ++i) { Row.Add(F[(Ny / 2) * Nx + i]); }
		};
		TArray<float> F; Grid->DownloadFoam(F); Acc(F, NX, NY, FdIn, FdRowIn);
		if (GridOuter.IsValid()) { GridOuter->DownloadFoam(F); Acc(F, OutNX, OutNY, FdOut, FdRowOut); }
		++FdN;
	}
	if (bAuto && NextShot >= ShotTimes.Num() && SimTime > ShotTimes.Last() + 1.f && FdN > 0)
	{
		FString Csv = TEXT("grid,x,F_mean,frac_active,frac_vis\n");
		auto Put = [&](const TCHAR* G, const TArray<double>* A, int32 Nx, int32 Ny, float D) { for (int32 i = 0; i < A[0].Num(); ++i) { const double n = (double)FdN * Ny; Csv += FString::Printf(TEXT("%s,%.3f,%.5f,%.5f,%.5f\n"), G, (i + 0.5) * D, A[0][i] / n, A[1][i] / n, A[2][i] / n); } };
		Put(TEXT("in"), FdIn, NX, NY, Dx); if (FdOut[0].Num() > 0) { Put(TEXT("out"), FdOut, OutNX, OutNY, OutDx); }
		const FString Base = ShotPath.LeftChop(4);
		FFileHelper::SaveStringToFile(Csv, *(Base + TEXT("_foam.csv")));
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowIn.GetData(), FdRowIn.Num() * sizeof(float)), *(Base + TEXT("_foamrow.bin")));
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowOut.GetData(), FdRowOut.Num() * sizeof(float)), *(Base + TEXT("_foamrowo.bin")));
		FdN = 0;
	}
	if (bAuto && NextShot >= ShotTimes.Num() && SimTime > ShotTimes.Last() + 1.f) { UE_LOG(LogSandWaves, Display, TEXT("T5 프레임: 평균 %.2f ms (%d 프레임, 10 s 뒤) · 격자 GPU %.2f ms · GPU 프레임 %.2f · 게임 스레드 %.2f · 렌더 스레드 %.2f ms"), 1000.0 * WallSum / FMath::Max(WallN, 1), WallN, Grid->LastGpuMs(), GpuSumMs / FMath::Max(WallN, 1), GameSumMs / FMath::Max(WallN, 1), RenderSumMs / FMath::Max(WallN, 1)); UE_LOG(LogSandWaves, Display, TEXT("T6 도구: 파냄 %.1f L · 쌓음 %.1f L · 손 %.1f L · 부은 물 %.1f L"), DugM3 * 1e3, PiledM3 * 1e3, HandM3 * 1e3f, ToolWaterM3 * 1e3f); if (!AbName.IsEmpty()) { UE_LOG(LogSandWaves, Display, TEXT("T5 A/B %s: %s = %.3f ms (%d 프레임) · %s = %.3f ms (%d 프레임) · 차 %+.3f ms"), *AbName, *AbV[0], 1000.0 * AbWall[0] / FMath::Max(AbN[0], 1), AbN[0], *AbV[1], 1000.0 * AbWall[1] / FMath::Max(AbN[1], 1), AbN[1], 1000.0 * (AbWall[1] / FMath::Max(AbN[1], 1) - AbWall[0] / FMath::Max(AbN[0], 1))); } FPlatformMisc::RequestExit(false); return false; }   // 마지막 스크린샷이 찍힐 프레임을 남긴다
	return true;
}

// ------------------------------------------------------------------------------------------------
// T3b 측정 — `-run=SpikeSweep -gridwaves -AllowCommandletRendering [장면 옵션] [-wavesecs=1500] [-wavetag=]`
// 화면 없이 GPU 격자를 돌려 0.1 s 마다 CSV: 시각 · 해안선 4 줄 처오름 높이 · 경계 근처 η · u · 포락선 A² (m3-plan T3b, USGS DS 602 방식으로 분석)
// swash 유체 검증 (papers D-M6-7): Kikkert et al. (2012) dam-break — 저수조 0.983 m · h_d 0.6 m · 앞 h0 0.062 m · 게이트 → toe 4.2 m · 1:10 · 물가 4.82 m.
// `-gridwaves -dambreak [-dbdx=0.01] [-ks=] [-wavesecs=12] [-wavetag=]` → _db.csv (t, 선단 x, 측정 5 곳 h · u). x 는 물가에서 육지쪽 + (수평 — 1:10 경사 길이와 0.5 % 차)
static int32 RunDamBreak(const FString& Params)
{
	float Dx = 0.01f; FParse::Value(*Params, TEXT("dbdx="), Dx);
	const double Res = 0.983, Toe = 4.2, Shore = 4.82, SMax = Shore + 5.5, L = SMax + Res;
	const int32 NX = FMath::CeilToInt(L / Dx), NY = 4;
	FSandGridGpuInit G;
	G.NX = NX; G.NY = NY; G.Dx = Dx; G.Dy = Dx; G.bPeriodicY = true; G.bOpenEast = false;
	G.Ks = 3.f * 1.5f * 1.32e-3f; FParse::Value(*Params, TEXT("ks="), G.Ks);   // 우리 규칙 k_s = 3·D90 (D90 ≈ 1.5·d50, D-M3-15) · Kikkert sand d50 1.32 mm
	auto BedAt = [&](double x) { const double s = SMax - x; return s > Toe ? (s - Toe) / 10.0 : 0.0; };   // s = 게이트에서 육지쪽 거리
	G.BCorner.SetNum((NX + 1) * (NY + 1));
	for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i) { G.BCorner[j * (NX + 1) + i] = (float)BedAt(i * Dx); }
	G.W.SetNum(NX * NY); G.HU.Init(0.f, NX * NY); G.HV.Init(0.f, NX * NY);
	for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i)
	{
		const double Bc[4] = { BedAt(i * Dx), BedAt((i + 1) * Dx), BedAt(i * Dx), BedAt((i + 1) * Dx) };
		const double s = SMax - (i + 0.5) * Dx, Lev = s < 0.0 ? 0.6 : 0.062;
		G.W[j * NX + i] = (float)(0.25 * (Bc[0] + Bc[1] + Bc[2] + Bc[3]) + FSandGridCpu::CellVolume(Bc, Lev));
	}
	FSandGridGpu Grid; Grid.Init(G);
	float Secs = 12.f; FParse::Value(*Params, TEXT("wavesecs="), Secs);
	FString Tag = TEXT("db"); FParse::Value(*Params, TEXT("wavetag="), Tag);
	const double Gx[5] = { 0.072, 0.772, 1.567, 2.377, 3.177 };   // Kikkert 측정 위치 (물가에서 경사 따라)
	int32 Gi[5]; for (int32 k = 0; k < 5; ++k) { Gi[k] = FMath::Clamp(FMath::FloorToInt((SMax - (Shore + Gx[k])) / Dx), 0, NX - 1); }
	FString Csv = FString::Printf(TEXT("# Kikkert 2012 dam-break · dx %.3f · ks %.4f\nt,front"), Dx, G.Ks);
	for (int32 k = 0; k < 5; ++k) { Csv += FString::Printf(TEXT(",h%d,u%d"), k, k); }
	Csv += TEXT("\n");
	TArray<float> W, HU, HV; float T = 0.f, NextRec = 0.f, Rmax = -1e9f, TRmax = 0.f;
	while (T < Secs)
	{
		Grid.Advance(1.f / 240.f, 64);
		Grid.Download(W, HU, HV, &T);
		if (T + 1e-4f < NextRec) { continue; }
		NextRec += 0.02f;
		float Front = -1e9f;   // 선단: 육지쪽에서 처음 젖은 칸 (h > 1 mm)
		for (int32 i = 0; i < NX; ++i) { const double b = 0.5 * (BedAt(i * Dx) + BedAt((i + 1) * Dx)); if (W[i] - b > 1e-3) { Front = (float)(SMax - (i + 0.5) * Dx - Shore); break; } }
		if (Front > Rmax) { Rmax = Front; TRmax = T; }
		Csv += FString::Printf(TEXT("%.3f,%.4f"), T, Front);
		for (int32 k = 0; k < 5; ++k)
		{
			const int32 i = Gi[k]; const double b = 0.5 * (BedAt(i * Dx) + BedAt((i + 1) * Dx)), h = FMath::Max(0.0, W[i] - b);
			Csv += FString::Printf(TEXT(",%.4f,%.4f"), h, h > 1e-3 ? -HU[i] / h : 0.0);   // u 육지쪽 + (격자 x 는 바다쪽 +)
		}
		Csv += TEXT("\n");
	}
	const FString Path = FPaths::ProjectSavedDir() / TEXT("MeshRuns") / FString::Printf(TEXT("db_%s.csv"), *Tag);
	FFileHelper::SaveStringToFile(Csv, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogSandWaves, Display, TEXT("dam-break: 최대 처오름 %.2f m (t %.2f s) — Kikkert 2012 sand 4.52 m · 5.5 s → %s"), Rmax, TRmax, *Path);
	return 0;
}

// M5 E1 조석 시험 (m5-plan E1, papers D-M5-2) — `-run=SpikeSweep -gridwaves -tidetest [-tidedx=0.5] [-tideslope=0.05] [-tidehours=12.42] [-tidea=0.65] [-tideground] [-wavetag=]`
// 파도 없는 평면 경사 단면 (해안 방향 4 칸 주기) 에 바다 경계 기준 수위만 조석으로. 60 s 마다: 조석 · 물가 근처 수위 · 젖은 끝 x · 물 부피 · 최대 |u|.
// 이론 (평면 경사): 물가 x_s = (Z_top − η)/tanβ, 수평 속도 최대 aω/tanβ, 밀물 반주기 평균 2a/(T/2)/tanβ. 판정: 수위 오차 · 물가 속도 · 부피 = 기하 부피 (V(η))
static int32 RunTideTest(const FString& Params)
{
	FEnvClock Clk; Clk.ParseCmd(*Params); Clk.bTide = true;
	float Dx = 0.5f; FParse::Value(*Params, TEXT("tidedx="), Dx);
	float Frame = 1.f; FParse::Value(*Params, TEXT("tideframe="), Frame);   // 프레임 (s) — 서브스텝 64 안에 들게 (칸 5 cm 면 0.1)
	double TanB = 0.05; FParse::Value(*Params, TEXT("tideslope="), TanB);
	const double ZTop = 2.0, H0 = 3.0;   // 땅 끝 높이 · 바다 경계 수심 (조석 0 기준)
	const int32 NX = FMath::CeilToInt((ZTop + H0) / TanB / Dx), NY = 4;
	auto BedAt = [&](double x) { return ZTop - x * TanB; };
	FSandGridGpuInit G;
	G.NX = NX; G.NY = NY; G.Dx = Dx; G.Dy = Dx; G.bPeriodicY = true; G.bOpenEast = true;
	G.SeaLevel = 0.f; G.BoundaryDepth = (float)-BedAt(NX * Dx); G.Ks = (float)(3.0 * 1.5 * 3e-4);
	G.bGround = FParse::Param(*Params, TEXT("tideground"));
	const double Tide0 = Clk.TideOffsetAt(0.0);
	G.Tide = (float)Tide0;
	G.BCorner.SetNum((NX + 1) * (NY + 1));
	for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i) { G.BCorner[j * (NX + 1) + i] = (float)BedAt(i * Dx); }
	G.W.SetNum(NX * NY); G.HU.Init(0.f, NX * NY); G.HV.Init(0.f, NX * NY);
	TArray<double> Bm; Bm.SetNum(NX);
	for (int32 i = 0; i < NX; ++i)
	{
		const double Bc[4] = { BedAt(i * Dx), BedAt((i + 1) * Dx), BedAt(i * Dx), BedAt((i + 1) * Dx) };
		Bm[i] = 0.5 * (Bc[0] + Bc[1]);
		for (int32 j = 0; j < NY; ++j) { G.W[j * NX + i] = (float)(Bm[i] + FSandGridCpu::CellVolume(Bc, Tide0)); }
	}
	FSandGridGpu Grid; Grid.Init(G);
	double Hours = Clk.TidePeriod / 3600.0; FParse::Value(*Params, TEXT("tidehours="), Hours);
	FString Tag = TEXT("tide"); FParse::Value(*Params, TEXT("wavetag="), Tag);
	// 기하 부피 (단위 폭, 칸 이선형 표본 = CellVolume) — 수위 η 일 때 있어야 할 물
	auto VGeo = [&](double Eta) { double V = 0.0; for (int32 i = 0; i < NX; ++i) { const double Bc[4] = { BedAt(i * Dx), BedAt((i + 1) * Dx), BedAt(i * Dx), BedAt((i + 1) * Dx) }; V += FSandGridCpu::CellVolume(Bc, Eta) * Dx; } return V; };
	FString Csv = FString::Printf(TEXT("# M5 E1 tide test dx %.2f tanB %.3f a %.3f T %.0f s ground %d NX %d\nt,tide,eta_near,eta_bnd,x_wet,x_theory,vol,vol_geo,umax,i_umax,i_wet,h_umax\n"), Dx, TanB, Clk.TideAmp, Clk.TidePeriod, G.bGround ? 1 : 0, NX);
	TArray<float> W, HU, HV;
	float T = 0.f; double TEst = 0.0;
	double MaxEtaErr = 0.0, MaxVolErr = 0.0, MaxU = 0.0;
	TArray<double> Ts, Xw, Tides;
	const double T0w = FPlatformTime::Seconds();
	int32 Frames = 0;
	while (T < Hours * 3600.0)
	{
		// 프레임 1 s (서브스텝 ≤ 64) — 조석은 프레임 앞 시각으로 (게임 Tick 과 같은 방식). 60 프레임마다 동기 내려받기로 실제 시각 맞춤
		Clk.SimTime = TEst;
		Grid.SetTide((float)Clk.TideOffset());
		Grid.Advance(Frame, 64);
		TEst += Frame;
		if (++Frames % 60 != 0) { continue; }
		Grid.Download(W, HU, HV, &T);
		TEst = T;
		const double Tide = Clk.TideOffsetAt(T);
		// 젖은 끝: 땅 쪽에서 처음 h > 1 mm 칸 (j = 0). 물가 근처 수위 = 그 칸에서 4 칸 바다 쪽 (온전히 잠긴 칸의 w = 수위)
		int32 Iw = NX - 1; for (int32 i = 0; i < NX; ++i) { if (W[i] - Bm[i] > 1e-3) { Iw = i; break; } }
		const double EtaNear = W[FMath::Min(Iw + 4, NX - 1)], EtaBnd = W[NX - 1];
		const double XWet = Iw * Dx, XTh = (ZTop - Tide) / TanB;
		double Vol = 0.0, Um = 0.0; int32 IUm = -1;
		for (int32 i = 0; i < NX; ++i) { const double h = FMath::Max(0.0, (double)W[i] - Bm[i]); Vol += h * Dx; if (h > 0.01 && FMath::Abs((double)HU[i]) / h > Um) { Um = FMath::Abs((double)HU[i]) / h; IUm = i; } }
		const double Vg = VGeo(Tide);
		Csv += FString::Printf(TEXT("%.1f,%.5f,%.5f,%.5f,%.3f,%.3f,%.4f,%.4f,%.5f,%d,%d,%.4f\n"), T, Tide, EtaNear, EtaBnd, XWet, XTh, Vol, Vg, Um, IUm, Iw, IUm >= 0 ? W[IUm] - Bm[IUm] : 0.0);
		MaxEtaErr = FMath::Max(MaxEtaErr, FMath::Abs(EtaNear - Tide)); MaxVolErr = FMath::Max(MaxVolErr, FMath::Abs(Vol - Vg)); MaxU = FMath::Max(MaxU, Um);
		Ts.Add(T); Xw.Add(XWet); Tides.Add(Tide);
	}
	// 물가 수평 속도: 1 h 창 선형 회귀 (dx 양자화 평균) — 최대 · 밀물 반주기 평균 (조석 최저 → 최고 사이 이동 / 시간)
	double VMax = 0.0;
	for (int32 a = 0; a + 60 < Ts.Num(); ++a)
	{
		double Sx = 0, Sy = 0, Sxx = 0, Sxy = 0; const int32 M = 61;
		for (int32 k = a; k < a + M; ++k) { Sx += Ts[k]; Sy += Xw[k]; Sxx += Ts[k] * Ts[k]; Sxy += Ts[k] * Xw[k]; }
		const double Sl = (M * Sxy - Sx * Sy) / (M * Sxx - Sx * Sx);
		VMax = FMath::Max(VMax, FMath::Abs(Sl) * 3600.0);
	}
	int32 KLo = 0, KHi = 0; for (int32 k = 0; k < Tides.Num(); ++k) { if (Tides[k] < Tides[KLo]) { KLo = k; } if (Tides[k] > Tides[KHi]) { KHi = k; } }
	const double Om = UE_TWO_PI / Clk.TidePeriod, VthMax = Clk.TideAmp * Om / TanB * 3600.0;
	const double VMean = Ts.Num() ? FMath::Abs(Xw[KHi] - Xw[KLo]) / FMath::Max(1.0, FMath::Abs(Ts[KHi] - Ts[KLo])) * 3600.0 : 0.0;
	const double VthMean = 2.0 * Clk.TideAmp / (Clk.TidePeriod / 2.0) / TanB * 3600.0;
	const FString Path = FPaths::ProjectSavedDir() / TEXT("MeshRuns") / FString::Printf(TEXT("tide_%s.csv"), *Tag);
	FFileHelper::SaveStringToFile(Csv, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogSandWaves, Display, TEXT("조석 시험 (%.2f h · dx %.2f · tanβ %.3f · a %.2f · 지하수 %s · 벽시계 %.0f s): 물가 수위 오차 최대 %.4f m · 부피 오차 최대 %.4f m²/m (조차 부피 %.2f) · 최대 |u| %.4f m/s"),
		Hours, Dx, TanB, Clk.TideAmp, G.bGround ? TEXT("켬") : TEXT("끔"), FPlatformTime::Seconds() - T0w, MaxEtaErr, MaxVolErr, VGeo(Clk.TideAmp) - VGeo(-Clk.TideAmp), MaxU);
	UE_LOG(LogSandWaves, Display, TEXT("  물가 속도: 최대 %.2f m/h (이론 %.2f, 1 h 창 회귀) · 최저→최고 평균 %.2f m/h (이론 %.2f, 반주기 전부 볼 때만) → %s"), VMax, VthMax, VMean, VthMean, *Path);
	return 0;
}

int32 RunWaveMeasure(const FString& Params)
{
	if (FParse::Param(*Params, TEXT("tidetest"))) { return RunTideTest(Params); }
	if (FParse::Param(*Params, TEXT("dambreak"))) { return RunDamBreak(Params); }
	FWaveScene Sc;
	BuildWaveScene(*Params, Sc);
	UE_LOG(LogSandWaves, Display, TEXT("%s"), *Sc.Info);
	FSandGridGpu Outer, Grid;
	if (Sc.bNest) { Outer.Init(Sc.GO); Sc.G.NestOuter = &Outer; }
	Grid.Init(Sc.G);
	float Secs = 1500.f; FParse::Value(*Params, TEXT("wavesecs="), Secs);
	TArray<float> Bed0;
	if (Sc.G.bMorph) { Grid.DownloadBed(Bed0); }
	FString Tag = TEXT("run"); FParse::Value(*Params, TEXT("wavetag="), Tag);
	const FString Path = FPaths::ProjectSavedDir() / TEXT("MeshRuns") / FString::Printf(TEXT("waves_%s.csv"), *Tag);
	const int32 NX = Sc.NX, NY = Sc.NY;
	const int32 Rows[4] = { NY / 8, 3 * NY / 8, 5 * NY / 8, 7 * NY / 8 };
	const int32 Jb = NY / 2, Ib = NX - 2;
	FString Csv = FString::Printf(TEXT("# %s\n# beta %.4f deepH0 %.3f Tp %.2f boundary_h0 %.3f\n"), *Sc.Info, Sc.Slope, Sc.DeepH0, Sc.Tp, Sc.H0);
	// -nest: 바깥 격자 경계 근처 (NXo − 12) · 안쪽 경계 위치 수면, 성분 표 (분석에서 묶인 IG 이론값)
	const int32 NXo = Sc.GO.NX, Jo = Sc.bNest ? FMath::Clamp(FMath::FloorToInt((Jb + 0.5f) * Sc.Dy / Sc.GO.Dy), 0, Sc.GO.NY - 1) : 0;
	const int32 Io = Sc.bNest ? FMath::Clamp(FMath::FloorToInt(NX * Sc.Dx / Sc.GO.Dx - 0.5f), 0, NXo - 2) : 0, IoB = FMath::Max(0, NXo - 12);
	const float FoX = Sc.bNest ? NX * Sc.Dx / Sc.GO.Dx - 0.5f - Io : 0.f;
	if (Sc.bNest)
	{
		Csv += FString::Printf(TEXT("# nest y %.3f x_b %.2f h_b %.3f x_ob %.2f\n"), (Jo + 0.5f) * Sc.GO.Dy, (IoB + 0.5f) * Sc.GO.Dx, Sc.GO.BoundaryDepth, NXo * Sc.GO.Dx);
		for (const FVector4f& Wv : Sc.GO.Waves) { Csv += FString::Printf(TEXT("# wave %.6f %.6f %.6f %.6f\n"), Wv.X, Wv.Y, Wv.Z, Wv.W); }
	}
	Csv += Sc.bNest ? TEXT("t,R0,R1,R2,R3,eta_b,u_b,A2,Rlo,Rhi,eta_nest,eta_ob\n") : TEXT("t,R0,R1,R2,R3,eta_b,u_b,A2,Rlo,Rhi\n");
	TArray<double> ProfV, ProfVn, ProfVo, ProfVon; ProfV.Init(0.0, NX); ProfVn.Init(0.0, NX); ProfVo.Init(0.0, NX); ProfVon.Init(0.0, NX);   // 해안 방향 평균 흐름 V(x) · 와도² (D-M7-54 수렴 시험)
	TArray<double> ProfVoC[2], ProfVoCn[2]; const int32 CgK[2] = { FMath::Max(1, FMath::RoundToInt(0.5f / Sc.Dy)), FMath::Max(1, FMath::RoundToInt(1.f / Sc.Dy)) }; for (int32 c = 0; c < 2; ++c) { ProfVoC[c].Init(0.0, NX); ProfVoCn[c].Init(0.0, NX); }   // 굵게 평균한 장의 와도 — 0.5 m · 1 m 줄 묶음 (m3-log #99 공정 비교, #102 에서 미터 기준으로)
	TArray<float> RyAll; int32 RyN = 0;   // 줄마다 처오름 (시간 × NY) — 줄별 R2% · 해안 방향 변동
	TArray<double> ProfW, ProfW2, ProfN, ProfG; ProfW.Init(0.0, NX); ProfW2.Init(0.0, NX); ProfN.Init(0.0, NX); ProfG.Init(0.0, NX); double ProfT = 0.0, ProfGn = 0.0;
	TArray<FVector2f> Gw;
	TArray<float> NuO; TArray<double> NuFrac, NuMean; double NuN = 0.0; TArray<float> RowNuO;
	TArray<float> EnS;
	TArray<float> RowTs, RowTsO, WoPrev, HUoPrev, HVoPrev; bool bNanSaved = false;   // _row.bin: 0.1 s 마다 [x = 4i·Dx (i 0..), 가운데 줄 j = NY/2] 수위
	TArray<float> W, HU, HV, Wo, HUo, HVo;
	// T1 맨 위 침식 진단 (-probe): 가운데 줄 swash 칸 (처음 바닥 −0.3 ~ +1.05 m) 의 0.1 s 시계열 [t, (W, HU, S=hC, B) × 칸] → _probe.bin · _probe.txt (칸 범위)
	const bool bProbe = FParse::Param(*Params, TEXT("probe")) && Sc.G.bSus;
	int32 PI0 = NX, PI1 = -1; TArray<float> ProbeTs, SusBuf;
	if (bProbe) { for (int32 i = 0; i < NX; ++i) { const float b = Sc.BCellV[Jb * NX + i]; if (b <= 1.05f && b >= -0.3f) { PI0 = FMath::Min(PI0, i); PI1 = FMath::Max(PI1, i); } } }
	// 물가 판정 수심 (기본 2cm) — 침투가 없어 되돌림 뒤 얇은 막이 남는다 (m3-log #7). Stockdon 은 비디오로 본 물가
	float RunH = 0.02f; FParse::Value(*Params, TEXT("runh="), RunH);
	float T = 0.f, NextRec = 0.f, FricX = Sc.G.FricX;
	double SubSumI = 0.0;
	FSwashZone Zone;
	const double T0 = FPlatformTime::Seconds();
	if (FParse::Param(*Params, TEXT("puretime")))
	{
		// 순수 계산 시간 (최적화 기준): 진단 · 상태 다운로드 없이 프레임 (1/60 s) 만
		const int32 Nf = FMath::RoundToInt(Secs * 60.f);
		double GpuO = 0, GpuI = 0, SubO = 0, SubI = 0;
		const bool bPtSync = FParse::Param(*Params, TEXT("ptsync"));
		for (int32 f = 0; f < Nf; ++f)
		{
			if (Sc.bNest) { Outer.Advance(1.f / 60.f, 64); GpuO += Outer.LastGpuMs(); SubO += Outer.GetLastSubsteps(); }
			Grid.Advance(1.f / 60.f, 64); GpuI += Grid.LastGpuMs(); SubI += Grid.GetLastSubsteps();
			FlushRenderingCommands();   // 게임 프레임처럼 렌더 스레드와 한 프레임씩 맞춤 (GPU 는 기다리지 않음 — 서브스텝 수는 비동기 readback, m3-plan p1)
			if (bPtSync) { float Tt; Grid.DownloadTime(&Tt); }   // -ptsync: 측정 루프처럼 매 프레임 GPU 를 기다림 (measure-time 진단)
		}
		Grid.DownloadTime(&T);   // 끝에 한 번 동기 (GPU 가 다 끝날 때까지)
		const double Wall = FPlatformTime::Seconds() - T0;
		UE_LOG(LogSandWaves, Display, TEXT("순수 계산: 시뮬 %.1f s · 벽시계 %.1f s · 실시간 배수 %.2f · 프레임당 벽시계 %.2f ms · GPU 안쪽 %.2f ms (서브스텝 %.1f) · 바깥 %.2f ms (서브스텝 %.1f)"),
			T, Wall, T / Wall, 1000.0 * Wall / Nf, GpuI / Nf, SubI / Nf, GpuO / Nf, SubO / Nf);
		return 0;
	}
	// 측정 시간 내역 (tools_runtime.md): [0] 120 s 전 · [1] 뒤 — 제출 (Advance) · 동기 내려받기 · 기록 (CPU 진단 · 추가 내려받기)
	double TmAdv[2] = { 0, 0 }, TmDl[2] = { 0, 0 }, TmRec[2] = { 0, 0 }; int32 TmN[2] = { 0, 0 }, TmRecN[2] = { 0, 0 };
	double TmRec0 = 0; int32 TmPh = 0; bool bTmRec = false;
	const bool bDlAll = FParse::Param(*Params, TEXT("dlall"));
	const bool bNoOvl = FParse::Param(*Params, TEXT("noovl"));   // 기록 CPU 를 다음 프레임 GPU 와 겹치지 않음 (예전 순서)
	bool bPreAdv = false;
	FEnvClock MClk; MClk.ParseCmd(*Params);   // M5 E1 조석 (-tide)
	auto TmEndRec = [&]() { if (bTmRec) { TmRec[TmPh] += FPlatformTime::Seconds() - TmRec0; ++TmRecN[TmPh]; bTmRec = false; } };
	while (T < Secs)
	{
		TmEndRec();
		const double Tm0 = FPlatformTime::Seconds();
		auto AdvanceFrame = [&]()
		{
			if (MClk.bTide) { const float Td = (float)MClk.TideOffset(); if (Sc.bNest) { Outer.SetTide(Td); } Grid.SetTide(Td); }   // M5 E1 — 게임 Tick 과 같은 순서 (프레임 앞 시각)
			MClk.Advance(1.f / 60.f);
			if (Sc.bNest) { Outer.Advance(1.f / 60.f, 64); }
			Grid.Advance(1.f / 60.f, 64); SubSumI += Grid.GetLastSubsteps();   // 서브스텝 합 (readback 1–3 프레임 늦음 — 평균엔 충분, perf-01)
		};
		if (!bPreAdv) { AdvanceFrame(); }   // 지난 기록 프레임에서 이미 넘겼으면 건너뜀
		bPreAdv = false;
		const double Tm1 = FPlatformTime::Seconds();
		// 기록 안 하는 프레임은 시간 · 최대 파속 (4 float) 만 동기로 — 다음 서브스텝 수가 전체 내려받기와 같아 결과 바이트 동일 (measure-time 4 절).
		// -dlall: 예전처럼 매 프레임 격자 전체
		if (bDlAll) { Grid.Download(W, HU, HV, &T); } else { Grid.DownloadTime(&T); }
		const bool bRecNow = T + 1e-4f >= NextRec;
		if (bRecNow && !bDlAll) { Grid.Download(W, HU, HV, &T); }
		TmPh = T > 120.f ? 1 : 0; TmAdv[TmPh] += Tm1 - Tm0; TmDl[TmPh] += FPlatformTime::Seconds() - Tm1; ++TmN[TmPh];
		if (!bRecNow) { continue; }
		TmRec0 = FPlatformTime::Seconds(); bTmRec = true;
		NextRec += 0.1f;
		// 기록에 필요한 GPU 읽기 · 쓰기를 모두 먼저 끝내고 다음 프레임을 GPU 에 넘긴다 → 아래 CPU 기록이 GPU 계산과 겹침.
		// 다음 Advance 직전 상태 (최대 파속 · 링 readback · 바닥 · 마찰 경계) 가 예전 순서와 같아 결과 바이트 동일 (measure-time 7 절)
		if (Sc.G.bMorph && FMath::FloorToInt(T) != FMath::FloorToInt(T - 0.1f))
		{
			// T4a: 바닥이 움직이면 물가 판정 · 처오름도 지금 바닥으로 (1 s 마다 내려받기)
			TArray<float> Bc; Grid.DownloadBed(Bc);
			for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i) { const int32 c = j * (NX + 1) + i; Sc.BCellV[j * NX + i] = 0.25f * (Bc[c] + Bc[c + 1] + Bc[c + NX + 1] + Bc[c + NX + 2]); }
		}
		if (T > 120.f && T - 0.1f <= 120.f) { Grid.ResetBreakDiag(); if (Sc.bNest) { Outer.ResetBreakDiag(); } }   // 판정량 진단은 시작 충격 뒤부터
		if (T > 120.f && bProbe && PI1 >= PI0) { Grid.DownloadSus(SusBuf); }
		const bool bGwNow = T > 120.f && Sc.G.bGround && FMath::FloorToInt(T) != FMath::FloorToInt(T - 0.1f);
		if (bGwNow) { Grid.DownloadGround(Gw); }
		if (Sc.bNest) { Outer.Download(Wo, HUo, HVo); }
		const bool bNuNow = Sc.bNest && T > 120.f && Sc.GO.BreakMode >= 2;
		if (bNuNow) { Outer.DownloadNu(NuO); }
		if (Sc.G.FricX > 0.f) { FricX = Zone.Update(W, Sc.BCellV, NX, NY, Sc.Dx, T); Grid.SetFricX(FricX); }
		if (!bNoOvl && T < Secs) { AdvanceFrame(); bPreAdv = true; }
		if (T > 120.f)
		{
			// 가운데 줄 수위 시계열 (4 칸마다, float32) — 단면 SS · IG 분리 스펙트럼 (D-M3-16). 마른 칸은 바닥값
			for (int32 i = 0; i < NX; i += 4) { RowTs.Add(W[Jb * NX + i]); }
			if (bProbe && PI1 >= PI0)
			{
				ProbeTs.Add(T);
				for (int32 i = PI0; i <= PI1; ++i) { const int32 k = Jb * NX + i; ProbeTs.Add(W[k]); ProbeTs.Add(HU[k]); ProbeTs.Add(SusBuf[k]); ProbeTs.Add(Sc.BCellV[k]); }
			}
		}
		// 바다 쪽에서 땅 쪽으로: 처음 3 칸 연속 마른 곳 바로 앞의 젖은 칸 수면 (뒤에 남은 웅덩이는 무시)
		auto Runup = [&](int32 j, float H)
		{
			int32 Last = NX - 1, Dry = 0;
			for (int32 i = NX - 1; i >= 0; --i)
			{
				const int32 k = j * NX + i;
				if (W[k] - Sc.BCellV[k] > H) { Last = i; Dry = 0; } else if (++Dry >= 3) { break; }
			}
			return W[j * NX + Last];
		};
		float R[4], RLo = 0.f, RHi = 0.f;
		for (int32 r = 0; r < 4; ++r) { R[r] = Runup(Rows[r], RunH); RLo += 0.25f * Runup(Rows[r], 0.005f); RHi += 0.25f * Runup(Rows[r], 0.05f); }   // 문턱 민감도 (papers D-M3-11)
		if (T > 120.f)
		{
			// 평균 수위 단면 (y 평균, 젖은 시간만) — 쇄파대 setup 기울기 (D-M3-11)
			for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i) { const int32 k = j * NX + i; if (W[k] - Sc.BCellV[k] > 0.001f) { ProfW[i] += W[k]; ProfW2[i] += (double)W[k] * W[k]; ProfN[i] += 1.0; } }
			ProfT += NY;
			{
				auto Vel = [&](int32 i, int32 j, float& u, float& v) { const int32 k = ((j % NY + NY) % NY) * NX + i; const float h = W[k] - Sc.BCellV[k]; if (h < 0.05f) { return false; } u = HU[k] / h; v = HV[k] / h; return true; };
				for (int32 j = 0; j < NY; ++j) for (int32 i = 1; i < NX - 1; ++i)
				{
					float u0, v0, ue, ve, uw, vw, un, vn, us, vs;
					if (!Vel(i, j, u0, v0)) { continue; }
					ProfV[i] += v0; ProfVn[i] += 1.0;
					if (Vel(i + 1, j, ue, ve) && Vel(i - 1, j, uw, vw) && Vel(i, j + 1, un, vn) && Vel(i, j - 1, us, vs))
					{
						const double Om = (ve - vw) / (2.0 * Sc.Dx) - (un - us) / (2.0 * Sc.Dy);
						ProfVo[i] += Om * Om; ProfVon[i] += 1.0;
					}
				}
				for (int32 c = 0; c < 2; ++c)
				{
					// K 줄씩 h · hu · hv 를 평균 (굵은 격자의 칸 평균과 같은 뜻) → 그 장에서 같은 중앙 차분. 남는 줄 (NY mod K) 은 버림
					const int32 K = CgK[c], Nb = NY / K; if (Nb < 3) { continue; }
					TArray<float> Hb, Ub, Vb; Hb.Init(0.f, Nb * NX); Ub.Init(0.f, Nb * NX); Vb.Init(0.f, Nb * NX);
					for (int32 b = 0; b < Nb; ++b) for (int32 jj = 0; jj < K; ++jj) for (int32 i = 0; i < NX; ++i) { const int32 k = (b * K + jj) * NX + i; const float h = FMath::Max(0.f, W[k] - Sc.BCellV[k]); Hb[b * NX + i] += h / K; Ub[b * NX + i] += HU[k] / K; Vb[b * NX + i] += HV[k] / K; }
					auto VelC = [&](int32 i, int32 b, float& u, float& v) { const int32 k = ((b % Nb + Nb) % Nb) * NX + i; if (Hb[k] < 0.05f) { return false; } u = Ub[k] / Hb[k]; v = Vb[k] / Hb[k]; return true; };
					for (int32 b = 0; b < Nb; ++b) for (int32 i = 1; i < NX - 1; ++i)
					{
						float u0, v0, ue, ve, uw, vw, un, vn, us, vs;
						if (VelC(i, b, u0, v0) && VelC(i + 1, b, ue, ve) && VelC(i - 1, b, uw, vw) && VelC(i, b + 1, un, vn) && VelC(i, b - 1, us, vs))
						{
							const double Om = (ve - vw) / (2.0 * Sc.Dx) - (un - us) / (2.0 * K * Sc.Dy);
							ProfVoC[c][i] += Om * Om; ProfVoCn[c][i] += 1.0;
						}
					}
				}
				for (int32 j = 0; j < NY; ++j) { RyAll.Add(Runup(j, RunH)); }
				++RyN;
			}
			if (bGwNow)
			{
				// 지하수면 단면 (1 초마다, y 평균) — c6 (내려받기는 위에서)
				for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i) { ProfG[i] += Gw[j * NX + i].X; }
				ProfGn += NY;
			}
		}
		const int32 kb = Jb * NX + Ib;
		const float Hb = FMath::Max(1e-4f, W[kb] - Sc.BCellV[kb]);
		double Re = 0, Im = 0;
		for (const FVector4f& Wv : (Sc.bNest ? Sc.GO.Waves : Sc.G.Waves)) { const double Ph = Wv.Z + Wv.W * (Jb + 0.5) * Sc.Dy - Wv.Y * T; Re += Wv.X * FMath::Cos(Ph); Im += Wv.X * FMath::Sin(Ph); }
		Csv += FString::Printf(TEXT("%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f"), T, R[0], R[1], R[2], R[3], W[kb], HU[kb] / Hb, Re * Re + Im * Im);
		Csv += FString::Printf(TEXT(",%.4f,%.4f"), RLo, RHi);
		if (Sc.bNest)
		{
			{
				// 진단 (m3-log #21): 바깥 격자에 NaN 이 처음 나오면 직전 상태 (WoPrev) 와 지금을 _nan.bin 으로 저장
				bool bBad = false; for (const float v : Wo) { if (!FMath::IsFinite(v)) { bBad = true; break; } }
				if (bBad && WoPrev.Num() == Wo.Num() && !bNanSaved)
				{
					TArray<float> Dump; Dump.Append(WoPrev); Dump.Append(HUoPrev); Dump.Append(HVoPrev); Dump.Append(Wo);
					FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Dump.GetData(), Dump.Num() * sizeof(float)), *Path.Replace(TEXT(".csv"), TEXT("_nan.bin")));
					UE_LOG(LogSandWaves, Warning, TEXT("바깥 격자 NaN t %.2f s — _nan.bin 저장 (NXo %d NYo %d)"), T, NXo, Sc.GO.NY);
					bNanSaved = true;
				}
				if (!bBad) { WoPrev = Wo; HUoPrev = HUo; HVoPrev = HVo; }
			}
			const float En = FMath::Lerp(Wo[Jo * NXo + Io], Wo[Jo * NXo + Io + 1], FoX);
			Csv += FString::Printf(TEXT(",%.4f,%.4f"), En, Wo[Jo * NXo + IoB]);
			if (T > 120.f) { EnS.Add(En); }   // 안쪽 경계에 실제로 들어오는 바깥 수위 (m3-log #25)
			if (T > 120.f) { for (int32 i = 0; i < NXo; ++i) { RowTsO.Add(Wo[Jo * NXo + i]); } }   // 모든 칸 (m3-log #27: 앞면 폭)
			if (bNuNow)
			{
				// 바깥 격자 쇄파 진단 (D-M3-20): x 별 ν > 0 비율 · 평균 ν (모든 j) — 내려받기는 위에서
				if (NuFrac.Num() != NXo) { NuFrac.Init(0.0, NXo); NuMean.Init(0.0, NXo); }
				for (int32 j = 0; j < Sc.GO.NY; ++j) for (int32 i = 0; i < NXo; ++i) { const float v = NuO[j * NXo + i]; if (v > 0.f) { NuFrac[i] += 1.0; } NuMean[i] += v; }
				NuN += Sc.GO.NY;
				for (int32 i = 0; i < NXo; ++i) { RowNuO.Add(NuO[Jo * NXo + i]); }   // _nurowo.bin: _rowo 와 같은 칸 ν (m3-log #24 고조파 · 점성 영역 진단)
			}   // _rowo.bin: 바깥 격자 줄 (2 칸마다, D-M3-18 진단)
		}
		Csv += TEXT("\n");
		if (FMath::FloorToInt(T / 100.f) != FMath::FloorToInt((T - 0.1f) / 100.f)) { UE_LOG(LogSandWaves, Display, TEXT("T3b %.0fs / %.0fs (벽시계 %.0fs)"), T, Secs, FPlatformTime::Seconds() - T0); }
	}
	TmEndRec();
	for (int32 p = 0; p < 2; ++p)
	{
		if (TmN[p] == 0) { continue; }
		UE_LOG(LogSandWaves, Display, TEXT("측정 내역 %s: 프레임 %d · 제출 %.1f s (%.2f ms/프레임) · 동기 내려받기 %.1f s (%.2f ms/프레임) · 기록 %.1f s (%.2f ms/기록, %d 번)"), p ? TEXT("120 s 뒤") : TEXT("120 s 전"),
			TmN[p], TmAdv[p], 1000.0 * TmAdv[p] / TmN[p], TmDl[p], 1000.0 * TmDl[p] / TmN[p], TmRec[p], TmRecN[p] ? 1000.0 * TmRec[p] / TmRecN[p] : 0.0, TmRecN[p]);
	}
	const double TmSave0 = FPlatformTime::Seconds();
	FFileHelper::SaveStringToFile(Csv, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)RowTs.GetData(), RowTs.Num() * sizeof(float)), *Path.Replace(TEXT(".csv"), TEXT("_row.bin")));
	if (ProbeTs.Num() > 0)
	{
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)ProbeTs.GetData(), ProbeTs.Num() * sizeof(float)), *Path.Replace(TEXT(".csv"), TEXT("_probe.bin")));
		FFileHelper::SaveStringToFile(FString::Printf(TEXT("i0 %d\ni1 %d\ndx %.4f\nj %d\n"), PI0, PI1, Sc.Dx, Jb), *Path.Replace(TEXT(".csv"), TEXT("_probe.txt")));
	}
	{
		// 쇄파 판정량 진단 (m3-log #23): x 별 — 줄 평균 · 줄 최대 의 칸별 최대 |∇η| 와 최대 η_t/√(gH). 바깥 · 안쪽
		auto DumpDiag = [&](FSandGridGpu& Gd, const FSandGridGpuInit& Pi, const TCHAR* Suffix)
		{
			TArray<FVector2f> Dg; Gd.DownloadBreakDiag(Dg);
			FString Df = TEXT("x,on_mean,on_max,etat_mean,etat_max,bed\n");   // on: ν > 0 누적 시간 (s, 120 s 뒤) · bed: 가운데 줄 바닥 (m3-log #27)
			for (int32 i = 0; i < Pi.NX; ++i)
			{
				double Sm = 0, Sx = 0, Em = 0, Ex = 0;
				for (int32 j = 0; j < Pi.NY; ++j) { const FVector2f v = Dg[j * Pi.NX + i]; Sm += v.X; Em += v.Y; Sx = FMath::Max(Sx, (double)v.X); Ex = FMath::Max(Ex, (double)v.Y); }
				const int32 Jm = Pi.NY / 2, W1 = Pi.NX + 1;
				const float Bd = 0.25f * (Pi.BCorner[Jm * W1 + i] + Pi.BCorner[Jm * W1 + i + 1] + Pi.BCorner[(Jm + 1) * W1 + i] + Pi.BCorner[(Jm + 1) * W1 + i + 1]);
				Df += FString::Printf(TEXT("%.3f,%.4f,%.4f,%.4f,%.4f,%.4f\n"), (i + 0.5f) * Pi.Dx, Sm / Pi.NY, Sx, Em / Pi.NY, Ex, Bd);
			}
			FFileHelper::SaveStringToFile(Df, *Path.Replace(TEXT(".csv"), Suffix), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		};
		DumpDiag(Grid, Sc.G, TEXT("_diag.csv"));
		if (Sc.bNest) { DumpDiag(Outer, Sc.GO, TEXT("_diago.csv")); }
	}
	if (NuN > 0.0)
	{
		FString Nf = TEXT("x,nu_frac,nu_mean\n");
		for (int32 i = 0; i < NuFrac.Num(); ++i) { Nf += FString::Printf(TEXT("%.3f,%.5f,%.5f\n"), (i + 0.5f) * Sc.GO.Dx, NuFrac[i] / NuN, NuMean[i] / NuN); }
		FFileHelper::SaveStringToFile(Nf, *Path.Replace(TEXT(".csv"), TEXT("_nuo.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	if (RowNuO.Num() > 0) { FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)RowNuO.GetData(), RowNuO.Num() * sizeof(float)), *Path.Replace(TEXT(".csv"), TEXT("_nurowo.bin"))); }
	if (RowTsO.Num() > 0) { FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)RowTsO.GetData(), RowTsO.Num() * sizeof(float)), *Path.Replace(TEXT(".csv"), TEXT("_rowo.bin"))); }
	{
		{
			// 해안 방향 지표 (D-M7-54): V(x) · 와도 rms · 줄별 처오름 R2% / 평균
			FString Vf = TEXT("x,v_mean,vort_rms,vort_c050,vort_c100\n");   // c050 · c100: y 0.5 m · 1 m 로 평균한 장의 와도 rms (m3-log #99 · #102)
			auto Rms = [](const TArray<double>& S, const TArray<double>& N, int32 i) { return N[i] > 0 ? FMath::Sqrt(S[i] / N[i]) : 0.0; };
			for (int32 i = 0; i < NX; ++i) { Vf += FString::Printf(TEXT("%.3f,%.5f,%.5f,%.5f,%.5f\n"), (i + 0.5f) * Sc.Dx, ProfVn[i] > 0 ? ProfV[i] / ProfVn[i] : 0.0, Rms(ProfVo, ProfVon, i), Rms(ProfVoC[0], ProfVoCn[0], i), Rms(ProfVoC[1], ProfVoCn[1], i)); }
			FFileHelper::SaveStringToFile(Vf, *Path.Replace(TEXT(".csv"), TEXT("_vort.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			FString Rf = TEXT("y,R2,Rmean\n");
			for (int32 j = 0; j < NY && RyN > 0; ++j)
			{
				TArray<float> Rs; Rs.SetNum(RyN); double Sm = 0; for (int32 s = 0; s < RyN; ++s) { Rs[s] = RyAll[s * NY + j]; Sm += Rs[s]; }
				Rs.Sort(); Rf += FString::Printf(TEXT("%.3f,%.4f,%.4f\n"), (j + 0.5f) * Sc.Dy, Rs[FMath::Clamp(FMath::FloorToInt(0.98 * RyN), 0, RyN - 1)], Sm / RyN);
			}
			FFileHelper::SaveStringToFile(Rf, *Path.Replace(TEXT(".csv"), TEXT("_ry.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		FString Pf = TEXT("x,B,eta_mean,wet_frac,gw_mean,eta_std\n");   // eta_std: 젖은 시간 수위 표준편차 — H_rms ≈ 2√2·σ (D-M3-16)
		for (int32 i = 0; i < NX; ++i) { Pf += FString::Printf(TEXT("%.3f,%.4f,%.4f,%.4f,%.4f,%.4f\n"), (i + 0.5f) * Sc.Dx, Sc.BCellV[Jb * NX + i], ProfN[i] > 0 ? ProfW[i] / ProfN[i] : 0.0, ProfT > 0 ? ProfN[i] / ProfT : 0.0, ProfGn > 0 ? ProfG[i] / ProfGn : 0.0,
			ProfN[i] > 1 ? FMath::Sqrt(FMath::Max(0.0, ProfW2[i] / ProfN[i] - FMath::Square(ProfW[i] / ProfN[i]))) : 0.0); }
		FFileHelper::SaveStringToFile(Pf, *Path.Replace(TEXT(".csv"), TEXT("_prof.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	if (EnS.Num() > 64)
	{
		// 안쪽 경계 실측 Hm0 (m3-log #25): 전체 · 입사파 대역 (> 0.05 Hz) — 로그의 "경계 Hs" 는 nesting 때 안 쓰는 포화 가정값
		const int32 Nn = EnS.Num(); double Mn = 0; for (const float v : EnS) { Mn += v; } Mn /= Nn;
		double Vt = 0; for (const float v : EnS) { Vt += FMath::Square(v - Mn); } Vt /= Nn;
		const int32 Wn = FMath::RoundToInt(20.0 / 0.1);   // 20 s 이동 평균 = IG (< 0.05 Hz) 근사
		TArray<double> Cs; Cs.SetNumZeroed(Nn + 1); for (int32 k = 0; k < Nn; ++k) { Cs[k + 1] = Cs[k] + EnS[k]; }
		double Vs = 0; int32 Ns = 0;
		for (int32 k = Wn / 2; k < Nn - Wn / 2; ++k) { const double Lo = (Cs[k + Wn / 2] - Cs[k - Wn / 2]) / Wn; Vs += FMath::Square(EnS[k] - Lo); ++Ns; }
		UE_LOG(LogSandWaves, Display, TEXT("안쪽 경계 실측 (수심 %.2f m): Hm0 전체 %.3f m · 입사파 (> 0.05 Hz) %.3f m · Hs/h %.2f"), Sc.H0, 4.0 * FMath::Sqrt(Vt), 4.0 * FMath::Sqrt(Vs / FMath::Max(Ns, 1)), 4.0 * FMath::Sqrt(Vs / FMath::Max(Ns, 1)) / Sc.H0);
	}
	if (Sc.G.bMorph)
	{
		// T4a: 모래 질량 (주기 y 라 꼭짓점 줄 NY 는 줄 0 과 같음 — 뺀다) · 단면 평균 Δb
		TArray<float> Bed1; Grid.DownloadBed(Bed1);
		double S0 = 0, S1 = 0, Abs = 0;
		FString Bf = TEXT("x,b0,b1,db_mean,db_min,db_max\n");
		for (int32 i = 0; i <= NX; ++i)
		{
			double M0 = 0, M1 = 0, Mn = 1e9, Mx = -1e9;
			for (int32 j = 0; j < NY; ++j)
			{
				const int32 c = j * (NX + 1) + i; const double d = Bed1[c] - Bed0[c];
				S0 += Bed0[c]; S1 += Bed1[c]; Abs += FMath::Abs(d); M0 += Bed0[c]; M1 += Bed1[c]; Mn = FMath::Min(Mn, d); Mx = FMath::Max(Mx, d);
			}
			Bf += FString::Printf(TEXT("%.3f,%.5f,%.5f,%.6f,%.6f,%.6f\n"), i * Sc.Dx, M0 / NY, M1 / NY, (M1 - M0) / NY, Mn, Mx);
		}
		FFileHelper::SaveStringToFile(Bf, *Path.Replace(TEXT(".csv"), TEXT("_bed.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		if (Sc.G.bSedDiag)
		{
			// perf-01: SedCellCS 칸별 횟수 — x 열마다 (처음 바닥, Δb ≠ 0 호출 합, BSort 재정렬 합) · 로그 요약
			TArray<FUintVector2> Sc2; Grid.DownloadSortCnt(Sc2);
			double CallAll = 0, SortAll = 0; int32 CellsSorted = 0;
			FString Sf = TEXT("x,b0,calls,sorts\n");
			for (int32 i = 0; i < NX; ++i)
			{
				double Ca = 0, So = 0, B0m = 0;
				for (int32 j = 0; j < NY; ++j)
				{
					const FUintVector2 V = Sc2[j * NX + i]; Ca += V.X; So += V.Y; if (V.Y > 0) { ++CellsSorted; }
					const int32 c = j * (NX + 1) + i; B0m += 0.25 * (Bed0[c] + Bed0[c + 1] + Bed0[c + NX + 1] + Bed0[c + NX + 2]);
				}
				CallAll += Ca; SortAll += So;
				Sf += FString::Printf(TEXT("%.3f,%.5f,%.0f,%.0f\n"), (i + 0.5f) * Sc.Dx, B0m / NY, Ca, So);
			}
			FFileHelper::SaveStringToFile(Sf, *Path.Replace(TEXT(".csv"), TEXT("_sortcnt.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			const double Sub = FMath::Max(SubSumI, 1.0);
			UE_LOG(LogSandWaves, Display, TEXT("perf-01 SedCell: 서브스텝 합 %.0f · 서브스텝당 Δb≠0 칸 %.0f · 재정렬 칸 %.0f (칸 %d 중) · 한 번이라도 재정렬한 칸 %d"), Sub, CallAll / Sub, SortAll / Sub, NX * NY, CellsSorted);
		}
		if (Sc.G.bSedDiag)
		{
			// 수송 분해 (m3-log #46): y 평균 시간 적분 — x+ = 바다쪽. 소류 · 부유 m² (= ∫q dt), k_b 시간 평균 (흐름 방향별), 젖은 시간 s
			TArray<FVector4f> D0, D1, D2, D3, D4, D5, D6, D7; Grid.DownloadSedDiag(D0, D1, &D2, &D3, &D4, &D5, &D6, &D7);
			FString Df = TEXT("x,b0,bed_off,bed_on,sus_off,sus_on,kb_on,kb_off,t_on,t_off,umax_on,umax_off,h_on,h_off,inf_m,exf_m,gw_depth,t_on1,t_off1,t_on2,t_off2\n");
			for (int32 i = 0; i < NX; ++i)
			{
				double A[8] = { 0 };
				for (int32 j = 0; j < NY; ++j) { const FVector4f& a = D0[j * NX + i]; const FVector4f& b = D1[j * NX + i]; A[0] += a.X; A[1] += a.Y; A[2] += a.Z; A[3] += a.W; A[4] += b.X; A[5] += b.Y; A[6] += b.Z; A[7] += b.W; }
				double Un = 0, Uf = 0, Hn = 0, Hf = 0;   // 최대 오름 (−) · 내림 (+) 속도 y 평균 · 흐름 방향별 평균 수심
				for (int32 j = 0; j < NY; ++j) { const FVector4f& c = D2[j * NX + i]; Un += c.X; Uf += c.Y; Hn += c.Z; Hf += c.W; }
				double Inf = 0, Exf = 0, Gd = 0, Gt = 0;   // 물 수지: ∫침투 · ∫침출 (m 수위) · 젖은 동안 평균 지하수면 깊이
				for (int32 j = 0; j < NY; ++j) { const FVector4f& c = D3[j * NX + i]; Inf += c.X; Exf += c.Y; Gd += c.Z; Gt += c.W; }
				double W1n = 0, W1f = 0, W2n = 0, W2f = 0;   // 젖은 시간 h > 1 · 2 cm (Hughes & Baldock 2004 센서 높이)
				for (int32 j = 0; j < NY; ++j) { const FVector4f& c = D4[j * NX + i]; W1n += c.X; W1f += c.Y; W2n += c.Z; W2f += c.W; }
				for (double& v : A) { v /= NY; }
				Df += FString::Printf(TEXT("%.3f,%.4f,%.6e,%.6e,%.6e,%.6e,%.6e,%.6e,%.2f,%.2f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,%.2f\n"), (i + 0.5) * Sc.Dx, Sc.BCellV[i], A[0], A[1], A[2], A[3], A[6] > 0 ? A[4] / A[6] : 0.0, A[7] > 0 ? A[5] / A[7] : 0.0, A[6], A[7],
					Un / NY, Uf / NY, A[6] > 0 ? Hn / NY / A[6] : 0.0, A[7] > 0 ? Hf / NY / A[7] : 0.0, Inf / NY, Exf / NY, Gt > 0 ? Gd / Gt : 0.0, W1n / NY, W1f / NY, W2n / NY, W2f / NY);
			}
			FFileHelper::SaveStringToFile(Df, *Path.Replace(TEXT(".csv"), TEXT("_flux.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			// 수심 구간별 소류 (m3-log #51): 바다쪽 · 육지쪽 ∫q dt, h < 1 mm (≈ 3 D50) · 1 mm–1 cm · 1–2 cm · > 2 cm (Hughes & Baldock 2004 센서 높이)
			FString Hf = TEXT("x,b0,off_a,off_b,off_c,off_d,on_a,on_b,on_c,on_d") LINE_TERMINATOR_ANSI;
			for (int32 i = 0; i < NX; ++i)
			{
				double O[4] = { 0 }, N4[4] = { 0 };
				for (int32 j = 0; j < NY; ++j) { const FVector4f& o = D5[j * NX + i]; const FVector4f& n = D6[j * NX + i]; O[0] += o.X; O[1] += o.Y; O[2] += o.Z; O[3] += o.W; N4[0] += n.X; N4[1] += n.Y; N4[2] += n.Z; N4[3] += n.W; }
				Hf += FString::Printf(TEXT("%.3f,%.4f,%.6e,%.6e,%.6e,%.6e,%.6e,%.6e,%.6e,%.6e"), (i + 0.5) * Sc.Dx, Sc.BCellV[i], O[0] / NY, O[1] / NY, O[2] / NY, O[3] / NY, N4[0] / NY, N4[1] / NY, N4[2] / NY, N4[3] / NY) + LINE_TERMINATOR_ANSI;
			}
			FFileHelper::SaveStringToFile(Hf, *Path.Replace(TEXT(".csv"), TEXT("_hbin.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			// 마찰 · 속도 몫 (m3-log #52): h > 2 cm, 흐름 방향별 시간 평균 c_f · |u|³ (t_on2 · t_off2 로 나눔)
			FString Cf = TEXT("x,b0,cf_on,cf_off,u3_on,u3_off,t_on2,t_off2") LINE_TERMINATOR_ANSI;
			for (int32 i = 0; i < NX; ++i)
			{
				double C[4] = { 0 }, Tn = 0, Tf = 0;
				for (int32 j = 0; j < NY; ++j) { const FVector4f& c = D7[j * NX + i]; C[0] += c.X; C[1] += c.Y; C[2] += c.Z; C[3] += c.W; Tn += D4[j * NX + i].Z; Tf += D4[j * NX + i].W; }
				Cf += FString::Printf(TEXT("%.3f,%.4f,%.5f,%.5f,%.4f,%.4f,%.2f,%.2f"), (i + 0.5) * Sc.Dx, Sc.BCellV[i], Tn > 0 ? C[0] / Tn : 0.0, Tf > 0 ? C[1] / Tf : 0.0, Tn > 0 ? C[2] / Tn : 0.0, Tf > 0 ? C[3] / Tf : 0.0, Tn / NY, Tf / NY) + LINE_TERMINATOR_ANSI;
			}
			FFileHelper::SaveStringToFile(Cf, *Path.Replace(TEXT(".csv"), TEXT("_cf.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		if (Sc.G.bSus) { TArray<float> Su; Grid.DownloadSus(Su); double Sm = 0, Mx = 0; for (float V : Su) { Sm += V; Mx = FMath::Max<double>(Mx, V); } UE_LOG(LogSandWaves, Display, TEXT("T4b 부유사: 물속 ΣhC %.3e m·칸 · 최대 hC %.3e m"), Sm, Mx); }
		UE_LOG(LogSandWaves, Display, TEXT("T4 모래: Σb 변화 %.3e m·칸 (|Δb| 합 %.3e, 비 %.2e) · 평균 |Δb| %.2f mm"), S1 - S0, Abs, Abs > 0 ? (S1 - S0) / Abs : 0.0, 1000.0 * Abs / ((NX + 1) * NY));
	}
	UE_LOG(LogSandWaves, Display, TEXT("측정 내역 끝: 파일 저장 · 마무리 진단 %.1f s"), FPlatformTime::Seconds() - TmSave0);
	UE_LOG(LogSandWaves, Display, TEXT("T3b 측정 끝 → %s (벽시계 %.0fs) · swash 마찰 경계 x %.2f m"), *Path, FPlatformTime::Seconds() - T0, FricX);
	return 0;
}

// ------------------------------------------------------------------------------------------------
// ui-02 t2 — 해변 상태 저장 · 적용 (IBaySimSource). 격자 · 시계 부분은 BayBeachState.cpp 자유 함수 (커맨드릿 -savetest 와 같은 길)
#define LOCTEXT_NAMESPACE "Bay"

bool USandWavesSubsystem::CanSave(FText& WhyNot) const
{
	if (!bUIShown) { WhyNot = LOCTEXT("SaveNoUI", "UI 없는 실행은 저장 안 됨"); return false; }   // 측정 · 스크린샷 실행은 그대로
	if (!Grid.IsValid()) { WhyNot = LOCTEXT("SaveNoBeach", "해변이 아직 없음"); return false; }
	if (Sand.IsValid()) { WhyNot = LOCTEXT("SaveParticles", "입자 모드는 저장 안 됨"); return false; }
	if (Net && Net->Mode() == ESandNetMode::Client) { WhyNot = LOCTEXT("SaveClient", "손님은 저장 · 불러오기 안 됨"); return false; }
	return true;
}

void USandWavesSubsystem::BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done)
{
	FText Why;
	if (!CanSave(Why)) { if (Done) { Done(nullptr); } return; }
	StateWaiting.Add(MoveTemp(Done));   // 다음 Tick 의 Advance 직후에 요청 (진행 중인 뜨기가 있으면 그게 끝난 뒤 — 늘 부른 뒤의 상태)
}

void USandWavesSubsystem::TickStateJobs()
{
	if (!StateReq.IsActive() && StateWaiting.Num() > 0)
	{
		UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
		if (!Env)
		{
			TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateWaiting);
			for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
		}
		else if (BayRequestBeachState(StateReq, BeachArgs, *Grid, GridOuter.Get(), Env->Clock()))
		{
			// CPU 필드도 요청 순간 (격자 CPU 상태 · 시계와 같은 순간)
			FBayBeachState& S = *StateReq.State;
			S.HandM3 = HandM3; S.BrushR = BrushR; S.ToolWaterM3 = ToolWaterM3; S.DugM3 = (float)DugM3; S.PiledM3 = (float)PiledM3;
			S.CamPos = Cam ? Cam->GetActorLocation() : FVector::ZeroVector; S.Yaw = Yaw; S.Pitch = Pitch;
			S.SwashLastDry = Swash.LastDry;
			StateInFlight = MoveTemp(StateWaiting);
		}
		// 아니면 (아직 안 돈 스탬프 · 시간 맞춤 — 멈춤 중 멀티 메시지 등) 다음 Tick 에 다시
	}
	if (!StateReq.IsActive()) { return; }
	const ESandStatePoll P = BayPollBeachState(StateReq, *Grid, GridOuter.Get());
	if (P == ESandStatePoll::Pending) { return; }
	if (P == ESandStatePoll::Failed) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변 상태 뜨기 실패 (격자 readback)")); }
	const TSharedPtr<FBayBeachState> Out = P == ESandStatePoll::Ready ? StateReq.State : nullptr;
	StateReq = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateInFlight);
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(Out); } }
}

void USandWavesSubsystem::FailStateJobs()
{
	// ui-02 t6 (R7-1): 맵이 바뀌어 이 시뮬이 사라짐 — 기다리던 · 받던 뜨기 콜백을 실패로 끝냄 (부른 쪽 — 세션 저장 — 이 '저장 중' 으로 남지 않게)
	StateReq = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateWaiting);
	Cbs.Append(MoveTemp(StateInFlight));
	StateWaiting.Reset(); StateInFlight.Reset();
	if (Cbs.Num() > 0) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변이 닫힘 — 상태 뜨기 %d 개 실패로 끝냄"), Cbs.Num()); }
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
}

void USandWavesSubsystem::ApplyRemote(const FSandResolvedStamp& S)
{
	// ui-02 t6 (R7-4): 넷 명령 (방장: 손님 RPC · 손님: 방장 중계) 은 월드 틱 — SandWaves Tick 사이에 온다. 바로 격자에 넣으면 쌓인 스탬프가 되어
	//   시뮬이 안 도는 동안 (멈춤 메뉴 · 멈추는 그 프레임에 온 것) 상태 뜨기 (RequestState) 가 거부돼 자동 저장이 안 끝남 (hostsave 시험).
	//   격자가 받는 때는 어차피 다음 Advance 라 결과는 같다 — 시뮬이 도는 다음 Tick 의 UpdateTools (되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞, FlushHeldRemote) 까지 잡아 둔다 (통계도 그때)
	HeldRemote.Add(S);
}

void USandWavesSubsystem::FlushHeldRemote()
{
	if (HeldRemote.Num() == 0) { return; }
	TArray<FSandResolvedStamp> H = MoveTemp(HeldRemote);
	HeldRemote.Reset();
	for (const FSandResolvedStamp& S : H) { ApplyResolved(S); }
}

bool USandWavesSubsystem::ApplyState(const FBayBeachState& S, FText& Err)
{
	FText Why;
	if (!CanSave(Why)) { Err = Why; return false; }
	if (!BayNetAllowsApply(Net.Get(), Why)) { Err = Why; return false; }   // ui-02 t3 (R4): 손님이 있는 방장도 적용 안 함 — 손님 화면이 뛰면 안 됨
	UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	if (!Env) { Err = LOCTEXT("ApplyNoClock", "환경 시계 없음"); return false; }
	if (S.SwashLastDry.Num() != 0 && S.SwashLastDry.Num() != NX) { Err = LOCTEXT("ApplySwash", "물가 기록 크기 다름"); return false; }
	FString E;
	if (!BayApplyBeachState(S, BeachArgs, *Grid, GridOuter.Get(), Env->Clock(), E)) { Err = FText::Format(LOCTEXT("ApplyFail", "이 해변 상태를 적용할 수 없음: {0}"), FText::FromString(E)); return false; }
	HandM3 = S.HandM3; BrushR = S.BrushR; ToolWaterM3 = S.ToolWaterM3; DugM3 = S.DugM3; PiledM3 = S.PiledM3;
	Yaw = S.Yaw; Pitch = S.Pitch;
	if (Cam) { Cam->SetActorLocationAndRotation(S.CamPos, FRotator(Pitch, Yaw, 0.f)); }
	Swash.LastDry = S.SwashLastDry;
	AfterStateReplaced();
	UndoRing.Clear(); UndoQueue.Reset();   // ui-02 t4: 적용 (불러오기) 은 되돌리기 단계가 아님 — 고리의 예전 기록은 다른 흐름
	return true;
}

void USandWavesSubsystem::AfterStateReplaced()
{
	// 격자 시각에 묶인 것: 시각 (UploadState 는 바로 · RestoreSlot 은 렌더 명령이 맞춤) · 다음 수면 요청 · 진단 · 누르던 도구
	SimTime = Grid->LastSimTime();
	NextWReq = SimTime; LastDiag = -1;
	LastTool = -1; ScoopWait = 0.f;
}

// ------------------------------------------------------------------------------------------------
// ui-02 t3 — 되돌리기 · 다시하기 10 단계 (설계 §3.2: 혼자일 때만). 고리 장부는 UI/BayUndo (월드 없이 -nettest 가 시험), 여기는 격자 · CPU · 시계
//   뜨기 순간 두 곳:
//   ① 도구 누르기 시작 (UpdateTools, 이 프레임 스탬프를 넣기 전 · 시계 Advance 전): CaptureSlot 은 쌓인 스탬프가 있으면 거부하므로 스탬프보다 먼저.
//      앞 프레임 Advance 가 쌓인 것을 다 넣었으니 비어 있다. GPU 큐 (render 명령 · async 면 GSandJobs) 는 넣은 순서대로 돌므로 이 복사는
//      앞 프레임 Run 뒤 · 이 프레임 Run 앞 = 누르기 직전 상태. 격자 CPU 상태 (SetTide 값) · 시계도 앞 프레임 끝 값이라 같은 순간.
//   ② 되돌리기 · 다시하기 (TickUndo, Advance 직후): 지금 상태 (이 프레임 Run 뒤 · 이 프레임 시계) 를 빈 칸에 뜨고 → 칸 복원.

FBayUndoGate USandWavesSubsystem::UndoGate() const
{
	FBayUndoGate G;
	G.bReady = UndoRing.MaxDepth() > 0;
	G.bParticles = Sand.IsValid();
	G.Net = Net.Get();
	return G;
}

void USandWavesSubsystem::InitUndo()
{
	// UI 가 뜨는 실행 · 손님 아님 · 입자 아님 — 측정 · 스크린샷 · -wavetooltest 실행은 슬롯 0 (바뀌는 것 없음)
	if (!bUIShown || !Grid.IsValid() || Sand.IsValid() || (Net && Net->Mode() == ESandNetMode::Client)) { return; }
	constexpr int32 Want = 11;   // 되돌리기 10 단계 + 되돌릴 때 지금 상태를 담을 칸 하나 (UI/BayUndo.h)
	const FSandGridSnapshotInfo Ii = Grid->SnapshotInfo(), Io = GridOuter.IsValid() ? GridOuter->SnapshotInfo() : FSandGridSnapshotInfo();
	int32 N = Grid->AllocSnapshotSlots(Want);
	if (GridOuter.IsValid())
	{
		const int32 No = GridOuter->AllocSnapshotSlots(N);   // 두 격자 같은 칸 수
		if (No < N) { N = Grid->AllocSnapshotSlots(No); }
	}
	UndoRing.Init(N);
	if (UndoRing.NumSlots() == 0 && N > 0) { Grid->FreeSnapshotSlots(); if (GridOuter.IsValid()) { GridOuter->FreeSnapshotSlots(); } }
	FTextureMemoryStats Ms; RHIGetTextureMemoryStats(Ms);
	const double Mb = 1.0 / 1048576.0;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 되돌리기 고리: 슬롯 %d (되돌리기 %d 단계) · 한 칸 안쪽 %.1f MB + 바깥 %.1f MB → VRAM %.1f MB · 전용 VRAM %.0f MB"),
		UndoRing.NumSlots(), UndoRing.MaxDepth(), Ii.Bytes * Mb, Io.Bytes * Mb, UndoRing.NumSlots() * (Ii.Bytes + Io.Bytes) * Mb, Ms.DedicatedVideoMemory * Mb);
	if (Net) { ClientJoinedHandle = BayClearUndoOnJoin(*Net, UndoRing, [this]() { UndoNote(LOCTEXT("UndoClearedGuest", "손님이 들어와 되돌리기 기록을 비움")); }); }   // 설계 §3.2 (Deinitialize 에서 해제)
}

bool USandWavesSubsystem::CanUndo(FText& WhyNot) const
{
	if (!BayUndoAllowed(UndoGate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (UndoRing.UndoDepth() == 0) { WhyNot = LOCTEXT("UndoEmpty", "되돌릴 것 없음"); return false; }
	return true;
}

bool USandWavesSubsystem::CanRedo(FText& WhyNot) const
{
	if (!BayUndoAllowed(UndoGate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (UndoRing.RedoDepth() == 0) { WhyNot = LOCTEXT("RedoEmpty", "다시 할 것 없음"); return false; }
	return true;
}

void USandWavesSubsystem::UndoStrokeEdge(bool bHeld, bool bWillStamp)
{
	bToolHeld = bHeld;
	if (!bHeld) { bStrokeCaptured = false; return; }
	if (bStrokeCaptured || !bWillStamp) { return; }   // 누른 동안 한 번 — 땅을 겨누지 않고 눌렀으면 처음 땅에 닿는 프레임에
	bStrokeCaptured = true;
	FText Why;
	if (!BayUndoAllowed(UndoGate(), Why)) { return; }
	const int32 Slot = UndoRing.PeekPush();
	if (Slot >= 0 && CaptureUndoSlot(Slot)) { UndoRing.CommitPush(Slot); return; }
	// 최종 리뷰 M2: 뜨지 못한 획은 조용히 빠지지 않게 (누른 동안 다시 뜨면 획 중간 상태라 이 획은 되돌리기 없음)
	UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 누르기 시작에 칸 %d 를 뜨지 못함 — 이 동작은 되돌릴 수 없음"), Slot);
	UndoNote(LOCTEXT("UndoStrokeCaptureFail", "이 동작은 되돌릴 수 없음"));
}

bool USandWavesSubsystem::CaptureUndoSlot(int32 Slot)
{
	UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	if (!Env || !UndoRing.Cpu.IsValidIndex(Slot)) { return false; }
	if (!Grid->CaptureSlot(Slot)) { return false; }   // 스탬프는 안쪽에만 쌓인다 — 안쪽이 받으면 바깥도 받음
	if (GridOuter.IsValid() && !GridOuter->CaptureSlot(Slot))
	{
		// 안쪽만 덮인 칸 (꽉 찬 고리면 가장 오래된 칸이었을 수 있음) — 짝이 깨진 기록을 남기지 않는다
		UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 바깥 격자 뜨기 거부 — 고리 비움"));
		UndoRing.Clear();
		return false;
	}
	FBayUndoCpu& C = UndoRing.Cpu[Slot];
	Env->Clock().GetTimes(C.EnvSimTime, C.EnvRealTime);
	C.HandM3 = HandM3; C.ToolWaterM3 = ToolWaterM3; C.DugM3 = DugM3; C.PiledM3 = PiledM3;
	C.SwashLastDry = Swash.LastDry;
	return true;
}

void USandWavesSubsystem::RestoreUndoSlot(int32 Slot)
{
	const FBayUndoCpu& C = UndoRing.Cpu[Slot];
	if (GridOuter.IsValid()) { GridOuter->RestoreSlot(Slot); }
	Grid->RestoreSlot(Slot);   // 격자 CPU 상태 (SeaLevel · FricX · …) 도 그 칸 값
	HandM3 = C.HandM3; ToolWaterM3 = C.ToolWaterM3; DugM3 = C.DugM3; PiledM3 = C.PiledM3;
	Swash.LastDry = C.SwashLastDry;
	// 시계 · 조석은 저장 적용과 같은 길 (BaySetBeachClock) — 다음 Advance 의 경계 · 조석 시각 = 복원한 격자 시각
	if (UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr) { BaySetBeachClock(Env->Clock(), C.EnvSimTime, C.EnvRealTime, *Grid, GridOuter.Get()); }
	FlushRenderingCommands();   // RestoreSlot 렌더 명령이 SimTimeSeen 을 칸의 시각으로 — 이 프레임부터 HUD · 물가 시각이 복원 값 (사용자 동작 한 번에 한 번)
	AfterStateReplaced();
}

void USandWavesSubsystem::TickUndo()
{
	if (UndoQueue.IsEmpty()) { return; }
	const TArray<bool> Q = MoveTemp(UndoQueue);
	UndoQueue.Reset();
	for (const bool bUndo : Q)
	{
		FText Why;
		if (!(bUndo ? CanUndo(Why) : CanRedo(Why)))
		{
			UndoNote(FText::Format(bUndo ? LOCTEXT("UndoNo", "되돌리기 안 됨 — {0}") : LOCTEXT("RedoNo", "다시하기 안 됨 — {0}"), Why));
			continue;
		}
		int32 Cap = -1, Res = -1;
		if (!(bUndo ? UndoRing.PeekUndo(Cap, Res) : UndoRing.PeekRedo(Cap, Res))) { continue; }
		if (!CaptureUndoSlot(Cap))   // 지금 상태 (다시하기 · 되돌리기 쪽으로) — 담지 못하면 복원도 안 함
		{
			UndoNote(LOCTEXT("UndoCaptureFail", "지금 상태를 담지 못해 되돌리기 안 됨"));
			continue;
		}
		RestoreUndoSlot(Res);
		if (bUndo) { UndoRing.CommitUndo(Cap); } else { UndoRing.CommitRedo(Cap); }
		UndoNote(FText::Format(bUndo ? LOCTEXT("UndoDone", "되돌림 {0}/{1}") : LOCTEXT("RedoDone", "다시함 {0}/{1}"), FText::AsNumber(UndoRing.UndoDepth()), FText::AsNumber(UndoRing.MaxDepth())));
		UE_LOG(LogSandWaves, Display, TEXT("ui-02 %s: 칸 %d 복원 (지금 → 칸 %d) · 되돌리기 %d · 다시하기 %d · 시뮬 %.3f s"), bUndo ? TEXT("되돌리기") : TEXT("다시하기"), Res, Cap, UndoRing.UndoDepth(), UndoRing.RedoDepth(), SimTime);
	}
}

// ------------------------------------------------------------------------------------------------
// ui-02 t4 — 불러오기. 세션이 PendingLoadId 를 정하고 맵을 다시 열면 (장면 = 파일의 정규화한 인자) 여기서 파일을 읽어 두고 (맵 불러오는 중 — 끊김 안 보임),
//   첫 Tick 의 시계 Advance · 격자 Advance 전에 적용한다 — 기본 장면이 한 프레임도 흐르지 않는다. 실패하면 세션이 이 해변 id 를 잊는다 (기본 장면이 파일을 덮지 않게)

void USandWavesSubsystem::BeginPendingLoad()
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
		UndoNote(FText::Format(LOCTEXT("LoadFailNote", "불러오기 실패 — {0}"), FText::FromString(Err)));
		return;
	}
	PendingLoad = S;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기: '%s' 읽음 (%.0f ms%s · 안쪽 %.1f MB · 바깥 %.1f MB) — 첫 Tick 에 적용"), *H.Name, LoadInfo.ReadMs, H.bFromBak ? TEXT(" · .bak") : TEXT(""), S->Inner.Num() / 1048576.0, S->Outer.Num() / 1048576.0);
}

// ui-02 t5 — 저장 고리: 이 장면은 방금 BeachArgs 로 만들었으니 그 격자 크기로 기대 지문을 미리 채운다 (게임 중 목록 · 불러오기 판정이 BuildWaveScene 88 ms 를 다시 돌리지 않게)
void USandWavesSubsystem::InitSaveHooks()
{
	BaySaveFiles::PrimeExpectedFingerprint(BeachArgs, NX, NY, GridOuter.IsValid() ? OutNX : 0, GridOuter.IsValid() ? OutNY : 0);
	// 손님이 나가면 자동 저장 한 번 (설계 §3.1, 방장만 — BayAutosaveOnGuestLeave 가 방장 세션에만 연결). Net 은 이 서브시스템 멤버라 먼저 사라진다 — 월드는 약하게
	if (Net) { BayAutosaveOnGuestLeave(*Net, [W = TWeakObjectPtr<UWorld>(GetWorld())]() { if (UBaySession* Ses = UBaySession::Get(W.Get())) { Ses->RequestGuestLeaveSave(); } }); }
}

void USandWavesSubsystem::ApplyPendingLoad()
{
	if (!PendingLoad.IsValid()) { return; }
	const TSharedPtr<FBayBeachState> S = MoveTemp(PendingLoad);
	PendingLoad.Reset();
	const UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	LoadInfo.EnvBefore = Env ? Env->Clock().SimTime : -1.0;
	LoadInfo.GridBefore = Grid->LastSimTime();
	FText Err;
	if (!ApplyState(*S, Err))
	{
		LoadInfo.Err = Err.ToString();
		if (UBaySession* Ses = UBaySession::Get(GetWorld())) { Ses->OnLoadFailed(LoadInfo.Id, LoadInfo.Err); }
		UndoNote(FText::Format(LOCTEXT("LoadApplyFailNote", "불러오기 실패 — {0}"), Err));
		return;
	}
	LoadInfo.bApplied = true;
	LoadInfo.SimTimeAfter = SimTime;
	LoadInfo.FrameApplied = Frames;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기 적용: Tick %d · 적용 전 시계 %.3f · 격자 %.3f s → 시뮬 %.3f s · 파냄 %.3f L · 손 %.3f L · 되돌리기 %d/%d"),
		Frames, LoadInfo.EnvBefore, LoadInfo.GridBefore, SimTime, DugM3 * 1e3, HandM3 * 1e3f, UndoRing.UndoDepth(), UndoRing.RedoDepth());
}

#undef LOCTEXT_NAMESPACE
