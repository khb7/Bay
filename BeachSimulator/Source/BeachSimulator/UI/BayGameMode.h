// ui-01a t2 — 전역 기본 게임 모드 (DefaultEngine.ini GlobalDefaultGameMode). 컨트롤러만 바꾼다:
//   UI 를 띄우는 실행 (BayShouldShowUI) 만 ABayPlayerController, 아니면 (-noui · -sandwavesshot · -sandplay) 보통 APlayerController — 측정 경로는 예전 키 폴링 그대로 (Ruling R5)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BayGameMode.generated.h"

UCLASS()
class ABayGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABayGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};
