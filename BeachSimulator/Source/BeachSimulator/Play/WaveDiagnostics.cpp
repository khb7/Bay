#include "WaveDiagnostics.h"
#include "SandWavesLog.h"

#include "RHI.h"
#include "RenderCore.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "SandGridGpu.h"

void FWaveDiagnostics::Init(const TCHAR* Cmd)
{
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
	// 이 둘은 전역 명령줄 (세션이 정한 해변 인자에는 없음)
	bFoam = FParse::Param(FCommandLine::Get(), TEXT("foamdiag"));
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("t6profile"));
}

void FWaveDiagnostics::BeginFrame(float SimTime)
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
	// 프레임 시간 (T5 비용)
	const double Now = FPlatformTime::Seconds();
	if (AbMark == 0 || AbMark == 1) { if (LastWall > 0.0) { AbWall[AbMark] += Now - LastWall; ++AbN[AbMark]; } }
	if (SimTime > 10.f && LastWall > 0.0)
	{
		WallSum += Now - LastWall; ++WallN;
		GpuSumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		GameSumMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
		RenderSumMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
	}
	LastWall = Now;
}

bool FWaveDiagnostics::EndFrame(UWorld* World, float SimTime, const FWaveDiagGrids& G, const FWaveToolTotals& T)
{
	if (bProfile && !bProfiled && SimTime >= 30.f)
	{
		bProfiled = true;   // M4 T6 1단계: 패스별 GPU 시간 (로그에 계층으로)
		GEngine->Exec(World, TEXT("ProfileGPU"));
	}
	const bool bAuto = IsAutoRun();
	if (bAuto && NextShot < ShotTimes.Num() && SimTime >= ShotTimes[NextShot])
	{
		const FString Path = FString::Printf(TEXT("%s_%02.0fs.png"), *ShotPath.LeftChop(4), ShotTimes[NextShot]);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogSandWaves, Display, TEXT("T3 %.1fs: 스크린샷 %s · 격자 GPU %.2f ms · 서브스텝 %d"), SimTime, *Path, G.Inner->LastGpuMs(), G.Inner->GetLastSubsteps());
		++NextShot;
	}
	if (bFoam && SimTime >= NextFd)
	{
		NextFd += 0.1;
		SampleFoam(G);
	}
	const bool bEnd = bAuto && NextShot >= ShotTimes.Num() && SimTime > ShotTimes.Last() + 1.f;   // 마지막 스크린샷이 찍힐 프레임을 남긴다
	if (bEnd && FdN > 0) { WriteFoam(G); }
	if (bEnd)
	{
		LogRunEnd(G, T);
		FPlatformMisc::RequestExit(false);
		return false;
	}
	return true;
}

void FWaveDiagnostics::SampleFoam(const FWaveDiagGrids& G)
{
	auto Acc = [](const TArray<float>& F, int32 Nx, int32 Ny, TArray<double>* A, TArray<float>& Row)
	{
		for (int32 q = 0; q < 3; ++q) { if (A[q].Num() != Nx) { A[q].Init(0.0, Nx); } }
		for (int32 j = 0; j < Ny; ++j) for (int32 i = 0; i < Nx; ++i) { const float f = F[j * Nx + i]; A[0][i] += f; A[1][i] += f > 0.9f ? 1.0 : 0.0; A[2][i] += f > 0.3f ? 1.0 : 0.0; }
		for (int32 i = 0; i < Nx; ++i) { Row.Add(F[(Ny / 2) * Nx + i]); }
	};
	TArray<float> F; G.Inner->DownloadFoam(F); Acc(F, G.NX, G.NY, FdIn, FdRowIn);
	if (G.Outer) { G.Outer->DownloadFoam(F); Acc(F, G.OutNX, G.OutNY, FdOut, FdRowOut); }
	++FdN;
}

void FWaveDiagnostics::WriteFoam(const FWaveDiagGrids& G)
{
	FString Csv = TEXT("grid,x,F_mean,frac_active,frac_vis\n");
	auto Put = [&](const TCHAR* Name, const TArray<double>* A, int32 Nx, int32 Ny, float D) { for (int32 i = 0; i < A[0].Num(); ++i) { const double n = (double)FdN * Ny; Csv += FString::Printf(TEXT("%s,%.3f,%.5f,%.5f,%.5f\n"), Name, (i + 0.5) * D, A[0][i] / n, A[1][i] / n, A[2][i] / n); } };
	Put(TEXT("in"), FdIn, G.NX, G.NY, G.Dx); if (FdOut[0].Num() > 0) { Put(TEXT("out"), FdOut, G.OutNX, G.OutNY, G.OutDx); }
	const FString Base = ShotPath.LeftChop(4);
	FFileHelper::SaveStringToFile(Csv, *(Base + TEXT("_foam.csv")));
	FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowIn.GetData(), FdRowIn.Num() * sizeof(float)), *(Base + TEXT("_foamrow.bin")));
	FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowOut.GetData(), FdRowOut.Num() * sizeof(float)), *(Base + TEXT("_foamrowo.bin")));
	FdN = 0;
}

void FWaveDiagnostics::LogRunEnd(const FWaveDiagGrids& G, const FWaveToolTotals& T) const
{
	const int32 N = FMath::Max(WallN, 1);
	UE_LOG(LogSandWaves, Display, TEXT("T5 프레임: 평균 %.2f ms (%d 프레임, 10 s 뒤) · 격자 GPU %.2f ms · GPU 프레임 %.2f · 게임 스레드 %.2f · 렌더 스레드 %.2f ms"),
		1000.0 * WallSum / N, WallN, G.Inner->LastGpuMs(), GpuSumMs / N, GameSumMs / N, RenderSumMs / N);
	UE_LOG(LogSandWaves, Display, TEXT("T6 도구: 파냄 %.1f L · 쌓음 %.1f L · 손 %.1f L · 부은 물 %.1f L"), T.DugM3 * 1e3, T.PiledM3 * 1e3, T.HandM3 * 1e3f, T.WaterM3 * 1e3f);
	if (!AbName.IsEmpty())
	{
		const int32 N0 = FMath::Max(AbN[0], 1), N1 = FMath::Max(AbN[1], 1);
		UE_LOG(LogSandWaves, Display, TEXT("T5 A/B %s: %s = %.3f ms (%d 프레임) · %s = %.3f ms (%d 프레임) · 차 %+.3f ms"),
			*AbName, *AbV[0], 1000.0 * AbWall[0] / N0, AbN[0], *AbV[1], 1000.0 * AbWall[1] / N1, AbN[1], 1000.0 * (AbWall[1] / N1 - AbWall[0] / N0));
	}
}
