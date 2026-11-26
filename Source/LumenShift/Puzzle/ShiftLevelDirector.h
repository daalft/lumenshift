#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftFixer.h"
#include "ShiftHue.h"
#include "ShiftPhaseComponent.h"
#include "ShiftLevelDirector.generated.h"

class AShiftMirrorBall;
class AShiftStageLight;
class UAnimSequence;
class UAkAudioEvent;
class UAkStateValue;
class UNiagaraComponent;
class UNiagaraSystem;
class UShiftConsoleWidget;

UENUM(BlueprintType)
enum class EShiftBeatType : uint8
{
    /** The Fixer raises the walkie and says a line. Uses Speaker, Text, Voice, Seconds. Skipped when the battery is dead. */
    Say,
    /** The Fixer walks to Marker. He waits by himself at any edge on the way. Uses Marker, bRun. */
    WalkTo,
    /** Waits until Phase Actor is solid. Meanwhile the "if stuck" fields apply. */
    WaitUntilSolid,
    /** Waits Seconds. */
    Wait,
    /** The Fixer plays Clip once, or Gesture when Clip is empty. Look Up faces Marker directly. Other gestures with a Marker turn square to it: along its
        local Y axis, the way nearer to how he stands. Doors and shutters are modelled with their width along X, so
        that is face on to them, whatever angle they stand at. */
    PlayClip,
    /** Sets Light to Lock Hue and holds it there, whatever the player does. */
    LockLight,
    /** Gives Light back to the player. */
    UnlockLight,
    /** A fall rewinds to this beat. The Fixer is put back at Marker. */
    Checkpoint,
    /** The level is won. */
    Finish,
    /** Waits until Phase Actor is a ghost. Meanwhile the "if stuck" fields apply. */
    WaitUntilGhost,
    /** The Fixer turns to Marker and points at it. */
    PointAt,
    /** Holds Light on whatever color it has now. */
    HoldLight,
    /** Fires On Beat Event with Event Name and goes straight on. */
    Event,
    /** Sets the walkie's battery to Seconds percent from here on (a fresh battery at the end of the chapter). */
    Battery,
    /** Keeps pushing toward Marker until the spike mark in Phase Actor is physically covered. */
    PushToMark,
    /** At the chapter-two ending, waits for darkness at Marker, then removes the shifter. */
    Vanish,
    /** Physically pushes the stack in Phase Actor to Marker, without parking it at an intermediate turn. */
    PushStack
};

/** One step of a level's script. Which fields matter depends on the type. */
USTRUCT(BlueprintType)
struct FShiftBeat
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat")
    EShiftBeatType Type = EShiftBeatType::Wait;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Say")
    FText Speaker;

    /** Words the radio loses go in square brackets: "This one wants [blue]." They show as static. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Say", meta = (MultiLine = "true"))
    FText Text;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Say")
    TObjectPtr<UAkAudioEvent> Voice = nullptr;

    /** Say: how long the line stays (0 = the voice clip's length, or a guess from the text). Wait: how long. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat")
    float Seconds = 0.f;

    /** Walk To and Checkpoint: where. Point At: what he points at. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Walk")
    TObjectPtr<AActor> Marker = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Walk")
    bool bRun = false;

    /** Any actor with a Shift Phase component. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Wait Until")
    TObjectPtr<AActor> PhaseActor = nullptr;

    // ---- if the player is stuck in a Wait Until beat
    /** He makes a gesture every this many seconds. 0 = never. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    float PointEvery = 20.f;

    /** What he points at, one per turn. Empty = the Phase Actor. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    TArray<TObjectPtr<AActor>> PointTargets;

    /** A gesture that takes a turn after the last point target. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    EShiftGesture StuckGesture = EShiftGesture::None;

    /** Said once, after his first gesture, while the battery lasts. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck", meta = (MultiLine = "true"))
    FText StuckText;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    TObjectPtr<UAkAudioEvent> StuckVoice = nullptr;

    /** One line of plain text on the console. It is not him talking, so it also shows when the radio is dead. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck", meta = (MultiLine = "true"))
    FText HintText;

    /** Seconds until the hint text shows and the Pulse Lights' buttons start to pulse. 0 = never. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    float HintAfter = 45.f;

    /** Their console buttons pulse once the hint is up. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    TArray<TObjectPtr<AShiftStageLight>> PulseLights;

    /**
     * For a wait only a mirror ball can end. If every ball in the level is broken and this beat is still
     * waiting, he shrugs and the level rewinds to the last checkpoint with the balls whole again.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|If Stuck")
    bool bRewindWhenBallsSpent = false;

    // ---- lights
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Light")
    TObjectPtr<AShiftStageLight> Light = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Light")
    EShiftHue LockHue = EShiftHue::Red;

    // ---- clips and events
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Clip")
    TObjectPtr<UAnimSequence> Clip = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Clip")
    EShiftGesture Gesture = EShiftGesture::None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Beat|Event")
    FName EventName;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShiftLevelEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShiftBeatEvent, FName, EventName);

/**
 * One per level. Holds the level's palette and its script (the beats), runs the
 * Fixer through it, shows his lines on the console, and handles winning and falling.
 * It also keeps the save (ShiftProgress): the room as the one the player is in when it starts, and as solved at its
 * Finish beat, with Next Level as where the title screen's CONTINUE goes on.
 */
UCLASS(Blueprintable)
class AShiftLevelDirector : public AActor
{
    GENERATED_BODY()

public:
    AShiftLevelDirector();

    /** The stops the hue picker offers in this level, in any order. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    TArray<EShiftHue> Palette;

    /** What ghosts do unless an object says otherwise. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    EShiftHintMode DefaultHintMode = EShiftHintMode::Always;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    TObjectPtr<AShiftFixer> Fixer;

    /** Used for lines whose own Speaker is empty. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    FText DefaultSpeaker;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    TArray<FShiftBeat> Beats;

    /** Seconds before the first beat. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level")
    float StartDelay = 1.f;

    // ---------------------------------------------------------------- the radio
    /** What the walkie's battery gauge shows in this level. At 0 the radio is dead and nothing is said. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Radio", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float BatteryPercent = 100.f;

    /** Drawn in place of the words the radio loses. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Radio")
    FString LostWordGlyph;

    /** Said the first time he is back at a checkpoint after a fall. Empty = nothing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Radio", meta = (MultiLine = "true"))
    FText FallText;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Radio")
    TObjectPtr<UAkAudioEvent> FallVoice;

    /** The music state this room sets as it starts. Empty = the music is left as it is. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Music")
    TObjectPtr<UAkStateValue> MusicState;

    // ---------------------------------------------------------------- winning
    /** What he does when the level is won. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win")
    EShiftGesture WinGesture = EShiftGesture::None;

    /** He dances when the level is won. Off: the dance belongs to the mirror ball. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win")
    bool bDanceOnWin = false;

    /** Above 0: this level is the end of that chapter. At the Finish beat it is written to the save (ShiftProgress), and the
        chapter menu then shows the chapter as completed. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win", meta = (ClampMin = "0"))
    int32 CompletesChapter = 0;

    /** Chapter two: every tape cross must still hold a solid stack at the Finish beat. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win")
    bool bRequireAllMarks = false;

    /** Level to open after winning. None = stay. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win")
    FName NextLevel;

    /** Seconds between the Finish beat and the start of the fade to black. The door behind him starts to shut at about
        the Finish beat and takes 0.8 s, so with a short delay it is seen swinging shut as the picture goes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win", meta = (ClampMin = "0.0"))
    float NextLevelDelay = 0.35f;

    /** Seconds the picture takes to go black before Next Level opens. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win", meta = (ClampMin = "0.0"))
    float FadeOutSeconds = 0.6f;

    /** With no Next Level the picture still goes black after the Finish beat, and stays black: the end of the chapter. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win")
    bool bFadeOutAtEnd = true;

    /** Seconds that last fade takes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level|Win", meta = (ClampMin = "0.0"))
    float EndFadeSeconds = 2.f;

    /** Seconds the picture takes to come up from black when the level starts. 0 = no fade in. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Level", meta = (ClampMin = "0.0"))
    float FadeInSeconds = 1.f;

    // ---------------------------------------------------------------- events
    UPROPERTY(BlueprintAssignable, Category = "Shift|Level")
    FShiftLevelEvent OnLevelWon;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Level")
    FShiftLevelEvent OnFixerFell;

    /** Fired by Event beats. */
    UPROPERTY(BlueprintAssignable, Category = "Shift|Level")
    FShiftBeatEvent OnBeatEvent;

    // ---------------------------------------------------------------- use
    /** Ends the line on screen early. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Level")
    void SkipLine();

    UFUNCTION(BlueprintPure, Category = "Shift|Level")
    int32 GetCurrentBeat() const { return BeatIndex; }

    UFUNCTION(BlueprintPure, Category = "Shift|Level")
    bool IsWon() const { return bWon; }

    /** True while the stuck-player help wants this light's console button to pulse. */
    UFUNCTION(BlueprintPure, Category = "Shift|Level")
    bool IsLightPulsing(const AShiftStageLight* Light) const;

    /** A written line as the radio delivers it: bracketed words become static. */
    UFUNCTION(BlueprintPure, Category = "Shift|Level")
    FText RadioText(const FText& Written) const;

    /** Called by a mirror ball as it wakes and as it breaks. */
    void HandleBallWoke(AShiftMirrorBall* Ball);
    void HandleBallBroke(AShiftMirrorBall* Ball);

    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void HandleFixerFell(AShiftFixer* InFixer);

    void EnterBeat(int32 NewIndex);
    void NextBeat();
    float BeginLine(const FText& Speaker, const FText& Text, UAkAudioEvent* Voice, float Seconds);
    void EndLine();
    void TickStuckHelp(const FShiftBeat& Beat, float DeltaSeconds);
    void EndStuckHelp();
    FVector PointOf(const AActor* Actor) const;
    UShiftConsoleWidget* GetConsole() const;
    void BeginRewind(bool bAllBalls);
    void Rewind();
    bool AreAllBallsSpent() const;
    bool IsWaitMet(const FShiftBeat& Beat) const;
    bool AreAllMarksCovered() const;
    bool IsGoodMomentUnderSweep(const FShiftBeat& Beat) const;
    bool IsBallSpinningUp() const;
    int32 FindMetWaitAhead() const;
    void HandleWalkBlocked(float DeltaSeconds);

    int32 BeatIndex = -1;
    float BeatTime = 0.f;
    float BeatDuration = 0.f;

    UPROPERTY()
    TObjectPtr<UNiagaraSystem> VanishEffect;
    TWeakObjectPtr<UNiagaraComponent> ActiveVanishEffect;

    // a Wait Until beat is over once its object has stayed that way for a moment, not on one lucky frame
    float WaitMetTime = 0.f;
    // he was stopped on his way (the thing he had waited for went again): the Walk To beat to go on with after that wait
    int32 ResumeBeat = INDEX_NONE;
    float BlockedTime = 0.f;
    bool bFadingToNext = false;
    bool bNextOpened = false;
    float StartTimer = 0.f;
    bool bStarted = false;
    bool bWon = false;
    float WonTimer = 0.f;

    // stuck-player help, for the Wait Until beat that is running
    float NextPointTime = 0.f;
    int32 PointCount = 0;
    float StuckLineAt = -1.f;
    float StuckLineLeft = 0.f;
    bool bHintShown = false;
    TArray<TWeakObjectPtr<AShiftStageLight>> PulsingLights;

    int32 CheckpointBeat = 0;
    UPROPERTY(Transient)
    TObjectPtr<AActor> CheckpointMarker;
    FVector FirstPosition = FVector::ZeroVector;
    float FirstYaw = 0.f;
    TArray<TWeakObjectPtr<AShiftMirrorBall>> BallsSinceCheckpoint;

    bool bRewinding = false;
    float RewindTimer = 0.f;
    float LostStackTime = 0.f;      // seconds a stack of crates has been lost
    bool bRewindPlaced = false;
    bool bFallLineSaid = false;
    float FallLineLeft = 0.f;
    bool bRewindAllBalls = false;
    float SpentBallTime = 0.f;
    bool bMusicStateSet = false;
};
