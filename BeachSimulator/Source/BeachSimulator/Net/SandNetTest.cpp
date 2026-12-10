// mp-01 시험 — 커맨드릿 `-run=SpikeSweep -nettest` (mp-01-impl.md). 시험마다 `NETTEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1

#include "SandNetCore.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "SandGridGpu.h"
#include "RenderingThread.h"
#include "SandNetSession.h"
#include "../UI/BayUndo.h"
#include "../UI/BayAutosave.h"
#include "Engine/World.h"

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

	void RelayPackStamps()
	{
		TArray<FSandNetStamp> In;
		for (int32 k = 0; k < 3; ++k)
		{
			FSandNetStamp M; M.Player = (uint8)(k + 1); M.Seq = 10 + k; M.SimTime = 1.5f * k; M.S.Kind = k == 0 ? ESandTool::Dig : k == 1 ? ESandTool::Pile : ESandTool::Pour;
			M.S.X = 0.5f * k; M.S.Y = -0.25f * k; M.S.Radius = 0.1f + k; M.S.Volume = k == 0 ? -2e-4f : 3e-4f; In.Add(M);
		}
		TArray<uint8> Buf; SandNetPackStamps(In, Buf);
		TArray<FSandNetStamp> Out; bool bOk = SandNetUnpackStamps(Buf, Out) && Out.Num() == In.Num();
		for (int32 k = 0; bOk && k < In.Num(); ++k)
		{
			const FSandNetStamp& A = In[k]; const FSandNetStamp& B = Out[k];
			bOk = A.Player == B.Player && A.Seq == B.Seq && A.SimTime == B.SimTime && A.S.Kind == B.S.Kind && A.S.X == B.S.X && A.S.Y == B.S.Y && A.S.Radius == B.S.Radius && A.S.Volume == B.S.Volume;
		}
		TArray<uint8> Bad = { 0xff, 0xff, 0xff, 0x7f, 1, 2 }; TArray<FSandNetStamp> Junk;
		const bool bRejects = !SandNetUnpackStamps(Bad, Junk);
		Report(TEXT("RelayPackStamps"), bOk && bRejects, FString::Printf(TEXT("%d B · 깨진 묶음 거부 %d"), Buf.Num(), (int32)bRejects));
	}

	void SanitizeStamps()
	{
		// 방장이 클라이언트 명령을 그대로 믿지 않는다 (리뷰 #1): NaN · 범위 밖 · 이상한 종류는 버리고, 반지름 · 부피는 상한, 개수 상한
		auto Mk = [](ESandTool K, float X, float Y, float R, float V) { FSandNetStamp M; M.S.Kind = K; M.S.X = X; M.S.Y = Y; M.S.Radius = R; M.S.Volume = V; return M; };
		TArray<FSandNetStamp> A;
		A.Add(Mk(ESandTool::Dig, 5.f, 5.f, 0.2f, -1e-3f));                 // 정상
		A.Add(Mk(ESandTool::Dig, NAN, 5.f, 0.2f, -1e-3f));                 // NaN
		A.Add(Mk(ESandTool::Pile, 5.f, 5.f, 1e6f, 1e6f));                  // 반지름 · 부피 상한
		A.Add(Mk((ESandTool)7, 5.f, 5.f, 0.2f, 0.f));                      // 종류 밖
		A.Add(Mk(ESandTool::Pour, -50.f, 5.f, 0.2f, 1e-4f));               // 격자 밖
		A.Add(Mk(ESandTool::Dig, 5.f, 5.f, 0.2f, +1e-3f));                 // 파기인데 부피 +
		const int32 Dropped = SandNetSanitizeStamps(A, 30.f, 12.f, 64);
		const float R2 = A.Num() >= 2 ? A[1].S.Radius : -1.f, V2 = A.Num() >= 2 ? A[1].S.Volume : -1.f;
		const bool bClamp = R2 == FSandNetLimits::MaxRadius && V2 <= 2.f / 3.f * UE_PI * R2 * R2 * R2 + 1e-6f;
		TArray<FSandNetStamp> Many; Many.Init(Mk(ESandTool::Dig, 5.f, 5.f, 0.2f, -1e-4f), 1000);
		const int32 DroppedMany = SandNetSanitizeStamps(Many, 30.f, 12.f, 64);
		Report(TEXT("SanitizeStamps"), Dropped == 4 && A.Num() == 2 && bClamp && Many.Num() == 64 && DroppedMany == 936, FString::Printf(TEXT("버림 %d · 남음 %d · R %.2f V %.4f · 많은 묶음 %d"), Dropped, A.Num(), R2, V2, Many.Num()));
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

	void ChunkAckOnly()
	{
		// 방장이 bed 변화 없이 확인 번호만 보낼 때 = 빈 조각 하나. 재조립기가 빈 묶음으로 끝내야 클라이언트가 확인을 처리한다
		FSandNetReassembler Re; TArray<uint8> Out = { 9 };
		const bool bDone = Re.Add(7, 0, 1, TArray<uint8>(), Out);
		TArray<uint8> Big; Big.SetNumZeroed(40000); TArray<TArray<uint8>> Ch; SandNetSplit(Big, 16 * 1024, Ch);
		bool bNext = false; TArray<uint8> Out2;
		for (int32 k = 0; k < Ch.Num(); ++k) { bNext = Re.Add(8, (uint16)k, (uint16)Ch.Num(), Ch[k], Out2); }
		Report(TEXT("ChunkAckOnly"), bDone && Out.Num() == 0 && bNext && Out2.Num() == Big.Num(), FString::Printf(TEXT("빈 묶음 %d · 다음 묶음 %d B"), (int32)bDone, Out2.Num()));
	}

	void ClockJumpOnce()
	{
		// 늦은 접속: 처음 pong 에서 차이가 크면 한 번 뛰고 (±2 % 로는 수천 초), 그 뒤는 배율만
		FSandNetClock Clk; float J = 0.f;
		const bool bNone = !Clk.TakeJump(0.f, 0.0, J);                 // pong 전
		Clk.OnPong(10.0, 10.1, 300.f, 2.f);                              // 방장 300 s · 나 2 s · RTT 0.1
		const bool bJump = Clk.TakeJump(2.f, 10.2, J);                  // 목표 300 + 0.05 + 0.1
		const bool bOk1 = bJump && FMath::Abs(J - 300.15f) < 1e-3f;
		const bool bOnce = !Clk.TakeJump(2.f, 10.2, J);
		FSandNetClock Small; float J2 = 0.f; Small.OnPong(0.0, 0.1, 5.1f, 5.f);   // 차 0.15 s — 배율로 따라잡음
		const bool bSmall = !Small.TakeJump(5.f, 0.1, J2);
		Report(TEXT("ClockJumpOnce"), bNone && bOk1 && bOnce && bSmall, FString::Printf(TEXT("뜀 %d → %.3f · 두 번째 %d · 작은 차 %d"), (int32)bJump, J, (int32)!bOnce, (int32)!bSmall));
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
	// ---------------------------------------------------------------- Task 2: GPU bed 리드백 · 패치 업로드
	FSandGridGpuInit DryGrid(int32 NX, int32 NY, float Dx, bool bPeriodic)
	{
		FSandGridGpuInit In;
		In.NX = NX; In.NY = NY; In.Dx = In.Dy = Dx; In.bGround = false; In.bMorph = false; In.bPeriodicY = bPeriodic;
		In.BCorner.SetNum((NX + 1) * (NY + 1));
		for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i) { In.BCorner[j * (NX + 1) + i] = 0.5f + 0.05f * i * Dx; }   // 물 없는 경사
		In.W.SetNum(NX * NY); In.HU.Init(0.f, NX * NY); In.HV.Init(0.f, NX * NY);
		for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i) { In.W[j * NX + i] = 0.5f + 0.05f * (i + 0.5f) * Dx; }
		return In;
	}

	void GridSetSimTime()
	{
		FSandGridGpu G; G.Init(DryGrid(64, 32, 0.05f, false));
		G.Advance(0.01f, 64); FlushRenderingCommands();
		float T0 = 0.f; G.DownloadTime(&T0);
		G.SetSimTime(300.f);
		G.Advance(0.01f, 64); FlushRenderingCommands();
		float T1 = 0.f; G.DownloadTime(&T1);
		Report(TEXT("GridSetSimTime"), FMath::Abs(T0 - 0.01f) < 1e-4f && FMath::Abs(T1 - 300.01f) < 1e-3f, FString::Printf(TEXT("%.4f → %.4f"), T0, T1));
	}

	void GpuBedRoundTrip()
	{
		FSandGridGpu G; G.Init(DryGrid(64, 32, 0.05f, false));
		TArray<float> Sync; G.DownloadBed(Sync);
		G.RequestBed();
		TArray<float> Async; bool bGot = false;
		for (int32 n = 0; n < 10 && !bGot; ++n) { G.StepFixed(1e-3f, 1); FlushRenderingCommands(); bGot = G.PollBed(Async); }
		Report(TEXT("GpuBedRoundTrip"), bGot && Async == Sync, FString::Printf(TEXT("받음 %d · %d / %d 점"), bGot, Async.Num(), Sync.Num()));
	}

	void UploadPatch()
	{
		const int32 NX = 64, NY = 32, NXc = NX + 1, T = FSandBedCodec::Tile;
		FSandGridGpu G; G.Init(DryGrid(NX, NY, 0.05f, false));
		TArray<float> B0; G.DownloadBed(B0);
		TArray<float> Tgt = B0;
		for (int32 j = 0; j < T; ++j) for (int32 i = T; i < 2 * T; ++i) { Tgt[j * NXc + i] += 0.1f; }   // 타일 1 (tx 1, ty 0)
		G.UploadBedPatch(Tgt, { 1 }, T);
		G.StepFixed(1e-3f, 1);
		TArray<float> B1; G.DownloadBed(B1);
		float MaxIn = 0.f, MaxOut = 0.f;
		for (int32 c = 0; c < B1.Num(); ++c)
		{
			const int32 i = c % NXc, j = c / NXc;
			const bool bIn = j < T && i >= T && i < 2 * T;
			(bIn ? MaxIn : MaxOut) = FMath::Max(bIn ? MaxIn : MaxOut, FMath::Abs(B1[c] - Tgt[c]));
		}
		Report(TEXT("UploadPatch"), B1.Num() == Tgt.Num() && MaxIn < 1e-5f && MaxOut < 1e-6f, FString::Printf(TEXT("타일 안 최대 차 %.2e · 밖 %.2e"), MaxIn, MaxOut));
	}

	void UploadDerived()
	{
		// 마른 칸의 수면 w = 칸 바닥 (수심 0). 업로드한 바닥을 칸 값 (w · BSort) 도 따라가야 한다 — 스탬프 경로와 같게
		const int32 NX = 64, NY = 32, NXc = NX + 1, T = FSandBedCodec::Tile;
		FSandGridGpu G; G.Init(DryGrid(NX, NY, 0.05f, false));
		TArray<float> B0; G.DownloadBed(B0);
		TArray<float> Tgt = B0;
		for (int32 j = 0; j < T; ++j) for (int32 i = T; i < 2 * T; ++i) { Tgt[j * NXc + i] += 0.1f; }
		G.UploadBedPatch(Tgt, { 1 }, T);
		G.StepFixed(1e-3f, 1);
		TArray<float> W, HU, HV; G.Download(W, HU, HV);
		float MaxD = 0.f;
		for (int32 j = 1; j < T - 2; ++j) for (int32 i = T + 1; i < 2 * T - 2; ++i)   // 타일 안쪽 칸
		{
			const int32 c = j * NXc + i;
			const float Bm = 0.25f * (Tgt[c] + Tgt[c + 1] + Tgt[c + NXc] + Tgt[c + NXc + 1]);
			MaxD = FMath::Max(MaxD, FMath::Abs(W[j * NX + i] - Bm));
		}
		Report(TEXT("UploadDerived"), MaxD < 1e-4f, FString::Printf(TEXT("타일 안 마른 칸 |w − 칸 바닥| 최대 %.2e m"), MaxD));
	}

	void UploadPeriodicRow()
	{
		const int32 NX = 64, NY = 32, NXc = NX + 1, T = FSandBedCodec::Tile;
		FSandGridGpu G; G.Init(DryGrid(NX, NY, 0.05f, true));
		TArray<float> B0; G.DownloadBed(B0);
		TArray<float> Tgt = B0;
		for (int32 i = 0; i < T; ++i) { Tgt[i] += 0.1f; }   // 줄 0 만 (줄 NY 는 그대로 둔 입력)
		G.UploadBedPatch(Tgt, { 0 }, T);
		G.StepFixed(1e-3f, 1);
		TArray<float> B1; G.DownloadBed(B1);
		float MaxD = 0.f; for (int32 i = 0; i < T; ++i) { MaxD = FMath::Max(MaxD, FMath::Abs(B1[NY * NXc + i] - B1[i])); }
		const float Up = B1.Num() > 0 ? B1[3] - B0[3] : 0.f;
		Report(TEXT("UploadPeriodicRow"), MaxD < 1e-6f && FMath::Abs(Up - 0.1f) < 1e-5f, FString::Printf(TEXT("줄 NY − 줄 0 최대 %.2e · 줄 0 올라감 %.4f"), MaxD, Up));
	}
}

namespace SandNetTest
{
	// ---------------------------------------------------------------- ui-02 t3: 되돌리기 고리 · 멀티 (설계 §3.2)
	void UndoRingLogic()
	{
		// 슬롯 11 → 되돌리기 10 단계. 11 번 사용 → 11 번 되돌리기 중 10 번. 다시하기 10 번. 새 사용이 다시하기를 비움. 칸은 늘 서로 다름
		FBayUndoRing R; R.Init(11);
		FString Why;
		auto Distinct = [&R](int32 Cap, int32 Res) { return Cap != Res && Cap >= 0 && Res >= 0 && Cap < R.NumSlots() && Res < R.NumSlots(); };
		for (int32 k = 0; k < 11; ++k) { const int32 S = R.PeekPush(); if (S < 0) { Why += TEXT("push −1 "); } R.CommitPush(S); }
		if (R.UndoDepth() != 10) { Why += FString::Printf(TEXT("11 번 뒤 깊이 %d "), R.UndoDepth()); }
		int32 NUndo = 0, NRedo = 0;
		for (int32 k = 0; k < 11; ++k)
		{
			int32 C, S;
			if (!R.PeekUndo(C, S)) { continue; }
			if (!Distinct(C, S)) { Why += FString::Printf(TEXT("되돌리기 칸 %d/%d "), C, S); }
			R.CommitUndo(C); ++NUndo;
		}
		for (int32 k = 0; k < 11; ++k)
		{
			int32 C, S;
			if (!R.PeekRedo(C, S)) { continue; }
			if (!Distinct(C, S)) { Why += FString::Printf(TEXT("다시하기 칸 %d/%d "), C, S); }
			R.CommitRedo(C); ++NRedo;
		}
		int32 C0, S0; R.PeekUndo(C0, S0); R.CommitUndo(C0);   // 하나 되돌리고 새 사용 → 다시하기 0
		R.CommitPush(R.PeekPush());
		const bool bCleared = R.RedoDepth() == 0 && R.UndoDepth() == 10;
		FBayUndoRing Off; Off.Init(1);
		const bool bOff = Off.PeekPush() == -1 && Off.MaxDepth() == 0;
		Report(TEXT("UndoRingLogic"), Why.IsEmpty() && NUndo == 10 && NRedo == 10 && bCleared && bOff, FString::Printf(TEXT("되돌리기 %d · 다시하기 %d · 새 사용 뒤 %d/%d · 1 칸 꺼짐 %d %s"), NUndo, NRedo, R.UndoDepth(), R.RedoDepth(), (int32)bOff, *Why));
	}

	void UndoDisabledWithClient()
	{
		// 가짜 방장 세션 (relay 없는 손님) — 손님 1 → 되돌리기 · 상태 적용 안 됨 + 이유, 고리 비움. 손님 0 → 새 뜨기부터 다시 됨. 손님 모드 → 안 됨
		FSandGridGpu G; G.Init(DryGrid(64, 32, 0.05f, false));
		UWorld* W = UWorld::CreateWorld(EWorldType::None, false);
		FString Why; bool bOk = true;
		auto Fail = [&](const FString& M) { bOk = false; Why += M; };
		{
			FSandNetSession S(ESandNetMode::Host, *W, G, 0.05f, 0.05f, false, 0u, [](const FSandResolvedStamp&) {});
			FBayUndoRing R; R.Init(11);
			int32 NCleared = 0;
			const FDelegateHandle H = BayClearUndoOnJoin(S, R, [&NCleared]() { ++NCleared; });   // SandWaves 와 같은 연결
			for (int32 k = 0; k < 3; ++k) { R.CommitPush(R.PeekPush()); }
			FBayUndoGate Gt; Gt.bReady = true; Gt.Net = &S;
			FText T;
			const bool bSolo = BayUndoAllowed(Gt, T) && BayNetAllowsApply(&S, T) && R.UndoDepth() == 3;
			S.TestAddFakeClient();
			FText Tu, Ta;
			const bool bUndo1 = BayUndoAllowed(Gt, Tu), bApply1 = BayNetAllowsApply(&S, Ta);
			const int32 Depth1 = R.UndoDepth();
			S.TestRemoveFakeClients();
			FText T2;
			const bool bUndo0 = BayUndoAllowed(Gt, T2);
			const int32 Depth0 = R.UndoDepth();   // 나가도 예전 기록은 안 돌아옴
			R.CommitPush(R.PeekPush());
			S.OnClientJoined.Remove(H);
			if (!bSolo) { Fail(TEXT("혼자인데 안 됨 ")); }
			if (S.NumClients() != 0) { Fail(TEXT("손님 안 빠짐 ")); }
			if (bUndo1 || Tu.IsEmpty()) { Fail(TEXT("손님 1 인데 되돌리기 됨 ")); }
			if (bApply1 || Ta.IsEmpty()) { Fail(TEXT("손님 1 인데 적용 됨 ")); }
			if (Depth1 != 0 || NCleared != 1) { Fail(FString::Printf(TEXT("들어올 때 고리 %d (비움 %d 번) "), Depth1, NCleared)); }
			if (!bUndo0 || Depth0 != 0 || R.UndoDepth() != 1) { Fail(FString::Printf(TEXT("손님 0 → 허용 %d · 깊이 %d → 새 뜨기 %d "), bUndo0, Depth0, R.UndoDepth())); }
			Why += FString::Printf(TEXT("[이유 '%s' / '%s'] "), *Tu.ToString(), *Ta.ToString());
		}
		{
			FSandNetSession C(ESandNetMode::Client, *W, G, 0.05f, 0.05f, false, 0u, [](const FSandResolvedStamp&) {});
			FBayUndoGate Gt; Gt.bReady = true; Gt.Net = &C;
			FText Tu, Ta;
			if (BayUndoAllowed(Gt, Tu) || BayNetAllowsApply(&C, Ta)) { Fail(TEXT("손님 모드인데 됨 ")); }
		}
		W->DestroyWorld(false);
		Report(TEXT("UndoDisabledWithClient"), bOk, Why);
	}

	void ClientLeaveSaves()
	{
		// ui-02 t5 (설계 §3.1): 가짜 방장 세션 — 손님 나감 → 저장 요청 1 회 → 자동 저장 시계가 다음 Tick 에 저장 (손님 있는 방장도 — bAllowWithGuests).
		//   누르는 중이면 뗀 뒤 · 멈춤 중이어도 · 두 번째 Tick 은 없음. 손님 모드 세션은 연결 안 됨 (손님은 저장 안 함)
		FSandGridGpu G; G.Init(DryGrid(64, 32, 0.05f, false));
		UWorld* W = UWorld::CreateWorld(EWorldType::None, false);
		FString Why; bool bOk = true;
		auto Fail = [&](const FString& M) { bOk = false; Why += M; };
		{
			FSandNetSession S(ESandNetMode::Host, *W, G, 0.05f, 0.05f, false, 0u, [](const FSandResolvedStamp&) {});
			FBayAutosaveClock C;
			int32 NReq = 0;
			const FDelegateHandle H = BayAutosaveOnGuestLeave(S, [&NReq, &C]() { ++NReq; C.RequestGuestLeft(); });
			FBayAutosaveInput In; In.IntervalSec = 600.0;
			S.TestAddFakeClient();
			S.TestAddFakeClient();
			const EBayAutosaveReason R0 = C.Tick(0.016, In);   // 들어오기만 — 저장 없음
			S.TestRemoveFakeClients();                         // 둘 나감 → 요청 2 · 저장은 한 번
			const int32 NReq1 = NReq;
			In.bToolHeld = true;
			const EBayAutosaveReason R1 = C.Tick(0.016, In);   // 누르는 중 — 미룸
			In.bToolHeld = false;
			const EBayAutosaveReason R2 = C.Tick(0.016, In);   // 뗌 — 저장
			const EBayAutosaveReason R3 = C.Tick(0.016, In);   // 한 번만
			S.TestAddFakeClient();
			S.TestRemoveFakeClients();
			In.bSimRunning = false;                            // 멈춤 중 (메뉴) — 손님 퇴장 저장은 함
			const EBayAutosaveReason R4 = C.Tick(0.016, In);
			S.OnClientLeft.Remove(H);
			if (!H.IsValid()) { Fail(TEXT("방장인데 연결 안 됨 ")); }
			if (NReq1 != 2 || NReq != 3) { Fail(FString::Printf(TEXT("요청 %d · %d (기대 2 · 3) "), NReq1, NReq)); }
			if (R0 != EBayAutosaveReason::None) { Fail(TEXT("들어올 때 저장 ")); }
			if (R1 != EBayAutosaveReason::None) { Fail(TEXT("누르는 중 저장 ")); }
			if (R2 != EBayAutosaveReason::GuestLeft) { Fail(FString::Printf(TEXT("뗀 뒤 %d "), (int32)R2)); }
			if (R3 != EBayAutosaveReason::None) { Fail(TEXT("두 번 저장 ")); }
			if (R4 != EBayAutosaveReason::GuestLeft) { Fail(FString::Printf(TEXT("멈춤 중 퇴장 %d "), (int32)R4)); }
			Why += FString::Printf(TEXT("[요청 %d · 저장 %d 번 (손님 둘 나감 → 1 · 하나 나감 → 1)] "), NReq, C.GetNumFired());
			if (C.GetNumFired() != 2) { Fail(TEXT("저장 횟수 ")); }
		}
		{
			FSandNetSession Cl(ESandNetMode::Client, *W, G, 0.05f, 0.05f, false, 0u, [](const FSandResolvedStamp&) {});
			int32 NReq = 0;
			const FDelegateHandle H = BayAutosaveOnGuestLeave(Cl, [&NReq]() { ++NReq; });
			Cl.OnClientLeft.Broadcast();
			if (H.IsValid() || NReq != 0) { Fail(FString::Printf(TEXT("손님 모드 연결 %d · 요청 %d "), H.IsValid(), NReq)); }
		}
		W->DestroyWorld(false);
		Report(TEXT("ClientLeaveSaves"), bOk, Why);
	}
}

int32 RunSandNetTest(const FString& Params)
{
	using namespace SandNetTest;
	NFail = 0;
	StampRoundTrip();
	RelayPackStamps();
	SanitizeStamps();
	BedCodecRoundTrip();
	BedCodecSkipsQuiet();
	BedCodecNoDrift();
	BedCodecPeriodicRow();
	BedCodecAll();
	ChunkReassemble();
	ChunkReassembleInterleave();
	ChunkAckOnly();
	ClockConverges();
	ClockClamped();
	ClockJumpOnce();
	TilesUnder();
	GpuBedRoundTrip();
	UploadPatch();
	UploadDerived();
	UploadPeriodicRow();
	GridSetSimTime();
	UndoRingLogic();
	UndoDisabledWithClient();
	ClientLeaveSaves();   // ui-02 t5
	UE_LOG(LogSandNetTest, Display, TEXT("NETTEST 끝: 실패 %d"), NFail);
	return NFail > 0 ? 1 : 0;
}
