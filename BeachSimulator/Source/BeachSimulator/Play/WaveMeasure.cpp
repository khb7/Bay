// 화면 없는 파도 측정 (`-run=SpikeSweep -gridwaves ...`) — SpikeSweepCommandlet 이 RunWaveMeasure 를 부른다.
//   게임 서브시스템 (SandWaves.cpp) 과 같은 장면 (WaveScene.h) 을 쓰되, 서브시스템 상태와는 무관하다.
#include "WaveScene.h"

#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SandGridGpu.h"
#include "../Grid/SandGridCpu.h"
#include "EnvironmentClock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandWaves, Log, All);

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

