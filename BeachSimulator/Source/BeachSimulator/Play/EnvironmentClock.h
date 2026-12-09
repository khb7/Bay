// M5 E1 — 환경 시계 (m5-plan E1 · system-design §3 `UEnvironmentClock` · papers D-M5-2).
//   전부 1× (system-design §시간): TimeScale 은 디버그용 빨리 감기 — 물리 상수가 아니라 시간만 균일하게 늘린다.
//   조석 = 반일주 M2 한 성분: offset(t) = a·cos(ω(t − t_HW)), ω = 2π / 12.42 h. 기본 a 0.65 m = Narrabeen 평균 대조차 1.3 m (Turner et al. 2016 Sci Data ✓).
//   시작 위상 기본 = 중조 밀물 (만조 3.1 h 전, offset 0 · 상승) — 물가가 가장 빨리 움직이는 구간 (D-M5-2 세션 체감).
//   명령줄: -tide (켬) -tidea= (m) -tidephase= (만조 뒤 시간 h, 음수 = 만조 전, 기본 −3.105) -tideperiod= (h) -timescale= -timeofday= (h, 기본 13) -sunlat= (도, 기본 −33.7 Narrabeen) -sunday= (연중 날, 기본 15 = 1 월 중순 여름)
//   태양 방향 (E4 가 쓴다) 좌표: 격자 x = 바다 쪽 = 동 = UE +X, UE +Y = 남 (UE 왼손 좌표 — 동을 보고 오른쪽), +Z 위.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EnvironmentClock.generated.h"

/** 상태 · 식만 (커맨드릿 시험이 월드 없이 쓴다) */
struct FEnvClock
{
	double SimTime = 0.0;           // s (TimeScale 적용 뒤 시뮬 시각)
	double RealTime = 0.0;          // s (벽시계 누적)
	float  TimeScale = 1.f;         // 디버그용 — 기본 1×
	bool   bTide = false;
	double TideAmp = 0.65;          // m
	double TidePeriod = 12.42 * 3600.0;   // s (M2)
	double TideHwTime = 3.105 * 3600.0;   // 만조 시각 (s, SimTime 기준) — 기본: 시작이 만조 3.105 h 전 = 중조 밀물
	double TimeOfDay0 = 13.0;       // 시작 지방 태양시 (h)
	double Latitude = -33.7;        // 도
	int32  DayOfYear = 15;

	void ParseCmd(const TCHAR* Cmd);
	/** 프레임 Δt (벽시계) → 시뮬 Δt (× TimeScale). SimTime · RealTime 갱신 */
	float Advance(float RealDt);
	double TideOffsetAt(double T) const { return bTide ? TideAmp * FMath::Cos(UE_TWO_PI / TidePeriod * (T - TideHwTime)) : 0.0; }
	double TideOffset() const { return TideOffsetAt(SimTime); }
	/** dη/dt (m/s) */
	double TideRate() const { const double Om = UE_TWO_PI / TidePeriod; return bTide ? -TideAmp * Om * FMath::Sin(Om * (SimTime - TideHwTime)) : 0.0; }
	/** 만조 기준 위상 (0 = 만조, 0.5 = 간조) */
	double TidePhase() const { const double P = FMath::Fmod((SimTime - TideHwTime) / TidePeriod, 1.0); return P < 0.0 ? P + 1.0 : P; }
	/** 태양 쪽 단위 벡터 (위 좌표). 고도 < 0 이면 z < 0 */
	FVector SunDir() const;
	/** ui-02 t2 저장 · 되돌리기: 시계 상태 = 두 시각 (나머지 — 배율 · 조석 · 태양 — 는 실행 인자에서 오고 인자가 같아야 적용된다) */
	void GetTimes(double& OutSim, double& OutReal) const { OutSim = SimTime; OutReal = RealTime; }
	void SetTimes(double Sim, double Real) { SimTime = Sim; RealTime = Real; }
};

UCLASS()
class UEnvironmentClock : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	FEnvClock& Clock() { return C; }
	const FEnvClock& Clock() const { return C; }
private:
	FEnvClock C;
};
