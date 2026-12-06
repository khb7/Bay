#include "BaySession.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogBaySession, Log, All);

void UBaySession::StartDefaultBeach()
{
	PendingArgs = DefaultBeachArgs;
	bDecided = true;
	ReopenMap();
}

void UBaySession::ReturnToTitle()
{
	PendingArgs.Reset();
	bDecided = true;
	ReopenMap();
}

void UBaySession::ReopenMap()
{
	// 같은 맵을 다시 연다 (GameDefaultMap = /Engine/Maps/Templates/OpenWorld). OpenLevel 은 다음 엔진 틱에 LoadMap — 부른 쪽 (단추 콜백) 이 끝난 뒤
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World) { UE_LOG(LogBaySession, Warning, TEXT("ui-01a: 월드 없음 — 맵을 못 엶")); return; }
	const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	UE_LOG(LogBaySession, Display, TEXT("ui-01a: 맵 다시 엶 %s · 해변 인자 '%s'"), *Map, *PendingArgs);
	UGameplayStatics::OpenLevel(World, FName(*Map));
}

UBaySession* UBaySession::Get(const UObject* WorldContext)
{
	const UWorld* W = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UBaySession>() : nullptr;
}

const TCHAR* BayBeachCmd(bool bDecided, const FString& SessionArgs, const TCHAR* CommandLine)
{
	return bDecided ? *SessionArgs : CommandLine;
}

const TCHAR* BayBeachCmd(const UBaySession* Session, const TCHAR* CommandLine)
{
	return Session ? BayBeachCmd(Session->HasDecided(), Session->GetBeachArgs(), CommandLine) : CommandLine;
}

bool BayWantsSandWaves(const TCHAR* Cmd)
{
	return Cmd && FCString::Stristr(Cmd, TEXT("-sandwaves")) != nullptr;   // 예전 규칙 그대로 (-sandwavesshot 도 포함)
}
