#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ShiftProgress.generated.h"

/**
 * What the player has done, kept between runs of the game in the save slot "MainSave" (the slot the title screen's
 * own Blueprint looks for before it shows CONTINUE).
 *
 * A ShiftLevelDirector writes it: the room it stands in as that room starts, the room as solved at its Finish beat,
 * and with Completes Chapter set the chapter as finished. The title screen's CONTINUE opens Get Continue Level; the
 * chapter menu reads Is Chapter Done; the settings screen shows Describe and can throw it all away.
 * (Until 2026-11-13 the slot was "ShiftProgress" and held the finished chapters only. Such a save is read once and
 * carried over.)
 */
UCLASS()
class UShiftProgress : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY()
    TArray<int32> ChaptersDone;

    /** The last room that was solved, as its level's long name (/Game/Maps/L_Tutorial_3). None = none yet. */
    UPROPERTY()
    FName LastSolved;

    /** Where CONTINUE goes: the room the player was last in, and from its Finish beat on the level that follows it. */
    UPROPERTY()
    FName ContinueLevel;

    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static bool IsChapterDone(int32 Chapter);

    UFUNCTION(BlueprintCallable, Category = "Shift|Progress")
    static void MarkChapterDone(int32 Chapter);

    /** The player is in this room now: CONTINUE comes back to it. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Progress", meta = (WorldContext = "WorldContextObject"))
    static void NoteRoomEntered(const UObject* WorldContextObject);

    /** This room is solved: CONTINUE goes on to Next Level (None = the chapter menu). */
    UFUNCTION(BlueprintCallable, Category = "Shift|Progress", meta = (WorldContext = "WorldContextObject"))
    static void MarkRoomSolved(const UObject* WorldContextObject, FName NextLevel);

    /** Something is saved at all: a room entered or solved, a chapter finished. */
    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static bool HasProgress();

    /** There is something to continue. */
    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static bool HasContinue();

    /** The level CONTINUE opens. A saved level that is no longer in the game gives the chapter menu. None = nothing saved. */
    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static FName GetContinueLevel();

    /** The last solved room's level. None = none yet. */
    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static FName GetLastSolved();

    /** One line for the settings screen: "Saved at room 9", "Chapter 1 completed", "Nothing saved yet". */
    UFUNCTION(BlueprintPure, Category = "Shift|Progress")
    static FText Describe();

    /** Throws the save away: nothing is finished any more. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Progress")
    static void ForgetEverything();
};
