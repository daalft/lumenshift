#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftStack.generated.h"

class AShiftFixer;
class UAkAudioEvent;
class UBoxComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UShiftPhaseComponent;

/**
 * A stack of crates on a dolly: what the scene shifter of chapter two pushes about.
 *
 * - It stops light (the actor has the tag ShiftShade): behind it, away from a lamp, lies a shadow, and in that shadow
 *   the lamp does not count. It does not shade the thing it stands on.
 * - Whoever walks into it pushes it ahead of him. It rolls only onto floor: at an edge with nothing beyond, or against
 *   a solid door, it stops, and he stops behind it.
 * - It stands on whatever is solid under it, rides a lift, and falls when a bridge under it lets go.
 * - It parks only when pushed onto a ShiftSpikeMark. The mark never pulls it sideways.
 * - Fallen and not on a mark, it is Lost; the level director then rewinds the room, which puts it back.
 */
UCLASS(Blueprintable)
class AShiftStack : public AActor
{
    GENERATED_BODY()

public:
    AShiftStack();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    TObjectPtr<UStaticMeshComponent> Mesh;

    /** What is in his way and what stops the light: a box fitted round the mesh. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    TObjectPtr<UBoxComponent> Box;

    /** Optional gel crates. A ghost stack neither collides, moves nor shades another object. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    TObjectPtr<UShiftPhaseComponent> GelPhase;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    bool bGel = false;

    /** Scenery stacks already placed in earlier rooms, including the final ring. They still use the fitted box. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    bool bStartParked = false;

    UFUNCTION(BlueprintPure, Category = "Shift|Stack")
    bool IsSolid() const;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    TObjectPtr<UStaticMesh> StackMesh;

    /** He pushes it once his front is this near its face, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    float PushReach = 16.f;

    /** While he pushes it stays this far ahead of him. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    float HoldGap = 4.f;

    /** It never rolls faster than this, in cm per second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    float MaxPushSpeed = 260.f;

    /** There has to be floor this far beyond its leading edge, or it does not roll on. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    float EdgeProbe = 6.f;

    /** Come to rest this far below where it started, and not on a mark, it is lost. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack")
    float LostBelow = 60.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Stack|Audio")
    TObjectPtr<UAkAudioEvent> LandEvent;

    UFUNCTION(BlueprintPure, Category = "Shift|Stack")
    bool IsParked() const { return bParked; }

    UFUNCTION(BlueprintPure, Category = "Shift|Stack")
    bool IsFalling() const { return FallSpeed > 0.f; }

    /** It has dropped (a bridge let go under it) and come to rest. */
    UFUNCTION(BlueprintPure, Category = "Shift|Stack")
    bool HasFallen() const { return bFell && FallSpeed <= 0.f; }

    UFUNCTION(BlueprintPure, Category = "Shift|Stack")
    bool IsLost() const;

    /** What it stands on. It does not shade that. */
    const AActor* GetRestingOn() const { return RestingOn.Get(); }

    /** Stops horizontal movement at its actual position, without snapping or interpolation. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Stack")
    void ParkInPlace();

    /** Back to where it stood when the level began. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Stack")
    void ResetToStart();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ApplyAssets();
    bool TryMove(const FVector& Delta);
    bool HasFloorAt(const FVector& Point) const;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AShiftFixer>> Pushers;

    TWeakObjectPtr<AActor> RestingOn;
    FVector StartLocation = FVector::ZeroVector;
    float FallSpeed = 0.f;
    bool bParked = false;
    bool bFell = false;
};
