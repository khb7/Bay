// M3 장면 그리기 — SandWaves::OnWorldBeginPlay 에서 분리 (solid-01 후속 6).
//   안쪽 격자 메시 (조각 · 옆 장, m3-log #61 · #66 · #105) · GridRt 렌더 타깃 + 모래 · 물 재질 (T5 WPO),
//   먼 바다 = 바깥 격자 메시 + OuterRt (-nest, m3-log #64 · #76) · 후빈 고정 모래 (m3-log #71 · papers D-M7-7) · 해 방향.
//   배경 (FBeachSky) 이 쓸 배치 (SkyLayout) 도 여기서 계산 — Setup 은 SandWaves 가 부른다.
//   한 번 만들고 끝 (실행 중 다시 안 만듦). 메시 높이 · 색은 재질이 렌더 타깃에서 읽는다.
#pragma once

#include "CoreMinimal.h"
#include "BeachSky.h"
#include "WaveVisuals.generated.h"

class FSandGridGpu;
class UProceduralMeshComponent;
class UTextureRenderTarget2D;
struct FWaveScene;

/** 만든 것 — 서브시스템이 UPROPERTY 로 들고 있어 GC 에서 붙잡는다 */
USTRUCT()
struct FWaveVisuals
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Mesh = nullptr;   // 안쪽 루트 (첫 조각)
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> InnerMeshes;   // 안쪽 메시 조각 (넓은 안쪽은 해안 방향 조각, m3-log #105) — Mesh 가 첫 조각
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> GridRt = nullptr;   // T5: (w, h, b, 젖음)
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> OuterRt = nullptr;   // 바깥 격자 렌더 (m3-log #64)
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> OuterMesh = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> BackMesh = nullptr;   // 후빈 고정 모래 (perf-01 v1 그림자 A/B 용)

	FVector GridBase = FVector::ZeroVector;   // 격자 원점 (cm, 월드)
	FBeachSkyLayout SkyLayout;

	/** r.SandWaves.ShadowMask 비트 1 안쪽 · 2 바깥 · 4 후빈 (8 모래 블록은 입자 모드) */
	void SetCastShadowMask(int32 Mask) const;
};

/** 그릴 격자 — 안쪽 · 바깥 (-nest 아니면 null) 격자와 처음 바닥 꼭짓점 (m) */
struct FWaveVisualsGrid
{
	FSandGridGpu* Grid = nullptr;
	FSandGridGpu* GridOuter = nullptr;
	const TArray<float>* BCorner = nullptr;
	int32 NX = 0, NY = 0;
	float Dx = 0.f, Dy = 0.f, H0 = 0.f;
};

/** 격자 Init 뒤에 한 번. Owner = 렌더 타깃 · 재질 인스턴스의 Outer. 격자에 내보내기 대상 (SetExportTarget) 도 건다 */
void BuildWaveVisuals(UWorld& World, UObject* Owner, const TCHAR* Cmd, const FWaveScene& Sc, const FWaveVisualsGrid& G, FWaveVisuals& Out);
