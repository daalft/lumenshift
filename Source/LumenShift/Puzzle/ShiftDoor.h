#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftDoor.generated.h"

class AShiftFixer;
class UAkAudioEvent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * One of a room's two doors: a frame and a leaf that swings on its hinge.
 * It works by itself from where the Fixer is.
 *   The way in  (Exit off): open while he is still outside or has only just come in, shut once he is well inside.
 *   The way out (Exit on):  opens as he walks up to it on his way out, shuts when he is through.
 * "Inside" is toward X = 0: the rooms are centred there and the doors are in the two end walls.
 * Nothing here has collision; the wall around the doorway keeps him on his path.
 */
UCLASS(Blueprintable)
class AShiftDoor : public AActor
{
    GENERATED_BODY()

public:
    AShiftDoor();

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    TObjectPtr<UStaticMeshComponent> Frame;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    TObjectPtr<UStaticMeshComponent> Leaf;

    // ---------------------------------------------------------------- assets
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door|Assets")
    TObjectPtr<UStaticMesh> FrameMesh;

    /** Its origin is the hinge line on the floor; the leaf runs from there along +X. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door|Assets")
    TObjectPtr<UStaticMesh> LeafMesh;

    /** Where the hinge is in the frame's space. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door|Assets")
    FVector HingeOffset = FVector(50.0, 0.0, 0.0);

    // ---------------------------------------------------------------- how it moves
    /** The hinge's yaw while shut (the leaf runs back across the opening) and while open. Change Open Yaw if it swings the wrong way. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    float ClosedYaw = 180.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    float OpenYaw = 95.f;

    /** Seconds to swing open or shut. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door", meta = (ClampMin = "0.05"))
    float Seconds = 0.8f;

    // ---------------------------------------------------------------- when it moves
    /** Off: the door he comes in by. On: the door he leaves by. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door")
    bool bExit = false;

    /** The way in shuts once he is this far inside the room. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door", meta = (ClampMin = "0.0"))
    float ShutOnceInside = 150.f;

    /** The way out opens when he is walking out and this close to it. The leaf swings into the room and crosses his
        path up to 90 cm from the doorway during the first 0.6 s, so at a run (about 210 cm/s) this has to be well over 240. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door", meta = (ClampMin = "0.0"))
    float OpenWithin = 340.f;

    /** The way out shuts once he is this far past it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door", meta = (ClampMin = "0.0"))
    float ShutOnceThrough = 70.f;

    // ---------------------------------------------------------------- sound hooks (optional)
    /** Posted on the door as it starts to open. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door|Audio")
    TObjectPtr<UAkAudioEvent> OpenSound;

    /** Posted on the door as it comes to rest shut. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Door|Audio")
    TObjectPtr<UAkAudioEvent> ShutSound;

    // ---------------------------------------------------------------- use
    UFUNCTION(BlueprintPure, Category = "Shift|Door")
    bool IsShut() const { return Swing <= 0.f; }

    UFUNCTION(BlueprintPure, Category = "Shift|Door")
    bool IsOpen() const { return Swing >= 1.f; }

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void ApplyAssets();
    void ApplySwing();
    bool WantsOpen();

    float Swing = 0.f;          // 0 shut, 1 open
    bool bOpening = false;
    bool bEntranceCleared = false;
};
