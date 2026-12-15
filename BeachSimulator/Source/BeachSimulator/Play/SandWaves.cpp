#include "SandWaves.h"
#include "SandWavesLog.h"

#include "RHI.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderCore.h"
#include "Camera/CameraActor.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SandGridGpu.h"
#include "../Grid/SandGridCpu.h"
#include "../Mesh/SandMaterialBuilder.h"
#include "../Net/SandNetCore.h"
#include "EnvironmentClock.h"
#include "DrawDebugHelpers.h"
#include "../UI/BayPlayerController.h"
#include "../UI/BayUISubsystem.h"
#include "../UI/BaySession.h"
#include "../UI/BaySaveFiles.h"
#include "../UI/BayAutosave.h"

DEFINE_LOG_CATEGORY(LogSandWaves);
// perf-01 v1: 그림자 드리우는 메시 고르기 (v2: 바깥 바닥이 VSM 래스터의 대부분 −0.91 ms) (비트 1 안쪽 조각·옆 장 · 2 바깥 · 4 후빈 · 8 모래 블록). WPO 메시는 VSM 캐시가 매 프레임 무효
// ui-01a t3: 화면 디버그 글자 (AddOnScreenDebugMessage). −1 = 자동 (UI 가 뜨면 0, 아니면 1 — 측정 · 스크린샷 실행은 그대로). 브러시 원 (DrawDebugCircle) 은 지금 유일한 커서 표시라 늘 그림
static TAutoConsoleVariable<int32> CVarBayDevHud(TEXT("Bay.DevHud"), -1, TEXT("ui-01a: SandWaves 디버그 글자. -1 자동 (UI 가 뜨면 0, 아니면 1) · 0 끔 · 1 켬"), ECVF_Default);
static TAutoConsoleVariable<int32> CVarSandWavesShadowMask(TEXT("r.SandWaves.ShadowMask"), 13, TEXT("perf-01 v1: 그림자 드리우는 메시 비트 (1 안쪽 · 2 바깥 · 4 후빈 · 8 모래 블록). 기본 13 = 바깥 (깊은 물 아래 바닥) 끔 — 장면 −0.9 ms, 화면 차 없음"), ECVF_Default);

bool USandWavesSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// ui-01a t6: 명령줄 -sandwaves, 또는 세션이 정한 해변 (타이틀 "새 해변"). 세션은 Outer 월드의 GameInstance 에서 —
	//   LoadMap 이 SetGameInstance 를 InitWorld (→ 서브시스템 만듦) 앞에서 부른다. 세션이 "타이틀로" 를 정했으면 명령줄 플래그가 있어도 안 만든다
	return BayWantsSandWaves(BayBeachCmd(UBaySession::Get(Outer), FCommandLine::Get()));
}

void USandWavesSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (!World.IsGameWorld()) { return; }
	UndoCtl.BindHost(*this);
	StateCtl.BindHost(*this);   // ui-02 t2 · t4: 뜨기 · 적용 · 불러오기 (격자는 Init)   // ui-02 t3: 켜짐 판정 · 알림 (슬롯은 InitUndo)
	const TCHAR* Cmd = BayBeachCmd(UBaySession::Get(&World), FCommandLine::Get());   // ui-01a t6: 세션이 정했으면 그 인자 (기본 해변), 아니면 명령줄. 개발 플래그 (t6profile 등) 는 계속 명령줄
	FWaveScene Sc;
	BuildWaveScene(Cmd, Sc);
	NX = Sc.NX; NY = Sc.NY; Dy = Sc.Dy; BCorner = Sc.BCorner; BCellV = Sc.BCellV; H0 = Sc.H0; Hs = Sc.Hs; bZone = Sc.G.FricX > 0.f; Xs0 = (float)Sc.Xs;
	FSandGridGpuInit& G = Sc.G;
	const double Xs = Sc.Xs;
	// T6: 게임은 모래 켬 — 판 구덩이가 사태로 무너져야 한다. 측정 경로 기본은 그대로 (BuildWaveScene). -nomorph 로 끔. mp-01 5-6: 클라이언트 (-mpjoin) 는 끔 — bed 는 방장 것
	if (!FParse::Param(Cmd, TEXT("nomorph")) && !FSandNetSession::IsClient(Cmd)) { G.bMorph = true; G.bSus = FParse::Param(Cmd, TEXT("sus")); }
	G.bAvalDiag = !FParse::Param(Cmd, TEXT("aval4"));   // 사태 8 이웃 — 판 구덩이가 사각뿔이 되지 않게. -aval4 로 예전 4 이웃
	Tools.Configure(Cmd);   // -handcap= · -wavetooltest
	Xs1 = (float)Xs;
	// 맵에 놓인 예전 입자 시험 액터는 끈다 (프레임마다 14ms — 이 화면과 무관)
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("SpikeActor"))) { It->SetActorTickEnabled(false); It->SetActorHiddenInGame(true); }
	}
	if (Sc.bNest) { GridOuter = MakeUnique<FSandGridGpu>(); GridOuter->Init(Sc.GO); G.NestOuter = GridOuter.Get(); }
	if (Sc.bNest) { OutDx = Sc.GO.Dx; OutNX = Sc.GO.NX; OutNY = Sc.GO.NY; }
	Grid = MakeUnique<FSandGridGpu>();
	Grid->Init(G);
	FSandGridGpu::EnableSceneHook();   // perf-01 a1: r.SandGrid.Async 1 이면 장면 graph 안 async compute
	UE_LOG(LogSandWaves, Display, TEXT("%s"), *Sc.Info);

	// 메시: 지형(모래) · 물 — Step 칸마다 정점
	const int32 VX = NX / Step + 1, VY = NY / Step + 1;
	AActor* Actor = World.SpawnActor<AActor>();
	Mesh = NewObject<UProceduralMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	Actor->SetActorLocation(FVector(300.0, -NY * Dy * 50.0, (Sc.bNest ? FMath::Max(H0, Sc.GO.BoundaryDepth) : H0) * 100.0 + 2.0));   // nesting 이면 바깥 격자 최대 수심 기준 — 안 그러면 바깥 바닥 (최대 3.3 m) 이 맵 바닥판 아래에 묻혀 체크무늬가 보임 (m3-log #76)   // 가장 깊은 곳이 바닥판(z = 0) 위로
	GridBase = Actor->GetActorLocation();
	{ FSandToolGrid TG; TG.Grid = Grid.Get(); TG.BCorner = &BCorner; TG.NX = NX; TG.NY = NY; TG.Dx = Dx; TG.Dy = Dy; TG.GridBase = GridBase; TG.TestX = Xs1; Tools.BindGrid(TG); }
	FBeachSkyLayout SkyL; SkyL.Base = GridBase;
	TArray<FVector> TV; TArray<int32> Tri; TArray<FVector> Nrm; TArray<FVector2D> UV; TArray<FProcMeshTangent> Tan;
	auto Corner = [&](int32 vi, int32 vj) { return BCorner[FMath::Min(vj * Step, NY) * (NX + 1) + FMath::Min(vi * Step, NX)]; };
	for (int32 vj = 0; vj < VY; ++vj)
	for (int32 vi = 0; vi < VX; ++vi)
	{
		TV.Add(FVector(vi * Step * Dx * 100.0, vj * Step * Dy * 100.0, Corner(vi, vj) * 100.0));
		const float zx = Corner(FMath::Min(vi + 1, VX - 1), vj) - Corner(FMath::Max(vi - 1, 0), vj);
		const float zy = Corner(vi, FMath::Min(vj + 1, VY - 1)) - Corner(vi, FMath::Max(vj - 1, 0));
		Nrm.Add(FVector(-zx / (2.0 * Step * Dx), -zy / (2.0 * Step * Dy), 1.0).GetSafeNormal());
		UV.Add(FVector2D(vi, vj));
	}
	for (int32 vj = 0; vj + 1 < VY; ++vj)
	for (int32 vi = 0; vi + 1 < VX; ++vi)
	{
		const int32 a = vj * VX + vi, b = a + 1, c = a + VX, d = c + 1;
		Tri.Append({ a, c, b, b, c, d });
	}
	// T5: 정점은 처음 바닥 (경계 상자용), 실제 높이 · 색은 재질이 GridRt 에서 읽는다 (WPO)
	for (int32 v = 0; v < TV.Num(); ++v) { UV[v] = FVector2D((double)(v % VX) * Step / NX, (double)(v / VX) * Step / NY); }
	TArray<FColor> NoCol;
	// 넓은 안쪽 (m3-log #105): 메시를 해안 방향 ChunkM 조각마다 컴포넌트로 → 화면 밖 조각은 컬링. 안쪽이 바깥 폭만큼 넓으면 옆 장도 기본 0 (#104: 장만 빼도 −1.8 ms)
	float ChunkM = NY * Dy >= 60.f ? 20.f : 0.f; FParse::Value(Cmd, TEXT("meshchunk="), ChunkM);
	TilesDef = ChunkM > 0.f ? 0 : 2;
	int32 TilesIn = TilesDef; FParse::Value(Cmd, TEXT("tiles="), TilesIn); TilesIn = FMath::Clamp(TilesIn, 0, 8);
	const int32 NMainV = TV.Num(), NMainT = Tri.Num();
	// 파도 모양 (m3-log #61): y 는 주기 경계라 같은 UV 의 판을 옆으로 이어 붙이면 이음매가 없다 — 영역 옆면 (수직 벽) 이 안 보이게. -tiles= (한쪽 장 수, 기본 2)
	{
		// 옆 장은 정점 4 칸 (20 cm) 간격 — 가운데 장만 촘촘히 (렌더 스레드 +3.6 ms → 줄임, m3-log #66)
		const int32 Sd = 4, SdY = FMath::Max(1, FMath::RoundToInt(Sd * Dx / Dy)), SX = NX / Sd + 1, SY = NY / SdY + 1;   // y 도 ~20 cm (dy 가 굵으면 칸마다)
		TArray<FVector> SV, SN; TArray<FVector2D> SU; TArray<int32> ST;
		for (int32 sj = 0; sj < SY; ++sj)
		for (int32 si = 0; si < SX; ++si)
		{
			const int32 ci = FMath::Min(si * Sd, NX), cj = FMath::Min(sj * SdY, NY);
			SV.Add(FVector(ci * Dx * 100.0, cj * Dy * 100.0, BCorner[cj * (NX + 1) + ci] * 100.0));
			SN.Add(FVector::UpVector);
			SU.Add(FVector2D((double)ci / NX, (double)cj / NY));
		}
		for (int32 sj = 0; sj + 1 < SY; ++sj)
		for (int32 si = 0; si + 1 < SX; ++si) { const int32 q = sj * SX + si; ST.Append({ q, q + SX, q + 1, q + 1, q + SX, q + SX + 1 }); }
		for (int32 t = -TilesIn; t <= TilesIn; ++t)
		{
			if (t == 0) { continue; }
			const int32 Off = TV.Num();
			for (int32 v = 0; v < SV.Num(); ++v) { TV.Add(SV[v] + FVector(0.0, t * NY * Dy * 100.0, 0.0)); Nrm.Add(SN[v]); UV.Add(SU[v]); }
			for (int32 q = 0; q < ST.Num(); ++q) { Tri.Add(ST[q] + Off); }
		}
	}
	InnerMeshes.Reset();
	if (ChunkM <= 0.f)
	{
		Mesh->CreateMeshSection(0, TV, Tri, Nrm, UV, NoCol, Tan, false);
		Mesh->CreateMeshSection(1, TV, Tri, Nrm, UV, NoCol, Tan, false);
		Mesh->SetBoundsScale(2.f);
		InnerMeshes.Add(Mesh);
	}
	else
	{
		// 조각 경계 줄은 양쪽에 같은 정점 (같은 UV · 위치) → WPO 뒤에도 틈 없음. 경계 상자는 BoundsScale (가로도 2 배 — 컬링이 둔해짐) 대신
		// 삼각형이 안 쓰는 정점 2 개로 z 만 넓힘 (물 · 처오름은 처음 바닥보다 높다)
		auto Build = [&](UProceduralMeshComponent* C, TArray<FVector>& V, TArray<int32>& T, TArray<FVector>& N, TArray<FVector2D>& U)
		{
			FBox Bx(V); const FVector Ce = Bx.GetCenter();
			V.Add(FVector(Ce.X, Ce.Y, Bx.Min.Z - 50.0)); V.Add(FVector(Ce.X, Ce.Y, Bx.Max.Z + 300.0));
			N.Add(FVector::UpVector); N.Add(FVector::UpVector); U.Add(FVector2D::ZeroVector); U.Add(FVector2D::ZeroVector);
			C->CreateMeshSection(0, V, T, N, U, NoCol, Tan, false);
			C->CreateMeshSection(1, V, T, N, U, NoCol, Tan, false);
			InnerMeshes.Add(C);
		};
		auto NewComp = [&]() { UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(Actor); C->SetupAttachment(Mesh); C->RegisterComponent(); return C; };
		const int32 Rc = FMath::Max(1, FMath::RoundToInt(ChunkM / (Step * Dy)));
		for (int32 r0 = 0; r0 + 1 < VY; r0 += Rc)
		{
			const int32 r1 = FMath::Min(r0 + Rc, VY - 1);
			TArray<FVector> V, N; TArray<FVector2D> U; TArray<int32> T;
			for (int32 vj = r0; vj <= r1; ++vj) for (int32 vi = 0; vi < VX; ++vi) { const int32 k = vj * VX + vi; V.Add(TV[k]); N.Add(Nrm[k]); U.Add(UV[k]); }
			for (int32 vj = 0; vj < r1 - r0; ++vj) for (int32 vi = 0; vi + 1 < VX; ++vi) { const int32 a = vj * VX + vi, b = a + 1, c = a + VX, d = c + 1; T.Append({ a, c, b, b, c, d }); }
			Build(r0 == 0 ? Mesh.Get() : NewComp(), V, T, N, U);
		}
		// 옆 장: 장마다 한 컴포넌트 (TV 의 NMainV 뒤, 장마다 같은 수)
		const int32 NTile = 2 * TilesIn;
		if (NTile > 0)
		{
			const int32 PerV = (TV.Num() - NMainV) / NTile, PerT = (Tri.Num() - NMainT) / NTile;
			for (int32 t = 0; t < NTile; ++t)
			{
				const int32 Ov = NMainV + t * PerV, Ot = NMainT + t * PerT;
				TArray<FVector> V(&TV[Ov], PerV), N(&Nrm[Ov], PerV); TArray<FVector2D> U(&UV[Ov], PerV); TArray<int32> T;
				for (int32 q = 0; q < PerT; ++q) { T.Add(Tri[Ot + q] - Ov); }
				Build(NewComp(), V, T, N, U);
			}
		}
		UE_LOG(LogSandWaves, Display, TEXT("안쪽 메시 조각 %d 개 (%.0f m, 옆 장 %d)"), InnerMeshes.Num(), Rc * Step * Dy, NTile);
	}
	GridRt = NewObject<UTextureRenderTarget2D>(this);
	GridRt->bCanCreateUAV = true;
	GridRt->AddressX = GridRt->AddressY = TA_Clamp;
	GridRt->ClearColor = FLinearColor::Black;
	GridRt->InitCustomFormat(NX, NY, PF_A32B32G32R32F, false);
	GridRt->UpdateResourceImmediate(true);
	Grid->SetExportTarget(GridRt->GameThread_GetRenderTargetResource(), 1.f / 60.f / 1800.f);   // 마름 이완 Δt/τ, τ 30 분 (papers D-M5-1 — 젖은 표면은 게임 몇 분 동안 거의 안 마른다)
	auto Mid = [&](const FString& Path, int32 Section, const TCHAR* Name)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name));
		if (!Base) { UE_LOG(LogSandWaves, Warning, TEXT("%s 없음 — 커맨드릿 -makewatermat 로 만들 것"), Name); return; }
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		D->SetTextureParameterValue(TEXT("GridTex"), GridRt);
		D->SetScalarParameterValue(TEXT("CellCm"), Dx * 100.f);
		D->SetScalarParameterValue(TEXT("CellYCm"), Dy * 100.f);   // 해안 방향 칸 (m3-log #103)
		for (UProceduralMeshComponent* C : InnerMeshes) { C->SetMaterial(Section, D); }
	};
	Mid(SandMaterial::SandGridPath(), 0, TEXT("M_SandGrid"));
	Mid(SandMaterial::WaterPath(), 1, TEXT("M_Water"));
	// 먼 바다 (m3-log #64): 바깥 격자 (nesting) 를 안쪽 끝 너머로 그려 수직 벽 · 바둑판 바닥을 가린다. 같은 액터 기준, x 원점 같음, y 주기라 좌우 타일도 같은 수
	if (GridOuter.IsValid() && Sc.bNest)
	{
		const FSandGridGpuInit& O = Sc.GO;
		const int32 I0 = FMath::Clamp(FMath::FloorToInt(NX * Dx / O.Dx) - 1, 0, O.NX - 1);   // 안쪽 끝 한 칸 앞부터 (겹쳐 틈 없게)
		const int32 Os = 2;   // 먼 바다 정점 간격 (칸) — 렌더 비용 (m3-log #66)
		const int32 OVX = (O.NX - I0) / Os + 1, OVY = O.NY + 1;
		AActor* OA = World.SpawnActor<AActor>();
		OuterMesh = NewObject<UProceduralMeshComponent>(OA);
		OA->SetRootComponent(OuterMesh);
		OuterMesh->RegisterComponent();
		OA->SetActorLocation(GridBase);
		TArray<FVector> OV, ON; TArray<FVector2D> OU; TArray<int32> OT; TArray<FProcMeshTangent> OTan; TArray<FColor> OC;
		const double OW = O.NY * O.Dy * 100.0;   // 바깥 폭 (cm) — F4 -outly= 로 넓으면 안쪽 폭과 다름 (이전엔 NY*Dx 간격이라 겹침)
		int32 Tiles = FMath::Max(1, FMath::CeilToInt(128.0 / (O.NY * O.Dy) - 1e-3)); FParse::Value(Cmd, TEXT("outertiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 20);   // 한쪽 ~128 m (기본 폭이면 이전과 같은 10 장)   // 먼 바다는 시야가 넓어 더 많이 (칸 25 cm 라 가벼움)
		for (int32 t = -Tiles; t <= Tiles; ++t)
		{
			const int32 Off = OV.Num();
			for (int32 vj = 0; vj < OVY; ++vj)
			for (int32 vi = 0; vi < OVX; ++vi)
			{
				const int32 i = FMath::Min(I0 + vi * Os, O.NX);
				OV.Add(FVector(i * O.Dx * 100.0, vj * O.Dy * 100.0 + t * OW, O.BCorner[vj * (O.NX + 1) + i] * 100.0));
				ON.Add(FVector::UpVector);
				OU.Add(FVector2D((double)i / O.NX, (double)vj / O.NY));
			}
			for (int32 vj = 0; vj + 1 < OVY; ++vj)
			for (int32 vi = 0; vi + 1 < OVX; ++vi)
			{
				const int32 a = Off + vj * OVX + vi, b = a + 1, c = a + OVX, d = c + 1;
				OT.Append({ a, c, b, b, c, d });
			}
		}
		OuterMesh->CreateMeshSection(0, OV, OT, ON, OU, OC, OTan, false);
		OuterMesh->CreateMeshSection(1, OV, OT, ON, OU, OC, OTan, false);
		OuterMesh->SetBoundsScale(4.f);
		SkyL.Outer = FBox2D(FVector2D(I0 * O.Dx * 100.0, -Tiles * OW), FVector2D(O.NX * O.Dx * 100.0, (Tiles + 1) * OW));
		OuterRt = NewObject<UTextureRenderTarget2D>(this);
		OuterRt->bCanCreateUAV = true;
		OuterRt->AddressX = OuterRt->AddressY = TA_Clamp;
		OuterRt->ClearColor = FLinearColor::Black;
		OuterRt->InitCustomFormat(O.NX, O.NY, PF_A32B32G32R32F, false);
		OuterRt->UpdateResourceImmediate(true);
		GridOuter->SetExportTarget(OuterRt->GameThread_GetRenderTargetResource(), 1.f / 60.f / 1800.f);
		auto OMid = [&](const FString& Path, int32 Section, const TCHAR* Name)
		{
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name));
			if (!Base) { return; }
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
			D->SetTextureParameterValue(TEXT("GridTex"), OuterRt);
			D->SetScalarParameterValue(TEXT("CellCm"), O.Dx * 100.f);
			D->SetScalarParameterValue(TEXT("CellYCm"), O.Dy * 100.f);
			OuterMesh->SetMaterial(Section, D);
		};
		OMid(SandMaterial::SandGridPath(), 0, TEXT("M_SandGrid"));
		OMid(SandMaterial::WaterPath(), 1, TEXT("M_Water"));
	}

	// 후빈 (m3-log #71 · papers D-M7-7): 계산 땅끝 (x 0, 1.30 m) 뒤로 고정 모래 — 사구 발치 z_t 2.53 m (USGS OFR 2015-1154 Table 2 평균) 까지
	//   경사 0.059 (같은 표 MHW ~ 발치 평균) → 약 21 m. 그 뒤는 사구 문헌 전까지 발치 높이 평지 (임시). 물리 계산 밖 — 평상 처오름 최고 1.15 m 는 땅끝을 안 넘음 (#70). -nobackshore 로 끔
	if (!FParse::Param(Cmd, TEXT("nobackshore")))
	{
		const float Z0 = BCorner[0], Zt = 2.53f, Mb = 0.059f, Flat = 30.f, Bs = 0.25f;
		const float Lb = FMath::Max(0.f, (Zt - Z0) / Mb), L = Lb + Flat;
		const int32 BX = FMath::CeilToInt(L / Bs) + 1;
		int32 Tiles = TilesDef; FParse::Value(Cmd, TEXT("tiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 8);
		const float Y0 = -Tiles * NY * Dy, Y1 = (Tiles + 1) * NY * Dy;
		const int32 BY = FMath::CeilToInt((Y1 - Y0) / 0.5f) + 1;
		AActor* BA = World.SpawnActor<AActor>();
		UProceduralMeshComponent* BM = NewObject<UProceduralMeshComponent>(BA);
		BA->SetRootComponent(BM); BM->RegisterComponent(); BA->SetActorLocation(GridBase);
		BackMesh = BM;
		TArray<FVector> BV, BN; TArray<FVector2D> BU; TArray<int32> BT; TArray<FColor> BC; TArray<FProcMeshTangent> BTan;
		for (int32 vj = 0; vj < BY; ++vj)
		for (int32 vi = 0; vi < BX; ++vi)
		{
			const float d = FMath::Min(vi * Bs, L);   // 땅끝에서 땅쪽 거리
			const float z = Z0 + Mb * FMath::Min(d, Lb);
			BV.Add(FVector(-d * 100.0, (Y0 + FMath::Min(vj * 0.5f, Y1 - Y0)) * 100.0, z * 100.0));
			BN.Add(FVector(d < Lb ? Mb : 0.f, 0.f, 1.f).GetSafeNormal());
			BU.Add(FVector2D::ZeroVector);   // M_Sand 는 UV 를 모션 벡터로 씀 — 0 = 정지
		}
		for (int32 vj = 0; vj + 1 < BY; ++vj)
		for (int32 vi = 0; vi + 1 < BX; ++vi) { const int32 a = vj * BX + vi, b = a + 1, c = a + BX, e = c + 1; BT.Append({ a, b, c, b, e, c }); }
		BM->CreateMeshSection(0, BV, BT, BN, BU, BC, BTan, false);
		if (UMaterialInterface* Sm = LoadObject<UMaterialInterface>(nullptr, *(FString(SandMaterial::DefaultPath()) + TEXT(".M_Sand")))) { BM->SetMaterial(0, Sm); }
		SkyL.LandBackX = -L * 100.0; SkyL.LandZ = Zt * 100.0;
	}
	{
		// 배경 (papers D-L1): 메시가 덮는 범위 밖을 바다 · 땅 평면으로, 템플릿 산 숨김, 구름 fair-weather cumulus. -keepterrain 이면 예전 그대로
		int32 Tiles = TilesDef; FParse::Value(Cmd, TEXT("tiles="), Tiles); Tiles = FMath::Clamp(Tiles, 0, 8);
		if (SkyL.LandZ == 0.0) { SkyL.LandZ = BCorner[0] * 100.0; }
		SkyL.Inner = FBox2D(FVector2D(SkyL.LandBackX, -Tiles * NY * Dy * 100.0), FVector2D(NX * Dx * 100.0, (Tiles + 1) * NY * Dy * 100.0));
		SkyL.ShoreX = NX * Dx * 100.0;
		for (int32 i = 0; i < NX; ++i) { if (BCorner[i] > 0.f && BCorner[i + 1] <= 0.f) { SkyL.ShoreX = (i + BCorner[i] / (BCorner[i] - BCorner[i + 1])) * Dx * 100.0; break; } }
		Sky.Setup(World, Cmd, SkyL, this);
	}

	for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
	{
		It->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		It->SetActorRotation(FRotator(-40.0, 150.0, 0.0));
		break;
	}
	// 카메라: 땅 쪽 위에서 바다를 비스듬히
	const FVector Base = Actor->GetActorLocation();
	const bool bLand = FParse::Param(Cmd, TEXT("camland"));   // 확인용: 바다에서 땅 (후빈) 쪽을 봄
	const bool bTop = FParse::Param(Cmd, TEXT("camtop"));   // 확인용: 바깥 격자 위에서 비스듬히 내려다봄 (m3-log #76)
	const FVector Eye = bTop ? Base + FVector(3000.0, NY * Dy * 50.0 - 6000.0, 3500.0) : Base + (bLand ? FVector(Xs * 100.0 + 600.0, NY * Dy * 50.0, 250.0) : FVector(Xs * 100.0 - 700.0, NY * Dy * 50.0, 300.0));
	const FVector Look = bTop ? Base + FVector(10000.0, NY * Dy * 50.0, -200.0) : Base + (bLand ? FVector(-1500.0, NY * Dy * 50.0, 100.0) : FVector(Xs * 100.0 + 500.0, NY * Dy * 50.0, 0.0));
	const FRotator Rot = (Look - Eye).Rotation();
	FreeCam.SetRotation(Rot);
	Cam = World.SpawnActor<ACameraActor>(Eye, Rot);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(&World, 0))
	{
		PC->SetViewTarget(Cam);
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	if (FParse::Param(Cmd, TEXT("wavesand")) && FSandNetSession::IsRequested(Cmd)) { UE_LOG(LogSandWaves, Warning, TEXT("mp-01: 멀티에선 입자 모래 (-wavesand) 를 켜지 않는다 — 입자 동기화 전 (설계 5-6)")); }
	else if (FParse::Param(Cmd, TEXT("wavesand")))
	{
		if (FMath::Abs(Dy - Dx) > 1e-4f) { UE_LOG(LogSandWaves, Warning, TEXT("-wavesand 는 dx = dy 격자만 (지금 dy %.2f m) — 입자 모래 끔"), Dy); }
		else
		{
			FSandParticleGrid PG; PG.Grid = Grid.Get(); PG.BCorner = &BCorner; PG.NX = NX; PG.NY = NY; PG.Dx = Dx; PG.Dy = Dy; PG.GridBase = GridBase;
			Particles = MakeUnique<FSandParticleMode>(PG);
			Particles->Init(World, Cmd, Xs1, Tools.Ledger.HandCapM3);
		}
	}
	Diag.Init(Cmd);   // 측정 · 진단 (Play/WaveDiagnostics.h)
	if (FSandNetSession::IsRequested(Cmd))   // mp-01 ④ — 플래그 없으면 null
	{
		const float Key[4] = { (float)NX, (float)NY, Dx, Dy };
		const uint32 SceneHash = FCrc::MemCrc32(Key, sizeof(Key), FCrc::StrCrc32(*Sc.Info));   // 방장 · 클라이언트 장면이 같은지 (5-4)
		Net = FSandNetSession::CreateFromCommandLine(Cmd, World, *Grid, Dx, Dy, G.bPeriodicY, SceneHash, [this](const FSandResolvedStamp& S) { ApplyRemote(S); });   // ui-02 t6: 다음 Advance 직전까지 잡아 둠
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USandWavesSubsystem::Tick));
	bUIShown = BayShouldShowUI(IsRunningCommandlet(), Cmd);
	StateCtl.Init(&World, *Grid, GridOuter.Get(), Net.Get(), BayNormalizeBeachArgs(Cmd));   // ui-02 t2 · t4 (R5): 장면 플래그만 — 플래그 실행의 저장도 보통 실행에서 열림
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(&World)) { UI->SetSimSource(this); }   // ui-01a t3: HUD 값
	InitUndo();   // ui-02 t3
	StateCtl.BeginPendingLoad();   // ui-02 t4
	InitSaveHooks();   // ui-02 t5
}

void USandWavesSubsystem::GetHudData(FBayHudData& Out) const
{
	Out.SimTime = SimTime;
	Out.HandFill01 = Tools.Ledger.HandFill01();
	Out.BrushRadiusM = Tools.BrushR;
	Out.bTideKnown = false;   // 조석 M5
	Out.UndoNote = UndoNoteText; Out.UndoNoteSerial = UndoNoteSerial;   // ui-02 t3
}

bool USandWavesSubsystem::DevHudOn() const
{
	const int32 V = CVarBayDevHud.GetValueOnGameThread();
	return V < 0 ? !bUIShown : V != 0;
}

void USandWavesSubsystem::Deinitialize()
{
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(GetWorld())) { if (UI->GetSimSource() == this) { UI->SetSimSource(nullptr); } }
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	if (Particles) { Particles->ReleaseSurface(); }
	if (Grid.IsValid()) { Grid->SetStructSource(nullptr, FSandGridGpu::FStructMap()); }
	UndoCtl.Shutdown();   // ui-02 t3: 손님 입장 연결 해제 · 되돌리기 VRAM
	StateCtl.Shutdown();   // ui-02 t6 (R7-1): 기다리던 · 받던 상태 뜨기 → 실패 (nullptr)
	FlushRenderingCommands();
	FSandGridGpu::FlushPendingJobs();   // 입자 모드: 쌓인 async 격자 작업이 입자 시뮬 (Sim) 을 날 포인터로 쥠 — 입자 모드를 지우기 전에 돌림 (격자 소멸자가 돌리면 지운 Sim 을 읽어 렌더 스레드 크래시)
	Particles.Reset();
	Tools.BindGrid(FSandToolGrid());   // 격자보다 먼저 놓음 (끊긴 포인터를 안 들게)
	Grid.Reset();
	GridOuter.Reset();
	Super::Deinitialize();
}

void USandWavesSubsystem::BeforeToolStamps(bool bHeld, bool bWillStamp)
{
	if (Particles) { Particles->BeginToolFrame(); }   // 입자 쌓기 높이 — 프레임마다 새로
	UndoCtl.StrokeEdge(bHeld, bWillStamp);  // ui-02 t3: 누르기 시작 프레임에 되돌리기 칸 뜨기 — 이 프레임 스탬프를 넣기 전
	FlushHeldRemote();                  // ui-02 t6: 지난 Tick 뒤 (멈춘 동안 포함) 온 넷 명령 — 이 프레임 Advance 가 넣음 (로컬 도구 앞). 최종 리뷰 M2: 뜨기 뒤 (쌓인 스탬프가 있으면 CaptureSlot 이 거부)
}

void USandWavesSubsystem::UpdateSwash()
{
	// T5: 렌더는 GPU 안에서 끝남 — CPU 는 swash 마찰 구역 · 진단용 수면만 1 s 마다 비동기로
	SimTime = Grid->LastSimTime();
	if (SimTime >= NextWReq) { Grid->RequestW(); NextWReq = SimTime + 1.f; }
	if (!Grid->PollW(LastW)) { return; }
	if (bZone) { Grid->SetFricX(Swash.Update(LastW, BCellV, NX, NY, Dx, SimTime)); }
	if (FMath::FloorToInt(SimTime / 5.f) != LastDiag)
	{
		LastDiag = FMath::FloorToInt(SimTime / 5.f);
		double V = 0, Lev = 0; int32 Nl = 0; int32 Shore = NX;
		for (int32 j = 0; j < NY; ++j) for (int32 i = 0; i < NX; ++i)
		{
			const int32 k = j * NX + i; const float h = LastW[k] - BCellV[k];
			V += FMath::Max(0.f, h);
			if (i > NX - 20) { Lev += LastW[k]; ++Nl; }
			if (h > 0.003f) { Shore = FMath::Min(Shore, i); }
		}
		UE_LOG(LogSandWaves, Display, TEXT("T3 진단 %.0fs: 물 부피 %.2f m³ · 경계 근처 평균 수위 %+.3f m · 물 닿은 땅 쪽 끝 x %.2f m (정지 물가 %.2f)"),
			SimTime, V * Dx * Dy, Lev / FMath::Max(1, Nl), Shore * Dx, Xs0);
	}
}

bool USandWavesSubsystem::Tick(float DeltaTime)
{
	Diag.BeginFrame(SimTime);   // Tick 번호 · A/B cvar · 프레임 시간 (일찍 돌아가는 프레임도)
	UWorld* World = GetWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!Grid.IsValid() || !PC || !Cam) { if (Grid.IsValid()) { StateCtl.Tick(); } return true; }   // ui-02 t3: 컨트롤러 · 카메라가 없어도 뜨기 대기 · 받기는 돈다 (Advance 없는 프레임 — 멈춤과 같음)
	StateCtl.ApplyPendingLoad();   // ui-02 t4: 불러온 해변 — 이 Tick 의 시계 · 격자 Advance 전에
	if (const int32 Sm = CVarSandWavesShadowMask.GetValueOnGameThread(); Sm != ShadowMaskNow)
	{
		ShadowMaskNow = Sm;
		for (UProceduralMeshComponent* C : InnerMeshes) { if (C) { C->SetCastShadow((Sm & 1) != 0); } }
		if (OuterMesh) { OuterMesh->SetCastShadow((Sm & 2) != 0); }
		if (BackMesh) { BackMesh->SetCastShadow((Sm & 4) != 0); }
		if (Particles) { Particles->SetCastShadow((Sm & 8) != 0); }
	}
	const bool bAuto = Diag.IsAutoRun();
	float Dt = bAuto ? 1.f / 60.f : FMath::Min(DeltaTime, 1.f / 30.f);   // 자동 시험은 고정 (프레임 속도와 무관하게 같은 장면)
	if (Net)   // mp-01 ③ — 클라이언트 시간 보정: 배율은 1/30 상한 뒤에 (5-4) · 접속 때 한 번 방장 시간으로
	{
		Dt *= Net->TimeScale();
		float J = 0.f;
		if (Net->TakeTimeJump(J)) { Grid->SetSimTime(J); if (GridOuter.IsValid()) { GridOuter->SetSimTime(J); } }
	}
	if (!bAuto) { FreeCam.Update(PC, Cam, Dt); }
	// ui-01a t5: 메뉴 · 확인창이 떠 있으면 시뮬 멈춤 (하늘 · 도구 · 격자 · 모래 · 물가 건너뜀, 화면은 마지막 그대로). UI 없는 실행은 늘 false
	const bool bRun = !bSimPaused;
	if (bRun)
	{
		Sky.Tick(*World, Dt);   // ui-02: 넷 명령 (FlushHeldRemote) 은 Tools.Update 안 — 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞
		Tools.Update(PC, World, SimTime, PC->IsInputKeyDown(EKeys::LeftShift) ? 3.f : 1.f, Diag.IsAutoRun(), *this);
		if (UEnvironmentClock* Env = World->GetSubsystem<UEnvironmentClock>())
		{
			// M5 E1: 시계가 조석 수위를 정하고 두 격자의 정지 수위 · 경계 기준 수위를 옮긴다 (m5-plan E1). 조석 끔이면 0 — 예전과 같음
			Env->Clock().Advance(Dt);
			const float Tide = (float)Env->Clock().TideOffset();
			if (GridOuter.IsValid()) { GridOuter->SetTide(Tide); }
			Grid->SetTide(Tide);
		}
		if (GridOuter.IsValid()) { GridOuter->Advance(Dt, 64); }   // 바깥 먼저 (안쪽 경계가 이 프레임 끝 값을 쓴다)
		Grid->Advance(Dt, 64);
	}
	UndoCtl.Tick(SimTime);   // ui-02 t3: 되돌리기 · 다시하기 — Advance 직후 (쌓인 스탬프 없음 · 시계와 격자가 같은 순간). 아래 뜨기 앞이라 같은 프레임 뜨기는 복원 뒤 상태
	StateCtl.Tick();   // ui-02 t2: 대기 중인 상태 뜨기 · 받기 — 두 격자 Advance 직후 (SetTide 와 Advance 사이 금지: CPU 상태는 요청 때 · 버퍼는 이 프레임 Run 뒤라 같은 순간). 멈춤 중에도
	if (Net) { Net->Tick(SimTime, Dt); }   // mp-01 ② (멈춘 동안에도 접속 · 메시지는 돈다)
	if (bRun)
	{
		if (Particles) { Particles->Update(SimTime, Tools.Ledger.HandM3); }   // M4 T1: 격자 다음 (이번 프레임 바닥 위에서)
		UpdateSwash();
	}
	if (GEngine && DevHudOn())
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(TEXT("파도 %.1fs · Hs %.2fm · 격자 GPU %.2f ms (서브스텝 %d) · 가운데 끌기 둘러보기 · WASDQE (Shift 빠르게)"), SimTime, Hs, Grid->LastGpuMs(), Grid->GetLastSubsteps()));
	}
	FWaveDiagGrids DG;
	DG.Inner = Grid.Get(); DG.Outer = GridOuter.Get(); DG.NX = NX; DG.NY = NY; DG.Dx = Dx; DG.OutNX = OutNX; DG.OutNY = OutNY; DG.OutDx = OutDx;
	FWaveToolTotals TT;
	TT.DugM3 = Tools.Ledger.DugM3; TT.PiledM3 = Tools.Ledger.PiledM3; TT.HandM3 = Tools.Ledger.HandM3; TT.WaterM3 = Tools.Ledger.ToolWaterM3;
	return Diag.EndFrame(World, SimTime, DG, TT);   // ProfileGPU · 스크린샷 · 거품 · 자동 실행 끝 (false = 종료 요청함)
}

// ------------------------------------------------------------------------------------------------
// ui-02 t2 — 해변 상태 저장 · 적용 (IBaySimSave). 순서 · 대기열 · 불러오기는 Play/SandStateController, 여기는 켜는 조건과 CPU 쪽 (손 · 통계 · 카메라 · 물가)
#define LOCTEXT_NAMESPACE "Bay"

bool USandWavesSubsystem::CanSave(FText& WhyNot) const
{
	if (!bUIShown) { WhyNot = LOCTEXT("SaveNoUI", "UI 없는 실행은 저장 안 됨"); return false; }   // 측정 · 스크린샷 실행은 그대로
	if (!Grid.IsValid()) { WhyNot = LOCTEXT("SaveNoBeach", "해변이 아직 없음"); return false; }
	if (Particles.IsValid()) { WhyNot = LOCTEXT("SaveParticles", "입자 모드는 저장 안 됨"); return false; }
	if (Net && Net->Mode() == ESandNetMode::Client) { WhyNot = LOCTEXT("SaveClient", "손님은 저장 · 불러오기 안 됨"); return false; }
	return true;
}

void USandWavesSubsystem::ApplyRemote(const FSandResolvedStamp& S)
{
	// ui-02 t6 (R7-4): 넷 명령 (방장: 손님 RPC · 손님: 방장 중계) 은 월드 틱 — SandWaves Tick 사이에 온다. 바로 격자에 넣으면 쌓인 스탬프가 되어
	//   시뮬이 안 도는 동안 (멈춤 메뉴 · 멈추는 그 프레임에 온 것) 상태 뜨기 (RequestState) 가 거부돼 자동 저장이 안 끝남 (hostsave 시험).
	//   격자가 받는 때는 어차피 다음 Advance 라 결과는 같다 — 시뮬이 도는 다음 Tick 의 Tools.Update (되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞, FlushHeldRemote) 까지 잡아 둔다 (통계도 그때)
	HeldRemote.Add(S);
}

void USandWavesSubsystem::FlushHeldRemote()
{
	if (HeldRemote.Num() == 0) { return; }
	TArray<FSandResolvedStamp> H = MoveTemp(HeldRemote);
	HeldRemote.Reset();
	for (const FSandResolvedStamp& S : H) { Tools.ApplyResolved(S); }
}

void USandWavesSubsystem::CaptureStateCpu(FBayBeachState& S) const
{
	S.HandM3 = Tools.Ledger.HandM3; S.BrushR = Tools.BrushR; S.ToolWaterM3 = Tools.Ledger.ToolWaterM3; S.DugM3 = (float)Tools.Ledger.DugM3; S.PiledM3 = (float)Tools.Ledger.PiledM3;
	S.CamPos = Cam ? Cam->GetActorLocation() : FVector::ZeroVector; S.Yaw = FreeCam.Yaw; S.Pitch = FreeCam.Pitch;
	S.SwashLastDry = Swash.LastDry;
}

bool USandWavesSubsystem::CheckStateCpu(const FBayBeachState& S, FText& Err) const
{
	if (S.SwashLastDry.Num() != 0 && S.SwashLastDry.Num() != NX) { Err = LOCTEXT("ApplySwash", "물가 기록 크기 다름"); return false; }
	return true;
}

void USandWavesSubsystem::ApplyStateCpu(const FBayBeachState& S)
{
	Tools.Ledger.HandM3 = S.HandM3; Tools.BrushR = S.BrushR; Tools.Ledger.ToolWaterM3 = S.ToolWaterM3; Tools.Ledger.DugM3 = S.DugM3; Tools.Ledger.PiledM3 = S.PiledM3;
	FreeCam.Yaw = S.Yaw; FreeCam.Pitch = S.Pitch;
	if (Cam) { Cam->SetActorLocationAndRotation(S.CamPos, FreeCam.Rotation()); }
	Swash.LastDry = S.SwashLastDry;
	AfterStateReplaced();
	UndoCtl.ClearHistory();   // ui-02 t4: 적용 (불러오기) 은 되돌리기 단계가 아님 — 고리의 예전 기록은 다른 흐름
}

FString USandWavesSubsystem::DescribeAfterLoad() const
{
	return FString::Printf(TEXT("파냄 %.3f L · 손 %.3f L · 되돌리기 %d/%d"), Tools.Ledger.DugM3 * 1e3, Tools.Ledger.HandM3 * 1e3f, UndoCtl.UndoDepth(), UndoCtl.RedoDepth());
}

void USandWavesSubsystem::AfterStateReplaced()
{
	// 격자 시각에 묶인 것: 시각 (UploadState 는 바로 · RestoreSlot 은 렌더 명령이 맞춤) · 다음 수면 요청 · 진단 · 누르던 도구
	SimTime = Grid->LastSimTime();
	NextWReq = SimTime; LastDiag = -1;
	Tools.ResetStroke();
}

// ------------------------------------------------------------------------------------------------
// ui-02 t3 — 되돌리기 (Play/SandUndoController). 여기는 CPU 쪽 (손 재고 · 물가 · 시계) 과 켜는 조건만

void USandWavesSubsystem::InitUndo()
{
	// UI 가 뜨는 실행 · 손님 아님 · 입자 아님 — 측정 · 스크린샷 · -wavetooltest 실행은 슬롯 0 (바뀌는 것 없음)
	if (!bUIShown || !Grid.IsValid() || Particles.IsValid() || (Net && Net->Mode() == ESandNetMode::Client)) { return; }
	UndoCtl.Init(*Grid, GridOuter.Get(), Net.Get());
}

bool USandWavesSubsystem::CanCaptureUndoCpu() const
{
	return GetWorld() && GetWorld()->GetSubsystem<UEnvironmentClock>();
}

void USandWavesSubsystem::CaptureUndoCpu(FBayUndoCpu& C) const
{
	GetWorld()->GetSubsystem<UEnvironmentClock>()->Clock().GetTimes(C.EnvSimTime, C.EnvRealTime);
	C.HandM3 = Tools.Ledger.HandM3; C.ToolWaterM3 = Tools.Ledger.ToolWaterM3; C.DugM3 = Tools.Ledger.DugM3; C.PiledM3 = Tools.Ledger.PiledM3;
	C.SwashLastDry = Swash.LastDry;
}

void USandWavesSubsystem::RestoreUndoCpu(const FBayUndoCpu& C)
{
	Tools.Ledger.HandM3 = C.HandM3; Tools.Ledger.ToolWaterM3 = C.ToolWaterM3; Tools.Ledger.DugM3 = C.DugM3; Tools.Ledger.PiledM3 = C.PiledM3;
	Swash.LastDry = C.SwashLastDry;
	// 시계 · 조석은 저장 적용과 같은 길 (BaySetBeachClock) — 다음 Advance 의 경계 · 조석 시각 = 복원한 격자 시각
	if (UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr) { BaySetBeachClock(Env->Clock(), C.EnvSimTime, C.EnvRealTime, *Grid, GridOuter.Get()); }
	FlushRenderingCommands();   // RestoreSlot 렌더 명령이 SimTimeSeen 을 칸의 시각으로 — 이 프레임부터 HUD · 물가 시각이 복원 값 (사용자 동작 한 번에 한 번)
	AfterStateReplaced();
}

// ------------------------------------------------------------------------------------------------
// ui-02 t4 · t5 — 불러오기 (흐름은 Play/SandStateController) · 저장 고리

// ui-02 t5 — 저장 고리: 이 장면은 방금 BeachArgs 로 만들었으니 그 격자 크기로 기대 지문을 미리 채운다 (게임 중 목록 · 불러오기 판정이 BuildWaveScene 88 ms 를 다시 돌리지 않게)
void USandWavesSubsystem::InitSaveHooks()
{
	BaySaveFiles::PrimeExpectedFingerprint(StateCtl.GetBeachArgs(), NX, NY, GridOuter.IsValid() ? OutNX : 0, GridOuter.IsValid() ? OutNY : 0);
	// 손님이 나가면 자동 저장 한 번 (설계 §3.1, 방장만 — BayAutosaveOnGuestLeave 가 방장 세션에만 연결). Net 은 이 서브시스템 멤버라 먼저 사라진다 — 월드는 약하게
	if (Net) { BayAutosaveOnGuestLeave(*Net, [W = TWeakObjectPtr<UWorld>(GetWorld())]() { if (UBaySession* Ses = UBaySession::Get(W.Get())) { Ses->RequestGuestLeaveSave(); } }); }
}

#undef LOCTEXT_NAMESPACE
