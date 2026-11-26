#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftSpikeMark.generated.h"

class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class AShiftStack;

/**
 * A spike mark: the cross of tape on a stage floor that shows where a piece of scenery goes. Here: where a stack of
 * crates has to end up. The stack must actually be pushed onto it (or land on it). The tape never moves a stack.
 *
 * In a level script, a Wait Until Solid beat with this actor as its Phase Actor waits until a stack stands on it.
 */
UCLASS(Blueprintable)
class AShiftSpikeMark : public AActor
{
    GENERATED_BODY()

public:
    AShiftSpikeMark();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    TObjectPtr<UStaticMesh> MarkMesh;

    /** Parameters Color and Strength. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    TObjectPtr<UMaterialInterface> GlowMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    FLinearColor Color = FLinearColor(1.f, 0.82f, 0.15f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    float GlowWaiting = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    float GlowCovered = 0.6f;

    /** Optional assignment, for rooms with more than one stack. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    TObjectPtr<AShiftStack> RequiredStack;

    /** Centimetres of placement tolerance, on either horizontal axis. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    float CatchAlong = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Mark")
    float CatchAcross = 10.f;

    UFUNCTION(BlueprintPure, Category = "Shift|Mark")
    bool IsCovered() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Mark")
    void ResetMark();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void ApplyAssets();
    bool bCovered = false;
    TWeakObjectPtr<AShiftStack> CoveredStack;
};
