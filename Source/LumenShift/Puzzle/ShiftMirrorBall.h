#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftMirrorBall.generated.h"

class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class UAkAudioEvent;
class UAkStateValue;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class AShiftMirrorBall;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShiftBallEvent, AShiftMirrorBall*, Ball);

/**
 * The mirror ball. White light on it (two opposite colors mixed) wakes it. While it
 * spins, nothing in the level is solid and the Fixer dances forward. Then it drops
 * and breaks, and every object goes back to what its light says. One use.
 * The actor's origin is the ceiling plate; the ball hangs below it.
 */
UCLASS(Blueprintable)
class AShiftMirrorBall : public AActor
{
    GENERATED_BODY()

public:
    AShiftMirrorBall();

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<UStaticMeshComponent> Hanger;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<UStaticMeshComponent> Ball;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<UStaticMeshComponent> Broken;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<UPointLightComponent> Sparkle;

    /** Turns slowly while the ball is awake and carries the dots of light it throws round the room. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<USceneComponent> DotPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TArray<TObjectPtr<USpotLightComponent>> Dots;

    /** A small white lamp just outside the hanging ball, on the booth's side: it puts moving glints on the facets, so the ball can be found in the dark. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    TObjectPtr<UPointLightComponent> Glint;

    // ---------------------------------------------------------------- assets
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Assets")
    TObjectPtr<UStaticMesh> HangerMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Assets")
    TObjectPtr<UStaticMesh> BallMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Assets")
    TObjectPtr<UStaticMesh> BrokenMesh;

    /** Shown on the ball until it wakes: the same ghost look as the phase objects, in white. Empty = the ball's own look. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Assets")
    TObjectPtr<UMaterialInterface> GhostMaterial;

    // ---------------------------------------------------------------- the room while it spins
    /** While the ball has the room, everything tagged ShiftBallGhost wears the ghost material as well: the dressing along
        the walls and the cage walls. The phase objects and the Fixer turn by themselves (Ball Glow, his Ghost Material). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts")
    bool bGhostThings = true;

    /** What those things wear. Needs "Glow" (scalar). Empty = the ball's own Ghost Material. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts")
    TObjectPtr<UMaterialInterface> ThingGhostMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts")
    FLinearColor ThingTint = FLinearColor(0.55f, 0.75f, 1.f, 1.f);

    /** The ghost material's Glow on those things once they have settled: -0.2 is a faint outline. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts")
    float ThingGlow = -0.2f;

    /** They flare to this Glow at the moment the ball lets go. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts")
    float ThingFlare = 0.8f;

    /** Seconds from the flare to the outline. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Ghosts", meta = (ClampMin = "0.05"))
    float ThingSettleSeconds = 0.8f;

    // ---------------------------------------------------------------- setup
    /** How far below the ceiling plate the ball's centre hangs, in the actor's own centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    float HangLength = 87.f;

    /** Seconds the ball spins. Nothing is solid for this long, plus the short drop. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball", meta = (ClampMin = "1.0"))
    float Duration = 8.f;

    /** White has to rest on the ball for this long before it wakes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball", meta = (ClampMin = "0.0"))
    float WakeDelay = 0.3f;

    /** Brightness of the ball's own white glow while it spins, in candelas. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball", meta = (ClampMin = "0.0"))
    float SparkleCandelas = 400.f;

    // ---------------------------------------------------------------- in step with the music
    /** The disco track takes about this long to come in after its music state is set. The state is set the moment the
     *  ball is lit white; the ball spins up for this long, and only then does everything let go and he start to dance. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Music", meta = (ClampMin = "0.0"))
    float MusicLeadSeconds = 2.f;

    /** The disco track announces its end for about this long before it whooshes back. The music state is set back this
     *  long before the ball drops, so the whoosh and the drop come together. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Music", meta = (ClampMin = "0.0"))
    float MusicTailSeconds = 3.5f;

    /** On: the ball does not start, and does not let go, while the Fixer stands on a bridge, plank or catwalk.
     *  A ball lit white while he is crossing waits for him to step off. Off: it goes at once and he falls. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball")
    bool bWaitsForHimToBeClear = true;

    // ---------------------------------------------------------------- the dots of light while it spins
    static constexpr int32 NumDots = 20;

    /** Candelas of each dot. 0 = no dots. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Dots", meta = (ClampMin = "0.0"))
    float DotCandelas = 800.f;

    /** Half the angle of each dot's little beam, in degrees: 2.4 is a dot about 35 cm across at 4 m. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Dots", meta = (ClampMin = "0.5", ClampMax = "20.0"))
    float DotConeDegrees = 2.4f;

    /** Degrees a second the dots travel round the room. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Dots")
    float DotSpeed = 40.f;

    /** The dots take these colors in turn. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Dots")
    TArray<FLinearColor> DotTints;

    // ---------------------------------------------------------------- where it lands
    /** Room the broken ball needs on each side. A ball that would land on the lip of a pit goes over the edge instead,
     *  and one that lands in a pit lands clear of its wall. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Landing", meta = (ClampMin = "0.0"))
    float SettleRadius = 45.f;

    /** A landing below this world height counts as far away: down in a pit. It gets the far crash. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Landing")
    float FarBelowZ = -50.f;

    // ---------------------------------------------------------------- how it looks while it hangs
    /** On: the real ball hangs there, with the ghost material laid over it as a white outline. Off: only the outline, see-through. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Hanging")
    bool bSolidWhileHanging = true;

    /** Candelas of the glint lamp while the ball hangs. It breathes a little. 0 = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Hanging", meta = (ClampMin = "0.0"))
    float GlintCandelas = 6.f;

    /** Where the glint lamp is, from the middle of the ball: toward the booth and above. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Hanging")
    FVector GlintOffset = FVector(0.0, -70.0, 45.0);

    /** How bright the white outline is with no light on the ball, with some light, and with white light (the ghost material's Glow). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Hanging")
    FVector OutlineGlow = FVector(0.7, 0.9, 1.3);

    // ---------------------------------------------------------------- sound hooks (optional)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Audio")
    TObjectPtr<UAkAudioEvent> WakeEvent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Audio")
    TObjectPtr<UAkAudioEvent> BreakEvent;

    /** Posted instead of Break Event when the ball lands down in a pit. Empty = Break Event there too. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Audio")
    TObjectPtr<UAkAudioEvent> FarBreakEvent;

    /** Music state set when the ball wakes (the disco track). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Audio")
    TObjectPtr<UAkStateValue> DanceMusicState;

    /** Music state set when the ball breaks, if the level director names no music state of its own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Ball|Audio")
    TObjectPtr<UAkStateValue> AfterMusicState;

    // ---------------------------------------------------------------- events
    UPROPERTY(BlueprintAssignable, Category = "Shift|Ball")
    FShiftBallEvent OnWoke;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Ball")
    FShiftBallEvent OnBroke;

    // ---------------------------------------------------------------- use
    /** True from the moment everything lets go until the ball hits the floor. Not yet true while it spins up. */
    UFUNCTION(BlueprintPure, Category = "Shift|Ball")
    bool IsAwake() const { return BallState == EBallState::Awake || BallState == EBallState::Falling; }

    /** True while it spins up: lit white, the music on its way in, nothing changed yet. */
    UFUNCTION(BlueprintPure, Category = "Shift|Ball")
    bool IsSpinningUp() const { return BallState == EBallState::SpinningUp; }

    UFUNCTION(BlueprintPure, Category = "Shift|Ball")
    bool IsBroken() const { return BallState == EBallState::Broken; }

    /** Hangs it up again, whole. It will not wake until the white light has left it once. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Ball")
    void ResetBall();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    enum class EBallState : uint8
    {
        Hanging,
        SpinningUp,
        Awake,
        Falling,
        Broken
    };

    void SpinUp();
    void Wake();
    void StartFall();
    void ApplyDots();
    void ShowDots(bool bShow);
    bool FloorUnder(double X, const FVector& From, double& OutZ) const;
    bool IsHeInTheWay() const;
    void Shatter();
    void ReleaseOverride();
    void ShowAsGhost(bool bGhost);
    UAkStateValue* MusicAfterDance() const;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> SavedMaterials;

    /** The ghost material as the hanging ball's outline, when the ball itself stays visible. */
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Outline;

    float Glow = 0.7f;

    EBallState BallState = EBallState::Hanging;
    float WhiteTime = 0.f;
    float TimeLeft = 0.f;
    float Age = 0.f;
    float FallSpeed = 0.f;
    double FloorZ = 0.0;
    bool bHoldsOverride = false;
    bool bWaitForDark = false;
    float LeadLeft = 0.f;           // seconds of spin-up still to go
    bool bMusicSetBack = false;     // the music state has already been set back for this dance
    double LandX = 0.0;             // where it comes down, if not straight below
    double SlideSpeed = 0.0;        // sideways speed while it falls, to get there
    float DotYaw = 0.f;
};
