#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftHue.h"
#include "ShiftApparition.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Something that is only there in the wrong light: a shape that shows as a faint silhouette while the light on it
 * is near one color, and is gone in any other. It is never solid, he never notices it, and no puzzle needs it.
 * Give it a color that is not one of the room's answers, so the player only meets it on the way past.
 *
 * It fades in and out (Fade Seconds) instead of switching, so a beam sweeping over it, or a color gliding
 * through its hue, shows it for a moment and takes it away again.
 */
UCLASS(Blueprintable)
class AShiftApparition : public AActor
{
    GENERATED_BODY()

public:
    AShiftApparition();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Apparition")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition|Assets")
    TObjectPtr<UStaticMesh> ShapeMesh;

    /** The phase objects' ghost material (parameters PhaseColor, Glow). It is drawn with Tint as its color. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition|Assets")
    TObjectPtr<UMaterialInterface> GhostMaterial;

    /** The light it shows in. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition")
    EShiftHue Hue = EShiftHue::Magenta;

    /** How far from that hue the light may be, in degrees, and still show it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition", meta = (ClampMin = "1.0", ClampMax = "90.0"))
    float Tolerance = 22.f;

    /** Seconds to come fully in, or go fully out. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition", meta = (ClampMin = "0.05"))
    float FadeSeconds = 1.4f;

    /** Black is a silhouette: a darker shape standing in the light. A color makes it glow like an outline. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition")
    FLinearColor Tint = FLinearColor(0.f, 0.f, 0.f, 1.f);

    /** How much of it there is at its fullest: the ghost material's Glow. 0.2 is faint, 1 is plain to see. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Apparition", meta = (ClampMin = "-0.6", ClampMax = "2.0"))
    float Strength = 0.35f;

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void Apply();

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Look;

    float Shown = 0.f;      // 0 gone, 1 as much there as it gets
};
