#include "ShiftDoor.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ShiftFixer.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"

AShiftDoor::AShiftDoor()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
    Frame->SetupAttachment(Root);
    Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Root);

    Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
    Leaf->SetupAttachment(Hinge);
    Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Leaf->SetMobility(EComponentMobility::Movable);
}

void AShiftDoor::ApplyAssets()
{
    if (FrameMesh)
    {
        Frame->SetStaticMesh(FrameMesh);
    }
    if (LeafMesh)
    {
        Leaf->SetStaticMesh(LeafMesh);
    }
    Hinge->SetRelativeLocation(HingeOffset);
    ApplySwing();
}

void AShiftDoor::ApplySwing()
{
    const float Eased = FMath::SmoothStep(0.f, 1.f, Swing);
    Hinge->SetRelativeRotation(FRotator(0.f, FMath::Lerp(ClosedYaw, OpenYaw, Eased), 0.f));
}

void AShiftDoor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftDoor::BeginPlay()
{
    Super::BeginPlay();
    Swing = 0.f;
    bOpening = false;
    bEntranceCleared = false;
    ApplyAssets();
}

bool AShiftDoor::WantsOpen()
{
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    const AShiftLevelDirector* Director = Puzzle ? Puzzle->GetDirector() : nullptr;
    const AShiftFixer* Fixer = Director ? Director->Fixer.Get() : nullptr;
    if (!Fixer)
    {
        return false;
    }

    // How far he is inside the room, measured from this door. Negative: he is out in the corridor.
    const double DoorX = GetActorLocation().X;
    const double Inward = DoorX >= 0.0 ? -1.0 : 1.0;
    const double Inside = (Fixer->GetActorLocation().X - DoorX) * Inward;

    if (!bExit)
    {
        // Once he has entered, a trip back past the doorway is still inside the room.
        // Rewinding to his start in the corridor begins a fresh entrance.
        if (Inside < 0.0)
        {
            bEntranceCleared = false;
        }
        else if (Inside >= ShutOnceInside)
        {
            bEntranceCleared = true;
        }
        return !bEntranceCleared;
    }

    FVector Target;
    const bool bWalkingOut = Fixer->GetWalkTarget(Target) && (Target.X - DoorX) * Inward < 0.0;
    return bWalkingOut && Inside < OpenWithin && Inside > -ShutOnceThrough;
}

void AShiftDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const bool bWant = WantsOpen();
    if (bWant && !bOpening && OpenSound)
    {
        UAkGameplayStatics::PostEvent(OpenSound, this, 0, FOnAkPostEventCallback(), false);
    }
    bOpening = bWant;

    const float Before = Swing;
    Swing = FMath::FInterpConstantTo(Swing, bWant ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(Seconds, 0.05f));
    if (Swing != Before)
    {
        ApplySwing();
        if (Swing <= 0.f && ShutSound)
        {
            UAkGameplayStatics::PostEvent(ShutSound, this, 0, FOnAkPostEventCallback(), false);
        }
    }
}
