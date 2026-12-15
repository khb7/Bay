// M3 장면 그리기 — SandWaves::OnWorldBeginPlay 에서 분리 (solid-01 후속 6). 설명은 WaveVisuals.h
#include "WaveVisuals.h"
#include "SandWavesLog.h"

#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"
#include "SandGridGpu.h"
#include "WaveScene.h"
#include "../Mesh/SandMaterialBuilder.h"

void FWaveVisuals::SetCastShadowMask(int32 Sm) const
{
	for (UProceduralMeshComponent* C : InnerMeshes) { if (C) { C->SetCastShadow((Sm & 1) != 0); } }
	if (OuterMesh) { OuterMesh->SetCastShadow((Sm & 2) != 0); }
	if (BackMesh) { BackMesh->SetCastShadow((Sm & 4) != 0); }
}

void BuildWaveVisuals(UWorld& World, UObject* Owner, const TCHAR* Cmd, const FWaveScene& Sc, const FWaveVisualsGrid& VG, FWaveVisuals& Out)
{
	FSandGridGpu* Grid = VG.Grid; FSandGridGpu* GridOuter = VG.GridOuter;
	const TArray<float>& BCorner = *VG.BCorner;
	const int32 NX = VG.NX, NY = VG.NY, Step = 1;   // 메시는 Step 칸마다 정점
	const float Dx = VG.Dx, Dy = VG.Dy, H0 = VG.H0;
	TObjectPtr<UProceduralMeshComponent>& Mesh = Out.Mesh;
	TArray<TObjectPtr<UProceduralMeshComponent>>& InnerMeshes = Out.InnerMeshes;
	TObjectPtr<UTextureRenderTarget2D>& GridRt = Out.GridRt;
	TObjectPtr<UTextureRenderTarget2D>& OuterRt = Out.OuterRt;
	TObjectPtr<UProceduralMeshComponent>& OuterMesh = Out.OuterMesh;
	TObjectPtr<UProceduralMeshComponent>& BackMesh = Out.BackMesh;
	FVector& GridBase = Out.GridBase;
	FBeachSkyLayout& SkyL = Out.SkyLayout;
	int32 TilesDef = 2;   // -tiles 기본 (넓은 안쪽이면 0)

	// 메시: 지형(모래) · 물 — Step 칸마다 정점
	const int32 VX = NX / Step + 1, VY = NY / Step + 1;
	AActor* Actor = World.SpawnActor<AActor>();
	Mesh = NewObject<UProceduralMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	Actor->SetActorLocation(FVector(300.0, -NY * Dy * 50.0, (Sc.bNest ? FMath::Max(H0, Sc.GO.BoundaryDepth) : H0) * 100.0 + 2.0));   // nesting 이면 바깥 격자 최대 수심 기준 — 안 그러면 바깥 바닥 (최대 3.3 m) 이 맵 바닥판 아래에 묻혀 체크무늬가 보임 (m3-log #76)   // 가장 깊은 곳이 바닥판(z = 0) 위로
	GridBase = Actor->GetActorLocation();
	SkyL.Base = GridBase;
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
	GridRt = NewObject<UTextureRenderTarget2D>(Owner);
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
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Owner);
		D->SetTextureParameterValue(TEXT("GridTex"), GridRt);
		D->SetScalarParameterValue(TEXT("CellCm"), Dx * 100.f);
		D->SetScalarParameterValue(TEXT("CellYCm"), Dy * 100.f);   // 해안 방향 칸 (m3-log #103)
		for (UProceduralMeshComponent* C : InnerMeshes) { C->SetMaterial(Section, D); }
	};
	Mid(SandMaterial::SandGridPath(), 0, TEXT("M_SandGrid"));
	Mid(SandMaterial::WaterPath(), 1, TEXT("M_Water"));
	// 먼 바다 (m3-log #64): 바깥 격자 (nesting) 를 안쪽 끝 너머로 그려 수직 벽 · 바둑판 바닥을 가린다. 같은 액터 기준, x 원점 같음, y 주기라 좌우 타일도 같은 수
	if (GridOuter && Sc.bNest)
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
		OuterRt = NewObject<UTextureRenderTarget2D>(Owner);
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
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Owner);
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
	}

	for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
	{
		It->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		It->SetActorRotation(FRotator(-40.0, 150.0, 0.0));
		break;
	}
}
