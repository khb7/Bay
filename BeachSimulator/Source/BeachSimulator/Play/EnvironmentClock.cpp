#include "EnvironmentClock.h"

#include "Misc/CommandLine.h"
#include "../UI/BaySession.h"
#include "Misc/Parse.h"

void FEnvClock::ParseCmd(const TCHAR* Cmd)
{
	bTide = FParse::Param(Cmd, TEXT("tide"));
	FParse::Value(Cmd, TEXT("tidea="), TideAmp);
	double PerH = TidePeriod / 3600.0; if (FParse::Value(Cmd, TEXT("tideperiod="), PerH) && PerH > 0.0) { TidePeriod = PerH * 3600.0; }
	double PhH = -3.105; FParse::Value(Cmd, TEXT("tidephase="), PhH);   // 시작 = 만조 뒤 PhH 시간
	TideHwTime = -PhH * 3600.0;
	FParse::Value(Cmd, TEXT("timescale="), TimeScale);
	FParse::Value(Cmd, TEXT("timeofday="), TimeOfDay0);
	FParse::Value(Cmd, TEXT("sunlat="), Latitude);
	FParse::Value(Cmd, TEXT("sunday="), DayOfYear);
}

float FEnvClock::Advance(float RealDt)
{
	RealTime += RealDt;
	const float Dt = RealDt * TimeScale;
	SimTime += Dt;
	return Dt;
}

FVector FEnvClock::SunDir() const
{
	// 근사 태양 위치 (적위 Cooper 1969 꼴 · 시간각 15°/h, 균시차 무시) — 그림자 · 일사 방향용. 정밀 천문 계산 아님
	const double Decl = FMath::DegreesToRadians(-23.44 * FMath::Cos(UE_TWO_PI * (DayOfYear + 10) / 365.0));
	const double Hour = TimeOfDay0 + SimTime / 3600.0;
	const double Ha = FMath::DegreesToRadians(15.0 * (FMath::Fmod(Hour, 24.0) - 12.0));
	const double Lat = FMath::DegreesToRadians(Latitude);
	// 지평 좌표: 동 · 북 · 위
	const double Up = FMath::Sin(Lat) * FMath::Sin(Decl) + FMath::Cos(Lat) * FMath::Cos(Decl) * FMath::Cos(Ha);
	const double East = -FMath::Cos(Decl) * FMath::Sin(Ha);
	const double North = FMath::Cos(Lat) * FMath::Sin(Decl) - FMath::Sin(Lat) * FMath::Cos(Decl) * FMath::Cos(Ha);
	return FVector(East, -North, Up).GetSafeNormal();   // UE: +X 동 · +Y 남 · +Z 위
}

void UEnvironmentClock::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	C.ParseCmd(BayBeachCmd(UBaySession::Get(GetWorld()), FCommandLine::Get()));   // ui-02 t4: 해변 인자 (세션이 정했으면 세션 · 불러온 파일의 -tide…, 아니면 명령줄) — 장면과 같은 인자
}
