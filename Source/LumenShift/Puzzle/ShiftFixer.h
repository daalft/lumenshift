#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShiftFixer.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UShiftFixerAnimInstance;
class AShiftFixer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShiftFixerEvent, AShiftFixer*, Fixer);

/** His gestures by name, so a level script can ask for one without holding the clip asset. */
UENUM(BlueprintType)
enum class EShiftGesture : uint8
{
    None,
    PointAhead,
    PointUp,
    Shrug,
    Impatient,
    CatchBreath,
    WalkieDead,
    DoorRattle,
    FistPump,
    ThrowBreaker,
    LookUp,         // looks up at the booth and away again
    Bow,            // a stage bow
    LookAtHands     // raises his hands and looks at them
};

/**
 * The Fixer. Never controlled by the player: the level director tells him where to
 * walk and when to talk. He obeys the floor: he will not step off an edge by
 * himself, and he falls when the floor under him turns into a ghost.
 */
UCLASS(Blueprintable)
class AShiftFixer : public ACharacter
{
    GENERATED_BODY()

public:
    AShiftFixer();

    // ---------------------------------------------------------------- clips
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> IdleClip;

    /** Played now and then while he stands around. Each must start and end in the idle pose. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TArray<TObjectPtr<UAnimSequence>> IdleVariations;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> WalkClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> RunClip;

    /** The first pointing clip. Used when Point Ahead or Point Up is missing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> PointClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> WalkieRaiseClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> WalkieTalkClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> WalkieLowerClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> DanceClip;

    // The gestures he uses once the radio is failing. All start and end in the idle pose unless noted.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> PointAheadClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> PointUpClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> ShrugClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> ImpatientClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> CatchBreathClip;

    /** He keys the radio, gets nothing, shakes it and puts it away. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> WalkieDeadClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> DoorRattleClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> FistPumpClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> ThrowBreakerClip;

    /** Loops while he drops. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> FallClip;

    /** Loops while the mirror ball has him: a dance that travels. Animated for Strut Speed. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> StrutClip;

    /** Loops while he pushes a stack of crates. Animated for Push Speed. Empty = he pushes with his walk. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> PushClip;

    /** Loops while he leans on a stack that will not move. Empty = he stands. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips")
    TObjectPtr<UAnimSequence> PushHoldClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> LookUpClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> BowClip;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Clips|Gestures")
    TObjectPtr<UAnimSequence> LookAtHandsClip;

    /** Another body than the Fixer's: the scene shifter, the Understudy. Its clips have to be set too, every one of them,
        because a clip only plays on the skeleton it was made for. Empty = the Fixer. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    TObjectPtr<USkeletalMesh> BodyMesh;

    // ---------------------------------------------------------------- tuning
    /** Ground speed the Walk clip was animated for, cm/s at play rate 1 (0.5 m per 0.64 s stance). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float WalkSpeed = 78.f;

    /** Ground speed the Run clip was animated for, cm/s at play rate 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float RunSpeed = 167.f;

    /** How fast he goes while he pushes a stack of crates, in cm per second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float PushSpeed = 62.f;

    /** Ground speed the Strut clip was animated for, cm/s. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float StrutSpeed = 53.f;

    /** Speeds up walking and running together, clip and ground speed alike, so the feet still do not slide. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer", meta = (ClampMin = "0.25", ClampMax = "3.0"))
    float LocomotionRate = 1.25f;

    /** Seconds one clip takes to fade into the next. 0 = hard cuts, with the plain single-clip player. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float ClipBlendTime = 0.2f;

    /** Turn this if the mesh faces the wrong way: the model looks along +Y, the character walks along +X. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float MeshYawOffset = -90.f;

    /** How close to a walk target counts as there, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float ArriveDistance = 20.f;

    /** He has fallen once he is this far below where he was placed, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float FallDepth = 80.f;

    /** Degrees per second when he turns on the spot to point at something. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    float TurnSpeed = 240.f;

    /** Seconds between idle variations, picked at random in this range. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer")
    FVector2D IdleVariationEvery = FVector2D(7.0, 14.0);

    // ---------------------------------------------------------------- ghost
    /** Put on him while a mirror ball has the room, when nothing is solid and he dances through it. One copy per part of
        him, each given the color of the material it replaces ("OwnColor", read from that material's BaseColorFactor), so
        he stays himself: see-through, with a lit rim. Parameters: OwnColor, RimColor (vectors), Opacity, Glow (scalars).
        Needs Used with Skeletal Mesh. Empty = he keeps his own look. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost")
    TObjectPtr<UMaterialInterface> GhostMaterial;

    /** The color of the rim of light round him as a ghost. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost")
    FLinearColor GhostTint = FLinearColor(0.35f, 0.80f, 1.f, 1.f);

    /** How much of what is behind him he hides as a ghost: 1 = solid, 0 = only the rim. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float GhostOpacity = 0.72f;

    /** How bright the rim is once he has settled: the material's Glow. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost")
    float GhostGlow = 0.5f;

    /** The Glow the rim flares to at the moment he turns, before it settles to Ghost Glow. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost")
    float GhostFlare = 3.f;

    /** Seconds the flare takes to settle. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Fixer|Ghost", meta = (ClampMin = "0.05"))
    float GhostSettleSeconds = 0.6f;

    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    bool IsGhost() const { return bGhost; }

    // ---------------------------------------------------------------- events
    UPROPERTY(BlueprintAssignable, Category = "Shift|Fixer")
    FShiftFixerEvent OnArrived;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Fixer")
    FShiftFixerEvent OnFell;

    // ---------------------------------------------------------------- orders
    /** Walk in a straight line to a point. He stops by himself at an edge and goes on when a floor appears. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void WalkTo(const FVector& WorldPoint, bool bRun = false);

    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StopWalking();

    /** True while he still has somewhere to go. */
    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    bool IsWalking() const { return bHasTarget; }

    /** The way he is walking, or last walked. */
    FVector GetHeading() const { return LastHeading; }

    /** He has fallen and the room has not put him back yet. */
    bool HasFallen() const { return bFell; }

    /** Called by a stack of crates every frame he pushes it: while he pushes he goes at Push Speed. */
    void NotePushing();

    /** Called by a stack every frame he leans on it and it does not move. */
    void NoteBraced();

    /** True while what he stands on is a color object: a bridge, a plank, a catwalk. */
    bool IsOnPhaseObject() const;

    /** Where he is walking to. False while he is not walking anywhere. */
    bool GetWalkTarget(FVector& OutTarget) const { OutTarget = WalkTarget; return bHasTarget; }

    /** True while he wants to walk but something (an edge, a wall) holds him. */
    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    bool IsBlocked() const { return StuckTime > 0.4f; }

    /** Plays a clip once, then returns to idle or walking. Returns how long it runs, 0 if it could not start. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    float PlayOneShot(UAnimSequence* Clip);

    /** The clip behind a gesture. Null for None, and for a gesture whose clip has not been imported. */
    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    UAnimSequence* GetGestureClip(EShiftGesture Gesture) const;

    /** Plays a gesture once. Returns how long it runs, 0 if there is no clip for it. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    float PlayGesture(EShiftGesture Gesture);

    /** Turns toward a point and points at it: up for things overhead, ahead for the rest. Returns the seconds it takes. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    float PointAt(const FVector& WorldPoint);

    /** Raises the walkie and keeps talking until StopTalking. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StartTalking();

    /** He turns on the spot until he faces this way (degrees, world yaw). Walking on turns him back by itself. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void Face(float WorldYaw);

    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StopTalking();

    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    bool IsTalking() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StartDancing();

    /**
     * The mirror ball's dance. He dances toward his walk target, or straight ahead when he
     * has none, and edges no longer stop him. Ends with StopStrut.
     */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StartStrut();

    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void StopStrut();

    UFUNCTION(BlueprintPure, Category = "Shift|Fixer")
    bool IsStrutting() const { return State == EFixerState::Strut; }

    /** Puts him on the floor at a point (the point is at his feet) and clears a fall. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Fixer")
    void PlaceAt(const FVector& FeetPoint, float Yaw);

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    enum class EFixerState : uint8
    {
        Locomotion,
        OneShot,
        TalkRaise,
        TalkLoop,
        TalkLower,
        Dance,
        Strut
    };

    void PlayClip(UAnimSequence* Clip, bool bLoop, float Rate);
    void EnterLocomotion();
    void SetGhost(bool bNewGhost);

    /** One per material slot, made the first time he turns. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> GhostLooks;

    /** His own materials, kept while the ghost material is on him. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> OwnMaterials;

    bool bGhost = false;
    bool bOwnShadow = true;
    float GhostGlowNow = 0.f;
    float ClipLength(const UAnimSequence* Clip, float Rate) const;
    float GroundSpeed() const;

    EFixerState State = EFixerState::Locomotion;
    float StateTimeLeft = 0.f;
    bool bStopTalkRequested = false;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> CurrentClip;

    /** Set while Clip Blend Time is above zero and the fading player could be put on the mesh. */
    UPROPERTY(Transient)
    TObjectPtr<UShiftFixerAnimInstance> Fader;

    FVector WalkTarget = FVector::ZeroVector;
    float PreviousWalkDistance = BIG_NUMBER;
    bool bHasTarget = false;
    bool bRunning = false;
    float StuckTime = 0.f;
    float PushingUntil = -1.f;      // world time; he counts as pushing until then
    float BracedUntil = -1.f;       // world time; he leans on a stack that does not move until then
    bool bSlowedForPush = false;

    bool bStrutOnSpot = false;

    /** The way he was last walking. The mirror ball's dance carries him on along it when he has no target. */
    FVector LastHeading = FVector::ZeroVector;

    bool bFacing = false;
    float FaceYaw = 0.f;

    float HomeZ = 0.f;
    bool bFell = false;
    float AirTime = 0.f;
    bool bFallPose = false;
    float NextVariationIn = 8.f;
};
