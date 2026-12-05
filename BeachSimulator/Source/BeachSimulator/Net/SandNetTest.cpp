// mp-01 시험 — 커맨드릿 `-run=SpikeSweep -nettest` (mp-01-impl.md). 시험마다 `NETTEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1

#include "SandNetCore.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandNetTest, Log, All);

namespace SandNetTest
{
	int32 NFail = 0;
	void Report(const TCHAR* Name, bool bOk, const FString& Why = FString())
	{
		if (bOk) { UE_LOG(LogSandNetTest, Display, TEXT("NETTEST %s PASS"), Name); }
		else { ++NFail; UE_LOG(LogSandNetTest, Error, TEXT("NETTEST %s FAIL %s"), Name, *Why); }
	}

	TArray<float> Slope(int32 NXc, int32 NYc, float Dx)
	{
		TArray<float> B; B.SetNumUninitialized(NXc * NYc);
		for (int32 j = 0; j < NYc; ++j) { for (int32 i = 0; i < NXc; ++i) { B[j * NXc + i] = 0.02f * i * Dx - 0.3f; } }
		return B;
	}

	void StampRoundTrip()
	{
		FSandNetStamp A; A.Player = 3; A.Seq = 123456; A.SimTime = 42.5f; A.S.Kind = ESandTool::Pour; A.S.X = 1.25f; A.S.Y = -2.5f; A.S.Radius = 0.2f; A.S.Volume = 3.5e-4f;
		TArray<uint8> Buf; { FMemoryWriter W(Buf); W << A; }
		FSandNetStamp B; { FMemoryReader R(Buf); R << B; }
		const bool bOk = Buf.Num() > 0 && A.Player == B.Player && A.Seq == B.Seq && A.SimTime == B.SimTime && A.S.Kind == B.S.Kind
			&& A.S.X == B.S.X && A.S.Y == B.S.Y && A.S.Radius == B.S.Radius && A.S.Volume == B.S.Volume;
		Report(TEXT("StampRoundTrip"), bOk, FString::Printf(TEXT("%d B"), Buf.Num()));
	}

	void BedCodecRoundTrip()
	{
		const int32 NXc = 129, NYc = 65; const float Dx = 0.05f;
		TArray<float> Bed = Slope(NXc, NYc, Dx);
		FSandBedCodec H, C; H.Init(NXc, NYc, false, Bed); C.Init(NXc, NYc, false, Bed);
		for (int32 j = 0; j < NYc; ++j) for (int32 i = 0; i < NXc; ++i)
		{
			const float R2 = FMath::Square(i * Dx - 3.2f) + FMath::Square(j * Dx - 1.6f);
			if (R2 < 0.09f) { Bed[j * NXc + i] -= 0.05f * (1.f - R2 / 0.09f); }
		}
		TArray<uint8> Msg; TArray<int32> TH, TC;
		H.Encode(Bed, false, Msg, &TH);
		const bool bDec = C.Decode(Msg, TC);
		float MaxD = 0.f; for (int32 k = 0; k < Bed.Num(); ++k) { MaxD = FMath::Max(MaxD, FMath::Abs(C.Baseline.IsValidIndex(k) ? C.Baseline[k] - Bed[k] : 1.f)); }
		Report(TEXT("BedCodecRoundTrip"), bDec && TH.Num() > 0 && TH == TC && MaxD <= 0.00025f + 1e-6f,
			FString::Printf(TEXT("decode %d · 타일 %d/%d · 최대 차 %.6f m · %d B"), bDec, TH.Num(), TC.Num(), MaxD, Msg.Num()));
	}

	void BedCodecSkipsQuiet()
	{
		const int32 NXc = 129, NYc = 65;
		TArray<float> Bed = Slope(NXc, NYc, 0.05f);
		FSandBedCodec H; H.Init(NXc, NYc, false, Bed);
		for (float& B : Bed) { B += 0.0004f; }
		TArray<uint8> Msg; TArray<int32> T;
		H.Encode(Bed, false, Msg, &T);
		Report(TEXT("BedCodecSkipsQuiet"), T.Num() == 0 && Msg.Num() == 0, FString::Printf(TEXT("타일 %d · %d B"), T.Num(), Msg.Num()));
	}

	void BedCodecNoDrift()
	{
		const int32 NXc = 65, NYc = 33;
		TArray<float> Bed = Slope(NXc, NYc, 0.05f);
		FSandBedCodec H, C; H.Init(NXc, NYc, false, Bed); C.Init(NXc, NYc, false, Bed);
		FRandomStream Rng(7);
		bool bOk = true;
		for (int32 n = 0; n < 1000 && bOk; ++n)
		{
			for (int32 m = 0; m < 20; ++m) { Bed[Rng.RandRange(0, Bed.Num() - 1)] += Rng.FRandRange(-0.0003f, 0.0003f); }
			TArray<uint8> Msg; TArray<int32> T;
			H.Encode(Bed, false, Msg, nullptr);
			if (Msg.Num() > 0) { bOk = C.Decode(Msg, T); }
			bOk = bOk && H.Baseline.Num() == C.Baseline.Num() && FMemory::Memcmp(H.Baseline.GetData(), C.Baseline.GetData(), H.Baseline.Num() * sizeof(float)) == 0;
		}
		float MaxD = 0.f; for (int32 k = 0; k < Bed.Num() && k < H.Baseline.Num(); ++k) { MaxD = FMath::Max(MaxD, FMath::Abs(H.Baseline[k] - Bed[k])); }
		Report(TEXT("BedCodecNoDrift"), bOk && H.Baseline.Num() == Bed.Num() && MaxD <= FSandBedCodec::QuantM + 1e-6f, FString::Printf(TEXT("같음 %d · 방장 baseline 과 bed 최대 차 %.6f"), bOk, MaxD));
	}

	void BedCodecPeriodicRow()
	{
		const int32 NXc = 33, NYc = 33;
		TArray<float> Bed = Slope(NXc, NYc, 0.05f);
		FSandBedCodec H, C; H.Init(NXc, NYc, true, Bed); C.Init(NXc, NYc, true, Bed);
		for (int32 i = 0; i < NXc; ++i) { Bed[i] += 0.01f; }   // 줄 0 만 (줄 NYc−1 은 그대로)
		TArray<uint8> Msg; TArray<int32> T;
		H.Encode(Bed, false, Msg, nullptr);
		const bool bDec = C.Decode(Msg, T);
		bool bSame = C.Baseline.Num() == Bed.Num();
		float Up = 0.f;
		if (bSame)
		{
			bSame = FMemory::Memcmp(&C.Baseline[0], &C.Baseline[(NYc - 1) * NXc], NXc * sizeof(float)) == 0;
			Up = C.Baseline[5] - (0.02f * 5 * 0.05f - 0.3f);
		}
		Report(TEXT("BedCodecPeriodicRow"), bDec && bSame && FMath::Abs(Up - 0.01f) <= 0.00025f + 1e-6f, FString::Printf(TEXT("decode %d · 줄 0 == 줄 NY %d · 올라간 값 %.5f"), bDec, bSame, Up));
	}

	void BedCodecAll()
	{
		const int32 NXc = 129, NYc = 65;
		TArray<float> Bed = Slope(NXc, NYc, 0.05f);
		FSandBedCodec H, C; H.Init(NXc, NYc, false, Bed);
		TArray<float> Zero; Zero.SetNumZeroed(Bed.Num()); C.Init(NXc, NYc, false, Zero);   // 클라이언트는 아무것도 모름 (늦은 접속)
		TArray<uint8> Msg; TArray<int32> T, TC;
		H.Encode(Bed, true, Msg, &T);
		const bool bDec = C.Decode(Msg, TC);
		float MaxD = 0.f; for (int32 k = 0; k < Bed.Num() && k < C.Baseline.Num(); ++k) { MaxD = FMath::Max(MaxD, FMath::Abs(C.Baseline[k] - Bed[k])); }
		Report(TEXT("BedCodecAll"), bDec && T.Num() == H.NumTilesX() * H.NumTilesY() && MaxD <= 0.00025f + 1e-6f, FString::Printf(TEXT("타일 %d / %d · 최대 차 %.6f · %d B"), T.Num(), H.NumTilesX() * H.NumTilesY(), MaxD, Msg.Num()));
	}

	TArray<uint8> Bytes(int32 N, uint8 Seed) { TArray<uint8> A; A.SetNumUninitialized(N); for (int32 k = 0; k < N; ++k) { A[k] = (uint8)(k * 31 + Seed); } return A; }

	void ChunkReassemble()
	{
		const TArray<uint8> Msg = Bytes(50000, 1);
		TArray<TArray<uint8>> Ch; SandNetSplit(Msg, 16384, Ch);
		FSandNetReassembler R; TArray<uint8> Out; int32 NTrue = 0;
		for (int32 k = 0; k < Ch.Num(); ++k) { NTrue += R.Add(7, (uint16)k, (uint16)Ch.Num(), Ch[k], Out) ? (k == Ch.Num() - 1 ? 1 : 100) : 0; }
		bool bMax = true; for (const TArray<uint8>& C : Ch) { bMax &= C.Num() <= 16384; }
		Report(TEXT("ChunkReassemble"), Ch.Num() == 4 && bMax && NTrue == 1 && Out == Msg, FString::Printf(TEXT("조각 %d · 완성 %d · 같음 %d"), Ch.Num(), NTrue, Out == Msg));
	}

	void ChunkReassembleInterleave()
	{
		const TArray<uint8> A = Bytes(40000, 1), B = Bytes(20000, 2);
		TArray<TArray<uint8>> CA, CB; SandNetSplit(A, 16384, CA); SandNetSplit(B, 16384, CB);
		FSandNetReassembler R; TArray<uint8> Out;
		const bool b0 = R.Add(1, 0, (uint16)CA.Num(), CA[0], Out);
		const bool b1 = R.Add(2, 0, (uint16)CB.Num(), CB[0], Out);
		const bool b2 = CB.Num() == 2 && R.Add(2, 1, 2, CB[1], Out);
		Report(TEXT("ChunkReassembleInterleave"), !b0 && !b1 && b2 && Out == B, FString::Printf(TEXT("%d %d %d · B 같음 %d"), b0, b1, b2, Out == B));
	}

	void ClockConverges()
	{
		FSandNetClock Clk;
		const double Dt = 1.0 / 60.0, Rtt = 0.1;
		double Wall = 0.0; float ClientSim = 0.f;
		double NextPing = 0.0; double PendingRecv = -1.0, PendingSend = 0.0; float PendingHost = 0.f;
		float MaxLate = 0.f;
		for (int32 n = 0; n < 60 * 60; ++n)
		{
			Wall += Dt;
			if (PendingRecv >= 0.0 && Wall >= PendingRecv) { Clk.OnPong(PendingSend, Wall, PendingHost, ClientSim); PendingRecv = -1.0; }
			if (Wall >= NextPing) { PendingSend = Wall; PendingHost = (float)(Wall + Rtt / 2); PendingRecv = Wall + Rtt; NextPing += 1.0; }   // 방장 sim = 벽시계
			ClientSim += (float)(0.99 * Dt) * Clk.TimeScale(ClientSim, Wall);
			if (Wall > 50.0) { MaxLate = FMath::Max(MaxLate, FMath::Abs((float)Wall - ClientSim)); }
		}
		Report(TEXT("ClockConverges"), MaxLate < 0.05f, FString::Printf(TEXT("마지막 10 s 최대 |e| %.4f s"), MaxLate));
	}

	void ClockClamped()
	{
		FSandNetClock Clk;
		Clk.OnPong(0.0, 0.0, 10.f, 0.f);
		const float S = Clk.TimeScale(0.f, 0.0), S2 = Clk.TimeScale(20.f, 0.0);
		Report(TEXT("ClockClamped"), S == 1.02f && S2 == 0.98f, FString::Printf(TEXT("%.4f · %.4f"), S, S2));
	}

	void TilesUnder()
	{
		const int32 NXc = 129, NYc = 65, NTX = FMath::DivideAndRoundUp(NXc, FSandBedCodec::Tile);
		FSandResolvedStamp S; S.X = 0.8f; S.Y = 0.4f; S.Radius = 0.2f;
		TArray<int32> T; SandNetTilesUnder(S, 0.05f, 0.05f, NXc, NYc, false, T);
		const bool b1 = T.Num() == 2 && T.Contains(0) && T.Contains(1);
		S.X = 3.f; S.Y = 0.01f;
		TArray<int32> T2; SandNetTilesUnder(S, 0.05f, 0.05f, NXc, NYc, true, T2);
		const int32 Tx = FMath::FloorToInt(3.f / 0.05f) / FSandBedCodec::Tile;
		const bool b2 = T2.Contains(Tx) && T2.Contains(3 * NTX + Tx);   // 줄 0 근처 → 주기라 줄 60–63 (타일 줄 3) 도
		Report(TEXT("TilesUnder"), b1 && b2, FString::Printf(TEXT("가장자리 %d (%d 개) · 주기 %d (%d 개)"), b1, T.Num(), b2, T2.Num()));
	}
}

int32 RunSandNetTest(const FString& Params)
{
	using namespace SandNetTest;
	NFail = 0;
	StampRoundTrip();
	BedCodecRoundTrip();
	BedCodecSkipsQuiet();
	BedCodecNoDrift();
	BedCodecPeriodicRow();
	BedCodecAll();
	ChunkReassemble();
	ChunkReassembleInterleave();
	ClockConverges();
	ClockClamped();
	TilesUnder();
	UE_LOG(LogSandNetTest, Display, TEXT("NETTEST 끝: 실패 %d"), NFail);
	return NFail > 0 ? 1 : 0;
}
