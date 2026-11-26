#include "ShiftBoothController.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "ShiftBoothConsole.h"
#include "ShiftConsoleWidget.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"
#include "ShiftStageLight.h"

namespace
{
    /** Where a hue sits on the picker bar, 0 = left end, 1 = right end (magenta at both). */
    float BarPosition(EShiftHue Hue)
    {
        return UShiftHueLibrary::WrapDegrees(300.f - UShiftHueLibrary::HueToDegrees(Hue)) / 360.f;
    }
}

AShiftBoothController::AShiftBoothController()
{
    bShowMouseCursor = true;
    PrimaryActorTick.bCanEverTick = true;
}

void AShiftBoothController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalController())
    {
        return;
    }

    bShowMouseCursor = true;
    FInputModeGameAndUI BoothInputMode;
    BoothInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    BoothInputMode.SetHideCursorDuringCapture(false);
    SetInputMode(BoothInputMode);

    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<ACameraActor> It(World); It; ++It)
        {
            if (It->ActorHasTag(CameraTag))
            {
                SetViewTargetWithBlend(*It, 0.f);
                break;
            }
        }
    }

    UClass* WidgetClass = ConsoleClass ? ConsoleClass.Get() : UShiftConsoleWidget::StaticClass();
    Console = CreateWidget<UShiftConsoleWidget>(this, WidgetClass);
    if (Console)
    {
        Console->SetBooth(this);
        Console->AddToViewport(0);
    }

    // With the modelled controls in the level, the hue bar and the light buttons live on the console itself.
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AShiftBoothConsole> It(World); It; ++It)
        {
            PanelControls = *It;
            break;
        }
    }
    if (Console && PanelControls)
    {
        Console->SetOnScreenControls(false);
    }
}

void AShiftBoothController::RefreshLights()
{
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    if (!Puzzle)
    {
        return;
    }
    TArray<AShiftStageLight*> Sorted = Puzzle->GetLightsSorted();
    Sorted.RemoveAll([](const AShiftStageLight* Light) { return Light->LightNumber <= 0; });
    bool bSame = Sorted.Num() == Lights.Num();
    for (int32 Index = 0; bSame && Index < Sorted.Num(); ++Index)
    {
        bSame = Sorted[Index] == Lights[Index];
    }
    if (bSame)
    {
        return;
    }

    AShiftStageLight* Previous = GetSelectedLight();
    Lights.Reset();
    for (AShiftStageLight* Light : Sorted)
    {
        Lights.Add(Light);
    }
    SelectedIndex = INDEX_NONE;
    const int32 Kept = Previous ? Lights.IndexOfByKey(Previous) : INDEX_NONE;
    SelectLight(Kept != INDEX_NONE ? Kept : 0);
}

void AShiftBoothController::SelectLight(int32 Index)
{
    if (!Lights.IsValidIndex(Index))
    {
        return;
    }
    if (AShiftStageLight* Old = GetSelectedLight())
    {
        Old->SetHighlighted(false);
    }
    SelectedIndex = Index;
    if (AShiftStageLight* New = GetSelectedLight())
    {
        New->SetHighlighted(true);
    }
}

AShiftStageLight* AShiftBoothController::GetSelectedLight() const
{
    return Lights.IsValidIndex(SelectedIndex) ? Lights[SelectedIndex].Get() : nullptr;
}

AShiftStageLight* AShiftBoothController::GetLight(int32 Index) const
{
    return Lights.IsValidIndex(Index) ? Lights[Index].Get() : nullptr;
}

TArray<EShiftHue> AShiftBoothController::GetPalette() const
{
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        if (const AShiftLevelDirector* Director = Puzzle->GetDirector())
        {
            if (Director->Palette.Num() > 0)
            {
                return Director->Palette;
            }
        }
    }
    return { EShiftHue::Red, EShiftHue::Yellow, EShiftHue::Green, EShiftHue::Cyan, EShiftHue::Blue, EShiftHue::Magenta };
}

AShiftLevelDirector* AShiftBoothController::GetDirector() const
{
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    return Puzzle ? Puzzle->GetDirector() : nullptr;
}

void AShiftBoothController::PickHue(EShiftHue Hue)
{
    if (AShiftStageLight* Light = GetSelectedLight())
    {
        Light->SetTargetHue(Hue);
    }
}

void AShiftBoothController::StepHue(int32 Direction)
{
    AShiftStageLight* Light = GetSelectedLight();
    if (!Light || Direction == 0)
    {
        return;
    }

    TArray<EShiftHue> Stops = GetPalette();
    Stops.Remove(EShiftHue::White);
    if (Stops.Num() == 0)
    {
        return;
    }
    Stops.Sort([](const EShiftHue& A, const EShiftHue& B)
    {
        return BarPosition(A) < BarPosition(B);
    });

    int32 Current = Stops.IndexOfByKey(Light->GetTargetHue());
    if (Current == INDEX_NONE)
    {
        Current = 0;
    }
    const int32 Next = ((Current + (Direction > 0 ? 1 : -1)) % Stops.Num() + Stops.Num()) % Stops.Num();
    Light->SetTargetHue(Stops[Next]);
}

void AShiftBoothController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);

    RefreshLights();

    if (AShiftBoothConsole* MusicConsole = GetMusicConsole())
    {
        static const FKey MusicKeys[] = {
            EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
            EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(MusicKeys); ++Index)
        {
            if (WasInputKeyJustPressed(MusicKeys[Index]))
            {
                MusicConsole->SelectTrack(Index);
            }
        }
        if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
        {
            MusicConsole->HandleClick(this);
        }
        if (WasInputKeyJustPressed(EKeys::BackSpace) || WasInputKeyJustPressed(EKeys::Escape))
        {
            ReturnToTitle();
        }
        return;
    }

    static const FKey NumberKeys[] = {
        EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
        EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(NumberKeys); ++Index)
    {
        if (WasInputKeyJustPressed(NumberKeys[Index]))
        {
            SelectLight(Index);
        }
    }

    if (WasInputKeyJustPressed(EKeys::A) || WasInputKeyJustPressed(EKeys::Left) || WasInputKeyJustPressed(EKeys::MouseScrollDown))
    {
        StepHue(-1);
    }
    if (WasInputKeyJustPressed(EKeys::D) || WasInputKeyJustPressed(EKeys::Right) || WasInputKeyJustPressed(EKeys::MouseScrollUp))
    {
        StepHue(1);
    }

    if (WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Enter))
    {
        if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
        {
            if (AShiftLevelDirector* Director = Puzzle->GetDirector())
            {
                Director->SkipLine();
            }
        }
    }

    // A click on the modelled console works its buttons and its color shifter; a click on a fixture selects it.
    // Clicks on the on-screen widgets never get here: the widgets take them.
    if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        FHitResult Hit;
        if (PanelControls && PanelControls->HandleClick(this))
        {
            // taken by the console
        }
        else if (GetHitResultUnderCursor(ECC_Visibility, false, Hit))
        {
            if (AShiftStageLight* Light = Cast<AShiftStageLight>(Hit.GetActor()))
            {
                const int32 Index = Lights.IndexOfByKey(Light);
                if (Index != INDEX_NONE)
                {
                    SelectLight(Index);
                }
            }
        }
    }
}

bool AShiftBoothController::IsLineShown() const
{
    return Console && Console->IsLineShown();
}

AShiftBoothConsole* AShiftBoothController::GetMusicConsole() const
{
    return PanelControls && PanelControls->bMusicRoom ? PanelControls.Get() : nullptr;
}

void AShiftBoothController::ReturnToTitle()
{
    UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/L_TitleScreen"));
}
