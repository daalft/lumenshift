#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShiftMenuGameMode.generated.h"

/**
 * Game mode for the chapter menu: no pawn (the default one is a visible sphere at the origin) and the plain player
 * controller. The ShiftMenuDirector in the level does the rest. Set it in the level's World Settings.
 */
UCLASS(Blueprintable)
class AShiftMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AShiftMenuGameMode();
};
