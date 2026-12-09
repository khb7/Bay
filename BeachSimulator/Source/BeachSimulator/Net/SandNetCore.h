// mp-01 멀티플레이 뼈대 — 네트워크와 무관한 코어 (Docs/design/mp-01-plan.md · mp-01-impl.md Task 1)
//   도구 명령 직렬화 · bed Δ 코덱 (16×16 꼭짓점 타일, 0.5 mm int16, Oodle) · 조각 나누기/붙이기 · 클라이언트 시계 보정
//   UE 복제 · GPU 를 모른다 — 커맨드릿 `-run=SpikeSweep -nettest` 로 시험 (Net/SandNetTest.cpp)

#pragma once

#include "CoreMinimal.h"
#include "../Spike/SandSpike.h"   // ESandTool

/** 이미 정해진 부피의 도구 명령 — 손 재고는 명령을 만든 사람이 정했다 (설계 5-2) */
struct FSandResolvedStamp
{
	ESandTool Kind = ESandTool::Dig;
	float X = 0.f, Y = 0.f, Radius = 0.f;   // m (격자 좌표)
	float Volume = 0.f;                     // m³: 바닥 ± (쌓기 +, 파기 −) · 물 +
};

struct FSandNetStamp
{
	uint8 Player = 0;
	uint32 Seq = 0;
	float SimTime = 0.f;
	FSandResolvedStamp S;
};
FArchive& operator<<(FArchive& Ar, FSandNetStamp& M);

/** bed Δ 코덱. 방장 · 클라이언트가 같은 식으로 Baseline 에 양자화 Δ 를 더해 비트 단위로 같게 유지한다 (papers D-N1) */
struct FSandBedCodec
{
	static constexpr int32 Tile = 16;
	static constexpr float QuantM = 0.0005f;
	int32 NXc = 0, NYc = 0;      // 꼭짓점 수 (NX+1, NY+1)
	bool bPeriodicY = false;     // 꼭짓점 줄 NYc−1 == 줄 0
	TArray<float> Baseline;

	void Init(int32 InNXc, int32 InNYc, bool bInPeriodicY, const TArray<float>& Initial);
	/** 방장: |Bed − Baseline| > QuantM 인 점이 있는 타일만 (bAll = 전부). Baseline 갱신. 보낼 타일이 없으면 Out 은 비움 */
	void Encode(const TArray<float>& Bed, bool bAll, TArray<uint8>& Out, TArray<int32>* OutTiles = nullptr);
	/** 클라이언트: Baseline 에 더하고 바뀐 타일 번호. 형식이 틀리면 false */
	bool Decode(const TArray<uint8>& In, TArray<int32>& OutTiles);
	int32 NumTilesX() const { return FMath::DivideAndRoundUp(NXc, Tile); }
	int32 NumTilesY() const { return FMath::DivideAndRoundUp(NYc, Tile); }
};

/** 조각 나누기 (MaxBytes 이하) */
void SandNetSplit(const TArray<uint8>& Msg, int32 MaxBytes, TArray<TArray<uint8>>& OutChunks);

/** 조각 다시 붙이기 — 다른 MsgId 의 조각이 오면 진행 중이던 것을 버린다 (경고) */
struct FSandNetReassembler
{
	uint32 CurMsg = 0; uint16 CurCount = 0, Next = 0; bool bActive = false;
	TArray<uint8> Buf;
	bool Add(uint32 MsgId, uint16 Idx, uint16 Count, const TArray<uint8>& Chunk, TArray<uint8>& OutMsg);
};

/** 클라이언트 시계 — 방장 SimTime 을 RTT/2 보정해 목표로 두고, Dt 배율 1 ± 2 % 로 따라간다 */
struct FSandNetClock
{
	float K = 0.5f;          // 1/s
	float MaxScale = 0.02f;
	void OnPong(double LocalSendWall, double LocalRecvWall, float HostSim, float LocalSimAtRecv);
	/** NowWall = 지금 벽시계 (마지막 pong 뒤 흐른 만큼 목표도 전진) */
	float TimeScale(float LocalSim, double NowWall) const;
	/** 처음 pong 뒤 한 번만: 차이가 JumpMin 보다 크면 true 와 지금 목표 시간 (늦은 접속 — ±2 % 로는 못 따라잡음). 그 뒤는 늘 false */
	bool TakeJump(float LocalSim, double NowWall, float& OutTarget);
	float JumpMin = 0.5f;    // s
	float LastError() const { return ErrorAtPong; }
	float LastRtt() const { return Rtt; }
	bool HasPong() const { return bHave; }
private:
	bool bHave = false, bJumpUsed = false;
	double TargetWall = 0.0; float TargetSim = 0.f;
	float Rtt = 0.f, ErrorAtPong = 0.f;
};

/** 아직 확인 안 된 자기 명령이 걸친 타일 (반지름 + 1 칸) — 깜빡임 막기 */
void SandNetTilesUnder(const FSandResolvedStamp& S, float Dx, float Dy, int32 NXc, int32 NYc, bool bPeriodicY, TArray<int32>& OutTiles);

/** 명령 여러 개 묶기 · 풀기 (RPC 하나에 싣는다) */
void SandNetPackStamps(const TArray<FSandNetStamp>& In, TArray<uint8>& Out);
bool SandNetUnpackStamps(const TArray<uint8>& In, TArray<FSandNetStamp>& Out);

/** 방장이 받은 클라이언트 명령 검사 (믿지 않는다): 수가 아닌 값 · 종류 밖 · 격자 [0,Lx]×[0,Ly] 밖 · 부호가 틀린 부피는 버리고,
 *  반지름은 MaxRadius, |부피| 는 반구 (2/3 π R³) 로 자른다. MaxCount 를 넘는 뒤쪽은 버린다. 버린 개수를 돌려준다 */
struct FSandNetLimits { static constexpr float MaxRadius = 1.f; static constexpr int32 MaxPerPack = 64; };
int32 SandNetSanitizeStamps(TArray<FSandNetStamp>& InOut, float Lx, float Ly, int32 MaxCount);
