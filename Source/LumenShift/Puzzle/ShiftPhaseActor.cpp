#include "ShiftPhaseActor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ShiftPhaseComponent.h"

AShiftPhaseActor::AShiftPhaseActor()
{
    PrimaryActorTick.bCanEverTick = false;

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetMobility(EComponentMobility::Movable);

    Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
    Collision->SetupAttachment(Mesh);
    Collision->SetCollisionProfileName(TEXT("BlockAll"));
    Collision->SetBoxExtent(FVector(50.0, 50.0, 10.0));

    Phase = CreateDefaultSubobject<UShiftPhaseComponent>(TEXT("Phase"));
}

void AShiftPhaseActor::FitCollision()
{
    if (bFitCollisionToMesh && Mesh->GetStaticMesh())
    {
        const FBoxSphereBounds MeshBounds = Mesh->GetStaticMesh()->GetBounds();
        Collision->SetRelativeLocation(MeshBounds.Origin);
        Collision->SetBoxExtent(MeshBounds.BoxExtent, false);
    }
}

void AShiftPhaseActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    FitCollision();
}

void AShiftPhaseActor::BeginPlay()
{
    FitCollision();     // before the phase component looks at the actor, and whatever mesh a script gave it
    Super::BeginPlay();
}
