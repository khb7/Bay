// ui-01a t2 — 전역 기본 게임 모드 (DefaultEngine.ini GlobalDefaultGameMode). 컨트롤러만 바꾼다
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
};
