#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftHue.h"
#include "ShiftLift.generated.h"

class UAkAudioEvent;
class UBoxComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * A lift: a platform that goes up while the light on it is its color, and comes down when it is not.
 *
 * It is always solid, so he can stand on it and ride it, and so it stops light: what is under a raised lift is dark
 * (the actor has the tag ShiftShade). The light is read on the platform itself, which moves: higher up fewer beams
 * reach it, as with anything on the upper level. A lift that sets off and sinks back has left a beam it needed.
 *
 * In a level script, a Wait Until Solid beat with this actor as its Phase Actor waits until the lift is at the top,
 * a Wait Until Ghost beat until it is at the bottom.
 */
UCLASS(Blueprintable)
class AShiftLift : public AActor
{
    GENERATED_BODY()

public:
    AShiftLift();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<USceneComponent> Root;

    /** What moves. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMeshComponent> Platform;

    /** What he stands on and what stops the light: a box fitted round the platform's mesh. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UBoxComponent> Deck;

    /** The guide rails. They stay where they are. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMeshComponent> Mast;

    /** Fixed color sign beside the guide rail, visible even with a load on the deck. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMeshComponent> ColorBadge;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMeshComponent> BadgeBracket;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UTextRenderComponent> ColorLabel;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMesh> PlatformMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UStaticMesh> MastMesh;

    /** For the platform's glowing strip (the slot named Glow Slot Name). Parameters: Color, Strength. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    TObjectPtr<UMaterialInterface> GlowMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    FName GlowSlotName = TEXT("LiftGlowMat");

    /** The color that sends it up. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    EShiftHue Hue = EShiftHue::Blue;

    /** How far it rises, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift", meta = (ClampMin = "0.0"))
    float Rise = 228.f;

    /** cm per second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift", meta = (ClampMin = "1.0"))
    float Speed = 70.f;

    /** The light has to have been right, or wrong, for this long before the lift changes its mind. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift", meta = (ClampMin = "0.0"))
    float SettleSeconds = 0.3f;

    /** Where on the platform the light is read, from the platform's origin. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    FVector SenseOffset = FVector(0.0, 0.0, 6.0);

    /** Strength of the strip's glow: resting, and while its light is right. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    float GlowRest = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift")
    float GlowLit = 12.f;

    /** Played when it sets off (either way) and when it arrives. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift|Audio")
    TObjectPtr<UAkAudioEvent> MoveEvent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Lift|Audio")
    TObjectPtr<UAkAudioEvent> ArriveEvent;

    UFUNCTION(BlueprintPure, Category = "Shift|Lift")
    bool IsUp() const { return Height >= Rise - 0.5f; }

    UFUNCTION(BlueprintPure, Category = "Shift|Lift")
    bool IsDown() const { return Height <= 0.5f; }

    /** Is the light on it its color right now? */
    UFUNCTION(BlueprintPure, Category = "Shift|Lift")
    bool IsLit() const { return bLit; }

    UFUNCTION(BlueprintPure, Category = "Shift|Lift")
    FVector GetSensePoint() const;

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void ApplyAssets();
    void ApplyGlow();

    float Height = 0.f;         // cm above its resting place
    bool bLit = false;
    bool bGoingUp = false;
    bool bMoving = false;
    float Disagree = 0.f;       // seconds the light has said something else than the lift is doing
    float Glow = 0.f;
};
