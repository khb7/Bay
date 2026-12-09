// mp-01 복제 액터 — 원격 플레이어마다 하나 (Owner = 그 클라이언트의 PlayerController, 그 클라이언트에만 복제).
//   RPC 만 나른다. 상태 · 판단은 FSandNetSession (Docs/design/mp-01-plan.md 5 · mp-01-impl.md Task 5)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SandNetRelay.generated.h"

UCLASS(NotPlaceable, Transient)
class ASandNetRelay : public AActor
{
	GENERATED_BODY()

public:
	ASandNetRelay();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** 방장 쪽: 이 relay 의 플레이어 번호 (1 부터, 방장 = 0) */
	uint8 Player = 0;

	// 클라이언트 → 방장
	UFUNCTION(Server, Reliable) void ServerReady();
	UFUNCTION(Server, Reliable) void ServerStamps(const TArray<uint8>& Packed);
	UFUNCTION(Server, Reliable) void ServerPing(uint32 Seq, double ClientWall);
	// 방장 → 클라이언트
	UFUNCTION(Client, Reliable) void ClientHello(uint32 SceneHash, uint8 YourPlayer);
	UFUNCTION(Client, Reliable) void ClientStamps(const TArray<uint8>& Packed);
	UFUNCTION(Client, Reliable) void ClientBedChunk(uint32 MsgId, uint16 Idx, uint16 Count, uint32 AckSeq, const TArray<uint8>& Chunk);
	UFUNCTION(Client, Reliable) void ClientPong(uint32 Seq, double ClientWall, float HostSim);
};
