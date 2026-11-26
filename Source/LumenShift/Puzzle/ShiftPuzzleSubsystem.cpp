#include "ShiftPuzzleSubsystem.h"

#include "Components/MeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ShiftLevelDirector.h"
#include "ShiftPhaseComponent.h"
#include "ShiftStack.h"
#include "ShiftLift.h"
#include "ShiftStageLight.h"

namespace
{
    /** Actors with this tag turn to ghosts while a mirror ball has the room. The setup script puts it on the dressing. */
    const FName BallGhostTag(TEXT("ShiftBallGhost"));
}

UShiftPuzzleSubsystem* UShiftPuzzleSubsystem::Get(const UObject* WorldContextObject)
{
    if (!GEngine || !WorldContextObject)
    {
        return nullptr;
    }
    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    return World ? World->GetSubsystem<UShiftPuzzleSubsystem>() : nullptr;
}

void UShiftPuzzleSubsystem::RegisterLight(AShiftStageLight* Light)
{
    if (Light)
    {
        Lights.AddUnique(Light);
    }
}

void UShiftPuzzleSubsystem::UnregisterLight(AShiftStageLight* Light)
{
    Lights.Remove(Light);
}

TArray<AShiftStageLight*> UShiftPuzzleSubsystem::GetLightsSorted() const
{
    TArray<AShiftStageLight*> Out;
    for (AShiftStageLight* Light : Lights)
    {
        if (IsValid(Light))
        {
            Out.Add(Light);
        }
    }
    Out.Sort([](const AShiftStageLight& A, const AShiftStageLight& B)
    {
        return A.LightNumber < B.LightNumber;
    });
    return Out;
}

void UShiftPuzzleSubsystem::RegisterStack(AShiftStack* Stack)
{
    if (Stack)
    {
        Stacks.AddUnique(Stack);
    }
}

void UShiftPuzzleSubsystem::UnregisterStack(AShiftStack* Stack)
{
    Stacks.Remove(Stack);
}

void UShiftPuzzleSubsystem::GatherShades() const
{
    UWorld* World = GetWorld();
    if (bShadesGathered || !World || !World->HasBegunPlay())
    {
        return;
    }
    bShadesGathered = true;
    static const FName ShadeTag(TEXT("ShiftShade"));
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(ShadeTag))
        {
            Shades.Add(*It);
        }
    }
    if (Shades.Num() > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("Shift: %d things in this level stop light."), Shades.Num());
    }
}

bool UShiftPuzzleSubsystem::IsShaded(const FVector& From, const FVector& To, const AActor* Ignore) const
{
    GatherShades();
    if (Shades.Num() == 0)
    {
        return false;
    }
    const FVector Way = To - From;
    for (const TWeakObjectPtr<AActor>& Entry : Shades)
    {
        const AActor* Shade = Entry.Get();
        if (!Shade || Shade == Ignore)
        {
            continue;
        }
        if (const AShiftStack* Stack = Cast<AShiftStack>(Shade))
        {
            if (Ignore && Stack->GetRestingOn() == Ignore)
            {
                continue;       // a stack does not shade the thing it stands on
            }
        }
        if (const UShiftPhaseComponent* Phase = Shade->FindComponentByClass<UShiftPhaseComponent>())
        {
            if (!Phase->IsSolid())
            {
                continue;       // a ghost lets the light through
            }
        }
        FBox Box = Shade->GetComponentsBoundingBox(false);
        if (const AShiftStack* Stack = Cast<AShiftStack>(Shade))
        {
            Box = Stack->Box->Bounds.GetBox();
        }
        else if (const AShiftLift* Lift = Cast<AShiftLift>(Shade))
        {
            Box = Lift->Deck->Bounds.GetBox(); // the moving platform casts the shadow, not its tall guide mast
        }
        if (Box.IsValid && FMath::LineBoxIntersection(Box, From, To, Way))
        {
            return true;
        }
    }
    return false;
}

FShiftMix UShiftPuzzleSubsystem::MixAt(const FVector& WorldPoint, const AActor* Ignore) const
{
    TArray<float> Hues;
    bool bAllSettled = true;
    for (const AShiftStageLight* Light : Lights)
    {
        if (IsValid(Light) && Light->Covers(WorldPoint) && !IsShaded(Light->GetBeamOrigin(), WorldPoint, Ignore))
        {
            Hues.Add(Light->GetCurrentHueDegrees());
            bAllSettled = bAllSettled && Light->IsSettled();
        }
    }
    return UShiftHueLibrary::Mix(Hues, bAllSettled);
}

void UShiftPuzzleSubsystem::PushNothingSolid(UMaterialInterface* ThingGhost, const FLinearColor& Tint, float Glow)
{
    if (++NothingSolidHolds == 1 && ThingGhost)
    {
        GhostThings(ThingGhost, Tint, Glow);
    }
}

void UShiftPuzzleSubsystem::PopNothingSolid()
{
    NothingSolidHolds = FMath::Max(NothingSolidHolds - 1, 0);
    if (NothingSolidHolds == 0)
    {
        RestoreThings();
    }
}

void UShiftPuzzleSubsystem::SetThingGlow(float Glow)
{
    if (ThingLook && ThingMeshes.Num() > 0)
    {
        ThingLook->SetScalarParameterValue(TEXT("Glow"), Glow);
    }
}

void UShiftPuzzleSubsystem::GhostThings(UMaterialInterface* Material, const FLinearColor& Tint, float Glow)
{
    RestoreThings();

    UWorld* World = GetWorld();
    if (!World || !Material)
    {
        return;
    }
    if (!ThingLook || ThingLook->Parent != Material)
    {
        ThingLook = UMaterialInstanceDynamic::Create(Material, this);
    }
    if (!ThingLook)
    {
        return;
    }
    ThingLook->SetVectorParameterValue(TEXT("PhaseColor"), Tint);
    ThingLook->SetScalarParameterValue(TEXT("Glow"), Glow);

    int32 NumActors = 0;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        AActor* Thing = *It;
        if (!Thing || !Thing->ActorHasTag(BallGhostTag))
        {
            continue;
        }
        ++NumActors;
        TInlineComponentArray<UMeshComponent*> Meshes(Thing);
        for (UMeshComponent* Mesh : Meshes)
        {
            for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
            {
                ThingMeshes.Add(Mesh);
                ThingSlots.Add(Slot);
                ThingMaterials.Add(Mesh->GetMaterial(Slot));
                Mesh->SetMaterial(Slot, ThingLook);
            }
        }
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: %d things in the room are ghosts while the ball spins (%d material slots)."), NumActors, ThingMeshes.Num());
}

void UShiftPuzzleSubsystem::RestoreThings()
{
    for (int32 Index = 0; Index < ThingMeshes.Num(); ++Index)
    {
        if (UMeshComponent* Mesh = ThingMeshes[Index].Get())
        {
            Mesh->SetMaterial(ThingSlots[Index], ThingMaterials[Index].Get());
        }
    }
    ThingMeshes.Reset();
    ThingSlots.Reset();
    ThingMaterials.Reset();
}

void UShiftPuzzleSubsystem::SetDirector(AShiftLevelDirector* InDirector)
{
    Director = InDirector;
}

AShiftLevelDirector* UShiftPuzzleSubsystem::GetDirector() const
{
    return Director;
}
