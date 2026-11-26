#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftHue.h"
#include "ShiftStageLight.generated.h"

class USceneComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class USphereComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UAkAudioEvent;
class UAkRtpc;
class AShiftStageLight;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FShiftLightHueEvent, AShiftStageLight*, Light, EShiftHue, Hue);

/**
 * A stage light on a rail. The holder never moves; the head hangs on one pivot at
 * the yoke pin and tilts about its local Y axis. Its hue glides between stops.
 * The actor's origin is the top of the yoke, where it clamps to the rail.
 */
UCLASS(Blueprintable)
class AShiftStageLight : public AActor
{
    GENERATED_BODY()

public:
    AShiftStageLight();

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<UStaticMeshComponent> Holder;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<USceneComponent> HeadPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<UStaticMeshComponent> Head;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<USpotLightComponent> Spot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<UStaticMeshComponent> Beam;

    /** Lets the player click the fixture to select it, whatever collision the meshes have. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<USphereComponent> ClickSphere;

    /** A small white lamp beside the fixture, lit only while this light is the selected one: it picks the fixture out of the dark. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    TObjectPtr<UPointLightComponent> SelectGlow;

    // ---------------------------------------------------------------- assets
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    TObjectPtr<UStaticMesh> HolderMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    TObjectPtr<UStaticMesh> HeadMesh;

    /** Unit cone: apex at the origin, axis +X, 100 units long, 100 units radius at the far end. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    TObjectPtr<UStaticMesh> BeamMesh;

    /** Needs a vector parameter "Color" and a scalar parameter "Intensity". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    TObjectPtr<UMaterialInterface> BeamMaterial;

    /** Put on the head's lens slot. Needs a vector parameter "Color". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    TObjectPtr<UMaterialInterface> LensMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    FName LensSlotName = TEXT("LensMat");

    /** Where the yoke pin sits relative to the top of the yoke, in the mesh's own centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    FVector HeadPivotOffset = FVector(0.29, 0.0, -20.79);

    /**
     * Where the lamp sits, relative to the pivot: the spot is here and the beam cone starts here. On the axis of the lens
     * (its middle is at 20.2, 0, -2.4), 8 cm behind the glass. It was (12, 0, 5) until 2026-11-13; the setup script sets it
     * on BP_ShiftStageLight and hangs every fixture so that its beam is where it was.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Assets")
    FVector LensOffset = FVector(12.0, 0.0, -2.4);

    // ---------------------------------------------------------------- setup per placed light
    /** The number on its console button. Nonpositive numbers are unpatched stage fixtures. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    int32 LightNumber = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    EShiftHue StartHue = EShiftHue::Green;

    /** Tilt of the head about its local Y axis. 0 = level, -90 = straight down. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "-120.0", ClampMax = "30.0"))
    float HeadPitch = -90.f;

    /** Half the opening angle of the beam, in degrees. Also what "inside the beam" means. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "2.0", ClampMax = "60.0"))
    float ConeHalfAngle = 16.f;

    /** How far the beam reaches, in world centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "50.0"))
    float BeamLength = 700.f;

    /** The lamp throws shadows. In a level where solid things stop light this shows what is in whose shade. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    bool bThrowShadows = false;

    /** A jammed light keeps the color it starts with. The picker cannot change it and the script cannot free it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light")
    bool bJammed = false;

    /** The head swings this many degrees either side of Head Pitch, by itself. 0 = it stays still. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "0.0", ClampMax = "60.0"))
    float SwingDegrees = 0.f;

    /** Seconds for one swing there and back. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "1.0"))
    float SwingPeriod = 6.f;

    /** Where in its swing the light starts, 0..1, so two lights can swing out of step. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float SwingStart = 0.f;

    /** Degrees of hue per second while gliding. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "10.0"))
    float GlideSpeed = 240.f;

    /** Spot light intensity in candelas. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "0.0"))
    float Intensity = 2500.f;

    /** Brightness of the visible beam cone. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light", meta = (ClampMin = "0.0"))
    float BeamBrightness = 0.6f;

    // ---------------------------------------------------------------- how the selected light stands out
    /** The selected light's beam cone is this many times as strong. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Selected", meta = (ClampMin = "1.0"))
    float SelectedBeamBoost = 2.5f;

    /** Glow of the lens (the lens material's Strength), normally and while selected. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Selected", meta = (ClampMin = "0.0"))
    float LensStrength = 8.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Selected", meta = (ClampMin = "0.0"))
    float SelectedLensStrength = 40.f;

    /** Candelas of the small white lamp that lights the selected fixture. 0 = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Selected", meta = (ClampMin = "0.0"))
    float SelectGlowCandelas = 20.f;

    /** Where that lamp sits, from the top of the holder: toward the booth and a little below. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Selected")
    FVector SelectGlowOffset = FVector(0.0, -24.0, -12.0);

    // ---------------------------------------------------------------- sound hooks (optional)
    /** Posted on this actor when a glide starts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Audio")
    TObjectPtr<UAkAudioEvent> ShiftEvent;

    /** Set to the target wheel index (0..11) just before ShiftEvent is posted. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Light|Audio")
    TObjectPtr<UAkRtpc> HueIndexRtpc;

    // ---------------------------------------------------------------- events
    UPROPERTY(BlueprintAssignable, Category = "Shift|Light")
    FShiftLightHueEvent OnGlideStarted;

    UPROPERTY(BlueprintAssignable, Category = "Shift|Light")
    FShiftLightHueEvent OnSettled;

    // ---------------------------------------------------------------- use
    /** Starts gliding to a stop. Ignored while the light is locked, and for white. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Light")
    void SetTargetHue(EShiftHue NewHue);

    /** Jumps to a stop without gliding. Works on a locked light too. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Light")
    void SnapToHue(EShiftHue NewHue);

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    EShiftHue GetTargetHue() const { return TargetHue; }

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    float GetCurrentHueDegrees() const { return CurrentHue; }

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    FLinearColor GetCurrentColor() const;

    /** True when the hue has arrived on its stop. */
    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    bool IsSettled() const { return !bGliding; }

    /** Where the beam starts: the lens. */
    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    FVector GetBeamOrigin() const;

    /** Is the point inside this light's beam? */
    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    bool Covers(const FVector& WorldPoint) const;

    /** A locked light ignores the picker until it is unlocked. A jammed light counts as locked for good. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Light")
    void SetLocked(bool bInLocked);

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    bool IsLocked() const { return bLocked || bJammed; }

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    bool IsJammed() const { return bJammed; }

    /** The selected light's beam is drawn brighter. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Light")
    void SetHighlighted(bool bInHighlighted);

    UFUNCTION(BlueprintPure, Category = "Shift|Light")
    bool IsHighlighted() const { return bHighlighted; }

    /** Eases the head to a new tilt. Seconds = 0 jumps there. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Light")
    void TiltTo(float NewPitch, float Seconds = 1.f);

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ApplyAssets();
    void ApplyGeometry();
    void ApplyColor();
    void ApplyTilt();
    void UpdateBeamShadow();

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> ClippedBeam;
    TArray<FBox> PreviousBlockers;
    FTransform PreviousBeamTransform;

    float CurrentHue = 120.f;
    EShiftHue TargetHue = EShiftHue::Green;
    bool bGliding = false;
    bool bLocked = false;
    bool bHighlighted = false;

    float TiltFrom = -90.f;
    float TiltTarget = -90.f;
    float TiltElapsed = 0.f;
    float TiltDuration = 0.f;

    float SwingTime = 0.f;
};
