#include "WaveScene.h"

#include "Math/RandomStream.h"
#include "Misc/Parse.h"
#include "../Grid/SandGridCpu.h"
#include "EnvironmentClock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandWaves, Log, All);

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
