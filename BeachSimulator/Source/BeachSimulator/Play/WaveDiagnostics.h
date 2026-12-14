// 파도 화면의 측정 · 진단 (게임 놀이와 무관 — 명령줄로만 켜짐). USandWavesSubsystem::Tick 이 앞 · 뒤에서 부른다.
//   -sandwavesshot=경로.png : 자동 실행 — 시뮬 20 · 35 · 50 s (-sandwavesend= 로 끝 하나 더) 에 스크린샷, 끝나면 프레임 시간 · 도구 누계를 로그하고 종료.
//                             이 동안 Dt 는 1/60 고정, 카메라 · 마우스 도구는 안 봄 (서브시스템이 IsAutoRun 으로 판단)
//   -foamdiag (m3-log #74)  : 0.1 s 마다 거품 F — x 별 (y 평균) 평균 · F>0.9 · F>0.3 비율, 가운데 줄 시계열 → 자동 실행 끝에 _foam.csv · _foamrow(o).bin
//   -abcvar=이름 (perf-01)   : 한 실행 안에서 cvar 를 -abv0= / -abv1= 로 -abperiod= 초 (시뮬) 마다 번갈아 — 세션 간 흔들림 없이 비교.
//                             프레임마다 게임 스레드에 빈 CPU 스코프 SandAB0 · SandAB1 (바꾼 직후 -abguard= 초는 SandABX) 를 남겨 트레이스에서 구간을 가른다
//   -t6profile (M4 T6)       : 시뮬 30 s 에 ProfileGPU 한 번
#pragma once

#include "CoreMinimal.h"

class FSandGridGpu;
class UWorld;

/** 진단이 읽는 격자 (바깥은 없을 수 있음) */
struct FWaveDiagGrids
{
	FSandGridGpu* Inner = nullptr;
	FSandGridGpu* Outer = nullptr;
	int32 NX = 0, NY = 0, OutNX = 0, OutNY = 0;
	float Dx = 0.f, OutDx = 0.f;
};

/** 자동 실행 끝 로그용 도구 누계 (m³) */
struct FWaveToolTotals
{
	double DugM3 = 0.0, PiledM3 = 0.0;
	float HandM3 = 0.f, WaterM3 = 0.f;
};

class FWaveDiagnostics
{
public:
	/** 명령줄 읽기 (장면 인자 Cmd · 전역 명령줄) */
	void Init(const TCHAR* Cmd);
	/** -sandwavesshot 자동 실행인가 */
	bool IsAutoRun() const { return !ShotPath.IsEmpty(); }
	/** Tick 번호 (1 = 첫 Tick) */
	int32 GetFrames() const { return Frames; }

	/** Tick 맨 앞 (일찍 돌아가는 프레임 포함): Tick 번호 · A/B cvar 전환 · 프레임 시간 누적. SimTime = 이번 진행 전 시뮬 시각 */
	void BeginFrame(float SimTime);
	/** Tick 끝: ProfileGPU · 스크린샷 · 거품 진단 · 자동 실행 끝. 실행을 끝냈으면 false (Tick 도 false 로) */
	bool EndFrame(UWorld* World, float SimTime, const FWaveDiagGrids& G, const FWaveToolTotals& T);

private:
	void SampleFoam(const FWaveDiagGrids& G);
	void WriteFoam(const FWaveDiagGrids& G);
	void LogRunEnd(const FWaveDiagGrids& G, const FWaveToolTotals& T) const;

	int32 Frames = 0;
	// 프레임 시간 (T5 비용, 시뮬 10 s 뒤)
	int32 WallN = 0;
	double LastWall = 0.0, WallSum = 0.0, GpuSumMs = 0.0, GameSumMs = 0.0, RenderSumMs = 0.0;
	// 자동 실행
	FString ShotPath;
	TArray<float> ShotTimes;
	int32 NextShot = 0;
	bool bProfile = false, bProfiled = false;
	// 거품
	bool bFoam = false;
	TArray<double> FdIn[3], FdOut[3]; int32 FdN = 0; TArray<float> FdRowIn, FdRowOut; double NextFd = 60.0;
	// A/B
	FString AbName, AbV[2] = { TEXT("0"), TEXT("1") };
	float AbStart = 25.f, AbPeriod = 2.f, AbGuard = 0.3f, AbFlipAt = -1.f;
	int32 AbArm = -1, AbN[2] = { 0, 0 };
	double AbWall[2] = { 0.0, 0.0 };
};
