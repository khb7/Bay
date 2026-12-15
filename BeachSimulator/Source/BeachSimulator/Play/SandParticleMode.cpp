// M4 (m4-plan) 입자 모래 모드 `-wavesand` — SandWaves 에서 분리 (solid-01 후속 5). 설명은 SandParticleMode.h
#include "SandParticleMode.h"
#include "SandWavesLog.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformTime.h"
#include "SandGridGpu.h"
#include "SandToolController.h"
#include "../Spike/SandSpike.h"
#include "../Mesh/SandSurface.h"
#include "../Mesh/SandSurfaceComponent.h"

FSandParticleMode::FSandParticleMode(const FSandParticleGrid& G)
	: Grid(G.Grid), BCorner(*G.BCorner), NX(G.NX), NY(G.NY), Dx(G.Dx), Dy(G.Dy), GridBase(G.GridBase)
{
}

FSandParticleMode::~FSandParticleMode() = default;

void FSandParticleMode::ReleaseSurface()
{
	if (SandComp) { SandComp->SetParticles({}); }
}

void FSandParticleMode::SetCastShadow(bool b)
{
	if (SandComp) { SandComp->SetCastShadow(b); }
}

bool FSandParticleMode::TryPile(const FSandToolStamp& T, FSandToolLedger& L)
{
	if (!bPileParticles) { return false; }
	// M4 T1 — 쌓기 = 입자 (M2 경로). 판 모래 부피를 입자 D³ 단위로 꺼내 무덤 풀에서 놓는다 (T5 환원과 같은 부피 정의)
	const float Rcm = Sand->GetParams().Radius, PV = FMath::Cube(2.f * Rcm / 100.f);
	const int32 N = FMath::Min(FMath::RoundToInt(T.Strength), FMath::FloorToInt(L.HandM3 / PV));
	if (N <= 0) { return true; }
	// 놓을 높이 = 처음 바닥과 반지름 안 입자 꼭대기 중 높은 쪽 (지난 위치 리드백 + 이번 프레임에 이미 놓은 몫). 낮으면 겹쳐 튀고, 높으면 떨어질 뿐
	const FVector2f Ccm(T.Center.X * 100.f, T.Center.Y * 100.f);
	const float Rr = T.Radius * 100.f;
	float Top = 100.f * BedAt(BCorner, T.Center.X, T.Center.Y);
	const bool bPrev = PrevSandPos.Num() == SandPos.Num();
	for (int32 i = 0; i < SandPos.Num(); ++i)
	{
		const FVector4f& X = SandPos[i];
		if (SandPool::IsGrave(FVector3f(X))) { continue; }
		if (bPrev && FMath::Abs(X.Z - PrevSandPos[i].Z) > 0.5f * Rcm) { continue; }   // 떨어지는 중인 입자는 바닥이 아니다 (방금 놓은 것 위에 또 놓아 공중 기둥이 선다)
		if (FVector2f::DistSquared(FVector2f(X.X, X.Y), Ccm) <= Rr * Rr) { Top = FMath::Max(Top, X.Z + Rcm); }
	}
	float& Extra = PileStackCm.FindOrAdd(FIntPoint(FMath::RoundToInt(Ccm.X / Rr), FMath::RoundToInt(Ccm.Y / Rr)));
	FSandToolStamp S = T;
	S.Center = FVector3f(Ccm.X, Ccm.Y, Top + Extra);
	S.Radius = Rr;
	S.Strength = (float)N;
	Sand->QueuePileOutside(S, PileW);
	Extra += 2.f * Rcm * N / FMath::Max(1.f, UE_PI * Rr * Rr / FMath::Square(2.f * Rcm));   // 같은 프레임 다음 스탬프는 그 위에
	L.HandM3 -= N * PV; L.PiledM3 += N * PV;
	return true;
}

float FSandParticleMode::BedAt(const TArray<float>& Bc, float X, float Y) const
{
	const float Gx = FMath::Clamp(X / Dx, 0.f, (float)NX), Gy = FMath::Clamp(Y / Dy, 0.f, (float)NY);
	const int32 i = FMath::Min((int32)Gx, NX - 1), j = FMath::Min((int32)Gy, NY - 1);
	const float u = Gx - i, v = Gy - j; const int32 W1 = NX + 1;
	return FMath::Lerp(FMath::Lerp(Bc[j * W1 + i], Bc[j * W1 + i + 1], u), FMath::Lerp(Bc[(j + 1) * W1 + i], Bc[(j + 1) * W1 + i + 1], u), v);
}

void FSandParticleMode::Init(UWorld& World, const TCHAR* Cmd, float Xs1, float HandCapM3)
{
	// 젖은 모래 블록 (기본 50 × 50 × 40 cm) 을 물가 위 마른 땅에 — 기둥마다 바닥은 그 자리 지면 위 (경사를 따른다). 결합을 맺어 선다
	float Half = 25.f, Tall = 40.f, Wet = 0.4f;
	FParse::Value(Cmd, TEXT("sandhalf="), Half); SandHalfCm = Half; FParse::Value(Cmd, TEXT("sandtall="), Tall); FParse::Value(Cmd, TEXT("sandwet="), Wet);
	float Back = 2.5f; FParse::Value(Cmd, TEXT("sandback="), Back);   // 정지 물가에서 땅 쪽으로 (m)
	const bool bTunnel = FParse::Param(Cmd, TEXT("sandtunnel"));      // M4 T2: 가운데 20 cm 폭 · 밑 5–20 cm 비운 터널 (x = 파도 방향)
	bSandTest = FParse::Param(Cmd, TEXT("wavesandtest"));
	bSandNoMesh = FParse::Param(Cmd, TEXT("nosandmesh"));
	bWakeDiag = FParse::Param(Cmd, TEXT("sandwakediag"));   // M4 검증: 깨우기 지연 · 1 프레임 지연 오차 (매 프레임 동기 읽기 — 느림)
	bSandMeshAlways = FParse::Param(Cmd, TEXT("sandmeshalways"));   // T6 비교: 매 프레임 메시   // T6 프로파일: 표면 메시 갱신 끔
	FSandParams SP;
	SP.Substeps = 1; SP.WarmStart = 1.f; SP.WarmGapTol = 0.05f; SP.bGpuResident = true;
	SP.bSleep = !FParse::Param(Cmd, TEXT("nosandsleep"));
	FParse::Value(Cmd, TEXT("-sandconv="), SP.ConvEvery);   // M4 T6 블록 조기 종료 (D-M4-9). 0 = 끔
	FParse::Value(Cmd, TEXT("-sandconvtol="), SP.ConvTol);
	FParse::Value(Cmd, TEXT("-sandskippass="), SP.DebugSkipMask);
	SP.bPassStamps = FParse::Param(Cmd, TEXT("sandpassts"));   // 진단 — 가운데 반복 패스별 GPU 시간   // 진단 전용 (물리 깨짐)
	SP.bRelMargin = !FParse::Param(Cmd, TEXT("absmargin"));   // M4 T6 깬 비용: 같이 떠밀리는 판의 쌍이 늘지 않게   // M4 T6: 입자 재우기 (C안, m0b-plan-sleep) — 파도 장면엔 꺼져 있었다
	ApplySandGpuProfile(TEXT("-gpu2"), SP);
	SP.bGatherApply = false; SP.bMassSplit = false;
	const float R = SP.Radius, D = 2.f * R;
	SandC = FVector2f(Xs1 - Back, NY * Dx * 0.5f);
	TArray<FVector3f> Pos; TArray<float> Inv;
	const int32 Nh = FMath::Max(1, FMath::RoundToInt(Half / D)), Nz = FMath::Max(1, FMath::RoundToInt(Tall / D));
	for (int32 a = -Nh; a < Nh; ++a)
	for (int32 c = -Nh; c < Nh; ++c)
	{
		const float X = SandC.X * 100.f + (a + 0.5f) * D, Y = SandC.Y * 100.f + (c + 0.5f) * D;
		const float Z0 = 100.f * BedAt(BCorner, X / 100.f, Y / 100.f) + R + 0.05f;
		for (int32 k = 0; k < Nz; ++k)
		{
			if (bTunnel && FMath::Abs(c + 0.5f) < 2.f && k >= 1 && k <= 3) { continue; }
			Pos.Add(FVector3f(X, Y, Z0 + k * D)); Inv.Add(1.f);
		}
	}
	Sand = MakeUnique<FSandSpike>();
	Sand->GroundSrc.GroundBed = Grid->GetBedBuffer(); Sand->GroundSrc.GroundStruct = Grid->GetStructBuffer(); Sand->GroundSrc.GroundNX = NX; Sand->GroundSrc.GroundNY = NY;
	Sand->GroundSrc.GroundCell = Dx * 100.f; Sand->GroundSrc.GroundOrigin = FVector2f::ZeroVector; Sand->GroundSrc.GroundZ = 0.f;
	if (!FParse::Param(Cmd, TEXT("noload")))
	{
		// M4 T4 ① 벽 하중 — 입자 한 개 = 지름 D 정육면체의 모래 (석영 2650 kg/m³ · 공극률은 격자 SedPor 와 같은 0.4)
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer(); Sand->GroundSrc.GroundLoad = Grid->GetLoadBuffer();
		Sand->GroundSrc.LoadMassKg = FMath::Cube(D / 100.f) * 2650.f * (1.f - 0.4f);
	}
	{
		// M4 T4 ② 잠긴 입자 부력 · 구 항력 — 질량은 T4 ① 과 같은 정의
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer();
		Sand->GroundSrc.SubMassKg = FMath::Cube(D / 100.f) * 2650.f * (1.f - 0.4f); Sand->GroundSrc.GrainDensity = 2650.f;
		Sand->GroundSrc.bBuoyancy = !FParse::Param(Cmd, TEXT("nobuoy"));
		Sand->GroundSrc.bDrag = !FParse::Param(Cmd, TEXT("nodrag"));
	}
	Sand->InitCustom(SP, Pos, Inv);
	// M4 T1 — 쌓기 입자 풀. 손 용량 (m³) 을 입자 D³ 로 나눈 수의 몇 배 — 쌓은 것이 T5 환원으로 무덤에 돌아오면 다시 쓴다
	bPileParticles = !FParse::Param(Cmd, TEXT("gridpile"));
	PileW = Wet;
	if (bPileParticles)
	{
		int32 Pool = 4 * FMath::CeilToInt(HandCapM3 / FMath::Cube(D / 100.f));
		FParse::Value(Cmd, TEXT("sandpool="), Pool);
		Sand->ReservePool(Pos.Num() + Pool);
	}
	if (FParse::Param(Cmd, TEXT("nowetting")))
	{
		Sand->SetWGlobal(Wet);
	}
	else
	{
		// M4 T3 젖음 — 입자별 W (물 닿으면 1) · 배수는 M2 놀이와 같은 임시 이완 (τ 10 s → WOptEnd)
		Sand->GroundSrc.GroundWater = Grid->GetWaterBuffer(); Sand->GroundSrc.bWetting = true;
		Sand->SetWGlobal(Wet);
		Sand->SetWet([Wet](int32, const FVector3f&) { return Wet; });
		Sand->DrainTau = 10.f; FParse::Value(Cmd, TEXT("sanddrain="), Sand->DrainTau);
	}
	const int32 Bonds = Sand->FormBonds();
	Sand->bAsyncStats = !FParse::Param(Cmd, TEXT("sandsyncstats"));   // 동기 통계 = 입자 GPU ms 측정 (T6 프로파일)
	Sand->Step(1.f / 60.f);   // GPU 상주 시뮬은 첫 스텝에서 만들어진다 — 메셔에 넘기기 전에
	if (!FParse::Param(Cmd, TEXT("nostruct")))
	{
		// M4 T2 장애물 마스크 — 다음 Advance 부터 입자 위치 (지난 프레임) 가 격자 유효 바닥에 들어간다
		FSandGridGpu::FStructMap Map; Map.CellCm = Dx * 100.f; Map.RadiusCm = R;
		Grid->SetStructSource(Sand->GetGpuSim(), Map);
		if (!FParse::Param(Cmd, TEXT("noreturn")))
		{
			// M4 T5 파괴 환원 — 입자 하나 = 지름 D 정육면체 (격자 b 와 같은 공극 포함 부피). 1/65536 단위의 바닥 높이 (m)
			Sand->GroundSrc.GroundReturn = Grid->GetReturnBuffer();
			Sand->GroundSrc.bReturnNow = FParse::Param(Cmd, TEXT("returnnow"));
			Grid->SetReturnScale(FMath::Cube(D / 100.f) / (Dx * Dx) / 65536.f);
		}
	}
	AActor* Actor = World.SpawnActor<AActor>();
	SandComp.Reset(NewObject<USandSurfaceComponent>(Actor));
	Actor->SetRootComponent(SandComp.Get());
	SandComp->RegisterComponent();
	Actor->SetActorLocation(GridBase);
	const FVector3f C3(SandC.X * 100.f, SandC.Y * 100.f, 100.f * BedAt(BCorner, SandC.X, SandC.Y));
	SandComp->SetSimSource(Sand->GetGpuSim(), C3 - FVector3f(150.f, 150.f, 60.f), C3 + FVector3f(150.f, 150.f, Tall + 60.f));
	UE_LOG(LogSandWaves, Display, TEXT("M4 T1 모래 블록: 입자 %d · 반지름 %.2f cm · %d×%d×%d · 가운데 (%.2f, %.2f) m · W %.2f · 결합 %d"), Pos.Num(), R, 2 * Nh, 2 * Nh, Nz, SandC.X, SandC.Y, Wet, Bonds);
}

// M4 검증 (milestones "sleep/wake" · "1프레임 지연"): 매 프레임 동기 — 블록 둘레 (b_struct > 0 칸과 그 1 칸 이웃) 젖은 칸 수 · 잠든 입자 수 · 입자 프레임 이동 최대 / 99 %.
// 물이 처음 닿은 프레임부터 120 프레임, 그 뒤 잠든 수가 바뀌는 프레임만. 마스크 · 하중은 지난 프레임 위치를 쓰므로 프레임 이동 = 그 지연이 만드는 위치 오차
void FSandParticleMode::WakeDiag()
{
	TArray<float> Bc, Sc, Wd, Hu, Hv; Grid->DownloadBed(Bc); Grid->DownloadBed(Sc, true); Grid->Download(Wd, Hu, Hv);
	const int32 W1 = NX + 1;
	int32 NWet = 0;
	const int32 I0 = FMath::Max(1, (int32)((SandC.X - 2.f) / Dx)), I1 = FMath::Min(NX - 2, (int32)((SandC.X + 2.f) / Dx)), J0 = FMath::Max(1, (int32)((SandC.Y - 2.f) / Dx)), J1 = FMath::Min(NY - 2, (int32)((SandC.Y + 2.f) / Dx));
	for (int32 j = J0; j <= J1; ++j) for (int32 i = I0; i <= I1; ++i)
	{
		bool bNear = false;
		for (int32 dj = -1; dj <= 2 && !bNear; ++dj) for (int32 di = -1; di <= 2; ++di) { if (Sc[(j + dj) * W1 + i + di] > 0.f) { bNear = true; break; } }
		if (!bNear) { continue; }
		const int32 c = j * W1 + i;
		NWet += Wd[j * NX + i] - 0.25f * (Bc[c] + Bc[c + 1] + Bc[c + W1] + Bc[c + W1 + 1]) > 0.003f;
	}
	const TArray<FVector3f>& P = Sand->GetPositions();
	TArray<float> Dz; Dz.Reserve(P.Num());
	if (WakePrev.Num() == P.Num())
	{
		for (int32 i = 0; i < P.Num(); ++i) { if (!SandPool::IsGrave(P[i]) && !SandPool::IsGrave(WakePrev[i])) { Dz.Add(FVector3f::Dist(P[i], WakePrev[i])); } }
	}
	WakePrev = P;
	Dz.Sort();
	const float DMax = Dz.Num() ? Dz.Last() : 0.f, D99 = Dz.Num() ? Dz[(int32)(0.99f * (Dz.Num() - 1))] : 0.f;
	const int32 Asleep = Sand->LastNumAsleep();
	++WakeFrame;
	if (WakeFirstWet < 0 && NWet > 0) { WakeFirstWet = WakeFrame; }
	const bool bWindow = WakeFirstWet >= 0 && WakeFrame - WakeFirstWet < 120;
	if (bWindow || Asleep != WakeLastAsleep)
	{
		UE_LOG(LogSandWaves, Display, TEXT("M4 깨우기 f%d %.3fs: 둘레 젖은 칸 %d · 잠든 입자 %d · 깬 블록 %d · 프레임 이동 최대 %.2f / 99%% %.3f cm"), WakeFrame, SimTime, NWet, Asleep, Sand->LastNumAwakeBlocks(), DMax, D99);
	}
	WakeLastAsleep = Asleep;
}

void FSandParticleMode::Update(float InSimTime, float HandM3)
{
	SimTime = InSimTime;
	if (bSandTest && !bSandPitDone && SimTime >= 3.f && !FParse::Param(FCommandLine::Get(), TEXT("nosandpit")))
	{
		// 블록 +y 가장자리에 구덩이 (반지름 30 cm, 40 L) — 밑동이 걸친 쪽이 무너져 들어가야 한다
		Grid->QueueBedStamp(SandC.X, SandC.Y + 0.30f, 0.3f, -0.04f);
		bSandPitDone = true;
		UE_LOG(LogSandWaves, Display, TEXT("M4 T1 %.1fs: 구덩이 (%.2f, %.2f) R 0.30 m · 40 L"), SimTime, SandC.X, SandC.Y + 0.30f);
	}
	Sand->Step(1.f / 60.f);
	SandGpuSum += Sand->LastGpuMs(); ++SandGpuN;
	Sand->GetGpuSim()->RequestPositionsAsync();
	TArray<FVector4f> Before = SandPos;
	const bool bGot = Sand->GetGpuSim()->TakePositionsAsync(SandPos);
	if (bGot) { PrevSandPos = MoveTemp(Before); }
	if (bGot)
	{
		// M4 T6 3단계 — 메시는 깬 입자 (w > 0) 가 있거나 무덤 수가 바뀔 때만 다시. 위치 읽기가 늦으니 조용해진 뒤 몇 프레임 더
		int32 NAwake = 0, NGrave = 0;
		for (const FVector4f& X : SandPos) { if (SandPool::IsGrave(FVector3f(X))) { ++NGrave; } else if (X.W > 0.f) { ++NAwake; } }
		if (NAwake > 0 || NGrave != LastGraveCount) { MeshQuietFrames = 0; } else { ++MeshQuietFrames; }
		LastGraveCount = NGrave;
	}
	if (bWakeDiag) { WakeDiag(); }
	const bool bMeshNeeded = MeshQuietFrames < 8 || bSandMeshAlways;
	if (!bSandNoMesh && bMeshNeeded) { SandComp->UpdateFromSim(); ++MeshBuilds; }
	++MeshFrames;
	if (bSandTest && bGot && SimTime >= SandNextLog)
	{
		SandNextLog = SimTime + 1.f;
		TArray<float> Bc, Sc, Wd, Hu, Hv; Grid->DownloadBed(Bc); Grid->DownloadBed(Sc, true); Grid->Download(Wd, Hu, Hv);
		// M4 T2: 블록 둘레 칸 — 벽 (네 꼭짓점 b_struct > 15 cm) · 터널 (0 < 모두 ≤ 10 cm) · 고리 (블록 밖 30 cm 안) 의 물 닿은 칸 수
		int32 NWall = 0, WetWall = 0, NTun = 0, WetTun = 0, NRing = 0, WetRing = 0; float SMax = 0.f;
		{
			const int32 W1 = NX + 1, I0 = FMath::Max(0, (int32)((SandC.X - 0.6f) / Dx)), I1 = FMath::Min(NX - 1, (int32)((SandC.X + 0.6f) / Dx)), J0 = FMath::Max(0, (int32)((SandC.Y - 0.6f) / Dx)), J1 = FMath::Min(NY - 1, (int32)((SandC.Y + 0.6f) / Dx));
			for (int32 j = J0; j <= J1; ++j) for (int32 i = I0; i <= I1; ++i)
			{
				const int32 c = j * W1 + i;
				const float s[4] = { Sc[c], Sc[c + 1], Sc[c + W1], Sc[c + W1 + 1] };
				const float Smin = FMath::Min(FMath::Min(s[0], s[1]), FMath::Min(s[2], s[3])), Smx = FMath::Max(FMath::Max(s[0], s[1]), FMath::Max(s[2], s[3]));
				SMax = FMath::Max(SMax, Smx);
				const bool bWet = Wd[j * NX + i] - 0.25f * (Bc[c] + Bc[c + 1] + Bc[c + W1] + Bc[c + W1 + 1]) > 0.003f;
				if (Smin > 0.15f) { ++NWall; WetWall += bWet; }
				else if (Smin > 0.f && Smx <= 0.10f) { ++NTun; WetTun += bWet; }
				else if (Smx == 0.f) { ++NRing; WetRing += bWet; }
			}
		}
		for (int32 c = 0; c < Bc.Num(); ++c) { Bc[c] -= Sc[c]; }   // 모래 b (입자 지면)
		double DbVol = 0.0;   // M4 T5: 격자 모래 부피 변화 (꼭짓점 Δb · 칸 넓이, 내부 꼭짓점 합 = 부피) + 부유사 (hC / (1 − p))
		for (int32 c = 0; c < Bc.Num(); ++c) { DbVol += ((double)Bc[c] - BCorner[c]) * Dx * Dy; }
		double SusVol = 0.0; { TArray<float> Ss; Grid->DownloadSus(Ss); for (float s : Ss) { SusVol += (double)s * Dx * Dy / (1.0 - 0.4); } }
		const float R = Sand->GetParams().Radius;
		float MinGap = 1e9f, Top = -1e9f; int32 Alive = 0, InPit = 0, Bad = 0;
		for (const FVector4f& X : SandPos)
		{
			if (SandPool::IsGrave(FVector3f(X))) { continue; }
			if (!FMath::IsFinite(X.X + X.Y + X.Z)) { ++Bad; continue; }
			++Alive;
			const float Gx = X.X / 100.f, Gy = X.Y / 100.f, H = 100.f * BedAt(Bc, Gx, Gy), Hb0 = 100.f * BedAt(BCorner, Gx, Gy);
			MinGap = FMath::Min(MinGap, X.Z - H - R);
			Top = FMath::Max(Top, X.Z + R - Hb0);
			if (X.Z - R < Hb0 - 1.f) { ++InPit; }   // 처음 지면보다 1 cm 넘게 아래 = 구덩이로 들어감
		}
		{
			const double PV = FMath::Cube((double)Sand->GetParams().Radius * 2.0 / 100.0);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T5 %.0fs: 입자 %d × D³ = %.5f m³ · 격자 Δb 부피 %.5f · 부유사 %.5f · 합 %.5f m³ (처음 %.5f)"), SimTime, Alive, Alive * PV, DbVol, SusVol, Alive * PV + DbVol + SusVol + HandM3, SandPos.Num() * PV);
		}
		UE_LOG(LogSandWaves, Display, TEXT("T6 메시 %.0fs: 지난 1 s 다시 만듦 %d / %d 프레임 · 프레임 평균 %.2f ms"), SimTime, MeshBuilds, MeshFrames, 1000.0 * (FPlatformTime::Seconds() - SecWall0) / FMath::Max(MeshFrames, 1)); MeshBuilds = MeshFrames = 0; SecWall0 = FPlatformTime::Seconds();
		UE_LOG(LogSandWaves, Display, TEXT("T6 입자 GPU 단계 %.0fs: 이웃·쌍 %.2f · 워밍·예측 %.2f · 반복 %.2f · 마무리 %.2f ms · 잠든 입자 %d · 깬 블록 %d · 배치 최대 %d 평균 %.1f · 쌍 %d · 조기종료 건너뜀 %d / 풂 %d"), SimTime, Sand->LastStageMs(0), Sand->LastStageMs(1), Sand->LastStageMs(2), Sand->LastStageMs(3), Sand->LastNumAsleep(), Sand->LastNumAwakeBlocks(), Sand->GetLastMaxBatch(), Sand->LastAvgBatch, Sand->LastPairs, Sand->LastConvSkipped, Sand->LastConvSolved);
		if (Sand->GetParams().bPassStamps)
		{
			const float* M = Sand->LastPassMs;
			UE_LOG(LogSandWaves, Display, TEXT("T6 반복 패스 %.0fs (가운데 반복, µs): 색 %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f · 결합 %.1f · 적용 %.1f · 합 %.1f"), SimTime,
				M[0]*1e3f, M[1]*1e3f, M[2]*1e3f, M[3]*1e3f, M[4]*1e3f, M[5]*1e3f, M[6]*1e3f, M[7]*1e3f, M[8]*1e3f, M[9]*1e3f,
				(M[0]+M[1]+M[2]+M[3]+M[4]+M[5]+M[6]+M[7]+M[8]+M[9])*1e3f);
		}
		{
			// M4 세굴 (milestones M4 검증): 블록 발자국 밖 30 cm 띠의 처음 대비 모래 바닥 변화 — 앞 (바다 +X) · 옆 (±Y) · 뒤 (−X) — 과 발자국 안 (기단). 평균 · 최저 cm
			const float Hm = SandHalfCm / 100.f, Ring = 0.3f;
			double Sum[4] = {}; float Min[4] = { 1e9f, 1e9f, 1e9f, 1e9f }; int32 Cnt[4] = {};
			double SumR[4] = {}, SumX[4] = {}; float MinX[4] = { 1e9f, 1e9f, 1e9f, 1e9f };   // 환원 몫 · 환원 뺀 변화 (= 흐름이 만든 변화)
			TArray<uint32> Rt; Grid->DownloadReturnTot(Rt); const float RtCm = 100.f * Grid->GetReturnScale();
			for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i)
			{
				const float dx = i * Dx - SandC.X, dy = j * Dx - SandC.Y;
				const float ax = FMath::Abs(dx), ay = FMath::Abs(dy);
				int32 k = -1;
				if (ax <= Hm && ay <= Hm) { k = 3; }
				else if (ax <= Hm + Ring && ay <= Hm + Ring) { k = ay > Hm && ax <= Hm ? 1 : (dx > 0.f ? 0 : 2); }
				if (k < 0) { continue; }
				const int32 c = j * (NX + 1) + i;
				const float d = 100.f * (Bc[c] - BCorner[c]);
				Sum[k] += d; Min[k] = FMath::Min(Min[k], d); ++Cnt[k];
				const float r = Rt.IsValidIndex(c) ? Rt[c] * RtCm : 0.f;
				SumR[k] += r; SumX[k] += d - r; MinX[k] = FMath::Min(MinX[k], d - r);
			}
			auto Avg = [&](int32 k) { return Cnt[k] ? (float)(Sum[k] / Cnt[k]) : 0.f; };
			UE_LOG(LogSandWaves, Display, TEXT("M4 세굴 %.0fs: 바닥 변화 cm (평균/최저) 앞 %.2f/%.2f · 옆 %.2f/%.2f · 뒤 %.2f/%.2f · 기단 %.2f/%.2f"), SimTime,
				Avg(0), Min[0], Avg(1), Min[1], Avg(2), Min[2], Avg(3), Min[3]);
			auto Av = [&](const double* S, int32 k) { return Cnt[k] ? (float)(S[k] / Cnt[k]) : 0.f; };
			UE_LOG(LogSandWaves, Display, TEXT("M4 세굴 환원 %.0fs: 환원 몫 cm 앞 %.2f · 옆 %.2f · 뒤 %.2f · 기단 %.2f | 환원 뺀 변화 (평균/최저) 앞 %.2f/%.2f · 옆 %.2f/%.2f · 뒤 %.2f/%.2f · 기단 %.2f/%.2f"), SimTime,
				Av(SumR, 0), Av(SumR, 1), Av(SumR, 2), Av(SumR, 3), Av(SumX, 0), MinX[0], Av(SumX, 1), MinX[1], Av(SumX, 2), MinX[2], Av(SumX, 3), MinX[3]);
			// 주저앉음 진단 ① 기단 안쪽 띠 (발자국 가장자리에서 안으로 0–10 · 10–30 · 30 cm+) 의 흐름 변화 (환원 뺀) 평균/최저
			double SI[3] = {}; float MI[3] = { 1e9f, 1e9f, 1e9f }; int32 CI[3] = {};
			for (int32 j = 0; j <= NY; ++j) for (int32 i = 0; i <= NX; ++i)
			{
				const float ax = FMath::Abs(i * Dx - SandC.X), ay = FMath::Abs(j * Dx - SandC.Y);
				if (ax > Hm || ay > Hm) { continue; }
				const float In = Hm - FMath::Max(ax, ay);
				const int32 k = In < 0.1f ? 0 : (In < 0.3f ? 1 : 2);
				const int32 c = j * (NX + 1) + i;
				const float x = 100.f * (Bc[c] - BCorner[c]) - (Rt.IsValidIndex(c) ? Rt[c] * RtCm : 0.f);
				SI[k] += x; MI[k] = FMath::Min(MI[k], x); ++CI[k];
			}
			// ② 기둥 (격자 칸) 마다 가장 낮은 산 입자의 간극 = 입자 바닥 (z − R) − 칸 가운데 모래 b. 매달린 기둥 = 간극 > R (밑이 파여 지지 잃음)
			// ③ 지난 1 s 에 무덤으로 간 입자: 그 칸의 지난 초 기둥 간극으로 분류 (매달린 칸 · 바닥에 닿은 칸)
			const float Rp = Sand->GetParams().Radius;
			const int32 NCell = NX * NY;
			TArray<float> ColZ; ColZ.Init(1e9f, NCell);
			TArray<float> ColTop; ColTop.Init(-1e9f, NCell);   // 기둥 꼭대기 (판 윗면) — 주저앉음 · 기울기
			auto CellOf = [&](const FVector3f& X) { const int32 i = FMath::Clamp((int32)(X.X / 100.f / Dx), 0, NX - 1), j = FMath::Clamp((int32)(X.Y / 100.f / Dx), 0, NY - 1); return j * NX + i; };
			int32 NAlive = 0, NRet = 0, NRetHang = 0, NRetLow = 0;
			if (ScourCell.Num() != SandPos.Num()) { ScourCell.Init(-1, SandPos.Num()); }
			for (int32 i = 0; i < SandPos.Num(); ++i)
			{
				const FVector3f X(SandPos[i]);
				if (SandPool::IsGrave(X))
				{
					const int32 pc = ScourCell[i];
					if (pc >= 0 && ScourColGap.IsValidIndex(pc)) { ++NRet; NRetHang += ScourColGap[pc] > Rp; NRetLow += ScourColGap[pc] <= 0.5f * Rp; }
					ScourCell[i] = -1; continue;
				}
				const int32 c = CellOf(X); ScourCell[i] = c; ++NAlive;
				ColZ[c] = FMath::Min(ColZ[c], X.Z); ColTop[c] = FMath::Max(ColTop[c], X.Z);
			}
			ScourColGap.Init(-1e9f, NCell);
			int32 NCol = 0, NHang = 0; float GapMax = 0.f;
			for (int32 c = 0; c < NCell; ++c)
			{
				if (ColZ[c] > 1e8f) { continue; }
				const float G = (ColZ[c] - Rp) - 100.f * BedAt(Bc, ((c % NX) + 0.5f) * Dx, ((c / NX) + 0.5f) * Dx);
				ScourColGap[c] = G; ++NCol;
				if (G > Rp) { ++NHang; GapMax = FMath::Max(GapMax, G); }
			}
			// ④ 내민 길이: 매달린 기둥에서 가장 가까운 받친 기둥 (간극 ≤ R) 까지 칸 거리 (4 이웃 BFS, 입자 있는 칸만 지남) × 칸 폭.
			//    사방이 받친 작은 구멍이면 1–2 칸, 내민 보면 길다. 문헌 L_max ≈ 12 cm (t 0.4 m, σ_t 2 kPa — D-M4-12)
			int32 OvMaxCells = 0, NOv10 = 0;
			{
				TArray<int32> Dist; Dist.Init(-1, NCell); TArray<int32> Q; Q.Reserve(NCell);
				for (int32 c = 0; c < NCell; ++c) { if (ScourColGap[c] > -1e8f && ScourColGap[c] <= Rp) { Dist[c] = 0; Q.Add(c); } }
				for (int32 h = 0; h < Q.Num(); ++h)
				{
					const int32 c = Q[h], ci = c % NX, cj = c / NX;
					const int32 Nb[4] = { ci > 0 ? c - 1 : -1, ci < NX - 1 ? c + 1 : -1, cj > 0 ? c - NX : -1, cj < NY - 1 ? c + NX : -1 };
					for (int32 n : Nb) { if (n >= 0 && Dist[n] < 0 && ScourColGap[n] > Rp) { Dist[n] = Dist[c] + 1; Q.Add(n); } }
				}
				for (int32 c = 0; c < NCell; ++c)
				{
					if (ScourColGap[c] <= Rp) { continue; }
					const int32 d = Dist[c] < 0 ? 999 : Dist[c];   // 999 = 받친 기둥과 이어지지 않음 (떨어진 덩어리)
					if (d < 999) { OvMaxCells = FMath::Max(OvMaxCells, d); }
					NOv10 += d < 999 && d * Dx * 100.f >= 10.f;
				}
			}
			{
				// 판 윗면: 발자국 안 기둥 꼭대기의 처음 바닥 대비 높이 — 가장자리 30 cm 띠를 앞 (+X) · 옆 · 뒤 로, 가운데. 평균 cm (기둥 수)
				double TS[4] = {}; int32 TN[4] = {};
				for (int32 c = 0; c < NCell; ++c)
				{
					if (ColTop[c] < -1e8f) { continue; }
					const float x = ((c % NX) + 0.5f) * Dx - SandC.X, y = ((c / NX) + 0.5f) * Dx - SandC.Y;
					const float ax = FMath::Abs(x), ay = FMath::Abs(y);
					if (ax > Hm || ay > Hm) { continue; }
					const float In = Hm - FMath::Max(ax, ay);
					const int32 k = In >= 0.3f ? 3 : (ay > ax ? 1 : (x > 0.f ? 0 : 2));
					TS[k] += ColTop[c] - 100.f * BedAt(BCorner, x + SandC.X, y + SandC.Y); ++TN[k];
				}
				UE_LOG(LogSandWaves, Display, TEXT("M4 판 윗면 %.0fs: 처음 바닥 위 cm (기둥) 앞 %.1f (%d) · 옆 %.1f (%d) · 뒤 %.1f (%d) · 가운데 %.1f (%d)"), SimTime,
					TN[0] ? TS[0] / TN[0] : 0.0, TN[0], TN[1] ? TS[1] / TN[1] : 0.0, TN[1], TN[2] ? TS[2] / TN[2] : 0.0, TN[2], TN[3] ? TS[3] / TN[3] : 0.0, TN[3]);
			}
			{
				// 진단: 메셔 SortCellsCS (해시 버킷마다 삽입 정렬) 와 같은 해시 — 가장 큰 버킷 · 무덤 수 · Σn² (정렬 일)
				const int32 N = SandPos.Num();
				const uint32 Table = FMath::RoundUpToPowerOfTwo((uint32)FMath::Max(64, 2 * N));
				TArray<int32> HC, CntG; HC.Init(0, Table); CntG.Init(0, Table);
				for (const FVector4f& X : SandPos)
				{
					const int32 cx = FMath::FloorToInt(X.X / 10.f), cy = FMath::FloorToInt(X.Y / 10.f), cz = FMath::FloorToInt(X.Z / 10.f);
					const uint32 H = ((uint32)(cx * 73856093)) ^ ((uint32)(cy * 19349663)) ^ ((uint32)(cz * 83492791));
					const uint32 K = H & (Table - 1u);
					++HC[K]; CntG[K] += SandPool::IsGrave(FVector3f(X));
				}
				int32 MaxB = 0, MaxG = 0; double Sum2 = 0;
				for (uint32 k = 0; k < Table; ++k) { Sum2 += (double)HC[k] * HC[k]; if (HC[k] > MaxB) { MaxB = HC[k]; MaxG = CntG[k]; } }
				UE_LOG(LogSandWaves, Display, TEXT("M4 메시 해시 %.0fs: 표 %u · 최대 버킷 %d (무덤 %d) · Σn² %.0f"), SimTime, Table, MaxB, MaxG, Sum2);
			}
			UE_LOG(LogSandWaves, Display, TEXT("M4 내민 길이 %.0fs: 매달린 기둥 중 받친 기둥까지 최대 %.0f cm · 10 cm 이상 %d 기둥"), SimTime, OvMaxCells * Dx * 100.f, NOv10);
			UE_LOG(LogSandWaves, Display, TEXT("M4 주저앉음 %.0fs: 기단 흐름 변화 (평균/최저) 가장자리 0–10 %.2f/%.2f · 10–30 %.2f/%.2f · 30+ %.2f/%.2f cm | 매달린 기둥 %d / %d (간극 최대 %.1f cm) · 산 %d | 지난 1 s 환원 %d (매달린 칸 %d · 바닥 닿은 칸 %d)"), SimTime,
				CI[0] ? SI[0] / CI[0] : 0.0, MI[0], CI[1] ? SI[1] / CI[1] : 0.0, MI[1], CI[2] ? SI[2] / CI[2] : 0.0, MI[2], NHang, NCol, GapMax, NAlive, NRet, NRetHang, NRetLow);
		}
		UE_LOG(LogSandWaves, Display, TEXT("M4 T1 %.0fs: 입자 %d (비유한 %d) · 처음 지면 위 최고 %.1f cm · 지면 최소 간극 %.2f cm · 구덩이 안 %d · 입자 GPU 평균 %.2f ms · 격자 GPU %.2f ms"),
			SimTime, Alive, Bad, Top, MinGap, InPit, SandGpuSum / FMath::Max(SandGpuN, 1), Grid->LastGpuMs());
		{
			// M4 T3: 입자 W — 포화 (≥ WSat, 결합 0) 수 · 밑 10 cm / 위 쪽 평균 W
			const TArray<float>& Wt = Sand->GetWet(); const TArray<FVector3f>& Ps = Sand->GetPositions();
			int32 NSat = 0, NLo = 0, NHi = 0; double WLo = 0, WHi = 0; FVector3d Cg(0); int32 NCg = 0;
			for (int32 i = 0; i < FMath::Min(Wt.Num(), Ps.Num()); ++i)
			{
				if (SandPool::IsGrave(Ps[i])) { continue; }
				NSat += Wt[i] >= Sand->GetParams().WSat; Cg += FVector3d(Ps[i]); ++NCg;
				const float Hb0 = 100.f * BedAt(BCorner, Ps[i].X / 100.f, Ps[i].Y / 100.f);
				if (Ps[i].Z - Hb0 < 10.f) { ++NLo; WLo += Wt[i]; } else { ++NHi; WHi += Wt[i]; }
			}
			TArray<FVector2f> Ld; Grid->DownloadLoad(Ld); FVector2d Fs(0); double Fa = 0; for (const FVector2f& F : Ld) { Fs += FVector2d(F); Fa += F.Size(); }
			Cg /= FMath::Max(NCg, 1);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T4 %.0fs: 벽 하중 합 (%.1f, %.1f) N · Σ|F| %.1f N · 입자 무게중심 (%.1f, %.1f, %.1f) cm"), SimTime, Fs.X, Fs.Y, Fa, Cg.X, Cg.Y, Cg.Z);
			UE_LOG(LogSandWaves, Display, TEXT("M4 T3 %.0fs: 포화 입자 %d · 밑 10 cm 평균 W %.2f (%d) · 위 평균 W %.2f (%d)"), SimTime, NSat, WLo / FMath::Max(NLo, 1), NLo, WHi / FMath::Max(NHi, 1), NHi);
		}
		UE_LOG(LogSandWaves, Display, TEXT("M4 T2 %.0fs: b_struct 최대 %.2f m · 벽 칸 젖음 %d/%d · 터널 칸 젖음 %d/%d · 둘레 칸 젖음 %d/%d"), SimTime, SMax, WetWall, NWall, WetTun, NTun, WetRing, NRing);
		SandGpuSum = 0.f; SandGpuN = 0;
	}
}
