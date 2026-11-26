#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShiftPuzzleGameMode.generated.h"

/** Game mode for puzzle levels: the booth controller, no pawn. Set it in the level's World Settings. */
UCLASS(Blueprintable)
class AShiftPuzzleGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AShiftPuzzleGameMode();
};
