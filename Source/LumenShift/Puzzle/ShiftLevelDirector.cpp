#include "ShiftLevelDirector.h"

#include "AkAudioEvent.h"
#include "AkComponent.h"
#include "AkGameplayStatics.h"
#include "AkStateValue.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ShiftBoothController.h"
#include "ShiftConsoleWidget.h"
#include "ShiftLift.h"
#include "ShiftMirrorBall.h"
#include "ShiftProgress.h"
#include "ShiftSpikeMark.h"
#include "ShiftStack.h"
#include "ShiftPuzzleSubsystem.h"
#include "ShiftStageLight.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogShiftScript, Log, All);

namespace
{
    constexpr float RewindFadeSeconds = 0.4f;
    constexpr float VanishEffectLeadSeconds = 0.5f;
    constexpr float RewindPlaceAt = 0.6f;
    constexpr float RewindDoneAt = 1.3f;
    constexpr float AfterGesturePause = 0.15f;
    constexpr float SpentBallSeconds = 3.5f;
    constexpr float WaitHoldSeconds = 0.25f;        // how long a thing must stay solid (or ghost) before he trusts it
    constexpr float SkipGestureAfter = 0.3f;        // a gesture that explains a puzzle already solved is cut after this
    constexpr float BlockedRewindSeconds = 5.f;     // blocked on a walk for no reason the script knows: back to the checkpoint
    constexpr float SweepJoinSeconds = 0.8f;        // under a swinging beam he sets off only this soon after the beam arrives

    FString NameOf(const AActor* Actor)
    {
        return Actor ? Actor->GetActorNameOrLabel() : FString(TEXT("-"));
    }
}

AShiftLevelDirector::AShiftLevelDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Darkness(
        TEXT("/Game/Niagara/NS_Chapter2_Darkness.NS_Chapter2_Darkness"));
    VanishEffect = Darkness.Object;

    Palette = { EShiftHue::Red, EShiftHue::Yellow, EShiftHue::Green, EShiftHue::Cyan, EShiftHue::Blue, EShiftHue::Magenta };
    DefaultSpeaker = NSLOCTEXT("Shift", "FixerName", "Fixer");
    LostWordGlyph = FString::Chr(TCHAR(0x2014));     // an em dash
}

void AShiftLevelDirector::BeginPlay()
{
    Super::BeginPlay();

    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        Puzzle->SetDirector(this);
    }

    // the save: the player is in this room now, and the title screen's CONTINUE comes back to it
    UShiftProgress::NoteRoomEntered(this);

    if (Fixer)
    {
        Fixer->OnFell.AddDynamic(this, &AShiftLevelDirector::HandleFixerFell);
        FirstPosition = Fixer->GetActorLocation() - FVector(0.0, 0.0, Fixer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        FirstYaw = Fixer->GetActorRotation().Yaw;
    }

    StartTimer = StartDelay;

    // Every room comes up out of black: the last one went to black behind its closing door.
    if (FadeInSeconds > 0.f)
    {
        const UWorld* World = GetWorld();
        APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
        if (Player && Player->PlayerCameraManager)
        {
            Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeInSeconds, FLinearColor::Black, false, false);
        }
    }
}

void AShiftLevelDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        if (Puzzle->GetDirector() == this)
        {
            Puzzle->SetDirector(nullptr);
        }
    }
    Super::EndPlay(EndPlayReason);
}

UShiftConsoleWidget* AShiftLevelDirector::GetConsole() const
{
    if (const UWorld* World = GetWorld())
    {
        if (const AShiftBoothController* Booth = Cast<AShiftBoothController>(World->GetFirstPlayerController()))
        {
            return Booth->GetConsole();
        }
    }
    return nullptr;
}

// ------------------------------------------------------------------------------------ the radio
FText AShiftLevelDirector::RadioText(const FText& Written) const
{
    const FString In = Written.ToString();
    FString Out;
    Out.Reserve(In.Len());

    // A lost stretch becomes a short run of static, about half as long as the words it replaces.
    auto AppendStatic = [this, &Out](int32 NumLetters)
    {
        const int32 Count = FMath::Clamp(NumLetters / 2, 2, 8);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Out += LostWordGlyph;
        }
    };

    bool bLost = false;
    int32 LostLetters = 0;
    for (const TCHAR Character : In)
    {
        if (Character == TEXT('['))
        {
            bLost = true;
            LostLetters = 0;
        }
        else if (Character == TEXT(']'))
        {
            if (bLost)
            {
                AppendStatic(LostLetters);
            }
            bLost = false;
        }
        else if (bLost)
        {
            if (!FChar::IsWhitespace(Character))
            {
                ++LostLetters;
            }
        }
        else
        {
            Out.AppendChar(Character);
        }
    }
    if (bLost)
    {
        AppendStatic(LostLetters);
    }
    return FText::FromString(Out);
}

float AShiftLevelDirector::BeginLine(const FText& Speaker, const FText& Text, UAkAudioEvent* Voice, float Seconds)
{
    const FText Shown = RadioText(Text);
    if (UShiftConsoleWidget* Console = GetConsole())
    {
        Console->ShowLine(Speaker.IsEmpty() ? DefaultSpeaker : Speaker, Shown);
    }
    if (Fixer)
    {
        Fixer->StartTalking();
    }
    if (Voice)
    {
        AActor* Emitter = Fixer.Get();
        if (!Emitter)
        {
            Emitter = this;
        }
        // His voice comes out of the radio in the booth, so nothing in the room may stand in its way. The Wwise
        // integration traces from the camera to every emitter five times a second and reports what it hits as
        // occlusion, and the project's occlusion curve takes 2 dB off for every percent of it. At the charger in the
        // last room that line runs through a lamp's click sphere, and the line was all but lost. A refresh interval
        // of 0 switches the trace off for this emitter; it has to be 0 before the event is posted, because posting
        // makes one trace of its own.
        bool bCreated = false;
        UAkComponent* Radio = UAkGameplayStatics::GetAkComponent(Emitter->GetRootComponent(), bCreated);
        if (Radio)
        {
            Radio->OcclusionRefreshInterval = 0.f;
            Radio->SetStopWhenOwnerDestroyed(false);        // as before: a line is not cut off when he leaves the level
            Radio->PostAkEvent(Voice, 0, FOnAkPostEventCallback());
        }
        else
        {
            UAkGameplayStatics::PostEvent(Voice, Emitter, 0, FOnAkPostEventCallback(), false);
        }
    }

    if (Seconds > 0.f)
    {
        return Seconds;
    }
    if (Voice && Voice->MaximumDuration > 0.1f)
    {
        return Voice->MaximumDuration + 0.3f;
    }
    return 1.5f + 0.055f * Shown.ToString().Len();
}

void AShiftLevelDirector::EndLine()
{
    if (Fixer)
    {
        Fixer->StopTalking();
    }
    if (UShiftConsoleWidget* Console = GetConsole())
    {
        Console->HideLine();
    }
}

void AShiftLevelDirector::SkipLine()
{
    if (FallLineLeft > 0.f)
    {
        FallLineLeft = 0.01f;
    }
    else if (Beats.IsValidIndex(BeatIndex) && Beats[BeatIndex].Type == EShiftBeatType::Say)
    {
        BeatTime = BeatDuration;
    }
    else if (StuckLineLeft > 0.f)
    {
        StuckLineLeft = 0.01f;
    }
}

// ------------------------------------------------------------------------------------ help for a stuck player
FVector AShiftLevelDirector::PointOf(const AActor* Actor) const
{
    if (!Actor)
    {
        return GetActorLocation();
    }
    if (const UShiftPhaseComponent* Phase = Actor->FindComponentByClass<UShiftPhaseComponent>())
    {
        return Phase->GetSensePoint();
    }
    return Actor->GetActorLocation();
}

bool AShiftLevelDirector::IsLightPulsing(const AShiftStageLight* Light) const
{
    for (const TWeakObjectPtr<AShiftStageLight>& Pulsing : PulsingLights)
    {
        if (Pulsing.Get() == Light)
        {
            return true;
        }
    }
    return false;
}

void AShiftLevelDirector::EndStuckHelp()
{
    if (StuckLineLeft > 0.f)
    {
        EndLine();
    }
    StuckLineLeft = 0.f;
    StuckLineAt = -1.f;
    PointCount = 0;
    PulsingLights.Reset();
    if (bHintShown)
    {
        bHintShown = false;
        if (UShiftConsoleWidget* Console = GetConsole())
        {
            Console->HideHint();
        }
    }
}

void AShiftLevelDirector::TickStuckHelp(const FShiftBeat& Beat, float DeltaSeconds)
{
    // ---- his one spoken nudge, if it is running
    if (StuckLineLeft > 0.f)
    {
        StuckLineLeft -= DeltaSeconds;
        if (StuckLineLeft <= 0.f)
        {
            EndLine();
        }
    }

    // ---- a gesture every so often: each point target in turn, then the stuck gesture, then round again
    if (Beat.PointEvery > 0.f && BeatTime >= NextPointTime && StuckLineLeft <= 0.f)
    {
        NextPointTime = BeatTime + Beat.PointEvery;

        float Busy = 0.f;
        if (Fixer)
        {
            const int32 NumTargets = FMath::Max(Beat.PointTargets.Num(), 1);
            const int32 NumTurns = NumTargets + (Beat.StuckGesture != EShiftGesture::None ? 1 : 0);
            const int32 Turn = PointCount % NumTurns;
            if (Turn >= NumTargets)
            {
                Busy = Fixer->PlayGesture(Beat.StuckGesture);
            }
            else
            {
                const AActor* Target = Beat.PointTargets.IsValidIndex(Turn) ? Beat.PointTargets[Turn].Get() : Beat.PhaseActor.Get();
                if (Target)
                {
                    Busy = Fixer->PointAt(PointOf(Target));
                }
            }
        }
        ++PointCount;

        if (PointCount == 1 && !Beat.StuckText.IsEmpty() && BatteryPercent > 0.f)
        {
            StuckLineAt = BeatTime + Busy + AfterGesturePause;
        }
    }

    if (StuckLineAt >= 0.f && BeatTime >= StuckLineAt)
    {
        StuckLineAt = -1.f;
        StuckLineLeft = BeginLine(FText::GetEmpty(), Beat.StuckText, Beat.StuckVoice, 0.f);
    }

    // ---- the plain hint, and the buttons that pulse with it
    if (!bHintShown && Beat.HintAfter > 0.f && BeatTime >= Beat.HintAfter && (!Beat.HintText.IsEmpty() || Beat.PulseLights.Num() > 0))
    {
        bHintShown = true;
        if (!Beat.HintText.IsEmpty())
        {
            if (UShiftConsoleWidget* Console = GetConsole())
            {
                Console->ShowHint(Beat.HintText);
            }
        }
        for (AShiftStageLight* Light : Beat.PulseLights)
        {
            if (Light)
            {
                PulsingLights.Add(Light);
            }
        }
    }
}

// ------------------------------------------------------------------------------------ the beats
void AShiftLevelDirector::NextBeat()
{
    EnterBeat(BeatIndex + 1);
}

void AShiftLevelDirector::EnterBeat(int32 NewIndex)
{
    EndStuckHelp();

    BeatIndex = NewIndex;
    BeatTime = 0.f;
    BeatDuration = 0.f;
    SpentBallTime = 0.f;
    WaitMetTime = 0.f;
    BlockedTime = 0.f;
    if (!Beats.IsValidIndex(BeatIndex))
    {
        return;     // the script has run out; the level just carries on
    }

    const FShiftBeat& Beat = Beats[BeatIndex];
    UE_LOG(LogShiftScript, Log, TEXT("beat %d: %s  (marker %s, object %s, light %s)"), BeatIndex,
        *StaticEnum<EShiftBeatType>()->GetNameStringByValue(static_cast<int64>(Beat.Type)),
        *NameOf(Beat.Marker), *NameOf(Beat.PhaseActor), *NameOf(Beat.Light));
    switch (Beat.Type)
    {
    case EShiftBeatType::Say:
        if (BatteryPercent <= 0.f)
        {
            NextBeat();     // the radio is dead
        }
        else
        {
            BeatDuration = BeginLine(Beat.Speaker, Beat.Text, Beat.Voice, Beat.Seconds);
        }
        break;
    case EShiftBeatType::WalkTo:
    case EShiftBeatType::PushToMark:
        NextPointTime = Beat.PointEvery;
        if (Fixer && Beat.Marker)
        {
            Fixer->WalkTo(Beat.Marker->GetActorLocation(), Beat.bRun);
        }
        else
        {
            NextBeat();
        }
        break;
    case EShiftBeatType::PushStack:
        NextPointTime = Beat.PointEvery;
        if (Fixer && Beat.Marker && Cast<AShiftStack>(Beat.PhaseActor))
        {
            const FVector Goal = Beat.Marker->GetActorLocation();
            const FVector Heading = (Goal - Beat.PhaseActor->GetActorLocation()).GetSafeNormal2D();
            Fixer->WalkTo(Goal + Heading * 160.0, false);
        }
        else
        {
            NextBeat();
        }
        break;
    case EShiftBeatType::WaitUntilSolid:
    case EShiftBeatType::WaitUntilGhost:
        NextPointTime = Beat.PointEvery;
        if (!Beat.PhaseActor)
        {
            NextBeat();
        }
        break;
    case EShiftBeatType::Wait:
        BeatDuration = Beat.Seconds;
        break;
    case EShiftBeatType::Vanish:
        NextPointTime = Beat.PointEvery;
        break;
    case EShiftBeatType::PlayClip:
    {
        UAnimSequence* Clip = Beat.Clip.Get();
        if (!Clip && Fixer)
        {
            Clip = Fixer->GetGestureClip(Beat.Gesture);
        }
        if (Fixer && Beat.Marker)
        {
            if (Beat.Gesture == EShiftGesture::LookUp)
            {
                const FVector TowardBooth = Beat.Marker->GetActorLocation() - Fixer->GetActorLocation();
                Fixer->Face(static_cast<float>(TowardBooth.Rotation().Yaw));
            }
            else
            {
                // What he lays his hands on stands at an angle to his path: he turns square to it, so they land on it.
                FVector Across = Beat.Marker->GetActorRightVector();
                Across.Z = 0.0;
                if (!Across.IsNearlyZero())
                {
                    if (FVector::DotProduct(Across, Fixer->GetActorForwardVector()) < 0.0)
                    {
                        Across = -Across;
                    }
                    Fixer->Face(static_cast<float>(Across.Rotation().Yaw));
                }
            }
        }
        const float Length = Fixer ? Fixer->PlayOneShot(Clip) : 0.f;
        if (Length > 0.f)
        {
            BeatDuration = Length + AfterGesturePause;
        }
        else
        {
            NextBeat();     // no clip for it (yet): the script goes on without the gesture
        }
        break;
    }
    case EShiftBeatType::PointAt:
    {
        const float Length = (Fixer && Beat.Marker) ? Fixer->PointAt(PointOf(Beat.Marker)) : 0.f;
        if (Length > 0.f)
        {
            BeatDuration = Length + AfterGesturePause;
        }
        else
        {
            NextBeat();
        }
        break;
    }
    case EShiftBeatType::LockLight:
        if (Beat.Light)
        {
            Beat.Light->SetLocked(false);
            Beat.Light->SetTargetHue(Beat.LockHue);
            Beat.Light->SetLocked(true);
        }
        NextBeat();
        break;
    case EShiftBeatType::HoldLight:
        if (Beat.Light)
        {
            Beat.Light->SetLocked(true);
        }
        NextBeat();
        break;
    case EShiftBeatType::UnlockLight:
        if (Beat.Light)
        {
            Beat.Light->SetLocked(false);
        }
        NextBeat();
        break;
    case EShiftBeatType::Checkpoint:
        CheckpointBeat = BeatIndex;
        CheckpointMarker = Beat.Marker;
        BallsSinceCheckpoint.Reset();
        NextBeat();
        break;
    case EShiftBeatType::Event:
        OnBeatEvent.Broadcast(Beat.EventName);
        NextBeat();
        break;
    case EShiftBeatType::Battery:
        BatteryPercent = FMath::Clamp(Beat.Seconds, 0.f, 100.f);
        NextBeat();
        break;
    case EShiftBeatType::Finish:
        if (bRequireAllMarks && !AreAllMarksCovered())
        {
            break;
        }
        bWon = true;
        WonTimer = 0.f;
        if (CompletesChapter > 0)
        {
            UShiftProgress::MarkChapterDone(CompletesChapter);
        }
        // the save: this room is solved. From here on CONTINUE opens what comes after it.
        UShiftProgress::MarkRoomSolved(this, NextLevel);
        if (UShiftConsoleWidget* Console = GetConsole())
        {
            Console->HideLine();
        }
        if (Fixer)
        {
            if (bDanceOnWin)
            {
                Fixer->StartDancing();
            }
            else
            {
                Fixer->PlayGesture(WinGesture);
            }
        }
        OnLevelWon.Broadcast();
        break;
    default:
        break;
    }
}

// ------------------------------------------------------------------------------------ waits and walks
bool AShiftLevelDirector::IsWaitMet(const FShiftBeat& Beat) const
{
    if (const AShiftMirrorBall* Ball = Cast<AShiftMirrorBall>(Beat.PhaseActor))
    {
        return Beat.Type == EShiftBeatType::WaitUntilSolid ? Ball->IsAwake() : Ball->IsBroken();
    }
    // a lift as the Phase Actor: "solid" is at the top, "ghost" is at the bottom
    if (const AShiftLift* Lift = Cast<AShiftLift>(Beat.PhaseActor))
    {
        return Beat.Type == EShiftBeatType::WaitUntilSolid ? Lift->IsUp() : Lift->IsDown();
    }
    // a spike mark as the Phase Actor: "solid" is a stack standing on it
    if (const AShiftSpikeMark* Mark = Cast<AShiftSpikeMark>(Beat.PhaseActor))
    {
        return Mark->IsCovered() == (Beat.Type == EShiftBeatType::WaitUntilSolid);
    }
    const UShiftPhaseComponent* Phase = Beat.PhaseActor ? Beat.PhaseActor->FindComponentByClass<UShiftPhaseComponent>() : nullptr;
    return !Phase || Phase->IsSolid() == (Beat.Type == EShiftBeatType::WaitUntilSolid);
}

bool AShiftLevelDirector::AreAllMarksCovered() const
{
    int32 Count = 0;
    for (TActorIterator<AShiftSpikeMark> It(GetWorld()); It; ++It)
    {
        ++Count;
        if (!It->IsCovered())
        {
            return false;
        }
    }
    return Count > 0;
}

bool AShiftLevelDirector::IsGoodMomentUnderSweep(const FShiftBeat& Beat) const
{
    // A span under a swinging beam is solid only while the beam is on it. He sets off as the beam arrives, when the
    // whole pass is still ahead of him, and lets a pass that is already half over go by.
    const UShiftPhaseComponent* Phase = Beat.PhaseActor ? Beat.PhaseActor->FindComponentByClass<UShiftPhaseComponent>() : nullptr;
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    if (!Phase || !Puzzle)
    {
        return true;
    }

    const FVector Point = Phase->GetSensePoint();
    float Period = 0.f;
    for (const AShiftStageLight* Light : Puzzle->GetLightsSorted())
    {
        if (Light && FMath::Abs(Light->SwingDegrees) > 0.f && Light->Covers(Point))
        {
            Period = FMath::Max(Period, Light->SwingPeriod);
        }
    }
    if (Period <= 0.f || Phase->GetStateSeconds() <= SweepJoinSeconds)
    {
        return true;        // no swinging beam on it, or the beam has only just arrived
    }
    return WaitMetTime >= Period + 1.f;     // it has been solid for a whole swing: the beam never leaves it
}

bool AShiftLevelDirector::IsBallSpinningUp() const
{
    for (TActorIterator<AShiftMirrorBall> It(GetWorld()); It; ++It)
    {
        if (It->IsSpinningUp())
        {
            return true;
        }
    }
    return false;
}

int32 AShiftLevelDirector::FindMetWaitAhead() const
{
    // Only gestures and pauses may lie between this beat and the wait: he is still explaining the puzzle.
    for (int32 Index = BeatIndex + 1; Beats.IsValidIndex(Index); ++Index)
    {
        const FShiftBeat& Later = Beats[Index];
        if (Later.Type == EShiftBeatType::PlayClip || Later.Type == EShiftBeatType::PointAt || Later.Type == EShiftBeatType::Wait)
        {
            continue;
        }
        const bool bIsWait = Later.Type == EShiftBeatType::WaitUntilSolid || Later.Type == EShiftBeatType::WaitUntilGhost;
        return (bIsWait && Later.PhaseActor && IsWaitMet(Later)) ? Index : INDEX_NONE;
    }
    return INDEX_NONE;
}

void AShiftLevelDirector::HandleWalkBlocked(float DeltaSeconds)
{
    // He stops at an edge by himself, and a door that is solid again stops him too. If that is because the thing he
    // had waited for has gone again (the player changed a light, a swinging beam moved on), that wait runs again
    // where he stands, with its pointing and its hint, and afterwards he goes on with this same walk.
    for (int32 Index = BeatIndex - 1; Beats.IsValidIndex(Index); --Index)
    {
        const FShiftBeat& Earlier = Beats[Index];
        if (Earlier.Type == EShiftBeatType::WalkTo || Earlier.Type == EShiftBeatType::Checkpoint || Earlier.Type == EShiftBeatType::Finish)
        {
            break;      // an earlier stretch of the room: not what holds him up now
        }
        const bool bIsWait = Earlier.Type == EShiftBeatType::WaitUntilSolid || Earlier.Type == EShiftBeatType::WaitUntilGhost;
        if (bIsWait && Earlier.PhaseActor && !IsWaitMet(Earlier))
        {
            UE_LOG(LogShiftScript, Log, TEXT("stopped on the way in beat %d: %s is not %s any more. Back to beat %d."), BeatIndex,
                *NameOf(Earlier.PhaseActor), Earlier.Type == EShiftBeatType::WaitUntilSolid ? TEXT("solid") : TEXT("a ghost"), Index);
            const int32 WalkBeat = BeatIndex;
            if (Fixer)
            {
                Fixer->StopWalking();
                Fixer->PlayGesture(EShiftGesture::Impatient);
            }
            EnterBeat(Index);
            ResumeBeat = WalkBeat;
            return;
        }
    }

    // Blocked by something no wait explains. Rather than stand there for good, the room goes back to its checkpoint.
    BlockedTime += DeltaSeconds;
    if (BlockedTime >= BlockedRewindSeconds)
    {
        UE_LOG(LogShiftScript, Warning, TEXT("blocked for %.0f s in beat %d with nothing to wait for: back to the checkpoint."), BlockedTime, BeatIndex);
        BeginRewind(false);
    }
}

// ------------------------------------------------------------------------------------ the mirror ball
void AShiftLevelDirector::HandleBallWoke(AShiftMirrorBall* Ball)
{
    BallsSinceCheckpoint.AddUnique(Ball);
    if (Fixer && !bWon && !bRewinding)
    {
        Fixer->StartStrut();
    }
}

void AShiftLevelDirector::HandleBallBroke(AShiftMirrorBall* Ball)
{
    if (Fixer)
    {
        Fixer->StopStrut();
    }
}

// ------------------------------------------------------------------------------------ falling
bool AShiftLevelDirector::AreAllBallsSpent() const
{
    int32 Count = 0;
    for (TActorIterator<AShiftMirrorBall> It(GetWorld()); It; ++It)
    {
        ++Count;
        if (!It->IsBroken())
        {
            return false;
        }
    }
    return Count > 0;
}

void AShiftLevelDirector::HandleFixerFell(AShiftFixer* InFixer)
{
    if (bWon || bRewinding)
    {
        return;
    }
    OnFixerFell.Broadcast();
    BeginRewind(false);
}

void AShiftLevelDirector::BeginRewind(bool bAllBalls)
{
    UE_LOG(LogShiftScript, Log, TEXT("rewind from beat %d to the checkpoint at beat %d%s"), BeatIndex, CheckpointBeat, bAllBalls ? TEXT(" (mirror ball wasted)") : TEXT(""));
    EndStuckHelp();
    ResumeBeat = INDEX_NONE;
    if (UShiftConsoleWidget* Console = GetConsole())
    {
        Console->HideLine();
    }

    bRewinding = true;
    bRewindPlaced = false;
    bRewindAllBalls = bAllBalls;
    RewindTimer = 0.f;
    FallLineLeft = 0.f;
    SpentBallTime = 0.f;

    if (const UWorld* World = GetWorld())
    {
        if (const APlayerController* Player = World->GetFirstPlayerController())
        {
            if (Player->PlayerCameraManager)
            {
                Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, RewindFadeSeconds, FLinearColor::Black, false, true);
            }
        }
    }
}

void AShiftLevelDirector::Rewind()
{
    if (UNiagaraComponent* Effect = ActiveVanishEffect.Get())
    {
        Effect->DestroyComponent();
    }
    ActiveVanishEffect.Reset();

    // The stacks of crates go back to where they stood, and their marks wait again.
    if (const UShiftPuzzleSubsystem* Stacks = UShiftPuzzleSubsystem::Get(this))
    {
        for (const TWeakObjectPtr<AShiftStack>& Entry : Stacks->GetStacks())
        {
            if (AShiftStack* Stack = Entry.Get())
            {
                Stack->ResetToStart();
            }
        }
    }
    for (const FShiftBeat& Beat : Beats)
    {
        if (AShiftSpikeMark* Mark = Cast<AShiftSpikeMark>(Beat.PhaseActor))
        {
            Mark->ResetMark();
        }
    }

    // Give every light the script may have locked back to the player. Jammed lights stay jammed.
    for (const FShiftBeat& Beat : Beats)
    {
        if (Beat.Light)
        {
            Beat.Light->SetLocked(false);
        }
    }

    // A ball used since the checkpoint hangs again, or the room could not be solved any more.
    // After a wasted ball every ball comes back, whenever it was used.
    if (bRewindAllBalls)
    {
        for (TActorIterator<AShiftMirrorBall> It(GetWorld()); It; ++It)
        {
            It->ResetBall();
        }
    }
    else
    {
        for (const TWeakObjectPtr<AShiftMirrorBall>& Used : BallsSinceCheckpoint)
        {
            if (AShiftMirrorBall* Ball = Used.Get())
            {
                Ball->ResetBall();
            }
        }
    }
    BallsSinceCheckpoint.Reset();

    if (Fixer)
    {
        Fixer->SetActorHiddenInGame(false);
        Fixer->SetActorEnableCollision(true);
        Fixer->StopStrut();
        if (CheckpointMarker)
        {
            Fixer->PlaceAt(CheckpointMarker->GetActorLocation(), CheckpointMarker->GetActorRotation().Yaw);
        }
        else
        {
            Fixer->PlaceAt(FirstPosition, FirstYaw);
        }
    }

    if (const UWorld* World = GetWorld())
    {
        if (const APlayerController* Player = World->GetFirstPlayerController())
        {
            if (Player->PlayerCameraManager)
            {
                Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, RewindDoneAt - RewindPlaceAt, FLinearColor::Black, false, false);
            }
        }
    }
}

void AShiftLevelDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // On the first tick, so it lands after whatever the level Blueprint set when the level began.
    if (!bMusicStateSet)
    {
        bMusicStateSet = true;
        if (MusicState)
        {
            UAkGameplayStatics::SetState(MusicState);
        }
    }

    // A stack of crates that has fallen where no mark takes it is lost: the room rewinds, as after a fall of his.
    if (!bRewinding && !bWon)
    {
        if (const UShiftPuzzleSubsystem* Stacks = UShiftPuzzleSubsystem::Get(this))
        {
            bool bLost = false;
            for (const TWeakObjectPtr<AShiftStack>& Entry : Stacks->GetStacks())
            {
                bLost = bLost || (Entry.IsValid() && Entry->IsLost());
            }
            LostStackTime = bLost ? LostStackTime + DeltaSeconds : 0.f;
            if (LostStackTime > 1.2f)
            {
                LostStackTime = 0.f;
                UE_LOG(LogShiftScript, Log, TEXT("a stack of crates is lost: the room rewinds"));
                BeginRewind(false);
            }
        }
    }

    if (bRewinding)
    {
        RewindTimer += DeltaSeconds;
        if (!bRewindPlaced && RewindTimer >= RewindPlaceAt)
        {
            bRewindPlaced = true;
            Rewind();
        }
        if (RewindTimer >= RewindDoneAt)
        {
            bRewinding = false;
            if (!bRewindAllBalls && !bFallLineSaid && !FallText.IsEmpty() && BatteryPercent > 0.f)
            {
                bFallLineSaid = true;       // once is funny
                FallLineLeft = BeginLine(FText::GetEmpty(), FallText, FallVoice, 0.f);
            }
            else
            {
                EnterBeat(CheckpointBeat);
            }
        }
        return;
    }

    if (FallLineLeft > 0.f)
    {
        FallLineLeft -= DeltaSeconds;
        if (FallLineLeft <= 0.f)
        {
            FallLineLeft = 0.f;
            EndLine();
            EnterBeat(CheckpointBeat);
        }
        return;
    }

    if (bWon)
    {
        // He is through the door and it shuts behind him: the picture goes black, then the next room opens.
        // In the last room there is no next one: the picture goes black more slowly and stays black.
        const bool bHasNext = !NextLevel.IsNone();
        if (bHasNext || bFadeOutAtEnd)
        {
            WonTimer += DeltaSeconds;
            if (!bFadingToNext && WonTimer >= NextLevelDelay)
            {
                bFadingToNext = true;
                const float FadeSeconds = bHasNext ? FadeOutSeconds : EndFadeSeconds;
                const UWorld* World = GetWorld();
                APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
                if (Player && Player->PlayerCameraManager && FadeSeconds > 0.f)
                {
                    Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, false, true);
                }
                if (!bHasNext)
                {
                    UE_LOG(LogShiftScript, Log, TEXT("no next level: the picture goes black over %.1f s and stays black"), FadeSeconds);
                }
            }
            if (bHasNext && bFadingToNext && !bNextOpened && WonTimer >= NextLevelDelay + FadeOutSeconds + 0.15f)
            {
                bNextOpened = true;
                UE_LOG(LogShiftScript, Log, TEXT("opening %s"), *NextLevel.ToString());
                UGameplayStatics::OpenLevel(this, NextLevel);
            }
        }
        return;
    }

    if (!bStarted)
    {
        StartTimer -= DeltaSeconds;
        if (StartTimer <= 0.f)
        {
            bStarted = true;
            EnterBeat(0);
        }
        return;
    }

    if (!Beats.IsValidIndex(BeatIndex))
    {
        return;
    }

    BeatTime += DeltaSeconds;
    const FShiftBeat& Beat = Beats[BeatIndex];
    switch (Beat.Type)
    {
    case EShiftBeatType::Finish:
        if (AreAllMarksCovered())
        {
            EnterBeat(BeatIndex);
        }
        break;
    case EShiftBeatType::Say:
        if (BeatTime >= BeatDuration)
        {
            EndLine();
            NextBeat();
        }
        break;
    case EShiftBeatType::PushStack:
    {
        AShiftStack* Stack = Cast<AShiftStack>(Beat.PhaseActor);
        if (!Stack || !Beat.Marker || FVector::Dist2D(Stack->GetActorLocation(), Beat.Marker->GetActorLocation()) <= 7.0 || Stack->IsParked())
        {
            if (Fixer)
            {
                Fixer->StopWalking();
            }
            NextBeat();
        }
        else if (!Stack->IsSolid())
        {
            if (Fixer)
            {
                Fixer->StopWalking();
            }
            TickStuckHelp(Beat, DeltaSeconds);
        }
        else
        {
            TickStuckHelp(Beat, DeltaSeconds);
            if (Fixer && !Fixer->IsWalking())
            {
                const FVector Goal = Beat.Marker->GetActorLocation();
                Fixer->WalkTo(Goal + (Goal - Stack->GetActorLocation()).GetSafeNormal2D() * 160.0, false);
            }
        }
        break;
    }
    case EShiftBeatType::PushToMark:
    {
        const AShiftSpikeMark* Mark = Cast<AShiftSpikeMark>(Beat.PhaseActor);
        if (Mark && Mark->IsCovered())
        {
            if (Fixer)
            {
                Fixer->StopWalking();
            }
            NextBeat();
        }
        else
        {
            // A blocked crate is a puzzle to solve, not a reason for a timed automatic rewind.
            TickStuckHelp(Beat, DeltaSeconds);
            if (Fixer && !Fixer->IsWalking() && Beat.Marker)
            {
                Fixer->WalkTo(Beat.Marker->GetActorLocation(), Beat.bRun);
            }
        }
        break;
    }
    case EShiftBeatType::Vanish:
    {
        const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
        const FVector Point = Beat.Marker ? Beat.Marker->GetActorLocation() + FVector(0.0, 0.0, 104.0)
            : (Fixer ? Fixer->GetActorLocation() : FVector::ZeroVector);
        if (BeatDuration == 0.f)
        {
            if (!Puzzle || Puzzle->MixAt(Point).NumBeams != 0)
            {
                TickStuckHelp(Beat, DeltaSeconds);
                break;
            }

            if (Fixer)
            {
                Fixer->StopWalking();
                if (VanishEffect)
                {
                    ActiveVanishEffect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
                        this, VanishEffect, Fixer->GetActorLocation());
                    if (ActiveVanishEffect.IsValid())
                    {
                        BeatDuration = BeatTime + VanishEffectLeadSeconds;
                        break;
                    }
                }
            }
        }

        if (BeatTime >= BeatDuration)
        {
            if (Fixer)
            {
                Fixer->SetActorHiddenInGame(true);
                Fixer->SetActorEnableCollision(false);
            }
            NextBeat();
        }
        break;
    }
    case EShiftBeatType::WalkTo:
        if (!Fixer || !Fixer->IsWalking())
        {
            NextBeat();
        }
        else if (Fixer->IsBlocked() && !Fixer->IsStrutting())
        {
            HandleWalkBlocked(DeltaSeconds);
        }
        else
        {
            BlockedTime = 0.f;
        }
        break;
    case EShiftBeatType::WaitUntilSolid:
    case EShiftBeatType::WaitUntilGhost:
    {
        // Met only once it has held for a moment: a bridge that flickers solid while the player steps through
        // the colors is not an invitation.
        const bool bMet = IsWaitMet(Beat);
        WaitMetTime = bMet ? WaitMetTime + DeltaSeconds : 0.f;
        // He does not set off across a span in a bad moment: late in a swinging beam's pass, or while a mirror ball
        // is winding up and about to take the span away.
        const bool bGoodMoment = Beat.Type != EShiftBeatType::WaitUntilSolid || (IsGoodMomentUnderSweep(Beat) && !IsBallSpinningUp());
        if (bMet && bGoodMoment && (WaitMetTime >= WaitHoldSeconds || !Beat.PhaseActor))
        {
            if (ResumeBeat > BeatIndex && Beats.IsValidIndex(ResumeBeat))
            {
                const int32 WalkBeat = ResumeBeat;      // he had already set off once: straight back to that walk
                ResumeBeat = INDEX_NONE;
                EnterBeat(WalkBeat);
            }
            else
            {
                ResumeBeat = INDEX_NONE;
                NextBeat();
            }
        }
        else if (!bMet)
        {
            TickStuckHelp(Beat, DeltaSeconds);

            // The one ball that could end this wait has been wasted: he shrugs, and the room is set up again.
            if (Beat.bRewindWhenBallsSpent && AreAllBallsSpent())
            {
                if (SpentBallTime <= 0.f && Fixer)
                {
                    Fixer->PlayGesture(EShiftGesture::Shrug);
                }
                SpentBallTime += DeltaSeconds;
                if (SpentBallTime >= SpentBallSeconds)
                {
                    BeginRewind(true);
                }
            }
            else
            {
                SpentBallTime = 0.f;
            }
        }
        break;
    }
    case EShiftBeatType::Wait:
    case EShiftBeatType::PlayClip:
    case EShiftBeatType::PointAt:
        if (BeatTime >= BeatDuration)
        {
            NextBeat();
        }
        else if (BeatTime >= SkipGestureAfter)
        {
            // He is still pointing out a puzzle the player has already solved: he drops it and gets on with it.
            const int32 Ahead = FindMetWaitAhead();
            if (Ahead != INDEX_NONE)
            {
                UE_LOG(LogShiftScript, Log, TEXT("beat %d cut short: what beat %d waits for is already there."), BeatIndex, Ahead);
                EnterBeat(Ahead);
            }
        }
        break;
    default:
        break;
    }
}
