#include "BayGameMode.h"
#include "BayPlayerController.h"

ABayGameMode::ABayGameMode()
{
	PlayerControllerClass = ABayPlayerController::StaticClass();
}
