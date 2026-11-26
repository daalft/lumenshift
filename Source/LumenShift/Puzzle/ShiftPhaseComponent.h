#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShiftHue.h"
#include "ShiftPhaseComponent.generated.h"

class UMaterialInterface;
class UMeshComponent;
class UPrimitiveComponent;
class UAkAudioEvent;
class UShiftPhaseComponent;

/** When a ghost is shown at all. */
UENUM(BlueprintType)
enum class EShiftHintMode : uint8
{
    /** Use what the level director says. */
    LevelDefault,
    /** The ghost is always faintly visible. */
    Always,
    /** The ghost shows only while a beam covers it. */
    InBeamOnly,
    /** Nothing shows until the object is solid. */
    Never
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShiftPhaseEvent, UShiftPhaseComponent*, Phase);

/**
 * Makes its actor a color-phase object: solid only while the beams covering it add
 * up to its color and have stopped moving. Otherwise a ghost without collision.
 */
UCLASS(ClassGroup = (Shift), meta = (BlueprintSpawnableComponent, DisplayName = "Shift Phase"))
class UShiftPhaseComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UShiftPhaseComponent();

    /** Disabled on ordinary crates; enabled on gel crates and normal phase scenery. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    bool bEnabled = true;

    /** The color that makes this object real. White and the in-between hues need two beams. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    EShiftHue Hue = EShiftHue::Red;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    EShiftHintMode HintMode = EShiftHintMode::LevelDefault;

    /** Seconds the glow takes to rise or fall around a change. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase", meta = (ClampMin = "0.01"))
    float FadeTime = 0.25f;

    /** Worn instead of Ghost Material while a mirror ball has the room, so that everything in it turns into the same kind
        of ghost. Needs "Glow" (scalar). Empty = Ghost Material stays on, at Ball Glow. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UMaterialInterface> BallGhostMaterial;

    /** The Glow while a mirror ball has the room, however well the light on the object matches. Without this a door under
        its own color glowed at full strength and he seemed to dance through a solid door. For Ghost Material: an unlit
        ghost is at 0.25, -0.2 is a faint outline, -0.6 is nothing. For the wisps of Ball Ghost Material: 1 is normal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    float BallGlow = -0.2f;

    /** The Glow it jumps to at the moment the ball lets go, before it settles to Ball Glow. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    float BallFlare = 0.8f;

    /** Shown while a ghost. Needs "PhaseColor" (vector) and "Glow" (scalar). If empty, the ghost is simply hidden. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UMaterialInterface> GhostMaterial;

    /** Shown while solid. Optional "PhaseColor" (vector) and "Flash" (scalar). If empty, the mesh's own materials are used. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UMaterialInterface> SolidMaterial;

    /** The point that has to be inside a beam, relative to the actor. Zero = centre of the actor's bounds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    FVector SenseOffset = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase|Audio")
    TObjectPtr<UAkAudioEvent> SolidEvent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase|Audio")
    TObjectPtr<UAkAudioEvent> GhostEvent;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Phase")
    FShiftPhaseEvent OnBecameSolid;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Phase")
    FShiftPhaseEvent OnBecameGhost;

    UFUNCTION(BlueprintPure, Category = "Shift|Phase")
    bool IsSolid() const { return !bEnabled || bSolid; }

    /** Seconds since it last changed between solid and ghost. */
    float GetStateSeconds() const { return StateSeconds; }

    /** 0..1: how close the light on it is to its color right now. */
    UFUNCTION(BlueprintPure, Category = "Shift|Phase")
    float GetMatch() const { return Match; }

    UFUNCTION(BlueprintPure, Category = "Shift|Phase")
    FVector GetSensePoint() const;

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
    virtual void BeginPlay() override;

private:
    void SetSolid(bool bNewSolid, bool bAnnounce);
    void ApplyMaterials();
    bool IsFixerInside() const;
    void ApplyLook();
    EShiftHintMode ResolveHintMode() const;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UPrimitiveComponent>> Primitives;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMeshComponent>> Meshes;

    /** The materials every mesh had before we touched it, all meshes in a row. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> SavedMaterials;

    /** Where each mesh's materials start in SavedMaterials, and how many slots it has. */
    TArray<int32> SavedStart;
    TArray<int32> SavedCount;

    TArray<TEnumAsByte<ECollisionEnabled::Type>> OriginalCollision;
    TArray<bool> OriginalShadow;

    bool bSolid = false;
    bool bBallLook = false;         // a mirror ball has the room
    float StateSeconds = 0.f;
    bool bCovered = false;
    float Match = 0.f;
    float Glow = 0.f;
    float Flash = 0.f;
};
