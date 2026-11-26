#include "ShiftPhaseComponent.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ShiftFixer.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"

UShiftPhaseComponent::UShiftPhaseComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    // After the lights have moved their hue for this frame.
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UShiftPhaseComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!bEnabled)
    {
        return;
    }

    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    TInlineComponentArray<UPrimitiveComponent*> Found(Owner);
    for (UPrimitiveComponent* Primitive : Found)
    {
        Primitives.Add(Primitive);
        OriginalCollision.Add(Primitive->GetCollisionEnabled());
        OriginalShadow.Add(Primitive->CastShadow ? true : false);

        if (UMeshComponent* Mesh = Cast<UMeshComponent>(Primitive))
        {
            Meshes.Add(Mesh);
            SavedStart.Add(SavedMaterials.Num());
            SavedCount.Add(Mesh->GetNumMaterials());
            for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
            {
                SavedMaterials.Add(Mesh->GetMaterial(Slot));
            }
        }
    }

    // Everything starts as a ghost; the first tick decides.
    bSolid = true;
    SetSolid(false, false);
}

FVector UShiftPhaseComponent::GetSensePoint() const
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return FVector::ZeroVector;
    }
    if (!SenseOffset.IsNearlyZero())
    {
        return Owner->GetActorTransform().TransformPosition(SenseOffset);
    }
    FVector Origin;
    FVector Extent;
    Owner->GetActorBounds(false, Origin, Extent);
    return Origin;
}

EShiftHintMode UShiftPhaseComponent::ResolveHintMode() const
{
    if (HintMode != EShiftHintMode::LevelDefault)
    {
        return HintMode;
    }
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        if (const AShiftLevelDirector* Director = Puzzle->GetDirector())
        {
            if (Director->DefaultHintMode != EShiftHintMode::LevelDefault)
            {
                return Director->DefaultHintMode;
            }
        }
    }
    return EShiftHintMode::Always;
}

void UShiftPhaseComponent::SetSolid(bool bNewSolid, bool bAnnounce)
{
    if (bSolid == bNewSolid)
    {
        return;
    }
    bSolid = bNewSolid;
    StateSeconds = 0.f;

    for (int32 Index = 0; Index < Primitives.Num(); ++Index)
    {
        if (UPrimitiveComponent* Primitive = Primitives[Index])
        {
            Primitive->SetCollisionEnabled(bSolid ? OriginalCollision[Index].GetValue() : ECollisionEnabled::NoCollision);
            Primitive->SetCastShadow(bSolid ? OriginalShadow[Index] : false);
        }
    }

    ApplyMaterials();

    if (bSolid)
    {
        Flash = 1.f;
    }
    ApplyLook();

    if (bAnnounce)
    {
        UE_LOG(LogTemp, Log, TEXT("Shift: %s is now %s."), *GetOwner()->GetActorNameOrLabel(), bSolid ? TEXT("solid") : TEXT("a ghost"));
        if (bSolid)
        {
            OnBecameSolid.Broadcast(this);
            if (SolidEvent)
            {
                UAkGameplayStatics::PostEvent(SolidEvent, GetOwner(), 0, FOnAkPostEventCallback(), false);
            }
        }
        else
        {
            OnBecameGhost.Broadcast(this);
            if (GhostEvent)
            {
                UAkGameplayStatics::PostEvent(GhostEvent, GetOwner(), 0, FOnAkPostEventCallback(), false);
            }
        }
    }
}

void UShiftPhaseComponent::ApplyMaterials()
{
    UMaterialInterface* Ghost = (bBallLook && BallGhostMaterial) ? BallGhostMaterial.Get() : GhostMaterial.Get();
    for (int32 Index = 0; Index < Meshes.Num(); ++Index)
    {
        UMeshComponent* Mesh = Meshes[Index];
        if (!Mesh)
        {
            continue;
        }
        for (int32 Slot = 0; Slot < SavedCount[Index]; ++Slot)
        {
            UMaterialInterface* Material = SavedMaterials[SavedStart[Index] + Slot];
            if (bSolid && SolidMaterial)
            {
                Material = SolidMaterial;
            }
            else if (!bSolid && Ghost)
            {
                Material = Ghost;
            }
            Mesh->SetMaterial(Slot, Material);
        }
    }
}

bool UShiftPhaseComponent::IsFixerInside() const
{
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    const AShiftLevelDirector* Director = Puzzle ? Puzzle->GetDirector() : nullptr;
    const AShiftFixer* Fixer = Director ? Director->Fixer.Get() : nullptr;
    if (!Fixer)
    {
        return false;
    }

    // His capsule as a box, a little short at both ends: standing on top of a thing is not being inside it.
    const UCapsuleComponent* Capsule = Fixer->GetCapsuleComponent();
    const FVector Centre = Capsule->GetComponentLocation();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const double HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - 6.0, 1.0);
    const FBox Body(Centre - FVector(Radius, Radius, HalfHeight), Centre + FVector(Radius, Radius, HalfHeight));

    for (int32 Index = 0; Index < Primitives.Num(); ++Index)
    {
        const UPrimitiveComponent* Primitive = Primitives[Index];
        if (Primitive && OriginalCollision[Index].GetValue() != ECollisionEnabled::NoCollision && Primitive->Bounds.GetBox().Intersect(Body))
        {
            return true;
        }
    }
    return false;
}

void UShiftPhaseComponent::ApplyLook()
{
    const FLinearColor Color = UShiftHueLibrary::HueToColor(Hue);
    const FVector ColorVector(Color.R, Color.G, Color.B);

    bool bVisible = true;
    if (!bSolid)
    {
        switch (ResolveHintMode())
        {
        case EShiftHintMode::Never:
            bVisible = false;
            break;
        case EShiftHintMode::InBeamOnly:
            bVisible = bCovered;
            break;
        default:
            break;
        }
        if (!GhostMaterial)
        {
            bVisible = false;
        }
    }

    for (UMeshComponent* Mesh : Meshes)
    {
        if (!Mesh)
        {
            continue;
        }
        Mesh->SetVisibility(bVisible, false);
        Mesh->SetVectorParameterValueOnMaterials(TEXT("PhaseColor"), ColorVector);
        Mesh->SetScalarParameterValueOnMaterials(TEXT("Glow"), Glow);
        Mesh->SetScalarParameterValueOnMaterials(TEXT("Flash"), Flash);
    }
}

void UShiftPhaseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!bEnabled)
    {
        return;
    }
    StateSeconds += DeltaTime;

    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    if (!Puzzle)
    {
        return;
    }

    const FShiftMix Mix = Puzzle->MixAt(GetSensePoint(), GetOwner());
    bCovered = Mix.NumBeams > 0;
    Match = UShiftHueLibrary::MatchAmount(Mix, Hue);

    // Solid only on arrival: the mix is our color AND none of the lights is still gliding.
    // Never while a mirror ball spins, and not on top of the Fixer: it waits until he is clear.
    bool bWantSolid = bCovered && Mix.bSettled && UShiftHueLibrary::Matches(Mix, Hue) && !Puzzle->IsNothingSolid();
    if (bWantSolid && !bSolid && IsFixerInside())
    {
        bWantSolid = false;
    }
    // A mirror ball taking or leaving the room changes what a ghost wears.
    const bool bBall = Puzzle->IsNothingSolid();
    const bool bLookChanged = bBall != bBallLook;
    bBallLook = bBall;
    if (bWantSolid != bSolid)
    {
        SetSolid(bWantSolid, true);
    }
    else if (bLookChanged && !bSolid)
    {
        ApplyMaterials();
    }
    if (bLookChanged && bBall)
    {
        Glow = BallFlare;
    }

    // The ghost glows brighter as the light gets closer to its color. While a mirror ball has the room the light on it
    // does not count: every ghost is at Ball Glow.
    const float GlowTarget = bSolid ? 1.f : (bBall ? BallGlow : 0.25f + 0.75f * Match);
    Glow = FMath::FInterpConstantTo(Glow, GlowTarget, DeltaTime, 1.f / FMath::Max(FadeTime, 0.01f));
    Flash = FMath::FInterpConstantTo(Flash, 0.f, DeltaTime, 1.f / FMath::Max(FadeTime * 2.f, 0.01f));
    ApplyLook();
}
