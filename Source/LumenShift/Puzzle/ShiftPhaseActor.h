#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftPhaseActor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UShiftPhaseComponent;

/**
 * A ready-made color-phase object: one mesh, a box to walk on, and the phase
 * component. Pick a mesh and a color and it works. The box is fitted to the mesh,
 * so the mesh needs no collision of its own.
 */
UCLASS(Blueprintable)
class AShiftPhaseActor : public AActor
{
    GENERATED_BODY()

public:
    AShiftPhaseActor();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UBoxComponent> Collision;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    TObjectPtr<UShiftPhaseComponent> Phase;

    /** Fit the collision box to the mesh's bounds whenever the actor is built. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Phase")
    bool bFitCollisionToMesh = true;

    virtual void OnConstruction(const FTransform& Transform) override;

protected:
    virtual void BeginPlay() override;

private:
    void FitCollision();
};
