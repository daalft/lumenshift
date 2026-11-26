#include "ShiftMenuDirector.h"

#include "AkGameplayStatics.h"
#include "AkStateValue.h"
#include "Algo/Sort.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LightComponent.h"
#include "Engine/Engine.h"
#include "Engine/Light.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ShiftChapterMenuWidget.h"
#include "ShiftChapterPane.h"
#include "ShiftFixer.h"

AShiftMenuDirector::AShiftMenuDirector()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AShiftMenuDirector::BeginPlay()
{
    Super::BeginPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // ---- the panes, by number
    TArray<AShiftChapterPane*> Found;
    for (TActorIterator<AShiftChapterPane> It(World); It; ++It)
    {
        Found.Add(*It);
    }
    Algo::Sort(Found, [](const AShiftChapterPane* A, const AShiftChapterPane* B) { return A->Number < B->Number; });
    Panes.Reset();
    for (AShiftChapterPane* Pane : Found)
    {
        Panes.Add(Pane);
    }

    // ---- what sways
    Swaying.Reset();
    SwayBase.Reset();
    Eggs.Reset();
    AActor* TaggedCamera = nullptr;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        AActor* Actor = *It;
        if (!SwayTag.IsNone() && Actor->ActorHasTag(SwayTag))
        {
            Swaying.Add(Actor);
            SwayBase.Add(Actor->GetActorRotation());
        }
        if (!EggTag.IsNone() && Actor->ActorHasTag(EggTag))
        {
            Eggs.Add(Actor);
        }
        if (!TaggedCamera && !CameraTag.IsNone() && Actor->ActorHasTag(CameraTag))
        {
            TaggedCamera = Actor;
        }
    }

    // ---- the player: cursor, picture, music
    APlayerController* Player = World->GetFirstPlayerController();
    if (Player)
    {
        Player->bShowMouseCursor = true;
        FInputModeGameAndUI MenuInputMode;
        MenuInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        MenuInputMode.SetHideCursorDuringCapture(false);
        Player->SetInputMode(MenuInputMode);

        if (AActor* View = Camera ? Camera.Get() : TaggedCamera)
        {
            Player->SetViewTargetWithBlend(View, 0.f);
        }
        if (Player->PlayerCameraManager && FadeInSeconds > 0.f)
        {
            Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeInSeconds, FLinearColor::Black, false, false);
        }
        AddTickPrerequisiteActor(Player);       // its keys and its cursor are read after it has taken this frame's input

        // ---- the panes on the screen instead of on the stage
        if (bPanesInWidget)
        {
            MenuWidget = CreateWidget<UShiftChapterMenuWidget>(Player, UShiftChapterMenuWidget::StaticClass());
            if (MenuWidget)
            {
                MenuWidget->SetLook(PaneLook);
                MenuWidget->AddToViewport(0);
            }
        }
    }
    if (MusicState)
    {
        UAkGameplayStatics::SetState(MusicState);
    }
    // ---- the secret waits out of sight
    bDancing = false;
    if (Dancer)
    {
        Dancer->SetActorLocation(DanceFrom, false, nullptr, ETeleportType::TeleportPhysics);
        Dancer->SetActorHiddenInGame(true);
    }
    if (FollowSpot && FollowSpot->GetLightComponent())
    {
        FollowSpot->GetLightComponent()->SetVisibility(false);
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: the chapter menu has %d panes and %d swaying lamps%s."), Panes.Num(), Swaying.Num(),
           (Dancer && Eggs.Num() > 0) ? TEXT(", and a secret") : TEXT(""));
}

float AShiftMenuDirector::GetPictureFade() const
{
    // the fade at the start runs from Begin Play, as Clock does; a picked pane knows how far its own fade has come
    float Fade = FadeInSeconds > 0.f ? FMath::Clamp(1.f - Clock / FadeInSeconds, 0.f, 1.f) : 0.f;
    for (const AShiftChapterPane* Pane : Panes)
    {
        if (Pane)
        {
            Fade = FMath::Max(Fade, Pane->GetFadeOut());
        }
    }
    return Fade;
}

float AShiftMenuDirector::GetMenuFade(const UObject* WorldContextObject)
{
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
    if (World)
    {
        TActorIterator<AShiftMenuDirector> It(World);
        if (It)
        {
            return It->GetPictureFade();
        }
    }
    return 0.f;
}

void AShiftMenuDirector::Select(AShiftChapterPane* Pane)
{
    if (Pane == Selected)
    {
        return;
    }
    if (Selected)
    {
        Selected->SetHovered(false);
    }
    Selected = Pane;
    if (Selected)
    {
        Selected->SetHovered(true);
    }
}

bool AShiftMenuDirector::IsCursorOnEgg(APlayerController* Player) const
{
    FVector2D Mouse;
    int32 SizeX = 0;
    int32 SizeY = 0;
    if (!Player || !Player->GetMousePosition(Mouse.X, Mouse.Y))
    {
        return false;
    }
    Player->GetViewportSize(SizeX, SizeY);
    const double Reach = EggClickPixels * FMath::Max(SizeY, 1) / 1080.0;
    for (const AActor* Egg : Eggs)
    {
        if (!Egg)
        {
            continue;
        }
        // the thing is tall and thin: how far is the cursor from the line from its foot to its top, on the screen?
        FVector Origin;
        FVector Extent;
        Egg->GetActorBounds(false, Origin, Extent);
        FVector2D Top;
        FVector2D Foot;
        if (!Player->ProjectWorldLocationToScreen(Origin + FVector(0.0, 0.0, Extent.Z), Top)
            || !Player->ProjectWorldLocationToScreen(Origin - FVector(0.0, 0.0, Extent.Z), Foot))
        {
            continue;
        }
        const FVector2D Along = Foot - Top;
        const double Length2 = Along.SizeSquared();
        const double T = Length2 > 1e-6 ? FMath::Clamp(FVector2D::DotProduct(Mouse - Top, Along) / Length2, 0.0, 1.0) : 0.0;
        if (FVector2D::Distance(Mouse, Top + Along * T) <= Reach)
        {
            return true;
        }
    }
    return false;
}

void AShiftMenuDirector::StartDance()
{
    if (bDancing || !Dancer)
    {
        return;
    }
    bDancing = true;
    const FVector Way = DanceTo - DanceFrom;
    Dancer->SetActorLocation(DanceFrom, false, nullptr, ETeleportType::TeleportPhysics);
    Dancer->SetActorRotation(FRotator(0.0, Way.Rotation().Yaw, 0.0));
    Dancer->SetActorHiddenInGame(false);
    Dancer->WalkTo(DanceTo, false);
    Dancer->StartStrut();
    if (FollowSpot && FollowSpot->GetLightComponent())
    {
        FollowSpot->GetLightComponent()->SetVisibility(true);
    }
    if (EggMusicState)
    {
        UAkGameplayStatics::SetState(EggMusicState);
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: the ghost light was clicked; he dances across the back."));
}

void AShiftMenuDirector::EndDance()
{
    if (!bDancing)
    {
        return;
    }
    bDancing = false;
    if (Dancer)
    {
        Dancer->StopStrut();
        Dancer->StopWalking();
        Dancer->SetActorHiddenInGame(true);
    }
    if (FollowSpot && FollowSpot->GetLightComponent())
    {
        FollowSpot->GetLightComponent()->SetVisibility(false);
    }
    if (EggMusicState && MusicState)
    {
        UAkGameplayStatics::SetState(MusicState);
    }
}

void AShiftMenuDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Clock += DeltaSeconds;

    // ---- the lamps in the background, each a little out of step with the next
    for (int32 Index = 0; Index < Swaying.Num(); ++Index)
    {
        if (AActor* Actor = Swaying[Index])
        {
            const float Phase = 2.f * PI * Clock / FMath::Max(SwaySeconds * (1.f + 0.17f * Index), 1.f) + 1.9f * Index;
            FRotator Now = SwayBase[Index];
            Now.Yaw += SwayDegrees * FMath::Sin(Phase);
            Actor->SetActorRotation(Now);
        }
    }

    // ---- the secret: the light follows him; when he is across (or has stopped for any reason) it is over
    if (bDancing && Dancer)
    {
        if (FollowSpot)
        {
            const FVector Aim = Dancer->GetActorLocation() - FollowSpot->GetActorLocation();
            if (!Aim.IsNearlyZero())
            {
                FollowSpot->SetActorRotation(Aim.Rotation());
            }
        }
        const FVector Way = DanceTo - DanceFrom;
        const double Gone = FVector::DotProduct(Dancer->GetActorLocation() - DanceFrom, Way.GetSafeNormal2D());
        if (Gone >= Way.Size2D() - 15.0 || !Dancer->IsWalking() || !Dancer->IsStrutting())
        {
            EndDance();
        }
    }

    // ---- a pane can also be picked from outside (a widget that draws it may call its Choose): the menu is over then too
    if (!bDone)
    {
        for (const AShiftChapterPane* Pane : Panes)
        {
            if (Pane && Pane->IsChosen())
            {
                bDone = true;
                break;
            }
        }
    }
    if (bDone)
    {
        return;
    }
    const UWorld* World = GetWorld();
    APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
    if (!Player)
    {
        return;
    }

    // ---- what the cursor is on, and whether it has moved since the last frame
    FHitResult HitResult;
    const bool bHasHit = Player->GetHitResultUnderCursor(ECC_Visibility, false, HitResult);
    AShiftChapterPane* Over = bHasHit ? Cast<AShiftChapterPane>(HitResult.GetActor()) : nullptr;
    bool bCursorMoved = bHasHit != bHadHit || (bHasHit && !HitResult.ImpactPoint.Equals(LastImpact, 0.5));
    bHadHit = bHasHit;
    LastImpact = bHasHit ? HitResult.ImpactPoint : FVector::ZeroVector;

    // ---- panes that a widget draws have no click box: the widget says which of them the cursor is on
    bool bAnyByWidget = false;
    AShiftChapterPane* Pointed = nullptr;
    for (AShiftChapterPane* Pane : Panes)
    {
        if (Pane && Pane->IsDrawnByWidget())
        {
            bAnyByWidget = true;
            if (!Pointed && Pane->IsPointed())
            {
                Pointed = Pane;
            }
        }
    }
    if (bAnyByWidget)
    {
        if (Pointed)
        {
            Over = Pointed;
        }
        // behind a widget the trace may meet nothing at all, so here the cursor's place on the screen says whether it moved
        FVector2D Mouse = LastMouse;
        if (Player->GetMousePosition(Mouse.X, Mouse.Y) && !Mouse.Equals(LastMouse, 1.0))
        {
            bCursorMoved = true;
        }
        LastMouse = Mouse;
        if (Pointed != PointedBefore)
        {
            bCursorMoved = true;
        }
        PointedBefore = Pointed;
    }

    // ---- the keys move along the row; a moving cursor takes over again
    int32 Step = 0;
    if (Player->WasInputKeyJustPressed(EKeys::Right) || Player->WasInputKeyJustPressed(EKeys::D) || Player->WasInputKeyJustPressed(EKeys::Down))
    {
        Step = 1;
    }
    else if (Player->WasInputKeyJustPressed(EKeys::Left) || Player->WasInputKeyJustPressed(EKeys::A) || Player->WasInputKeyJustPressed(EKeys::Up))
    {
        Step = -1;
    }

    if (Step != 0 && Panes.Num() > 0)
    {
        int32 Index = Panes.IndexOfByKey(Selected);
        Index = Index == INDEX_NONE ? (Step > 0 ? 0 : Panes.Num() - 1) : FMath::Clamp(Index + Step, 0, Panes.Num() - 1);
        Select(Panes[Index]);
        bByKeys = true;
    }
    else if (bCursorMoved || !bByKeys)
    {
        Select(Over);
        bByKeys = false;
    }

    // ---- picking
    AShiftChapterPane* Picked = nullptr;
    if (Player->WasInputKeyJustPressed(EKeys::LeftMouseButton) && Over)
    {
        Select(Over);
        bByKeys = false;
        Picked = Over;
    }
    else if (Player->WasInputKeyJustPressed(EKeys::LeftMouseButton) && !Over && !bDancing && Dancer && IsCursorOnEgg(Player))
    {
        StartDance();
    }
    else if ((Player->WasInputKeyJustPressed(EKeys::Enter) || Player->WasInputKeyJustPressed(EKeys::SpaceBar)) && Selected)
    {
        Picked = Selected;
    }
    else if (Player->WasInputKeyJustPressed(EKeys::Escape) || Player->WasInputKeyJustPressed(EKeys::BackSpace))
    {
        // the way back. (In the editor Escape stops Play before the game sees it: Backspace does the same thing.)
        for (AShiftChapterPane* Pane : Panes)
        {
            if (Pane && Pane->Kind == EShiftPaneKind::Back)
            {
                Select(Pane);
                bByKeys = true;
                Picked = Pane;
                break;
            }
        }
    }
    if (Picked && Picked->Choose(Player))
    {
        bDone = true;
    }
}
