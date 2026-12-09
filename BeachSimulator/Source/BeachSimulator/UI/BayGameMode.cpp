#include "BayGameMode.h"
#include "BayPlayerController.h"
#include "BayToolModel.h"
#include "Misc/CommandLine.h"

ABayGameMode::ABayGameMode()
{
	PlayerControllerClass = ABayPlayerController::StaticClass();
}

void ABayGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (!BayShouldShowUI(IsRunningCommandlet(), FCommandLine::Get())) { PlayerControllerClass = APlayerController::StaticClass(); }
	UE_LOG(LogGameMode, Display, TEXT("ui-01a 컨트롤러: %s"), *GetNameSafe(PlayerControllerClass));
}
