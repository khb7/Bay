#include "SandNetCore.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandNet, Log, All);

FArchive& operator<<(FArchive& Ar, FSandNetStamp& M)
{
	uint8 Kind = (uint8)M.S.Kind;
	Ar << M.Player << M.Seq << M.SimTime << Kind << M.S.X << M.S.Y << M.S.Radius << M.S.Volume;
	M.S.Kind = (ESandTool)Kind;
	return Ar;
}

void SandNetPackStamps(const TArray<FSandNetStamp>& In, TArray<uint8>& Out)
{
	Out.Reset();
	FMemoryWriter W(Out);
	uint16 N = (uint16)FMath::Min(In.Num(), 65535);
	W << N;
	for (int32 k = 0; k < N; ++k) { FSandNetStamp S = In[k]; W << S; }
}

bool SandNetUnpackStamps(const TArray<uint8>& In, TArray<FSandNetStamp>& Out)
{
	Out.Reset();
	FMemoryReader R(In);
	uint16 N = 0; R << N;
	for (int32 k = 0; k < N && !R.IsError(); ++k) { FSandNetStamp S; R << S; Out.Add(S); }
	return !R.IsError() && Out.Num() == N;
}

int32 SandNetSanitizeStamps(TArray<FSandNetStamp>& InOut, float Lx, float Ly, int32 MaxCount)
{
	const int32 N0 = InOut.Num();
	if (InOut.Num() > MaxCount) { InOut.SetNum(MaxCount); }
	InOut.RemoveAll([Lx, Ly](const FSandNetStamp& M)
	{
		const FSandResolvedStamp& S = M.S;
		if (!FMath::IsFinite(S.X) || !FMath::IsFinite(S.Y) || !FMath::IsFinite(S.Radius) || !FMath::IsFinite(S.Volume)) { return true; }
		if ((uint8)S.Kind > (uint8)ESandTool::Pile || S.Radius <= 0.f) { return true; }
		if (S.X < 0.f || S.X > Lx || S.Y < 0.f || S.Y > Ly) { return true; }
		return S.Kind == ESandTool::Dig ? S.Volume > 0.f : S.Volume < 0.f;
	});
	for (FSandNetStamp& M : InOut)
	{
		M.S.Radius = FMath::Min(M.S.Radius, FSandNetLimits::MaxRadius);
		const float Hemi = 2.f / 3.f * UE_PI * M.S.Radius * M.S.Radius * M.S.Radius;
		M.S.Volume = FMath::Clamp(M.S.Volume, -Hemi, Hemi);
	}
	return N0 - InOut.Num();
}

// ---------------------------------------------------------------- bed Δ 코덱
// 메시지 = [uint8 종류][uint32 압축 전 크기][Oodle 압축 본문]
//   종류 0 (Δ):   [uint16 타일 수] ([uint16 타일 번호][int16 × Tile²])…   — Baseline 에 q·QuantM 을 더한다 (방장 · 클라이언트 같은 식)
//   종류 1 (전체): [float × NXc·NYc] 방장 Baseline 그대로 — 늦게 들어온 사람. 방장 Baseline 은 바꾸지 않는다 (다른 클라이언트와 어긋나지 않게)
namespace
{
	constexpr int32 TileN = FSandBedCodec::Tile * FSandBedCodec::Tile;

	void Pack(uint8 Type, const TArray<uint8>& Raw, TArray<uint8>& Out)
	{
		const int32 Bound = FCompression::CompressMemoryBound(NAME_Oodle, Raw.Num());
		Out.SetNumUninitialized(5 + Bound);
		int32 Size = Bound;
		const bool bOk = FCompression::CompressMemory(NAME_Oodle, Out.GetData() + 5, Size, Raw.GetData(), Raw.Num());
		check(bOk);
		Out[0] = Type;
		const uint32 RawN = (uint32)Raw.Num();
		FMemory::Memcpy(Out.GetData() + 1, &RawN, 4);
		Out.SetNum(5 + Size, EAllowShrinking::No);
	}

	bool Unpack(const TArray<uint8>& In, uint8& Type, TArray<uint8>& Raw)
	{
		if (In.Num() < 5) { return false; }
		Type = In[0];
		uint32 RawN = 0; FMemory::Memcpy(&RawN, In.GetData() + 1, 4);
		if (RawN > 64u * 1024u * 1024u) { return false; }
		Raw.SetNumUninitialized((int32)RawN);
		return FCompression::UncompressMemory(NAME_Oodle, Raw.GetData(), (int32)RawN, In.GetData() + 5, In.Num() - 5);
	}
}

void FSandBedCodec::Init(int32 InNXc, int32 InNYc, bool bInPeriodicY, const TArray<float>& Initial)
{
	check(Initial.Num() == InNXc * InNYc);
	NXc = InNXc; NYc = InNYc; bPeriodicY = bInPeriodicY;
	Baseline = Initial;
	if (bPeriodicY) { FMemory::Memcpy(&Baseline[(NYc - 1) * NXc], &Baseline[0], NXc * sizeof(float)); }   // 줄 NY = 줄 0
}

void FSandBedCodec::Encode(const TArray<float>& Bed, bool bAll, TArray<uint8>& Out, TArray<int32>* OutTiles)
{
	Out.Reset();
	if (OutTiles) { OutTiles->Reset(); }
	check(Bed.Num() == NXc * NYc);
	const int32 NTX = NumTilesX(), NTY = NumTilesY();
	if (bAll)
	{
		TArray<uint8> Raw; Raw.SetNumUninitialized(Baseline.Num() * sizeof(float));
		FMemory::Memcpy(Raw.GetData(), Baseline.GetData(), Raw.Num());
		Pack(1, Raw, Out);
		if (OutTiles) { for (int32 t = 0; t < NTX * NTY; ++t) { OutTiles->Add(t); } }
		return;
	}
	TArray<uint8> Raw;
	FMemoryWriter W(Raw);
	uint16 NT = 0; W << NT;   // 나중에 채움
	int16 Q[TileN];
	for (int32 ty = 0; ty < NTY; ++ty)
	for (int32 tx = 0; tx < NTX; ++tx)
	{
		bool bChanged = false;
		FMemory::Memzero(Q, sizeof(Q));
		for (int32 dj = 0; dj < Tile; ++dj)
		{
			const int32 j = ty * Tile + dj; if (j >= NYc) { break; }
			const int32 jSrc = (bPeriodicY && j == NYc - 1) ? 0 : j;   // 주기: 줄 NY 는 줄 0 값
			for (int32 di = 0; di < Tile; ++di)
			{
				const int32 i = tx * Tile + di; if (i >= NXc) { break; }
				const float D = Bed[jSrc * NXc + i] - Baseline[j * NXc + i];
				bChanged |= FMath::Abs(D) > QuantM;
				Q[dj * Tile + di] = (int16)FMath::Clamp(FMath::RoundToInt(D / QuantM), -32767, 32767);
			}
		}
		if (!bChanged) { continue; }
		uint16 Idx = (uint16)(ty * NTX + tx); W << Idx;
		for (int32 k = 0; k < TileN; ++k) { W << Q[k]; }
		for (int32 dj = 0; dj < Tile; ++dj)
		{
			const int32 j = ty * Tile + dj; if (j >= NYc) { break; }
			for (int32 di = 0; di < Tile; ++di)
			{
				const int32 i = tx * Tile + di; if (i >= NXc) { break; }
				Baseline[j * NXc + i] += (float)Q[dj * Tile + di] * QuantM;
			}
		}
		++NT;
		if (OutTiles) { OutTiles->Add(Idx); }
	}
	if (NT == 0) { return; }
	FMemory::Memcpy(Raw.GetData(), &NT, sizeof(NT));
	Pack(0, Raw, Out);
}

bool FSandBedCodec::Decode(const TArray<uint8>& In, TArray<int32>& OutTiles)
{
	OutTiles.Reset();
	uint8 Type = 0; TArray<uint8> Raw;
	if (!Unpack(In, Type, Raw)) { return false; }
	const int32 NTX = NumTilesX(), NTY = NumTilesY();
	if (Type == 1)
	{
		if (Raw.Num() != NXc * NYc * (int32)sizeof(float)) { return false; }
		Baseline.SetNumUninitialized(NXc * NYc);
		FMemory::Memcpy(Baseline.GetData(), Raw.GetData(), Raw.Num());
		for (int32 t = 0; t < NTX * NTY; ++t) { OutTiles.Add(t); }
		return true;
	}
	if (Type != 0) { return false; }
	FMemoryReader R(Raw);
	uint16 NT = 0; R << NT;
	int16 Q[TileN];
	for (int32 n = 0; n < NT; ++n)
	{
		uint16 Idx = 0; R << Idx;
		for (int32 k = 0; k < TileN; ++k) { R << Q[k]; }
		if (R.IsError() || Idx >= NTX * NTY) { return false; }
		const int32 tx = Idx % NTX, ty = Idx / NTX;
		for (int32 dj = 0; dj < Tile; ++dj)
		{
			const int32 j = ty * Tile + dj; if (j >= NYc) { break; }
			for (int32 di = 0; di < Tile; ++di)
			{
				const int32 i = tx * Tile + di; if (i >= NXc) { break; }
				Baseline[j * NXc + i] += (float)Q[dj * Tile + di] * QuantM;
			}
		}
		OutTiles.Add(Idx);
	}
	return !R.IsError();
}

// ---------------------------------------------------------------- 조각
void SandNetSplit(const TArray<uint8>& Msg, int32 MaxBytes, TArray<TArray<uint8>>& OutChunks)
{
	OutChunks.Reset();
	for (int32 Off = 0; Off < Msg.Num(); Off += MaxBytes)
	{
		const int32 N = FMath::Min(MaxBytes, Msg.Num() - Off);
		OutChunks.Emplace(Msg.GetData() + Off, N);
	}
}

bool FSandNetReassembler::Add(uint32 MsgId, uint16 Idx, uint16 Count, const TArray<uint8>& Chunk, TArray<uint8>& OutMsg)
{
	if (!bActive || MsgId != CurMsg)
	{
		if (bActive) { UE_LOG(LogSandNet, Warning, TEXT("조각: 묶음 %u 이 끝나기 전에 %u 이 와서 버림 (%u / %u 조각)"), CurMsg, MsgId, Next, CurCount); }
		bActive = false; Buf.Reset();
		if (Idx != 0) { UE_LOG(LogSandNet, Warning, TEXT("조각: 묶음 %u 을 중간 (%u) 부터 받아 버림"), MsgId, Idx); return false; }
		bActive = true; CurMsg = MsgId; CurCount = Count; Next = 0;
	}
	if (Idx != Next || Count != CurCount)
	{
		UE_LOG(LogSandNet, Warning, TEXT("조각: 묶음 %u 순서 어긋남 (%u 기대, %u 받음) — 버림"), MsgId, Next, Idx);
		bActive = false; Buf.Reset();
		return false;
	}
	Buf.Append(Chunk);
	if (++Next < CurCount) { return false; }
	OutMsg = MoveTemp(Buf);
	Buf.Reset(); bActive = false;
	return true;
}

// ---------------------------------------------------------------- 시계
void FSandNetClock::OnPong(double LocalSendWall, double LocalRecvWall, float HostSim, float LocalSimAtRecv)
{
	Rtt = (float)(LocalRecvWall - LocalSendWall);
	TargetSim = HostSim + 0.5f * Rtt;
	TargetWall = LocalRecvWall;
	ErrorAtPong = TargetSim - LocalSimAtRecv;
	bHave = true;
}

float FSandNetClock::TimeScale(float LocalSim, double NowWall) const
{
	if (!bHave) { return 1.f; }
	const float E = TargetSim + (float)(NowWall - TargetWall) - LocalSim;
	return 1.f + FMath::Clamp(K * E, -MaxScale, MaxScale);
}

bool FSandNetClock::TakeJump(float LocalSim, double NowWall, float& OutTarget)
{
	if (!bHave || bJumpUsed) { return false; }
	bJumpUsed = true;
	const float Target = TargetSim + (float)(NowWall - TargetWall);
	if (FMath::Abs(Target - LocalSim) <= JumpMin) { return false; }
	OutTarget = Target;
	return true;
}

// ---------------------------------------------------------------- 깜빡임 막기
void SandNetTilesUnder(const FSandResolvedStamp& S, float Dx, float Dy, int32 NXc, int32 NYc, bool bPeriodicY, TArray<int32>& OutTiles)
{
	OutTiles.Reset();
	const int32 T = FSandBedCodec::Tile, NTX = FMath::DivideAndRoundUp(NXc, T);
	const int32 I0 = FMath::Max(0, FMath::FloorToInt((S.X - S.Radius) / Dx) - 1), I1 = FMath::Min(NXc - 1, FMath::CeilToInt((S.X + S.Radius) / Dx) + 1);
	const int32 J0 = FMath::FloorToInt((S.Y - S.Radius) / Dy) - 1, J1 = FMath::CeilToInt((S.Y + S.Radius) / Dy) + 1;
	const int32 NYp = NYc - 1;   // 주기 길이 (꼭짓점 줄 NYc−1 == 줄 0)
	auto AddRow = [&](int32 j) { for (int32 tx = I0 / T; tx <= I1 / T; ++tx) { OutTiles.AddUnique((j / T) * NTX + tx); } };
	for (int32 jj = J0; jj <= J1; ++jj)
	{
		int32 j = jj;
		if (bPeriodicY) { j = ((jj % NYp) + NYp) % NYp; }
		else if (j < 0 || j >= NYc) { continue; }
		AddRow(j);
		if (bPeriodicY && j == 0) { AddRow(NYc - 1); }
	}
}
