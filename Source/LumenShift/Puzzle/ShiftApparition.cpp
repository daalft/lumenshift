#include "ShiftApparition.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ShiftPuzzleSubsystem.h"

AShiftApparition::AShiftApparition()
{
    PrimaryActorTick.bCanEverTick = true;

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCastShadow(false);
}

void AShiftApparition::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (ShapeMesh)
    {
        Mesh->SetStaticMesh(ShapeMesh);
    }
}

void AShiftApparition::BeginPlay()
{
    Super::BeginPlay();
    if (ShapeMesh && Mesh->GetStaticMesh() != ShapeMesh)
    {
        Mesh->SetStaticMesh(ShapeMesh);
    }
    if (GhostMaterial)
    {
        Look = UMaterialInstanceDynamic::Create(GhostMaterial, this);
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
        {
            Mesh->SetMaterial(Slot, Look);
        }
    }
    Shown = 0.f;
    Apply();
}

void AShiftApparition::Apply()
{
    // The ghost material is see-through in proportion to Glow + 0.6, so -0.6 is nothing at all.
    if (Look)
    {
        Look->SetVectorParameterValue(TEXT("PhaseColor"), Tint);
        Look->SetScalarParameterValue(TEXT("Glow"), FMath::Lerp(-0.6f, Strength, Shown));
    }
    Mesh->SetVisibility(Shown > 0.01f);
}

void AShiftApparition::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    bool bInItsLight = false;
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        const FShiftMix Mix = Puzzle->MixAt(Mesh->Bounds.Origin);
        bInItsLight = Mix.NumBeams > 0 && !Mix.bWhite
            && FMath::Abs(UShiftHueLibrary::DeltaDegrees(Mix.HueDegrees, UShiftHueLibrary::HueToDegrees(Hue))) <= Tolerance;
    }

    const float Before = Shown;
    Shown = FMath::FInterpConstantTo(Shown, bInItsLight ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(FadeSeconds, 0.05f));
    if (Shown != Before)
    {
        Apply();
    }
}
