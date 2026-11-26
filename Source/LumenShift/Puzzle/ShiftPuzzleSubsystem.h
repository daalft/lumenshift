#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShiftHue.h"
#include "ShiftPuzzleSubsystem.generated.h"

class AActor;

class AShiftStack;
class AShiftStageLight;
class AShiftLevelDirector;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;

/** Knows every stage light in the level and answers "what light falls on this point?". */
UCLASS()
class UShiftPuzzleSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UShiftPuzzleSubsystem* Get(const UObject* WorldContextObject);

    void RegisterLight(AShiftStageLight* Light);
    void UnregisterLight(AShiftStageLight* Light);

    /** The stacks of crates in the level (chapter two). */
    void RegisterStack(AShiftStack* Stack);
    void UnregisterStack(AShiftStack* Stack);
    const TArray<TWeakObjectPtr<AShiftStack>>& GetStacks() const { return Stacks; }

    /** The level's lights, ordered by their Light Number. */
    UFUNCTION(BlueprintCallable, Category = "Shift")
    TArray<AShiftStageLight*> GetLightsSorted() const;

    /** Mix of all beams whose cone contains the point and that reach it: a beam stopped by a shade on its way does not
        count. Ignore is the thing that asks, which does not stand in its own light. */
    UFUNCTION(BlueprintCallable, Category = "Shift")
    FShiftMix MixAt(const FVector& WorldPoint, const AActor* Ignore = nullptr) const;

    /** Does a shade stand between the two points? Shades are the actors with the tag ShiftShade: a color-phase object
        only while it is solid, anything else always. What counts of each is the box round its colliding parts. */
    UFUNCTION(BlueprintCallable, Category = "Shift")
    bool IsShaded(const FVector& From, const FVector& To, const AActor* Ignore = nullptr) const;

    /** While anything holds this, no color-phase object is solid. The mirror ball takes it for its dance.
        Given a ghost material, the first hold also puts it on every mesh of every actor tagged ShiftBallGhost (the
        dressing along the walls, the cage walls) in Tint and at Glow, until the last hold is let go. */
    void PushNothingSolid(UMaterialInterface* ThingGhost = nullptr, const FLinearColor& Tint = FLinearColor::White, float Glow = 0.f);
    void PopNothingSolid();

    /** The ghost material's Glow on those things, for as long as they wear it. */
    void SetThingGlow(float Glow);

    UFUNCTION(BlueprintPure, Category = "Shift")
    bool IsNothingSolid() const { return NothingSolidHolds > 0; }

    void SetDirector(AShiftLevelDirector* InDirector);

    UFUNCTION(BlueprintPure, Category = "Shift")
    AShiftLevelDirector* GetDirector() const;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<AShiftStageLight>> Lights;

    TArray<TWeakObjectPtr<AShiftStack>> Stacks;

    void GatherShades() const;
    mutable TArray<TWeakObjectPtr<AActor>> Shades;
    mutable bool bShadesGathered = false;

    UPROPERTY(Transient)
    TObjectPtr<AShiftLevelDirector> Director;

    int32 NothingSolidHolds = 0;

    void GhostThings(UMaterialInterface* Material, const FLinearColor& Tint, float Glow);
    void RestoreThings();

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ThingLook;

    /** One entry per material slot that wears the ghost: the mesh, the slot (in ThingSlots) and what it had before. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMeshComponent>> ThingMeshes;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> ThingMaterials;

    TArray<int32> ThingSlots;
};
