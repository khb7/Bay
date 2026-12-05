#include "SandNetRelay.h"
#include "SandNetSession.h"

ASandNetRelay::ASandNetRelay()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
	SetReplicatingMovement(false);
	PrimaryActorTick.bCanEverTick = false;
	SetNetUpdateFrequency(1.f);   // 복제 속성이 없다 — RPC 만
}

void ASandNetRelay::BeginPlay()
{
	Super::BeginPlay();
	// 클라이언트: 자기 relay 가 복제돼 왔다 → 세션에 등록하고 방장에게 준비 알림
	if (GetLocalRole() != ROLE_Authority)
	{
		if (FSandNetSession* S = FSandNetSession::Get()) { S->OnLocalRelay(this); }
	}
}

void ASandNetRelay::EndPlay(const EEndPlayReason::Type Reason)
{
	if (FSandNetSession* S = FSandNetSession::Get()) { S->OnRelayGone(this); }
	Super::EndPlay(Reason);
}

void ASandNetRelay::ServerReady_Implementation() { if (FSandNetSession* S = FSandNetSession::Get()) { S->HostOnReady(this); } }
void ASandNetRelay::ServerStamps_Implementation(const TArray<uint8>& Packed) { if (FSandNetSession* S = FSandNetSession::Get()) { S->HostOnStamps(this, Packed); } }
void ASandNetRelay::ServerPing_Implementation(uint32 Seq, double ClientWall) { if (FSandNetSession* S = FSandNetSession::Get()) { S->HostOnPing(this, Seq, ClientWall); } }
void ASandNetRelay::ClientHello_Implementation(uint32 SceneHash, uint8 YourPlayer) { if (FSandNetSession* S = FSandNetSession::Get()) { S->ClientOnHello(SceneHash, YourPlayer); } }
void ASandNetRelay::ClientStamps_Implementation(const TArray<uint8>& Packed) { if (FSandNetSession* S = FSandNetSession::Get()) { S->ClientOnStamps(Packed); } }
void ASandNetRelay::ClientBedChunk_Implementation(uint32 MsgId, uint16 Idx, uint16 Count, uint32 AckSeq, const TArray<uint8>& Chunk) { if (FSandNetSession* S = FSandNetSession::Get()) { S->ClientOnBedChunk(MsgId, Idx, Count, AckSeq, Chunk); } }
void ASandNetRelay::ClientPong_Implementation(uint32 Seq, double ClientWall, float HostSim) { if (FSandNetSession* S = FSandNetSession::Get()) { S->ClientOnPong(Seq, ClientWall, HostSim); } }
