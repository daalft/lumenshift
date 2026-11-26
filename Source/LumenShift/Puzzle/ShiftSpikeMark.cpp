#include "ShiftSpikeMark.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ShiftPuzzleSubsystem.h"
#include "ShiftStack.h"

AShiftSpikeMark::AShiftSpikeMark()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Root);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
}

void AShiftSpikeMark::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftSpikeMark::BeginPlay()
{
    Super::BeginPlay();
    ApplyAssets();
    ResetMark();
}

void AShiftSpikeMark::ApplyAssets()
{
    if (MarkMesh)
    {
        Mesh->SetStaticMesh(MarkMesh);
    }
    if (GlowMaterial)
    {
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
        {
            Mesh->SetMaterial(Slot, GlowMaterial);
        }
    }
    Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R, Color.G, Color.B));
    Mesh->SetScalarParameterValueOnMaterials(TEXT("Strength"), bCovered ? GlowCovered : GlowWaiting);
}

void AShiftSpikeMark::ResetMark()
{
    bCovered = false;
    CoveredStack.Reset();
    Mesh->SetScalarParameterValueOnMaterials(TEXT("Strength"), GlowWaiting);
}

bool AShiftSpikeMark::IsCovered() const
{
    const AShiftStack* Stack = CoveredStack.Get();
    if (!bCovered || !Stack || !Stack->IsSolid() || Stack->IsFalling())
    {
        return false;
    }
    const FVector Off = Stack->GetActorLocation() - GetActorLocation();
    return FMath::Abs(Off.X) <= CatchAlong && FMath::Abs(Off.Y) <= CatchAcross && FMath::Abs(Off.Z) <= 8.0;
}

void AShiftSpikeMark::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bCovered)
    {
        // A gel load can disappear after parking. Show its mark as unfinished until it is solid again.
        Mesh->SetScalarParameterValueOnMaterials(TEXT("Strength"), IsCovered() ? GlowCovered : GlowWaiting);
        return;
    }
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    if (!Puzzle)
    {
        return;
    }
    const FVector Here = GetActorLocation();
    for (const TWeakObjectPtr<AShiftStack>& Entry : Puzzle->GetStacks())
    {
        AShiftStack* Stack = Entry.Get();
        if (!Stack || (RequiredStack && Stack != RequiredStack) || Stack->IsParked() || Stack->IsFalling() || !Stack->IsSolid())
        {
            continue;
        }
        const FVector Off = Stack->GetActorLocation() - Here;
        if (FMath::Abs(Off.Z) > 8.0)
        {
            continue;
        }
        const bool bComesBy = FMath::Abs(Off.X) <= CatchAlong && FMath::Abs(Off.Y) <= CatchAcross;
        if (bComesBy)
        {
            Stack->ParkInPlace();
            bCovered = true;
            CoveredStack = Stack;
            Mesh->SetScalarParameterValueOnMaterials(TEXT("Strength"), GlowCovered);
            UE_LOG(LogTemp, Log, TEXT("Shift: %s goes onto its mark %s."), *Stack->GetActorNameOrLabel(), *GetActorNameOrLabel());
            break;
        }
    }
}
