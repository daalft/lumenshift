#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftGrandMaster.generated.h"

class ALight;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UAkAudioEvent;
class UAkStateValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShiftMasterEvent);

/**
 * The Grand Master: the theatre's old master dimmer board, the thing the Fixer came to
 * repair. An Event beat named Throw Event Name starts it; the master lever then goes up
 * in step with his Throw Breaker clip and the work lights come on.
 * The actor's origin is on the floor, in the middle of the board's front face.
 */
UCLASS(Blueprintable)
class AShiftGrandMaster : public AActor
{
    GENERATED_BODY()

public:
    AShiftGrandMaster();

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    TObjectPtr<UStaticMeshComponent> Board;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    TObjectPtr<USceneComponent> LeverPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    TObjectPtr<UStaticMeshComponent> Lever;

    // ---------------------------------------------------------------- assets
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master|Assets")
    TObjectPtr<UStaticMesh> BoardMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master|Assets")
    TObjectPtr<UStaticMesh> LeverMesh;

    /** Where the lever's pivot sits on the board, in the board's own centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master|Assets")
    FVector LeverPivotOffset = FVector(0.0, -10.0, 152.0);

    // ---------------------------------------------------------------- setup
    /** The lever's roll while the board is off (handle down) and on (handle up), in degrees. Swap them if it moves the wrong way. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    float OffRoll = -42.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    float OnRoll = 42.f;

    /** The Event beat with this name throws the lever. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    FName ThrowEventName = TEXT("ThrowMaster");

    /** Seconds from the event until the lever starts to move. Throw Breaker heaves from frame 40 to 50 at 30 a second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master", meta = (ClampMin = "0.0"))
    float LeverDelay = 1.33f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master", meta = (ClampMin = "0.05"))
    float LeverSeconds = 0.33f;

    /** Lights that are dark until the lever is up, then rise to the brightness they were placed with. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master")
    TArray<TObjectPtr<ALight>> WorkLights;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master", meta = (ClampMin = "0.05"))
    float WorkLightSeconds = 1.5f;

    // ---------------------------------------------------------------- sound hooks (optional)
    /** Posted on this actor as the lever arrives at the top. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master|Audio")
    TObjectPtr<UAkAudioEvent> ThrowSound;

    /** Music state set as the lever arrives at the top. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Master|Audio")
    TObjectPtr<UAkStateValue> MusicStateAfter;

    // ---------------------------------------------------------------- events and use
    UPROPERTY(BlueprintAssignable, Category = "Shift|Master")
    FShiftMasterEvent OnThrown;

    /** Starts the throw: after Lever Delay the lever goes up, then the lights. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Master")
    void Throw();

    UFUNCTION(BlueprintPure, Category = "Shift|Master")
    bool IsOn() const { return bOn; }

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void HandleBeatEvent(FName EventName);

    void ApplyAssets();

    bool bListening = false;
    bool bThrowing = false;
    bool bOn = false;
    float ThrowTime = 0.f;
    float LightRise = 0.f;
    TArray<float> LightTargets;
};
