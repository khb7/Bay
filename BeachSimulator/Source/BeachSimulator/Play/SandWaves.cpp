#include "SandWaves.h"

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
#include "../Spike/SandSpike.h"
#include "../Net/SandNetCore.h"
#include "../Mesh/SandSurfaceComponent.h"
#include "EnvironmentClock.h"
#include "DrawDebugHelpers.h"
#include "../UI/BayPlayerController.h"
#include "../UI/BayUISubsystem.h"
#include "../UI/BaySession.h"
#include "../UI/BaySaveFiles.h"
#include "../UI/BayAutosave.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandWaves, Log, All);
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
	const TCHAR* Cmd = BayBeachCmd(UBaySession::Get(&World), FCommandLine::Get());   // ui-01a t6: 세션이 정했으면 그 인자 (기본 해변), 아니면 명령줄. 개발 플래그 (t6profile 등) 는 계속 명령줄
	FWaveScene Sc;
	BuildWaveScene(Cmd, Sc);
	NX = Sc.NX; NY = Sc.NY; Dy = Sc.Dy; BCorner = Sc.BCorner; BCellV = Sc.BCellV; H0 = Sc.H0; Hs = Sc.Hs; bZone = Sc.G.FricX > 0.f; Xs0 = (float)Sc.Xs;
	FSandGridGpuInit& G = Sc.G;
	const double Xs = Sc.Xs;
	// T6: 게임은 모래 켬 — 판 구덩이가 사태로 무너져야 한다. 측정 경로 기본은 그대로 (BuildWaveScene). -nomorph 로 끔. mp-01 5-6: 클라이언트 (-mpjoin) 는 끔 — bed 는 방장 것
	if (!FParse::Param(Cmd, TEXT("nomorph")) && !FSandNetSession::IsClient(Cmd)) { G.bMorph = true; G.bSus = FParse::Param(Cmd, TEXT("sus")); }
	G.bAvalDiag = !FParse::Param(Cmd, TEXT("aval4"));   // 사태 8 이웃 — 판 구덩이가 사각뿔이 되지 않게. -aval4 로 예전 4 이웃
	FParse::Value(Cmd, TEXT("handcap="), HandCapM3);
	bToolTest = FParse::Param(Cmd, TEXT("wavetooltest"));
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
		else { InitSand(Cmd); }
	}
	FParse::Value(Cmd, TEXT("sandwavesshot="), ShotPath);
	ShotTimes = { 20.f, 35.f, 50.f };
	{ float End = 50.f; if (FParse::Value(Cmd, TEXT("sandwavesend="), End) && End > 50.f) { ShotTimes = { 20.f, 35.f, 50.f, End }; } }   // 세굴 — 처오름 여러 번
	if (FParse::Value(Cmd, TEXT("abcvar="), AbName))   // perf-01 A/B
	{
		FParse::Value(Cmd, TEXT("abv0="), AbV[0]); FParse::Value(Cmd, TEXT("abv1="), AbV[1]);
		FParse::Value(Cmd, TEXT("abstart="), AbStart); FParse::Value(Cmd, TEXT("abperiod="), AbPeriod); FParse::Value(Cmd, TEXT("abguard="), AbGuard);
		if (!IConsoleManager::Get().FindConsoleVariable(*AbName)) { UE_LOG(LogSandWaves, Error, TEXT("A/B: cvar %s 없음 — 끔"), *AbName); AbName.Empty(); }
		else { UE_LOG(LogSandWaves, Display, TEXT("A/B: %s = %s / %s, %.1f s 부터 %.1f s 마다 (바꾼 뒤 %.2f s 버림)"), *AbName, *AbV[0], *AbV[1], AbStart, AbPeriod, AbGuard); }
	}
	if (FSandNetSession::IsRequested(Cmd))   // mp-01 ④ — 플래그 없으면 null
	{
		const float Key[4] = { (float)NX, (float)NY, Dx, Dy };
		const uint32 SceneHash = FCrc::MemCrc32(Key, sizeof(Key), FCrc::StrCrc32(*Sc.Info));   // 방장 · 클라이언트 장면이 같은지 (5-4)
		Net = FSandNetSession::CreateFromCommandLine(Cmd, World, *Grid, Dx, Dy, G.bPeriodicY, SceneHash, [this](const FSandResolvedStamp& S) { ApplyRemote(S); });   // ui-02 t6: 다음 Advance 직전까지 잡아 둠
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USandWavesSubsystem::Tick));
	bUIShown = BayShouldShowUI(IsRunningCommandlet(), Cmd);
	BeachArgs = BayNormalizeBeachArgs(Cmd);   // ui-02 t2 · t4 (R5): 장면 플래그만 — 플래그 실행의 저장도 보통 실행에서 열림
	if (UBayUISubsystem* UI = UBayUISubsystem::Get(&World)) { UI->SetSimSource(this); }   // ui-01a t3: HUD 값
	InitUndo();   // ui-02 t3
	BeginPendingLoad();   // ui-02 t4
	InitSaveHooks();   // ui-02 t5
}

void USandWavesSubsystem::GetHudData(FBayHudData& Out) const
{
	Out.SimTime = SimTime;
	Out.HandFill01 = HandCapM3 > 0.f ? FMath::Clamp(HandM3 / HandCapM3, 0.f, 1.f) : 0.f;
	Out.BrushRadiusM = BrushR;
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
	if (SandComp) { SandComp->SetParticles({}); }
	if (Grid.IsValid()) { Grid->SetStructSource(nullptr, FSandGridGpu::FStructMap()); }
	if (Net) { Net->OnClientJoined.Remove(ClientJoinedHandle); }   // ui-02 t3
	if (UndoRing.NumSlots() > 0) { Grid->FreeSnapshotSlots(); if (GridOuter.IsValid()) { GridOuter->FreeSnapshotSlots(); } UndoRing.Init(0); }   // ui-02 t3: 되돌리기 VRAM
	FailStateJobs();   // ui-02 t6 (R7-1): 기다리던 · 받던 상태 뜨기 → 실패 (nullptr)
	FlushRenderingCommands();
	Sand.Reset();
	Grid.Reset();
	GridOuter.Reset();
	Super::Deinitialize();
}

bool USandWavesSubsystem::PickBed(const FVector& O, const FVector& Dir, FVector2f& OutXY, float& OutZ) const
{
	// 처음 바닥과 광선 교차 (칸 크기 행진). 스탬프는 (x, y) 만 쓰므로 그 뒤 바뀐 바닥 높이 차는 커서 위치의 작은 오차로만 남는다
	const FVector P0 = (O - GridBase) / 100.0;
	const double Step1 = Dx * 0.5;
	for (double T = 0.0; T < 200.0; T += Step1)
	{
		const FVector P = P0 + Dir * T;
		const int32 i = FMath::RoundToInt(P.X / Dx), j = FMath::RoundToInt(P.Y / Dy);
		if (i < 0 || j < 0 || i > NX || j > NY) { continue; }
		const float B = BCorner[j * (NX + 1) + i];
		if (P.Z <= B) { OutXY = FVector2f((float)P.X, (float)P.Y); OutZ = B; return true; }
	}
	return false;
}

void USandWavesSubsystem::ApplyStamp(const FSandToolStamp& T)
{
	// mp-01 t3: 손 재고로 부피를 정하기 (ResolveStamp, 만든 사람만) · 격자에 적용하기 (ApplyResolved, 어디서나) 로 나눔. 입자 쌓기는 그대로 여기
	if (T.Kind == ESandTool::Pile && Sand && bPileParticles) { ApplyPileParticles(T); return; }
	FSandResolvedStamp R;
	if (ResolveStamp(T, R)) { ApplyResolved(R); }
}

bool USandWavesSubsystem::ResolveStamp(const FSandToolStamp& T, FSandResolvedStamp& Out)
{
	// M2 스탬프와 같은 구조체 · 같은 뜻 (m3-plan T6), 단위 m. 파기 Strength = 구 아래 반쪽을 퍼 담는 비율 · 쌓기 Strength = 입자 수 · 물 WetAdd = 포화도 증가 × 공극
	const float Hemi = 2.f / 3.f * UE_PI * T.Radius * T.Radius * T.Radius;
	Out.Kind = T.Kind; Out.X = T.Center.X; Out.Y = T.Center.Y; Out.Radius = T.Radius;
	if (T.Kind == ESandTool::Dig)
	{
		const float V = FMath::Min(T.Strength * Hemi, HandCapM3 - HandM3);   // 손이 차면 더 못 판다 (M2 와 같음)
		if (V <= 0.f) { return false; }
		HandM3 += V; Out.Volume = -V;
	}
	else if (T.Kind == ESandTool::Pile)
	{
		const float V = FMath::Min(T.Strength * 4.19e-3f / 600.f, HandM3);   // 입자 하나 = 손 용량 600 입자 ≈ 반지름 10 cm 구 (m2-plan)
		if (V <= 0.f) { return false; }
		HandM3 -= V; Out.Volume = V;
	}
	else
	{
		Out.Volume = T.WetAdd * 0.4f * Hemi;
	}
	return true;
}

void USandWavesSubsystem::ApplyResolved(const FSandResolvedStamp& S)
{
	if (S.Kind == ESandTool::Pour) { Grid->QueueWaterStamp(S.X, S.Y, S.Radius, S.Volume); ToolWaterM3 += S.Volume; return; }
	Grid->QueueBedStamp(S.X, S.Y, S.Radius, S.Volume);
	if (S.Volume < 0.f) { DugM3 += -S.Volume; } else { PiledM3 += S.Volume; }
}

void USandWavesSubsystem::ApplyPileParticles(const FSandToolStamp& T)
{
	// M4 T1 — 쌓기 = 입자 (M2 경로). 판 모래 부피를 입자 D³ 단위로 꺼내 무덤 풀에서 놓는다 (T5 환원과 같은 부피 정의)
	const float Rcm = Sand->GetParams().Radius, PV = FMath::Cube(2.f * Rcm / 100.f);
	const int32 N = FMath::Min(FMath::RoundToInt(T.Strength), FMath::FloorToInt(HandM3 / PV));
	if (N <= 0) { return; }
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
	HandM3 -= N * PV; PiledM3 += N * PV;
}

void USandWavesSubsystem::Scoop(const FVector2f& XY, const FVector2f& Dir)
{
	// 삽 한 번: 날 반폭 0.5R · 반길이 0.7R · 가운데 깊이 0.6R (R 기본 20 cm → 날 20 × 28 cm, 깊이 12 cm, ≈ 4 L — 손 50 L 에 열두 번쯤).
	// 날 크기는 손 삽 실물 (날 폭 ~20 cm) 에 맞춘 임시값 — 사용자 화면 판정
	const float Room = HandCapM3 - HandM3;
	if (Room <= 1e-6f) { return; }   // 손이 차면 더 못 판다 (M2 와 같음)
	const float V = Grid->QueueBedShovel(XY.X, XY.Y, Dir, ShovelHalfW(), 0.7f * BrushR, 0.6f * BrushR, Room);
	HandM3 += V; DugM3 += V;
}

void USandWavesSubsystem::UpdateTools(APlayerController* PC, float Mul)
{
	const ABayPlayerController* BPC = Cast<ABayPlayerController>(PC);   // ui-01a: 입력 묶음. 아니면 예전 키 폴링
	const int32 Steps = BPC ? BPC->GetFrame().BrushSteps : 0;
	const bool bUp = BPC ? Steps > 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollUp), bDown = BPC ? Steps < 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollDown);
	for (int32 k = 0; k < FMath::Max(1, FMath::Abs(Steps)); ++k)   // 휠 · 십자 누른 횟수만큼
	{
		if (bUp) { BrushR = FMath::Min(0.8f, BrushR * 1.15f); }
		if (bDown) { BrushR = FMath::Max(2.f * FMath::Max(Dx, Dy), BrushR / 1.15f); }   // 칸 두 개 아래는 격자가 못 그린다 (굵은 쪽 칸 기준)
	}
	int32 Tool = -1;
	FVector2f XY = FVector2f::ZeroVector;
	float Z = 0.f;
	bool bHit = false;
	if (bToolTest)
	{
		// 자동 시험: 물가 위 마른 땅 — 20~25 s 파기 · 25~30 s 옆에 쌓기 · 30~33 s 구덩이에 물
		XY = FVector2f(Xs1 - 2.5f, NY * Dy * (SimTime < 25.f || SimTime >= 30.f ? 0.5f : 0.56f));
		Tool = SimTime >= 20.f && SimTime < 25.f ? 0 : SimTime >= 25.f && SimTime < 30.f ? 1 : SimTime >= 30.f && SimTime < 33.f ? 2 : -1;
		Z = BCorner[FMath::RoundToInt(XY.Y / Dy) * (NX + 1) + FMath::RoundToInt(XY.X / Dx)];
		bHit = true;
	}
	else if (BPC && ShotPath.IsEmpty())   // ui-01a: 입력 묶음 — 주 / 보조 깊이 > 0.15 면 그 동작 (둘 다면 주), 지금 도구의 시뮬 도구로
	{
		const FBayInputFrame& F = BPC->GetFrame();
		FVector O, Dir;
		if (F.bAimValid && BPC->DeprojectScreenPositionToWorld((float)F.AimScreen.X, (float)F.AimScreen.Y, O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		const bool bP = F.PrimaryDepth > BayActionDepthMin, bS = F.SecondaryDepth > BayActionDepthMin;
		ESandTool Sim = ESandTool::Dig;
		if ((bP || bS) && BayToolToSim(BPC->Tools.Current, bP ? EBayAction::Primary : EBayAction::Secondary, Sim))
		{
			Tool = Sim == ESandTool::Dig ? 0 : Sim == ESandTool::Pile ? 1 : 2;
			Mul = BayStrengthMul(F.bAnalog, bP ? F.PrimaryDepth : F.SecondaryDepth, F.bBoost);
		}
	}
	else if (ShotPath.IsEmpty())   // 자동 측정 (스크린샷 실행) 은 마우스를 안 봄 — 커서 원 (CompositeDebugPrimitives ~0.2 ms) · 클릭이 측정을 흔들었다 (perf-01 p9)
	{
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		if (PC->IsInputKeyDown(EKeys::LeftMouseButton)) { Tool = 0; }
		else if (PC->IsInputKeyDown(EKeys::RightMouseButton)) { Tool = 1; }
		else if (PC->IsInputKeyDown(EKeys::F)) { Tool = 2; }
	}
	PileStackCm.Reset();
	if (bHit && !bToolTest && ShotPath.IsEmpty())
	{
		// 삽날은 시선 방향 (화면 안쪽) 으로 — 커서 광선의 수평 성분
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir) && FVector2D(Dir.X, Dir.Y).Size() > 1e-3) { ShovelDir = FVector2f((float)Dir.X, (float)Dir.Y).GetSafeNormal(); }
	}
	UndoStrokeEdge(Tool >= 0, bHit && Tool >= 0);   // ui-02 t3: 누르기 시작 프레임에 되돌리기 칸 뜨기 — 이 프레임 스탬프를 넣기 (아래) 전
	FlushHeldRemote();   // ui-02 t6: 지난 Tick 뒤 (멈춘 동안 포함) 온 넷 명령 — 이 프레임 Advance 가 넣음 (로컬 도구 앞). 최종 리뷰 M2: 뜨기 뒤 (쌓인 스탬프가 있으면 CaptureSlot 이 거부)
	if (bHit && Tool == 0)
	{
		// 파기 = 삽질. 누른 순간 한 번, 누르고 있으면 주기마다 한 번 (Shift ×3 빠르게). 한 번에 날 모양 한 덩어리를 뜬다
		ScoopWait -= GetWorld()->GetDeltaSeconds() * Mul;
		if (LastTool != 0 || ScoopWait <= 0.f)
		{
			Scoop(XY, ShovelDir);
			ScoopWait = 0.4f;
		}
	}
	else if (bHit && Tool >= 0)
	{
		// 연속 브러시 (M2 ApplyStroke): 같은 도구로 끌면 지난 점 → 지금 점을 반지름 0.4 배 간격으로. 한 프레임 양을 나눠 놓는다. 너무 먼 점프는 잇지 않는다
		const float Len = FVector2f::Distance(LastToolXY, XY), Gap = 0.4f * BrushR;
		const int32 K = (Tool == LastTool && Len > Gap && Len < 1.5f) ? FMath::Min(32, FMath::CeilToInt(Len / Gap)) : 1;
		for (int32 k = 1; k <= K; ++k)
		{
			FSandToolStamp T;
			const FVector2f C = K == 1 ? XY : FMath::Lerp(LastToolXY, XY, (float)k / K);
			T.Center = FVector3f(C.X, C.Y, 0.f);
			T.Radius = BrushR;
			// 세기는 격자 손맛 임시값 — 사용자 화면 판정 (M2 세기 0.15 는 5 cm 칸에서 프레임당 3 cm 로 너무 빠름)
			if (Tool == 0) { T.Kind = ESandTool::Dig; T.Strength = 0.02f * Mul / K; }
			else if (Tool == 1) { T.Kind = ESandTool::Pile; T.Radius = FMath::Max(2.f * FMath::Max(Dx, Dy), 0.4f * BrushR); T.Strength = (bPileParticles ? 4.f : 40.f) * Mul / K; }   // 입자 쌓기 = M2 놀이와 같은 프레임당 4 개 (한 번에 기둥이 서지 않게)
			else { T.Kind = ESandTool::Pour; T.WetAdd = 0.02f * Mul / K; }
			if (Net) { FSandResolvedStamp R; if (ResolveStamp(T, R)) { ApplyResolved(R); Net->SubmitStamp(R); } }   // mp-01 ① — 로컬 즉시 적용 + 중계
			else { ApplyStamp(T); }
		}
	}
	LastTool = bHit ? Tool : -1;
	LastToolXY = XY;
	if (bHit)
	{
		const FColor C = Tool == 0 ? FColor::Red : Tool == 1 ? FColor::Green : Tool == 2 ? FColor::Cyan : FColor::White;
		DrawDebugCircle(GetWorld(), GridBase + FVector(XY.X * 100.0, XY.Y * 100.0, Z * 100.0 + 1.0), BrushR * 100.f, 48, C, false, -1.f, SDPG_Foreground, 0.5f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		// 삽날 윤곽 (ShovelShape 의 0 등고선): 앞 = 둥근 날끝, 뒤 = 곧은 날 뿌리
		const float A = ShovelHalfW(), B = 0.7f * BrushR;
		const FVector2f Fw = ShovelDir, Sd(-ShovelDir.Y, ShovelDir.X);
		auto At = [&](float U, float V) { const FVector2f P = XY + Fw * U + Sd * V; return GridBase + FVector(P.X * 100.0, P.Y * 100.0, Z * 100.0 + 1.5); };
		const FColor Cs = Tool == 0 ? FColor::Red : FColor(255, 160, 120);
		constexpr int32 Ns = 16;
		for (int32 k = 0; k < Ns; ++k)
		{
			const float T0 = -1.f + 2.f * k / Ns, T1 = -1.f + 2.f * (k + 1) / Ns;
			DrawDebugLine(GetWorld(), At(B * FMath::Sqrt(1.f - T0 * T0), A * T0), At(B * FMath::Sqrt(1.f - T1 * T1), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
			DrawDebugLine(GetWorld(), At(-B * FMath::Pow(1.f - T0 * T0, 1.f / 6.f), A * T0), At(-B * FMath::Pow(1.f - T1 * T1, 1.f / 6.f), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
		}
	}
	if (GEngine && DevHudOn())
	{
		const int32 Fill = FMath::Clamp(FMath::RoundToInt(20.f * HandM3 / HandCapM3), 0, 20);
		const FBayToolSlot* Slot = BPC ? &BayToolSlot(BPC->Tools.Current) : nullptr;
		const FString Keys = Slot ? FString::Printf(TEXT("도구 %s (1–6) · 좌 %s · 우 %s"), *Slot->Name.ToString(), *Slot->ActionName[0].ToString(), *Slot->ActionName[1].ToString()) : FString(TEXT("좌 파기 · 우 쌓기 · F 물붓기"));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::Green, FString::Printf(TEXT("%s · 휠 반지름 %.0f cm · Shift ×3 · 손 [%s%s] %.1f L"), *Keys, BrushR * 100.f, *FString::ChrN(Fill, TEXT('#')), *FString::ChrN(20 - Fill, TEXT('.')), HandM3 * 1e3f));
	}
}

float USandWavesSubsystem::BedAt(const TArray<float>& Bc, float X, float Y) const
{
	const float Gx = FMath::Clamp(X / Dx, 0.f, (float)NX), Gy = FMath::Clamp(Y / Dy, 0.f, (float)NY);
	const int32 i = FMath::Min((int32)Gx, NX - 1), j = FMath::Min((int32)Gy, NY - 1);
	const float u = Gx - i, v = Gy - j; const int32 W1 = NX + 1;
	return FMath::Lerp(FMath::Lerp(Bc[j * W1 + i], Bc[j * W1 + i + 1], u), FMath::Lerp(Bc[(j + 1) * W1 + i], Bc[(j + 1) * W1 + i + 1], u), v);
}

void USandWavesSubsystem::InitSand(const TCHAR* Cmd)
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
	AActor* Actor = GetWorld()->SpawnActor<AActor>();
	SandComp = NewObject<USandSurfaceComponent>(Actor);
	Actor->SetRootComponent(SandComp);
	SandComp->RegisterComponent();
	Actor->SetActorLocation(GridBase);
	const FVector3f C3(SandC.X * 100.f, SandC.Y * 100.f, 100.f * BedAt(BCorner, SandC.X, SandC.Y));
	SandComp->SetSimSource(Sand->GetGpuSim(), C3 - FVector3f(150.f, 150.f, 60.f), C3 + FVector3f(150.f, 150.f, Tall + 60.f));
	UE_LOG(LogSandWaves, Display, TEXT("M4 T1 모래 블록: 입자 %d · 반지름 %.2f cm · %d×%d×%d · 가운데 (%.2f, %.2f) m · W %.2f · 결합 %d"), Pos.Num(), R, 2 * Nh, 2 * Nh, Nz, SandC.X, SandC.Y, Wet, Bonds);
}

// M4 검증 (milestones "sleep/wake" · "1프레임 지연"): 매 프레임 동기 — 블록 둘레 (b_struct > 0 칸과 그 1 칸 이웃) 젖은 칸 수 · 잠든 입자 수 · 입자 프레임 이동 최대 / 99 %.
// 물이 처음 닿은 프레임부터 120 프레임, 그 뒤 잠든 수가 바뀌는 프레임만. 마스크 · 하중은 지난 프레임 위치를 쓰므로 프레임 이동 = 그 지연이 만드는 위치 오차
void USandWavesSubsystem::WakeDiag()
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

void USandWavesSubsystem::UpdateSand()
{
	if (!Sand.IsValid()) { return; }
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
	++Frames;
	// perf-01 A/B: 시뮬 시각으로 구간을 정해 cvar 를 바꾸고, 프레임마다 구간 표시 (빈 CPU 스코프). 바꾼 직후 AbGuard 초는 X (어느 쪽에도 안 셈)
	int32 AbMark = -1;
	if (!AbName.IsEmpty() && SimTime >= AbStart)
	{
		const int32 Arm = (int32)FMath::FloorToInt((SimTime - AbStart) / AbPeriod) & 1;
		if (Arm != AbArm)
		{
			AbArm = Arm; AbFlipAt = SimTime;
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(*AbName)) { V->Set(*AbV[Arm], ECVF_SetByConsole); }
		}
		AbMark = SimTime - AbFlipAt < AbGuard ? 2 : AbArm;
		if (AbMark == 0) { TRACE_CPUPROFILER_EVENT_SCOPE(SandAB0); } else if (AbMark == 1) { TRACE_CPUPROFILER_EVENT_SCOPE(SandAB1); } else { TRACE_CPUPROFILER_EVENT_SCOPE(SandABX); }
	}
	{ const double Now = FPlatformTime::Seconds(); if (AbMark == 0 || AbMark == 1) { if (LastWall > 0.0) { AbWall[AbMark] += Now - LastWall; ++AbN[AbMark]; } } if (SimTime > 10.f && LastWall > 0.0) { WallSum += Now - LastWall; ++WallN; GpuSumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); GameSumMs += FPlatformTime::ToMilliseconds(GGameThreadTime); RenderSumMs += FPlatformTime::ToMilliseconds(GRenderThreadTime); } LastWall = Now; }   // 프레임 시간 (T5 비용)
	UWorld* World = GetWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!Grid.IsValid() || !PC || !Cam) { if (Grid.IsValid()) { TickStateJobs(); } return true; }   // ui-02 t3: 컨트롤러 · 카메라가 없어도 뜨기 대기 · 받기는 돈다 (Advance 없는 프레임 — 멈춤과 같음)
	ApplyPendingLoad();   // ui-02 t4: 불러온 해변 — 이 Tick 의 시계 · 격자 Advance 전에
	if (const int32 Sm = CVarSandWavesShadowMask.GetValueOnGameThread(); Sm != ShadowMaskNow)
	{
		ShadowMaskNow = Sm;
		for (UProceduralMeshComponent* C : InnerMeshes) { if (C) { C->SetCastShadow((Sm & 1) != 0); } }
		if (OuterMesh) { OuterMesh->SetCastShadow((Sm & 2) != 0); }
		if (BackMesh) { BackMesh->SetCastShadow((Sm & 4) != 0); }
		if (SandComp) { SandComp->SetCastShadow((Sm & 8) != 0); }
	}
	const bool bAuto = !ShotPath.IsEmpty();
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
		Sky.Tick(*World, Dt);   // ui-02: 넷 명령 (FlushHeldRemote) 은 UpdateTools 안 — 되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞
		UpdateTools(PC, PC->IsInputKeyDown(EKeys::LeftShift) ? 3.f : 1.f);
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
	TickUndo();        // ui-02 t3: 되돌리기 · 다시하기 — Advance 직후 (쌓인 스탬프 없음 · 시계와 격자가 같은 순간). 아래 뜨기 앞이라 같은 프레임 뜨기는 복원 뒤 상태
	TickStateJobs();   // ui-02 t2: 대기 중인 상태 뜨기 · 받기 — 두 격자 Advance 직후 (SetTide 와 Advance 사이 금지: CPU 상태는 요청 때 · 버퍼는 이 프레임 Run 뒤라 같은 순간). 멈춤 중에도
	if (Net) { Net->Tick(SimTime, Dt); }   // mp-01 ② (멈춘 동안에도 접속 · 메시지는 돈다)
	if (bRun)
	{
		UpdateSand();   // M4 T1: 격자 다음 (이번 프레임 바닥 위에서)
		UpdateSwash();
	}
	if (GEngine && DevHudOn())
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(TEXT("파도 %.1fs · Hs %.2fm · 격자 GPU %.2f ms (서브스텝 %d) · 가운데 끌기 둘러보기 · WASDQE (Shift 빠르게)"), SimTime, Hs, Grid->LastGpuMs(), Grid->GetLastSubsteps()));
	}
	if (!bProfiled && SimTime >= 30.f && FParse::Param(FCommandLine::Get(), TEXT("t6profile")))
	{
		bProfiled = true;   // M4 T6 1단계: 패스별 GPU 시간 (로그에 계층으로)
		GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
	}
	if (bAuto && NextShot < ShotTimes.Num() && SimTime >= ShotTimes[NextShot])
	{
		const FString Path = FString::Printf(TEXT("%s_%02.0fs.png"), *ShotPath.LeftChop(4), ShotTimes[NextShot]);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogSandWaves, Display, TEXT("T3 %.1fs: 스크린샷 %s · 격자 GPU %.2f ms · 서브스텝 %d"), SimTime, *Path, Grid->LastGpuMs(), Grid->GetLastSubsteps());
		++NextShot;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("foamdiag")) && SimTime >= NextFd)
	{
		NextFd += 0.1;
		auto Acc = [](const TArray<float>& F, int32 Nx, int32 Ny, TArray<double>* A, TArray<float>& Row)
		{
			for (int32 q = 0; q < 3; ++q) { if (A[q].Num() != Nx) { A[q].Init(0.0, Nx); } }
			for (int32 j = 0; j < Ny; ++j) for (int32 i = 0; i < Nx; ++i) { const float f = F[j * Nx + i]; A[0][i] += f; A[1][i] += f > 0.9f ? 1.0 : 0.0; A[2][i] += f > 0.3f ? 1.0 : 0.0; }
			for (int32 i = 0; i < Nx; ++i) { Row.Add(F[(Ny / 2) * Nx + i]); }
		};
		TArray<float> F; Grid->DownloadFoam(F); Acc(F, NX, NY, FdIn, FdRowIn);
		if (GridOuter.IsValid()) { GridOuter->DownloadFoam(F); Acc(F, OutNX, OutNY, FdOut, FdRowOut); }
		++FdN;
	}
	if (bAuto && NextShot >= ShotTimes.Num() && SimTime > ShotTimes.Last() + 1.f && FdN > 0)
	{
		FString Csv = TEXT("grid,x,F_mean,frac_active,frac_vis\n");
		auto Put = [&](const TCHAR* G, const TArray<double>* A, int32 Nx, int32 Ny, float D) { for (int32 i = 0; i < A[0].Num(); ++i) { const double n = (double)FdN * Ny; Csv += FString::Printf(TEXT("%s,%.3f,%.5f,%.5f,%.5f\n"), G, (i + 0.5) * D, A[0][i] / n, A[1][i] / n, A[2][i] / n); } };
		Put(TEXT("in"), FdIn, NX, NY, Dx); if (FdOut[0].Num() > 0) { Put(TEXT("out"), FdOut, OutNX, OutNY, OutDx); }
		const FString Base = ShotPath.LeftChop(4);
		FFileHelper::SaveStringToFile(Csv, *(Base + TEXT("_foam.csv")));
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowIn.GetData(), FdRowIn.Num() * sizeof(float)), *(Base + TEXT("_foamrow.bin")));
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)FdRowOut.GetData(), FdRowOut.Num() * sizeof(float)), *(Base + TEXT("_foamrowo.bin")));
		FdN = 0;
	}
	if (bAuto && NextShot >= ShotTimes.Num() && SimTime > ShotTimes.Last() + 1.f) { UE_LOG(LogSandWaves, Display, TEXT("T5 프레임: 평균 %.2f ms (%d 프레임, 10 s 뒤) · 격자 GPU %.2f ms · GPU 프레임 %.2f · 게임 스레드 %.2f · 렌더 스레드 %.2f ms"), 1000.0 * WallSum / FMath::Max(WallN, 1), WallN, Grid->LastGpuMs(), GpuSumMs / FMath::Max(WallN, 1), GameSumMs / FMath::Max(WallN, 1), RenderSumMs / FMath::Max(WallN, 1)); UE_LOG(LogSandWaves, Display, TEXT("T6 도구: 파냄 %.1f L · 쌓음 %.1f L · 손 %.1f L · 부은 물 %.1f L"), DugM3 * 1e3, PiledM3 * 1e3, HandM3 * 1e3f, ToolWaterM3 * 1e3f); if (!AbName.IsEmpty()) { UE_LOG(LogSandWaves, Display, TEXT("T5 A/B %s: %s = %.3f ms (%d 프레임) · %s = %.3f ms (%d 프레임) · 차 %+.3f ms"), *AbName, *AbV[0], 1000.0 * AbWall[0] / FMath::Max(AbN[0], 1), AbN[0], *AbV[1], 1000.0 * AbWall[1] / FMath::Max(AbN[1], 1), AbN[1], 1000.0 * (AbWall[1] / FMath::Max(AbN[1], 1) - AbWall[0] / FMath::Max(AbN[0], 1))); } FPlatformMisc::RequestExit(false); return false; }   // 마지막 스크린샷이 찍힐 프레임을 남긴다
	return true;
}

// ------------------------------------------------------------------------------------------------
// ui-02 t2 — 해변 상태 저장 · 적용 (IBaySimSource). 격자 · 시계 부분은 BayBeachState.cpp 자유 함수 (커맨드릿 -savetest 와 같은 길)
#define LOCTEXT_NAMESPACE "Bay"

bool USandWavesSubsystem::CanSave(FText& WhyNot) const
{
	if (!bUIShown) { WhyNot = LOCTEXT("SaveNoUI", "UI 없는 실행은 저장 안 됨"); return false; }   // 측정 · 스크린샷 실행은 그대로
	if (!Grid.IsValid()) { WhyNot = LOCTEXT("SaveNoBeach", "해변이 아직 없음"); return false; }
	if (Sand.IsValid()) { WhyNot = LOCTEXT("SaveParticles", "입자 모드는 저장 안 됨"); return false; }
	if (Net && Net->Mode() == ESandNetMode::Client) { WhyNot = LOCTEXT("SaveClient", "손님은 저장 · 불러오기 안 됨"); return false; }
	return true;
}

void USandWavesSubsystem::BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done)
{
	FText Why;
	if (!CanSave(Why)) { if (Done) { Done(nullptr); } return; }
	StateWaiting.Add(MoveTemp(Done));   // 다음 Tick 의 Advance 직후에 요청 (진행 중인 뜨기가 있으면 그게 끝난 뒤 — 늘 부른 뒤의 상태)
}

void USandWavesSubsystem::TickStateJobs()
{
	if (!StateReq.IsActive() && StateWaiting.Num() > 0)
	{
		UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
		if (!Env)
		{
			TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateWaiting);
			for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
		}
		else if (BayRequestBeachState(StateReq, BeachArgs, *Grid, GridOuter.Get(), Env->Clock()))
		{
			// CPU 필드도 요청 순간 (격자 CPU 상태 · 시계와 같은 순간)
			FBayBeachState& S = *StateReq.State;
			S.HandM3 = HandM3; S.BrushR = BrushR; S.ToolWaterM3 = ToolWaterM3; S.DugM3 = (float)DugM3; S.PiledM3 = (float)PiledM3;
			S.CamPos = Cam ? Cam->GetActorLocation() : FVector::ZeroVector; S.Yaw = FreeCam.Yaw; S.Pitch = FreeCam.Pitch;
			S.SwashLastDry = Swash.LastDry;
			StateInFlight = MoveTemp(StateWaiting);
		}
		// 아니면 (아직 안 돈 스탬프 · 시간 맞춤 — 멈춤 중 멀티 메시지 등) 다음 Tick 에 다시
	}
	if (!StateReq.IsActive()) { return; }
	const ESandStatePoll P = BayPollBeachState(StateReq, *Grid, GridOuter.Get());
	if (P == ESandStatePoll::Pending) { return; }
	if (P == ESandStatePoll::Failed) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변 상태 뜨기 실패 (격자 readback)")); }
	const TSharedPtr<FBayBeachState> Out = P == ESandStatePoll::Ready ? StateReq.State : nullptr;
	StateReq = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateInFlight);
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(Out); } }
}

void USandWavesSubsystem::FailStateJobs()
{
	// ui-02 t6 (R7-1): 맵이 바뀌어 이 시뮬이 사라짐 — 기다리던 · 받던 뜨기 콜백을 실패로 끝냄 (부른 쪽 — 세션 저장 — 이 '저장 중' 으로 남지 않게)
	StateReq = FBayStateRequest();
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Cbs = MoveTemp(StateWaiting);
	Cbs.Append(MoveTemp(StateInFlight));
	StateWaiting.Reset(); StateInFlight.Reset();
	if (Cbs.Num() > 0) { UE_LOG(LogSandWaves, Warning, TEXT("ui-02: 해변이 닫힘 — 상태 뜨기 %d 개 실패로 끝냄"), Cbs.Num()); }
	for (TFunction<void(TSharedPtr<FBayBeachState>)>& F : Cbs) { if (F) { F(nullptr); } }
}

void USandWavesSubsystem::ApplyRemote(const FSandResolvedStamp& S)
{
	// ui-02 t6 (R7-4): 넷 명령 (방장: 손님 RPC · 손님: 방장 중계) 은 월드 틱 — SandWaves Tick 사이에 온다. 바로 격자에 넣으면 쌓인 스탬프가 되어
	//   시뮬이 안 도는 동안 (멈춤 메뉴 · 멈추는 그 프레임에 온 것) 상태 뜨기 (RequestState) 가 거부돼 자동 저장이 안 끝남 (hostsave 시험).
	//   격자가 받는 때는 어차피 다음 Advance 라 결과는 같다 — 시뮬이 도는 다음 Tick 의 UpdateTools (되돌리기 칸 뜨기 뒤 · 로컬 스탬프 앞, FlushHeldRemote) 까지 잡아 둔다 (통계도 그때)
	HeldRemote.Add(S);
}

void USandWavesSubsystem::FlushHeldRemote()
{
	if (HeldRemote.Num() == 0) { return; }
	TArray<FSandResolvedStamp> H = MoveTemp(HeldRemote);
	HeldRemote.Reset();
	for (const FSandResolvedStamp& S : H) { ApplyResolved(S); }
}

bool USandWavesSubsystem::ApplyState(const FBayBeachState& S, FText& Err)
{
	FText Why;
	if (!CanSave(Why)) { Err = Why; return false; }
	if (!BayNetAllowsApply(Net.Get(), Why)) { Err = Why; return false; }   // ui-02 t3 (R4): 손님이 있는 방장도 적용 안 함 — 손님 화면이 뛰면 안 됨
	UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	if (!Env) { Err = LOCTEXT("ApplyNoClock", "환경 시계 없음"); return false; }
	if (S.SwashLastDry.Num() != 0 && S.SwashLastDry.Num() != NX) { Err = LOCTEXT("ApplySwash", "물가 기록 크기 다름"); return false; }
	FString E;
	if (!BayApplyBeachState(S, BeachArgs, *Grid, GridOuter.Get(), Env->Clock(), E)) { Err = FText::Format(LOCTEXT("ApplyFail", "이 해변 상태를 적용할 수 없음: {0}"), FText::FromString(E)); return false; }
	HandM3 = S.HandM3; BrushR = S.BrushR; ToolWaterM3 = S.ToolWaterM3; DugM3 = S.DugM3; PiledM3 = S.PiledM3;
	FreeCam.Yaw = S.Yaw; FreeCam.Pitch = S.Pitch;
	if (Cam) { Cam->SetActorLocationAndRotation(S.CamPos, FreeCam.Rotation()); }
	Swash.LastDry = S.SwashLastDry;
	AfterStateReplaced();
	UndoRing.Clear(); UndoQueue.Reset();   // ui-02 t4: 적용 (불러오기) 은 되돌리기 단계가 아님 — 고리의 예전 기록은 다른 흐름
	return true;
}

void USandWavesSubsystem::AfterStateReplaced()
{
	// 격자 시각에 묶인 것: 시각 (UploadState 는 바로 · RestoreSlot 은 렌더 명령이 맞춤) · 다음 수면 요청 · 진단 · 누르던 도구
	SimTime = Grid->LastSimTime();
	NextWReq = SimTime; LastDiag = -1;
	LastTool = -1; ScoopWait = 0.f;
}

// ------------------------------------------------------------------------------------------------
// ui-02 t3 — 되돌리기 · 다시하기 10 단계 (설계 §3.2: 혼자일 때만). 고리 장부는 UI/BayUndo (월드 없이 -nettest 가 시험), 여기는 격자 · CPU · 시계
//   뜨기 순간 두 곳:
//   ① 도구 누르기 시작 (UpdateTools, 이 프레임 스탬프를 넣기 전 · 시계 Advance 전): CaptureSlot 은 쌓인 스탬프가 있으면 거부하므로 스탬프보다 먼저.
//      앞 프레임 Advance 가 쌓인 것을 다 넣었으니 비어 있다. GPU 큐 (render 명령 · async 면 GSandJobs) 는 넣은 순서대로 돌므로 이 복사는
//      앞 프레임 Run 뒤 · 이 프레임 Run 앞 = 누르기 직전 상태. 격자 CPU 상태 (SetTide 값) · 시계도 앞 프레임 끝 값이라 같은 순간.
//   ② 되돌리기 · 다시하기 (TickUndo, Advance 직후): 지금 상태 (이 프레임 Run 뒤 · 이 프레임 시계) 를 빈 칸에 뜨고 → 칸 복원.

FBayUndoGate USandWavesSubsystem::UndoGate() const
{
	FBayUndoGate G;
	G.bReady = UndoRing.MaxDepth() > 0;
	G.bParticles = Sand.IsValid();
	G.Net = Net.Get();
	return G;
}

void USandWavesSubsystem::InitUndo()
{
	// UI 가 뜨는 실행 · 손님 아님 · 입자 아님 — 측정 · 스크린샷 · -wavetooltest 실행은 슬롯 0 (바뀌는 것 없음)
	if (!bUIShown || !Grid.IsValid() || Sand.IsValid() || (Net && Net->Mode() == ESandNetMode::Client)) { return; }
	constexpr int32 Want = 11;   // 되돌리기 10 단계 + 되돌릴 때 지금 상태를 담을 칸 하나 (UI/BayUndo.h)
	const FSandGridSnapshotInfo Ii = Grid->SnapshotInfo(), Io = GridOuter.IsValid() ? GridOuter->SnapshotInfo() : FSandGridSnapshotInfo();
	int32 N = Grid->AllocSnapshotSlots(Want);
	if (GridOuter.IsValid())
	{
		const int32 No = GridOuter->AllocSnapshotSlots(N);   // 두 격자 같은 칸 수
		if (No < N) { N = Grid->AllocSnapshotSlots(No); }
	}
	UndoRing.Init(N);
	if (UndoRing.NumSlots() == 0 && N > 0) { Grid->FreeSnapshotSlots(); if (GridOuter.IsValid()) { GridOuter->FreeSnapshotSlots(); } }
	FTextureMemoryStats Ms; RHIGetTextureMemoryStats(Ms);
	const double Mb = 1.0 / 1048576.0;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 되돌리기 고리: 슬롯 %d (되돌리기 %d 단계) · 한 칸 안쪽 %.1f MB + 바깥 %.1f MB → VRAM %.1f MB · 전용 VRAM %.0f MB"),
		UndoRing.NumSlots(), UndoRing.MaxDepth(), Ii.Bytes * Mb, Io.Bytes * Mb, UndoRing.NumSlots() * (Ii.Bytes + Io.Bytes) * Mb, Ms.DedicatedVideoMemory * Mb);
	if (Net) { ClientJoinedHandle = BayClearUndoOnJoin(*Net, UndoRing, [this]() { UndoNote(LOCTEXT("UndoClearedGuest", "손님이 들어와 되돌리기 기록을 비움")); }); }   // 설계 §3.2 (Deinitialize 에서 해제)
}

bool USandWavesSubsystem::CanUndo(FText& WhyNot) const
{
	if (!BayUndoAllowed(UndoGate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (UndoRing.UndoDepth() == 0) { WhyNot = LOCTEXT("UndoEmpty", "되돌릴 것 없음"); return false; }
	return true;
}

bool USandWavesSubsystem::CanRedo(FText& WhyNot) const
{
	if (!BayUndoAllowed(UndoGate(), WhyNot)) { return false; }
	if (bToolHeld) { WhyNot = LOCTEXT("UndoHeld", "도구를 누르는 중"); return false; }
	if (UndoRing.RedoDepth() == 0) { WhyNot = LOCTEXT("RedoEmpty", "다시 할 것 없음"); return false; }
	return true;
}

void USandWavesSubsystem::UndoStrokeEdge(bool bHeld, bool bWillStamp)
{
	bToolHeld = bHeld;
	if (!bHeld) { bStrokeCaptured = false; return; }
	if (bStrokeCaptured || !bWillStamp) { return; }   // 누른 동안 한 번 — 땅을 겨누지 않고 눌렀으면 처음 땅에 닿는 프레임에
	bStrokeCaptured = true;
	FText Why;
	if (!BayUndoAllowed(UndoGate(), Why)) { return; }
	const int32 Slot = UndoRing.PeekPush();
	if (Slot >= 0 && CaptureUndoSlot(Slot)) { UndoRing.CommitPush(Slot); return; }
	// 최종 리뷰 M2: 뜨지 못한 획은 조용히 빠지지 않게 (누른 동안 다시 뜨면 획 중간 상태라 이 획은 되돌리기 없음)
	UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 누르기 시작에 칸 %d 를 뜨지 못함 — 이 동작은 되돌릴 수 없음"), Slot);
	UndoNote(LOCTEXT("UndoStrokeCaptureFail", "이 동작은 되돌릴 수 없음"));
}

bool USandWavesSubsystem::CaptureUndoSlot(int32 Slot)
{
	UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	if (!Env || !UndoRing.Cpu.IsValidIndex(Slot)) { return false; }
	if (!Grid->CaptureSlot(Slot)) { return false; }   // 스탬프는 안쪽에만 쌓인다 — 안쪽이 받으면 바깥도 받음
	if (GridOuter.IsValid() && !GridOuter->CaptureSlot(Slot))
	{
		// 안쪽만 덮인 칸 (꽉 찬 고리면 가장 오래된 칸이었을 수 있음) — 짝이 깨진 기록을 남기지 않는다
		UE_LOG(LogSandWaves, Warning, TEXT("ui-02 되돌리기: 바깥 격자 뜨기 거부 — 고리 비움"));
		UndoRing.Clear();
		return false;
	}
	FBayUndoCpu& C = UndoRing.Cpu[Slot];
	Env->Clock().GetTimes(C.EnvSimTime, C.EnvRealTime);
	C.HandM3 = HandM3; C.ToolWaterM3 = ToolWaterM3; C.DugM3 = DugM3; C.PiledM3 = PiledM3;
	C.SwashLastDry = Swash.LastDry;
	return true;
}

void USandWavesSubsystem::RestoreUndoSlot(int32 Slot)
{
	const FBayUndoCpu& C = UndoRing.Cpu[Slot];
	if (GridOuter.IsValid()) { GridOuter->RestoreSlot(Slot); }
	Grid->RestoreSlot(Slot);   // 격자 CPU 상태 (SeaLevel · FricX · …) 도 그 칸 값
	HandM3 = C.HandM3; ToolWaterM3 = C.ToolWaterM3; DugM3 = C.DugM3; PiledM3 = C.PiledM3;
	Swash.LastDry = C.SwashLastDry;
	// 시계 · 조석은 저장 적용과 같은 길 (BaySetBeachClock) — 다음 Advance 의 경계 · 조석 시각 = 복원한 격자 시각
	if (UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr) { BaySetBeachClock(Env->Clock(), C.EnvSimTime, C.EnvRealTime, *Grid, GridOuter.Get()); }
	FlushRenderingCommands();   // RestoreSlot 렌더 명령이 SimTimeSeen 을 칸의 시각으로 — 이 프레임부터 HUD · 물가 시각이 복원 값 (사용자 동작 한 번에 한 번)
	AfterStateReplaced();
}

void USandWavesSubsystem::TickUndo()
{
	if (UndoQueue.IsEmpty()) { return; }
	const TArray<bool> Q = MoveTemp(UndoQueue);
	UndoQueue.Reset();
	for (const bool bUndo : Q)
	{
		FText Why;
		if (!(bUndo ? CanUndo(Why) : CanRedo(Why)))
		{
			UndoNote(FText::Format(bUndo ? LOCTEXT("UndoNo", "되돌리기 안 됨 — {0}") : LOCTEXT("RedoNo", "다시하기 안 됨 — {0}"), Why));
			continue;
		}
		int32 Cap = -1, Res = -1;
		if (!(bUndo ? UndoRing.PeekUndo(Cap, Res) : UndoRing.PeekRedo(Cap, Res))) { continue; }
		if (!CaptureUndoSlot(Cap))   // 지금 상태 (다시하기 · 되돌리기 쪽으로) — 담지 못하면 복원도 안 함
		{
			UndoNote(LOCTEXT("UndoCaptureFail", "지금 상태를 담지 못해 되돌리기 안 됨"));
			continue;
		}
		RestoreUndoSlot(Res);
		if (bUndo) { UndoRing.CommitUndo(Cap); } else { UndoRing.CommitRedo(Cap); }
		UndoNote(FText::Format(bUndo ? LOCTEXT("UndoDone", "되돌림 {0}/{1}") : LOCTEXT("RedoDone", "다시함 {0}/{1}"), FText::AsNumber(UndoRing.UndoDepth()), FText::AsNumber(UndoRing.MaxDepth())));
		UE_LOG(LogSandWaves, Display, TEXT("ui-02 %s: 칸 %d 복원 (지금 → 칸 %d) · 되돌리기 %d · 다시하기 %d · 시뮬 %.3f s"), bUndo ? TEXT("되돌리기") : TEXT("다시하기"), Res, Cap, UndoRing.UndoDepth(), UndoRing.RedoDepth(), SimTime);
	}
}

// ------------------------------------------------------------------------------------------------
// ui-02 t4 — 불러오기. 세션이 PendingLoadId 를 정하고 맵을 다시 열면 (장면 = 파일의 정규화한 인자) 여기서 파일을 읽어 두고 (맵 불러오는 중 — 끊김 안 보임),
//   첫 Tick 의 시계 Advance · 격자 Advance 전에 적용한다 — 기본 장면이 한 프레임도 흐르지 않는다. 실패하면 세션이 이 해변 id 를 잊는다 (기본 장면이 파일을 덮지 않게)

void USandWavesSubsystem::BeginPendingLoad()
{
	UBaySession* Ses = UBaySession::Get(GetWorld());
	const FString Id = Ses ? Ses->TakePendingLoadId() : FString();
	if (Id.IsEmpty()) { return; }
	LoadInfo = FBayLoadInfo();
	LoadInfo.bTried = true; LoadInfo.Id = Id;
	const double T0 = FPlatformTime::Seconds();
	TSharedPtr<FBayBeachState> S = MakeShared<FBayBeachState>();
	FBaySaveHeader H;
	FString Err;
	const bool bOk = BaySaveFiles::Read(Id, H, *S, Err);
	LoadInfo.ReadMs = (FPlatformTime::Seconds() - T0) * 1e3;
	if (!bOk)
	{
		LoadInfo.Err = Err;
		Ses->OnLoadFailed(Id, Err);
		UndoNote(FText::Format(LOCTEXT("LoadFailNote", "불러오기 실패 — {0}"), FText::FromString(Err)));
		return;
	}
	PendingLoad = S;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기: '%s' 읽음 (%.0f ms%s · 안쪽 %.1f MB · 바깥 %.1f MB) — 첫 Tick 에 적용"), *H.Name, LoadInfo.ReadMs, H.bFromBak ? TEXT(" · .bak") : TEXT(""), S->Inner.Num() / 1048576.0, S->Outer.Num() / 1048576.0);
}

// ui-02 t5 — 저장 고리: 이 장면은 방금 BeachArgs 로 만들었으니 그 격자 크기로 기대 지문을 미리 채운다 (게임 중 목록 · 불러오기 판정이 BuildWaveScene 88 ms 를 다시 돌리지 않게)
void USandWavesSubsystem::InitSaveHooks()
{
	BaySaveFiles::PrimeExpectedFingerprint(BeachArgs, NX, NY, GridOuter.IsValid() ? OutNX : 0, GridOuter.IsValid() ? OutNY : 0);
	// 손님이 나가면 자동 저장 한 번 (설계 §3.1, 방장만 — BayAutosaveOnGuestLeave 가 방장 세션에만 연결). Net 은 이 서브시스템 멤버라 먼저 사라진다 — 월드는 약하게
	if (Net) { BayAutosaveOnGuestLeave(*Net, [W = TWeakObjectPtr<UWorld>(GetWorld())]() { if (UBaySession* Ses = UBaySession::Get(W.Get())) { Ses->RequestGuestLeaveSave(); } }); }
}

void USandWavesSubsystem::ApplyPendingLoad()
{
	if (!PendingLoad.IsValid()) { return; }
	const TSharedPtr<FBayBeachState> S = MoveTemp(PendingLoad);
	PendingLoad.Reset();
	const UEnvironmentClock* Env = GetWorld() ? GetWorld()->GetSubsystem<UEnvironmentClock>() : nullptr;
	LoadInfo.EnvBefore = Env ? Env->Clock().SimTime : -1.0;
	LoadInfo.GridBefore = Grid->LastSimTime();
	FText Err;
	if (!ApplyState(*S, Err))
	{
		LoadInfo.Err = Err.ToString();
		if (UBaySession* Ses = UBaySession::Get(GetWorld())) { Ses->OnLoadFailed(LoadInfo.Id, LoadInfo.Err); }
		UndoNote(FText::Format(LOCTEXT("LoadApplyFailNote", "불러오기 실패 — {0}"), Err));
		return;
	}
	LoadInfo.bApplied = true;
	LoadInfo.SimTimeAfter = SimTime;
	LoadInfo.FrameApplied = Frames;
	UE_LOG(LogSandWaves, Display, TEXT("ui-02 불러오기 적용: Tick %d · 적용 전 시계 %.3f · 격자 %.3f s → 시뮬 %.3f s · 파냄 %.3f L · 손 %.3f L · 되돌리기 %d/%d"),
		Frames, LoadInfo.EnvBefore, LoadInfo.GridBefore, SimTime, DugM3 * 1e3, HandM3 * 1e3f, UndoRing.UndoDepth(), UndoRing.RedoDepth());
}

#undef LOCTEXT_NAMESPACE
