// ui-01a t6 — 세션: 해변을 열지, 어떤 인자로 열지 (설계 §5.6 · §6). 플래그 없는 실행 = 타이틀부터 — "새 해변" 은 README 게임 실행 기본값
//   (`-sandwaves -nest`) 을 명령줄 대신 데이터로 넘기고 같은 맵을 다시 연다. USandWavesSubsystem 이 ShouldCreateSubsystem · OnWorldBeginPlay 에서 읽는다
//   (LoadMap 은 SetGameInstance 를 InitWorld 앞에서 함 → 월드 서브시스템을 만들 때 Outer 월드의 GameInstance 로 세션을 찾을 수 있다)
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BaySession.generated.h"

UCLASS()
class UBaySession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** PendingArgs = DefaultBeachArgs → 같은 맵 OpenLevel */
	void StartDefaultBeach();
	/** PendingArgs 비움 → 같은 맵 OpenLevel */
	void ReturnToTitle();
	/** PendingArgs 비어 있지 않음 */
	bool HasBeach() const { return !PendingArgs.IsEmpty(); }
	const FString& GetBeachArgs() const { return PendingArgs; }
	/** 세션이 한 번이라도 정했나 (StartDefaultBeach · ReturnToTitle). 안 정했으면 명령줄이 정한다 (플래그 실행) */
	bool HasDecided() const { return bDecided; }

	static constexpr const TCHAR* DefaultBeachArgs = TEXT("-sandwaves -nest");   // 설계 §6: README 게임 실행 기본값을 데이터로
	static UBaySession* Get(const UObject* WorldContext);

private:
	void ReopenMap();

	FString PendingArgs;
	bool bDecided = false;
};

/** 해변 인자: 세션이 정했으면 세션 인자 (빈 = 타이틀), 아니면 명령줄 */
const TCHAR* BayBeachCmd(const UBaySession* Session, const TCHAR* CommandLine);
const TCHAR* BayBeachCmd(bool bDecided, const FString& SessionArgs, const TCHAR* CommandLine);
/** 이 인자로 USandWavesSubsystem 을 만드나 (-sandwaves) */
bool BayWantsSandWaves(const TCHAR* Cmd);
