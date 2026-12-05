#include "SandNetSession.h"
#include "SandGridGpu.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandNetSession, Log, All);

bool FSandNetSession::IsRequested(const TCHAR* Cmd)
{
	return FParse::Param(Cmd, TEXT("mploop")) || FParse::Param(Cmd, TEXT("mphost")) || FParse::Param(Cmd, TEXT("mpjoin"));
}

TUniquePtr<FSandNetSession> FSandNetSession::CreateFromCommandLine(const TCHAR* Cmd, FSandGridGpu& Grid, float Dx, float Dy, bool bPeriodicY)
{
	ESandNetMode M = ESandNetMode::Off;
	if (FParse::Param(Cmd, TEXT("mploop"))) { M = ESandNetMode::Loop; }
	else if (FParse::Param(Cmd, TEXT("mphost"))) { M = ESandNetMode::Host; }
	else if (FParse::Param(Cmd, TEXT("mpjoin"))) { M = ESandNetMode::Client; }
	if (M == ESandNetMode::Off) { return nullptr; }
	UE_LOG(LogSandNetSession, Display, TEXT("MP 세션: %s"), M == ESandNetMode::Loop ? TEXT("loop (측정, 네트워크 없음)") : M == ESandNetMode::Host ? TEXT("방장") : TEXT("클라이언트"));
	return MakeUnique<FSandNetSession>(M, Grid, Dx, Dy, bPeriodicY);
}

FSandNetSession::FSandNetSession(ESandNetMode InMode, FSandGridGpu& InGrid, float InDx, float InDy, bool bInPeriodicY)
	: NetMode(InMode), Grid(InGrid), Dx(InDx), Dy(InDy), bPeriodicY(bInPeriodicY)
{
	NXc = Grid.GetNX() + 1; NYc = Grid.GetNY() + 1;
}

bool FSandNetSession::SubmitStamp(const FSandResolvedStamp& S)
{
	return false;
}

void FSandNetSession::Tick(float SimTime, float Dt)
{
	if (NetMode != ESandNetMode::Loop && NetMode != ESandNetMode::Host) { return; }
	if (!bBedRequested && (!bCodecReady || SimTime >= NextSend))
	{
		Grid.RequestBed(); bBedRequested = true;
		NextSend = SimTime + SendPeriod;
	}
	TArray<float> Bed;
	if (bBedRequested && Grid.PollBed(Bed))
	{
		bBedRequested = false;
		if (!bCodecReady)
		{
			Codec.Init(NXc, NYc, bPeriodicY, Bed); bCodecReady = true; TotStart = SimTime;
			UE_LOG(LogSandNetSession, Display, TEXT("MP bed 기준 %d×%d 꼭짓점 · 타일 %d×%d"), NXc, NYc, Codec.NumTilesX(), Codec.NumTilesY());
		}
		else
		{
			TArray<uint8> Msg; TArray<int32> Tiles;
			Codec.Encode(Bed, false, Msg, &Tiles);
			LastTiles = Tiles.Num(); LastPacked = Msg.Num();
			LastRaw = 0; if (Msg.Num() >= 5) { uint32 R = 0; FMemory::Memcpy(&R, Msg.GetData() + 1, 4); LastRaw = (int32)R; }
			WinBytes += Msg.Num(); TotBytes += Msg.Num();
		}
	}
	if (SimTime >= NextLog) { LogLoop(SimTime); NextLog = FMath::FloorToFloat(SimTime) + 1.f; }
}

void FSandNetSession::LogLoop(float SimTime)
{
	if (!bCodecReady) { return; }
	const float KBs = WinBytes / 1024.f;   // 지난 1 s (sim)
	MaxKBs = FMath::Max(MaxKBs, KBs);
	const float Span = FMath::Max(SimTime - TotStart, 1e-3f);
	UE_LOG(LogSandNetSession, Display, TEXT("MP loop %.0fs: 타일 %d / %d · 압축 전 %d B · 후 %d B · %.1f KB/s (지난 1 s) · 최대 %.1f · 평균 %.2f KB/s"),
		SimTime, LastTiles, Codec.NumTilesX() * Codec.NumTilesY(), LastRaw, LastPacked, KBs, MaxKBs, TotBytes / 1024.f / Span);
	WinBytes = 0;
}
