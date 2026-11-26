#include "ShiftPuzzleGameMode.h"

#include "ShiftBoothController.h"

AShiftPuzzleGameMode::AShiftPuzzleGameMode()
{
    PlayerControllerClass = AShiftBoothController::StaticClass();
    DefaultPawnClass = nullptr;     // the player is a fixed camera, not a body
}
