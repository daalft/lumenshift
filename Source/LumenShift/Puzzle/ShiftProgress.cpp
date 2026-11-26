#include "ShiftProgress.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

namespace
{
    const FString ShiftProgressSlot = TEXT("MainSave");
    const FString ShiftProgressOldSlot = TEXT("ShiftProgress");         // until 2026-11-13: the finished chapters only

    // where CONTINUE goes when the last solved room has nothing after it (CHAPTER_MENU in shift_setup.py)
    const TCHAR* const ShiftProgressMenuLevel = TEXT("/Game/Maps/L_ChapterSelection");

    UShiftProgress* LoadShiftProgress()
    {
        if (UGameplayStatics::DoesSaveGameExist(ShiftProgressSlot, 0))
        {
            if (UShiftProgress* Progress = Cast<UShiftProgress>(UGameplayStatics::LoadGameFromSlot(ShiftProgressSlot, 0)))
            {
                return Progress;
            }
        }
        if (UGameplayStatics::DoesSaveGameExist(ShiftProgressOldSlot, 0))
        {
            return Cast<UShiftProgress>(UGameplayStatics::LoadGameFromSlot(ShiftProgressOldSlot, 0));
        }
        return nullptr;
    }

    UShiftProgress* LoadOrMakeShiftProgress()
    {
        UShiftProgress* Progress = LoadShiftProgress();
        if (!Progress)
        {
            Progress = Cast<UShiftProgress>(UGameplayStatics::CreateSaveGameObject(UShiftProgress::StaticClass()));
        }
        return Progress;
    }

    bool SaveShiftProgress(UShiftProgress* Progress)
    {
        return Progress && UGameplayStatics::SaveGameToSlot(Progress, ShiftProgressSlot, 0);
    }

    /** The level the asker stands in, as Open Level takes it: /Game/Maps/L_Tutorial_3, also in the editor's Play. */
    FName ShiftProgressLevelOf(const UObject* WorldContextObject)
    {
        if (!GEngine || !WorldContextObject)
        {
            return NAME_None;
        }
        const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
        if (!World)
        {
            return NAME_None;
        }
        return FName(*UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()));
    }

    /** The number a room's level ends in: 9 for /Game/Maps/L_Room_09. 0 = it ends in none. */
    int32 ShiftProgressRoomNumber(FName Level)
    {
        if (Level.IsNone())
        {
            return 0;
        }
        const FString Short = FPackageName::GetShortName(Level.ToString());
        int32 Start = Short.Len();
        while (Start > 0 && FChar::IsDigit(Short[Start - 1]))
        {
            --Start;
        }
        return Start < Short.Len() ? FCString::Atoi(*Short.Mid(Start)) : 0;
    }

    bool ShiftProgressIsEmpty(const UShiftProgress* Progress)
    {
        return !Progress || (Progress->ContinueLevel.IsNone() && Progress->LastSolved.IsNone() && Progress->ChaptersDone.Num() == 0);
    }
}

bool UShiftProgress::IsChapterDone(int32 Chapter)
{
    const UShiftProgress* Progress = LoadShiftProgress();
    return Progress && Progress->ChaptersDone.Contains(Chapter);
}

void UShiftProgress::MarkChapterDone(int32 Chapter)
{
    UShiftProgress* Progress = LoadOrMakeShiftProgress();
    if (!Progress || Progress->ChaptersDone.Contains(Chapter))
    {
        return;
    }
    Progress->ChaptersDone.Add(Chapter);
    const bool bSaved = SaveShiftProgress(Progress);
    UE_LOG(LogTemp, Log, TEXT("Shift: chapter %d is finished; %s."), Chapter, bSaved ? TEXT("saved") : TEXT("the save could NOT be written"));
}

void UShiftProgress::NoteRoomEntered(const UObject* WorldContextObject)
{
    const FName Level = ShiftProgressLevelOf(WorldContextObject);
    if (Level.IsNone())
    {
        return;
    }
    UShiftProgress* Progress = LoadOrMakeShiftProgress();
    if (!Progress || Progress->ContinueLevel == Level)
    {
        return;
    }
    Progress->ContinueLevel = Level;
    const bool bSaved = SaveShiftProgress(Progress);
    UE_LOG(LogTemp, Log, TEXT("Shift: CONTINUE now opens %s; %s."), *Level.ToString(), bSaved ? TEXT("saved") : TEXT("the save could NOT be written"));
}

void UShiftProgress::MarkRoomSolved(const UObject* WorldContextObject, FName NextLevel)
{
    const FName Level = ShiftProgressLevelOf(WorldContextObject);
    UShiftProgress* Progress = LoadOrMakeShiftProgress();
    if (!Progress || Level.IsNone())
    {
        return;
    }
    Progress->LastSolved = Level;
    Progress->ContinueLevel = NextLevel.IsNone() ? FName(ShiftProgressMenuLevel) : NextLevel;
    const bool bSaved = SaveShiftProgress(Progress);
    UE_LOG(LogTemp, Log, TEXT("Shift: %s is solved, CONTINUE now opens %s; %s."), *Level.ToString(), *Progress->ContinueLevel.ToString(),
        bSaved ? TEXT("saved") : TEXT("the save could NOT be written"));
}

FName UShiftProgress::GetContinueLevel()
{
    const UShiftProgress* Progress = LoadShiftProgress();
    if (ShiftProgressIsEmpty(Progress))
    {
        return NAME_None;
    }
    // A level given by its long name is looked for: a room that was renamed or taken out since the save must not
    // leave CONTINUE opening nothing. A short name (L_Tutorial_3) is taken as it is.
    const FString Saved = Progress->ContinueLevel.IsNone() ? FString() : Progress->ContinueLevel.ToString();
    if (!Saved.IsEmpty() && (!Saved.StartsWith(TEXT("/")) || FPackageName::DoesPackageExist(Saved)))
    {
        return Progress->ContinueLevel;
    }
    return FPackageName::DoesPackageExist(FString(ShiftProgressMenuLevel)) ? FName(ShiftProgressMenuLevel) : FName(NAME_None);
}

bool UShiftProgress::HasProgress()
{
    return !ShiftProgressIsEmpty(LoadShiftProgress());
}

bool UShiftProgress::HasContinue()
{
    return !GetContinueLevel().IsNone();
}

FName UShiftProgress::GetLastSolved()
{
    const UShiftProgress* Progress = LoadShiftProgress();
    return Progress ? Progress->LastSolved : FName(NAME_None);
}

FText UShiftProgress::Describe()
{
    const UShiftProgress* Progress = LoadShiftProgress();
    if (ShiftProgressIsEmpty(Progress))
    {
        return NSLOCTEXT("Shift", "ProgressNone", "Nothing saved yet");
    }
    const int32 Room = ShiftProgressRoomNumber(Progress->ContinueLevel);
    if (Room > 0)
    {
        return FText::Format(NSLOCTEXT("Shift", "ProgressRoom", "Saved at room {0}"), FText::AsNumber(Room));
    }
    if (Progress->ChaptersDone.Num() > 0)
    {
        return FText::Format(NSLOCTEXT("Shift", "ProgressChapter", "Chapter {0} completed"), FText::AsNumber(FMath::Max(Progress->ChaptersDone)));
    }
    return NSLOCTEXT("Shift", "ProgressSome", "A game is saved");
}

void UShiftProgress::ForgetEverything()
{
    for (const FString& SlotName : { ShiftProgressSlot, ShiftProgressOldSlot })
    {
        if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
        {
            UGameplayStatics::DeleteGameInSlot(SlotName, 0);
            UE_LOG(LogTemp, Log, TEXT("Shift: the save %s was deleted."), *SlotName);
        }
    }
}
