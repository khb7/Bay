// ui-02 t1 시험 — 커맨드릿 `-run=SpikeSweep -savetest` (ui-02-impl.md Task 1). 항목마다 `SAVETEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1.
// 정확 재개 (Global Constraints): 고정 Δt (StepFixed) 로 돈 두 격자 (-nest 바깥 · 안쪽) 를 떠서 복원 → 진행한 결과가 뜨지 않은 실행과 Download · DownloadBed · DownloadGround · DownloadTime 바이트 동일

#include "SandGridGpu.h"
#include "RenderingThread.h"
#include "HAL/IConsoleManager.h"
#include "../Play/SandWaves.h"
#include "../Play/EnvironmentClock.h"
#include "../UI/BayBeachState.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include <algorithm>

DEFINE_LOG_CATEGORY_STATIC(LogSandSaveTest, Log, All);

namespace SandSaveTest
{
	int32 NFail = 0;
	void Report(const TCHAR* Name, bool bOk, const FString& Why = FString())
	{
		if (bOk) { UE_LOG(LogSandSaveTest, Display, TEXT("SAVETEST %s PASS %s"), Name, *Why); }
		else { ++NFail; UE_LOG(LogSandSaveTest, Error, TEXT("SAVETEST %s FAIL %s"), Name, *Why); }
	}

	// 게임 기본 해변 (-sandwaves -nest, 게임은 모래 켬) + 부유사 (버퍼를 더 많이 돌림). 프레임 1/60 s — 안쪽 16 · 바깥 4 서브스텝 고정 Δt
	const TCHAR* SceneCmd = TEXT("-nest -morph -sus");
	constexpr float FrameT = 1.f / 60.f;
	constexpr int32 SubI = 16, SubO = 4;

	struct FPair
	{
		FWaveScene Sc;
		FSandGridGpu Outer, Inner;
		explicit FPair(const TCHAR* Cmd = SceneCmd)
		{
			BuildWaveScene(Cmd, Sc);
			Outer.Init(Sc.GO);
			Sc.G.NestOuter = &Outer;
			Inner.Init(Sc.G);
		}
		void Frame()
		{
			Outer.StepFixed(FrameT / SubO, SubO);   // 게임 · 측정과 같은 순서 (바깥 먼저)
			Inner.StepFixed(FrameT / SubI, SubI);
		}
		void Step(int32 Frames) { for (int32 f = 0; f < Frames; ++f) { Frame(); if (f % 30 == 29) { FlushRenderingCommands(); } } FlushRenderingCommands(); }
	};

	struct FGrab
	{
		TArray<float> W, HU, HV, B; TArray<FVector2f> Gw; float T = 0.f, Td = 0.f;
	};
	FGrab Grab(FSandGridGpu& G)
	{
		FGrab R;
		G.Download(R.W, R.HU, R.HV, &R.T);
		G.DownloadBed(R.B);
		G.DownloadGround(R.Gw);
		G.DownloadTime(&R.Td);
		return R;
	}
	template <typename T> int32 NumDiff(const TArray<T>& A, const TArray<T>& B)
	{
		if (A.Num() != B.Num()) { return FMath::Max(A.Num(), B.Num()); }
		int32 n = 0;
		for (int32 k = 0; k < A.Num(); ++k) { n += FMemory::Memcmp(&A[k], &B[k], sizeof(T)) != 0 ? 1 : 0; }
		return n;
	}
	bool Same(const FGrab& A, const FGrab& B, const TCHAR* Tag, FString& Why)
	{
		const int32 dW = NumDiff(A.W, B.W), dU = NumDiff(A.HU, B.HU), dV = NumDiff(A.HV, B.HV), dB = NumDiff(A.B, B.B), dG = NumDiff(A.Gw, B.Gw);
		const bool bT = FMemory::Memcmp(&A.T, &B.T, 4) == 0 && FMemory::Memcmp(&A.Td, &B.Td, 4) == 0;
		Why += FString::Printf(TEXT("%s: 다른 칸 w %d · hu %d · hv %d · 바닥 %d · 지하수 %d · 시각 %s (%.4f / %.4f) · "), Tag, dW, dU, dV, dB, dG, bT ? TEXT("같음") : TEXT("다름"), A.T, B.T);
		return dW == 0 && dU == 0 && dV == 0 && dB == 0 && dG == 0 && bT && A.W.Num() > 0;
	}
	bool SamePair(FPair& P, const FGrab& AO, const FGrab& AI, FString& Why)
	{
		const FGrab BO = Grab(P.Outer), BI = Grab(P.Inner);
		const bool bO = Same(AO, BO, TEXT("바깥"), Why), bI = Same(AI, BI, TEXT("안쪽"), Why);
		return bO && bI;
	}

	void SlotRoundTrip()
	{
		TUniquePtr<FPair> P = MakeUnique<FPair>();
		const int32 nO = P->Outer.AllocSnapshotSlots(1), nI = P->Inner.AllocSnapshotSlots(1);
		P->Step(600);
		const bool bCap = P->Outer.CaptureSlot(0) && P->Inner.CaptureSlot(0);
		P->Step(300);
		const FGrab AO = Grab(P->Outer), AI = Grab(P->Inner);
		P->Outer.RestoreSlot(0); P->Inner.RestoreSlot(0);
		P->Step(300);
		FString Why = FString::Printf(TEXT("슬롯 %d/%d · 뜨기 %d · "), nO, nI, bCap);
		const bool bOk = nO == 1 && nI == 1 && bCap && SamePair(*P, AO, AI, Why);
		Report(TEXT("SlotRoundTrip"), bOk, Why);
	}

	void StampFrames(FPair& P, int32 Frames)
	{
		for (int32 f = 0; f < Frames; ++f)
		{
			if (f % 100 == 0 && f < 300)
			{
				const float X = (float)P.Sc.Xs - 4.f, Y = 3.f + 3.f * (f / 100);   // 마른 해변 (물가 4 m 땅 쪽) 에 삽 세 번
				P.Inner.QueueBedShovel(X, Y, FVector2f(1.f, 0.f), 0.12f, 0.18f, 0.1f);
			}
			P.Frame();
			if (f % 30 == 29) { FlushRenderingCommands(); }
		}
		FlushRenderingCommands();
	}

	void SlotRoundTripWithStamp()
	{
		TUniquePtr<FPair> P = MakeUnique<FPair>();
		P->Outer.AllocSnapshotSlots(1); P->Inner.AllocSnapshotSlots(1);
		P->Step(600);
		const bool bCap = P->Outer.CaptureSlot(0) && P->Inner.CaptureSlot(0);
		StampFrames(*P, 300);
		TArray<float> BedStamped; P->Inner.DownloadBed(BedStamped);
		P->Outer.RestoreSlot(0); P->Inner.RestoreSlot(0);
		P->Step(300);
		const FGrab BO = Grab(P->Outer), BI = Grab(P->Inner);
		P.Reset();
		TUniquePtr<FPair> C = MakeUnique<FPair>();   // 스탬프 · 뜨기 없이 15 s
		C->Step(900);
		const int32 dStamp = NumDiff(BedStamped, BI.B);
		FString Why = FString::Printf(TEXT("뜨기 %d · 스탬프로 바뀐 꼭짓점 %d · "), bCap, dStamp);
		const bool bOk = SamePair(*C, BO, BI, Why) && dStamp > 0 && bCap;
		Report(TEXT("SlotRoundTripWithStamp"), bOk, Why);
	}

	bool PollBoth(FPair& P, TArray<uint8>& OutO, TArray<uint8>& OutI)
	{
		bool bO = false, bI = false;
		for (int32 n = 0; n < 2000 && !(bO && bI); ++n)
		{
			FlushRenderingCommands();
			if (!bO) { bO = P.Outer.PollState(OutO) == ESandStatePoll::Ready; }
			if (!bI) { bI = P.Inner.PollState(OutI) == ESandStatePoll::Ready; }
			if (!(bO && bI)) { FPlatformProcess::Sleep(0.001f); }
		}
		return bO && bI;
	}

	// BSort 판정 근거 (ui-02-log.md): 묶음의 BSort 가 BCorner 로 Init 식 (8×8 이선형 표본 정렬) 을 다시 만든 것과 같은가.
	// SedCellCS 는 |Δb| 누적 1e-4 m 넘을 때만 재정렬 (게으름) — 바뀐 칸 중 BSort 가 아직 처음 바닥 그대로인 칸이 있으면 BCorner 로 못 만든다
	void BSortCheck(const FPair& P, const TArray<uint8>& Bundle)
	{
		const TConstArrayView<uint8> Bc = FSandGridGpu::StateBuffer(Bundle, TEXT("BCorner")), Bs = FSandGridGpu::StateBuffer(Bundle, TEXT("BSort"));
		const int32 NX = P.Sc.NX, NY = P.Sc.NY, N = NX * NY;
		if (Bc.Num() != (NX + 1) * (NY + 1) * 4 || Bs.Num() != N * 64 * 4) { Report(TEXT("BSortCheck"), false, FString::Printf(TEXT("버퍼 없음 %d %d"), Bc.Num(), Bs.Num())); return; }
		const float* B = (const float*)Bc.GetData(); const float* S = (const float*)Bs.GetData(); const float* B0 = P.Sc.BCorner.GetData();
		auto Build = [&](const float* Src, int32 i, int32 j, float* Q)
		{
			const float b00 = Src[j * (NX + 1) + i], b10 = Src[j * (NX + 1) + i + 1], b01 = Src[(j + 1) * (NX + 1) + i], b11 = Src[(j + 1) * (NX + 1) + i + 1];
			for (int32 b = 0; b < 8; ++b) for (int32 a = 0; a < 8; ++a)
			{
				const float u = (a + 0.5f) / 8.f, v = (b + 0.5f) / 8.f;
				Q[b * 8 + a] = (1 - u) * (1 - v) * b00 + u * (1 - v) * b10 + (1 - u) * v * b01 + u * v * b11;
			}
			std::sort(Q, Q + 64);
		};
		int32 Changed = 0, Mismatch = 0, Stale = 0, MismatchSame = 0;
		float Q[64], Q0[64];
		for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i)
		{
			const int32 c = j * (NX + 1) + i;
			const bool bCh = B[c] != B0[c] || B[c + 1] != B0[c + 1] || B[c + NX + 1] != B0[c + NX + 1] || B[c + NX + 2] != B0[c + NX + 2];
			Build(B, i, j, Q);
			const float* Got = &S[(j * NX + i) * 64];
			const bool bMis = FMemory::Memcmp(Q, Got, sizeof(Q)) != 0;
			Changed += bCh ? 1 : 0; Mismatch += bMis ? 1 : 0;
			if (bMis && !bCh) { ++MismatchSame; }
			if (bMis && bCh) { Build(B0, i, j, Q0); Stale += FMemory::Memcmp(Q0, Got, sizeof(Q0)) == 0 ? 1 : 0; }
		}
		UE_LOG(LogSandSaveTest, Display, TEXT("SAVETEST BSortCheck 정보: 칸 %d · 바닥 바뀐 칸 %d · BCorner 로 다시 만든 BSort 와 다른 칸 %d (바닥 안 바뀐 칸 중 %d) · 그중 처음 바닥 표본 그대로 (재정렬 전) %d → %s"),
			N, Changed, Mismatch, MismatchSame, Stale, Mismatch == 0 ? TEXT("빼도 됨") : TEXT("넣어야 함"));
	}

	void FileRoundTrip()
	{
		TUniquePtr<FPair> P = MakeUnique<FPair>();
		P->Step(600);
		const bool bReq = P->Outer.RequestState() && P->Inner.RequestState();
		TArray<uint8> SO, SI;
		const bool bGot = bReq && PollBoth(*P, SO, SI);
		TUniquePtr<FPair> Q = MakeUnique<FPair>();
		FString EO, EI;
		const bool bUpO = bGot && Q->Outer.UploadState(SO, EO), bUpI = bGot && Q->Inner.UploadState(SI, EI);
		P->Step(300); Q->Step(300);
		const FGrab AO = Grab(P->Outer), AI = Grab(P->Inner);
		FString Why = FString::Printf(TEXT("받음 %d · 묶음 바깥 %.1f MB · 안쪽 %.1f MB · 올림 %d %d %s%s · "), bGot, SO.Num() / 1048576.0, SI.Num() / 1048576.0, bUpO, bUpI, *EO, *EI);
		const bool bOk = bGot && bUpO && bUpI && SamePair(*Q, AO, AI, Why);
		Report(TEXT("FileRoundTrip"), bOk, Why);
		if (bGot) { BSortCheck(*P, SI); }
	}

	FSandGridGpuInit DryGrid(int32 NX, int32 NY)
	{
		FSandGridGpuInit In;
		In.NX = NX; In.NY = NY; In.Dx = In.Dy = 0.05f; In.bGround = false;
		In.BCorner.SetNum((NX + 1) * (NY + 1));
		for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i) { In.BCorner[j * (NX + 1) + i] = 0.02f * i * 0.05f - 0.3f; }
		In.W.Init(0.f, NX * NY); In.HU.Init(0.f, NX * NY); In.HV.Init(0.f, NX * NY);
		for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i) { In.W[j * NX + i] = FMath::Max(0.f, 0.02f * (i + 0.5f) * 0.05f - 0.3f); }
		return In;
	}

	void UploadRejectsWrongSize()
	{
		FSandGridGpu A, B;
		A.Init(DryGrid(64, 32)); B.Init(DryGrid(65, 32));
		A.StepFixed(1e-3f, 20); B.StepFixed(1e-3f, 20); FlushRenderingCommands();
		const bool bReq = B.RequestState();
		TArray<uint8> SB; bool bGot = false;
		for (int32 n = 0; n < 2000 && bReq && !bGot; ++n) { FlushRenderingCommands(); bGot = B.PollState(SB) == ESandStatePoll::Ready; if (!bGot) { FPlatformProcess::Sleep(0.001f); } }
		const FGrab G0 = Grab(A);
		FString E1, E2;
		const bool b1 = A.UploadState(SB, E1);
		TArray<uint8> Cut = SB; Cut.SetNum(SB.Num() / 2);
		const bool b2 = B.UploadState(Cut, E2);
		FlushRenderingCommands();
		const FGrab G1 = Grab(A);
		FString Why = FString::Printf(TEXT("받음 %d · NX 다름 → %d (%s) · 잘린 묶음 → %d (%s) · "), bGot, b1, *E1, b2, *E2);
		const bool bOk = bGot && !b1 && !b2 && !E1.IsEmpty() && !E2.IsEmpty() && Same(G0, G1, TEXT("A 그대로"), Why);
		Report(TEXT("UploadRejectsWrongSize"), bOk, Why);
	}

	// 수정 1: readback Lock 실패 → Failed · 빈 Out (0 으로 채운 묶음 안 줌) · 요청 끝 (다시 요청하면 정상)
	void PollFailNoBundle()
	{
		FSandGridGpu A; A.Init(DryGrid(64, 32)); A.StepFixed(1e-3f, 5); FlushRenderingCommands();
		IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SandGrid.StateFailTest"));
		auto Poll = [&A](TArray<uint8>& Out)
		{
			ESandStatePoll R = ESandStatePoll::Pending;
			for (int32 n = 0; n < 2000 && R == ESandStatePoll::Pending; ++n) { FlushRenderingCommands(); R = A.PollState(Out); if (R == ESandStatePoll::Pending) { FPlatformProcess::Sleep(0.001f); } }
			return R;
		};
		if (Cv) { Cv->Set(1, ECVF_SetByCode); }
		const bool bReq1 = A.RequestState();
		TArray<uint8> Out1 = { 1, 2, 3 };
		const ESandStatePoll R1 = Poll(Out1);
		if (Cv) { Cv->Set(0, ECVF_SetByCode); }
		FlushRenderingCommands();
		const bool bReq2 = A.RequestState();   // 실패로 끝났으니 새 요청 받음
		TArray<uint8> Out2;
		const ESandStatePoll R2 = Poll(Out2);
		FString E;
		const bool bUp = R2 == ESandStatePoll::Ready && A.UploadState(Out2, E);
		const FString Why = FString::Printf(TEXT("cvar %d · 요청 %d → %d (0 Pending 1 Ready 2 Failed) · Out %d B · 다시 요청 %d → %d · %d B · 올림 %d %s"), Cv != nullptr, bReq1, (int32)R1, Out1.Num(), bReq2, (int32)R2, Out2.Num(), bUp, *E);
		Report(TEXT("PollFailNoBundle"), Cv && bReq1 && R1 == ESandStatePoll::Failed && Out1.Num() == 0 && bReq2 && R2 == ESandStatePoll::Ready && Out2.Num() > 0 && bUp, Why);
	}

	// 수정 2: 아직 안 돈 스탬프가 있으면 CaptureSlot · RequestState 거부 (false), 상태 · 슬롯 그대로. Run 뒤엔 받음
	void PendingRefused()
	{
		FSandGridGpu A; A.Init(DryGrid(64, 32));
		const int32 nS = A.AllocSnapshotSlots(1);
		A.StepFixed(1e-3f, 5); FlushRenderingCommands();
		const bool bCap0 = A.CaptureSlot(0);   // 깨끗한 상태 (스탬프 전) 를 슬롯에
		A.StepFixed(1e-3f, 5); FlushRenderingCommands();
		const FGrab G0 = Grab(A);
		A.QueueBedStamp(1.6f, 0.8f, 0.2f, 1e-3f);
		const bool bCap = A.CaptureSlot(0), bReq = A.RequestState();
		FlushRenderingCommands();
		const FGrab G1 = Grab(A);
		TArray<uint8> Junk; const ESandStatePoll R = A.PollState(Junk);   // 거부된 요청은 진행 중이 아님
		A.StepFixed(1e-3f, 1); FlushRenderingCommands();   // 스탬프 반영
		const FGrab GS = Grab(A);
		A.RestoreSlot(0); FlushRenderingCommands();
		const FGrab GR = Grab(A);   // 슬롯이 거부된 뜨기로 덮였으면 스탬프 바닥이 나온다
		const bool bCapAfter = A.CaptureSlot(0), bReqAfter = A.RequestState();
		TArray<uint8> Out; ESandStatePoll R2 = ESandStatePoll::Pending;
		for (int32 n = 0; n < 2000 && R2 == ESandStatePoll::Pending; ++n) { FlushRenderingCommands(); R2 = A.PollState(Out); if (R2 == ESandStatePoll::Pending) { FPlatformProcess::Sleep(0.001f); } }
		FString Why = FString::Printf(TEXT("슬롯 %d · 처음 뜨기 %d · 스탬프 대기 중 CaptureSlot %d · RequestState %d · Poll %d · 스탬프 반영 바닥 바뀜 %d · 복원 바닥 = 스탬프 전 %d · Run 뒤 CaptureSlot %d · RequestState %d → %d · "),
			nS, bCap0, bCap, bReq, (int32)R, NumDiff(G0.B, GS.B), NumDiff(GR.B, G0.B) == 0, bCapAfter, bReqAfter, (int32)R2);
		const bool bOk = nS == 1 && bCap0 && !bCap && !bReq && R == ESandStatePoll::Pending && NumDiff(G0.B, GS.B) > 0 && NumDiff(GR.B, G0.B) == 0
			&& bCapAfter && bReqAfter && R2 == ESandStatePoll::Ready && Same(G0, G1, TEXT("거부 뒤 그대로"), Why);
		Report(TEXT("PendingRefused"), bOk, Why);
	}

	void SnapshotBytes()
	{
		TUniquePtr<FPair> P = MakeUnique<FPair>();
		const FSandGridSnapshotInfo I = P->Inner.SnapshotInfo(), O = P->Outer.SnapshotInfo();
		const int32 nI = P->Inner.AllocSnapshotSlots(10), nO = P->Outer.AllocSnapshotSlots(10);
		P->Step(1);
		const bool bReq = P->Outer.RequestState() && P->Inner.RequestState();
		TArray<uint8> SO, SI;
		const bool bGot = bReq && PollBoth(*P, SO, SI);
		P->Inner.FreeSnapshotSlots(); P->Outer.FreeSnapshotSlots(); FlushRenderingCommands();
		const FString Why = FString::Printf(TEXT("한 칸 안쪽 %.2f MB (버퍼 %d, %d×%d) · 바깥 %.2f MB (버퍼 %d, %d×%d) · 10 칸 요청 → 안쪽 %d · 바깥 %d · 묶음 파일 안쪽 %d B · 바깥 %d B"),
			I.Bytes / 1048576.0, I.NumBuffers, P->Sc.NX, P->Sc.NY, O.Bytes / 1048576.0, O.NumBuffers, P->Sc.GO.NX, P->Sc.GO.NY, nI, nO, SI.Num(), SO.Num());
		Report(TEXT("SnapshotBytes"), bGot && I.Bytes > 0 && O.Bytes > 0 && SI.Num() > I.Bytes && SO.Num() > O.Bytes && nI == 10 && nO == 10, Why);
	}
}

// ui-02 t2 — FBayBeachState (두 격자 + CPU 상태) · 적용 뒤 시계 일치 · 복원 뒤 낡은 readback 버림
namespace SandSaveTest
{
	float StateTime(const TArray<uint8>& Bundle)
	{
		const TConstArrayView<uint8> T = FSandGridGpu::StateBuffer(Bundle, TEXT("Time"));
		return T.Num() >= 3 * (int32)sizeof(float) ? ((const float*)T.GetData())[2] : -1.f;
	}
	bool SameBits(float A, float B) { return FMemory::Memcmp(&A, &B, sizeof(float)) == 0; }

	void BeachStateArchive()
	{
		FBayBeachState A;
		A.Version = 1; A.Args = TEXT("-sandwaves -nest 해변"); A.NX = 672; A.NY = 256; A.OuterNX = 835; A.OuterNY = 51;
		A.EnvSimTime = 600.0123456789; A.EnvRealTime = 1234.5; A.HandM3 = 0.0142f; A.BrushR = 0.35f; A.ToolWaterM3 = 0.0241f; A.DugM3 = 0.0226f; A.PiledM3 = 0.0084f;
		A.CamPos = FVector(1.5, -2.25, 300.125); A.Yaw = 33.f; A.Pitch = -21.5f;
		for (int32 i = 0; i < 672; ++i) { A.SwashLastDry.Add(i * 0.5f - 1e9f * (i % 7 == 0)); }
		for (int32 i = 0; i < 5000; ++i) { A.Inner.Add((uint8)(i * 31)); }
		for (int32 i = 0; i < 1234; ++i) { A.Outer.Add((uint8)(i * 17 + 3)); }
		TArray<uint8> Bytes;
		{ FMemoryWriter W(Bytes); W << A; }
		FBayBeachState B;
		bool bErr = true;
		{ FMemoryReader R(Bytes); R << B; bErr = R.IsError() || R.Tell() != Bytes.Num(); }
		TArray<FString> Bad;
		auto Chk = [&Bad](bool bEq, const TCHAR* F) { if (!bEq) { Bad.Add(F); } };
		Chk(A.Version == B.Version, TEXT("Version")); Chk(A.Args == B.Args, TEXT("Args"));
		Chk(A.NX == B.NX && A.NY == B.NY && A.OuterNX == B.OuterNX && A.OuterNY == B.OuterNY, TEXT("크기"));
		Chk(A.EnvSimTime == B.EnvSimTime && A.EnvRealTime == B.EnvRealTime, TEXT("시계"));
		Chk(A.HandM3 == B.HandM3 && A.BrushR == B.BrushR && A.ToolWaterM3 == B.ToolWaterM3 && A.DugM3 == B.DugM3 && A.PiledM3 == B.PiledM3, TEXT("손 · 통계"));
		Chk(A.CamPos == B.CamPos && A.Yaw == B.Yaw && A.Pitch == B.Pitch, TEXT("카메라"));
		Chk(A.SwashLastDry == B.SwashLastDry, TEXT("물가")); Chk(A.Inner == B.Inner, TEXT("Inner")); Chk(A.Outer == B.Outer, TEXT("Outer"));
		// 잘린 바이트 → 읽기 오류 (Task 4 가 깨진 파일을 거르는 근거)
		TArray<uint8> Cut = Bytes; Cut.SetNum(Bytes.Num() / 2);
		FBayBeachState C; bool bCutErr = false;
		{ FMemoryReader R(Cut); R << C; bCutErr = R.IsError(); }
		const FString Why = FString::Printf(TEXT("%d B · 다른 필드 [%s] · 읽기 오류 %d · 잘린 묶음 오류 %d"), Bytes.Num(), *FString::Join(Bad, TEXT(", ")), bErr, bCutErr);
		Report(TEXT("BeachStateArchive"), Bad.Num() == 0 && !bErr && bCutErr, Why);
	}

	// Review Focus 4: 조석 켬 장면 600 s 에 떠서 → 1200 s 까지 → 적용 → 환경 시계 · 안쪽 / 바깥 Time[2] · SeaLevel 이 모두 600 s 값.
	// 적용 직후 (렌더 스레드 기다리지 않고) 와 첫 프레임 뒤 — readback 링에 남은 1200 s 값이 덮으면 안 된다.
	// 시간 절약: 590 s · 1190 s 로 시계와 두 격자 시각을 뛰고 (SetSimTime, 늦은 접속과 같은 길) 각각 10 s 를 실제로 돈다
	void RestoreClockConsistent()
	{
		const TCHAR* Cmd = TEXT("-nest -morph -sus -tide");
		const FString Args = Cmd;
		TUniquePtr<FPair> P = MakeUnique<FPair>(Cmd);
		FEnvClock Clk; Clk.ParseCmd(Cmd);
		auto Frame = [&]()   // SandWaves::Tick 순서: 시계 → SetTide (두 격자) → 바깥 · 안쪽 진행
		{
			Clk.Advance(FrameT);
			const float Tide = (float)Clk.TideOffset();
			P->Outer.SetTide(Tide); P->Inner.SetTide(Tide);
			P->Frame();
		};
		auto Run = [&](int32 N) { for (int32 f = 0; f < N; ++f) { Frame(); if (f % 30 == 29) { FlushRenderingCommands(); } } FlushRenderingCommands(); };
		auto JumpTo = [&](double T) { Clk.SimTime = T; Clk.RealTime = T; P->Outer.SetSimTime((float)T); P->Inner.SetSimTime((float)T); };
		JumpTo(590.0); Run(600);
		FBayStateRequest R;
		const bool bReq = BayRequestBeachState(R, Args, P->Inner, &P->Outer, Clk);   // Advance 직후 (게임도 같은 자리)
		const double Env600 = Clk.SimTime;
		const float SeaI600 = P->Inner.GetSeaLevel(), SeaO600 = P->Outer.GetSeaLevel();
		ESandStatePoll Pr = ESandStatePoll::Pending;
		for (int32 n = 0; n < 4000 && bReq && Pr == ESandStatePoll::Pending; ++n) { FlushRenderingCommands(); Pr = BayPollBeachState(R, P->Inner, &P->Outer); if (Pr == ESandStatePoll::Pending) { FPlatformProcess::Sleep(0.001f); } }
		const bool bGot = Pr == ESandStatePoll::Ready && R.State.IsValid();
		const float TI600 = bGot ? StateTime(R.State->Inner) : -1.f, TO600 = bGot ? StateTime(R.State->Outer) : -1.f;
		JumpTo(1190.0); Run(600);
		const float SeaI1200 = P->Inner.GetSeaLevel(), TI1200 = P->Inner.LastSimTime();
		FPlatformProcess::Sleep(0.2f);   // GPU 가 링 readback (1200 s 값) 을 다 끝내게 — 다음 Run 이 읽을 준비된 낡은 값
		FString Err;
		const bool bApply = bGot && BayApplyBeachState(*R.State, Args, P->Inner, &P->Outer, Clk, Err);
		const double EnvNow = Clk.SimTime;
		const float TINow = P->Inner.LastSimTime(), TONow = P->Outer.LastSimTime(), SeaINow = P->Inner.GetSeaLevel(), SeaONow = P->Outer.GetSeaLevel();
		FlushRenderingCommands();
		float TdI = -1.f, TdO = -1.f; P->Inner.DownloadTime(&TdI); P->Outer.DownloadTime(&TdO);
		Frame(); FlushRenderingCommands();   // 적용 뒤 첫 프레임
		const float TIF1 = P->Inner.LastSimTime(), TOF1 = P->Outer.LastSimTime();
		const bool bNow = EnvNow == Env600 && SameBits(TINow, TI600) && SameBits(TONow, TO600) && SameBits(SeaINow, SeaI600) && SameBits(SeaONow, SeaO600);
		const bool bGpu = SameBits(TdI, TI600) && SameBits(TdO, TO600);
		const bool bF1 = TIF1 >= TI600 && TIF1 < TI600 + 1.f && TOF1 >= TO600 && TOF1 < TO600 + 1.f && FMath::Abs(Clk.SimTime - (Env600 + FrameT)) < 1e-6;
		const bool bMeaningful = TI1200 > 1100.f && SeaI1200 != SeaI600 && TI600 > 590.f && TI600 < 650.f;
		const FString Why = FString::Printf(TEXT("요청 %d · 받음 %d · 적용 %d %s · 600 s: 시계 %.4f · 안쪽 %.4f · 바깥 %.4f · 수위 %.5f / 바깥 %.5f (1200 s: 안쪽 %.2f · 수위 %.5f) · ")
			TEXT("적용 직후: 시계 %.4f · 안쪽 %.4f · 바깥 %.4f · 수위 %.5f / %.5f → %d · GPU Time[2] %.4f / %.4f → %d · 첫 프레임 뒤: 안쪽 %.4f · 바깥 %.4f · 시계 %.4f → %d"),
			bReq, bGot, bApply, *Err, Env600, TI600, TO600, SeaI600, SeaO600, TI1200, SeaI1200, EnvNow, TINow, TONow, SeaINow, SeaONow, bNow, TdI, TdO, bGpu, TIF1, TOF1, Clk.SimTime, bF1);
		Report(TEXT("RestoreClockConsistent"), bReq && bGot && bApply && bMeaningful && bNow && bGpu && bF1, Why);
	}

	// t1 리뷰 넘김: RestoreSlot 뒤 readback 링 (1–3 프레임 전 Run) 의 복원 전 시각 · 최대 파속이 LastSimTime · AMax 를 덮으면 안 된다
	void SlotRestoreDropsStale()
	{
		TUniquePtr<FPair> P = MakeUnique<FPair>();
		const int32 nO = P->Outer.AllocSnapshotSlots(1), nI = P->Inner.AllocSnapshotSlots(1);
		P->Step(300);
		const bool bCap = P->Outer.CaptureSlot(0) && P->Inner.CaptureSlot(0);
		float T5I = -1.f, T5O = -1.f; P->Inner.DownloadTime(&T5I); P->Outer.DownloadTime(&T5O);
		P->Step(300);
		FPlatformProcess::Sleep(0.2f);
		const float TIBefore = P->Inner.LastSimTime();
		P->Outer.RestoreSlot(0); P->Inner.RestoreSlot(0);
		FlushRenderingCommands();
		const float TIR = P->Inner.LastSimTime(), TOR = P->Outer.LastSimTime();
		P->Frame(); FlushRenderingCommands();
		const float TIF1 = P->Inner.LastSimTime(), TOF1 = P->Outer.LastSimTime();
		const bool bR = SameBits(TIR, T5I) && SameBits(TOR, T5O);
		const bool bF1 = TIF1 >= T5I && TIF1 < T5I + 1.f && TOF1 >= T5O && TOF1 < T5O + 1.f;
		const FString Why = FString::Printf(TEXT("슬롯 %d/%d · 뜨기 %d · 뜬 시각 안쪽 %.4f · 바깥 %.4f · 복원 전 안쪽 %.4f · 복원 뒤 안쪽 %.4f · 바깥 %.4f → %d · 첫 프레임 뒤 안쪽 %.4f · 바깥 %.4f → %d"),
			nO, nI, bCap, T5I, T5O, TIBefore, TIR, TOR, bR, TIF1, TOF1, bF1);
		Report(TEXT("SlotRestoreDropsStale"), nO == 1 && nI == 1 && bCap && TIBefore > T5I + 4.f && bR && bF1, Why);
	}
}

int32 RunSandSaveTest(const FString& Params)
{
	using namespace SandSaveTest;
	NFail = 0;
	SnapshotBytes();
	UploadRejectsWrongSize();
	PollFailNoBundle();
	PendingRefused();
	SlotRoundTrip();
	SlotRoundTripWithStamp();
	FileRoundTrip();
	BeachStateArchive();
	SlotRestoreDropsStale();
	RestoreClockConsistent();
	UE_LOG(LogSandSaveTest, Display, TEXT("SAVETEST 끝: 실패 %d"), NFail);
	return NFail > 0 ? 1 : 0;
}
