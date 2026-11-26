#include "ShiftStack.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ShiftFixer.h"
#include "ShiftPhaseComponent.h"
#include "ShiftPuzzleSubsystem.h"

AShiftStack::AShiftStack()
{
    PrimaryActorTick.bCanEverTick = true;
    Tags.Add(TEXT("ShiftShade"));

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Root->SetMobility(EComponentMobility::Movable);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Root);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
    Box->SetupAttachment(Root);
    Box->SetMobility(EComponentMobility::Movable);
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetCanEverAffectNavigation(false);
    Box->SetBoxExtent(FVector(45.0, 40.0, 97.0));
    Box->SetRelativeLocation(FVector(0.0, 0.0, 97.0));
    GelPhase = CreateDefaultSubobject<UShiftPhaseComponent>(TEXT("GelPhase"));
    GelPhase->bEnabled = false;
}

void AShiftStack::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftStack::ApplyAssets()
{
    GelPhase->bEnabled = bGel;
    if (StackMesh)
    {
        Mesh->SetStaticMesh(StackMesh);
        const FBoxSphereBounds Bounds = StackMesh->GetBounds();
        Box->SetBoxExtent(Bounds.BoxExtent);
        Box->SetRelativeLocation(Bounds.Origin);
    }
}

void AShiftStack::BeginPlay()
{
    Super::BeginPlay();
    ApplyAssets();
    StartLocation = GetActorLocation();
    bParked = bStartParked;
    Pushers.Reset();
    for (TActorIterator<AShiftFixer> It(GetWorld()); It; ++It)
    {
        Pushers.Add(*It);
    }
    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        Puzzle->RegisterStack(this);
    }
}

void AShiftStack::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        Puzzle->UnregisterStack(this);
    }
    Super::EndPlay(EndPlayReason);
}

bool AShiftStack::IsLost() const
{
    return !bParked && HasFallen() && GetActorLocation().Z < StartLocation.Z - LostBelow;
}

bool AShiftStack::IsSolid() const
{
    return !bGel || GelPhase->IsSolid();
}

void AShiftStack::ParkInPlace()
{
    bParked = true;
}

void AShiftStack::ResetToStart()
{
    SetActorTickEnabled(true);
    bParked = bStartParked;
    bFell = false;
    FallSpeed = 0.f;
    RestingOn = nullptr;
    SetActorLocation(StartLocation);
}

bool AShiftStack::HasFloorAt(const FVector& Point) const
{
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ShiftStackFloor), false, this);
    return GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.0, 0.0, 12.0), Point - FVector(0.0, 0.0, 25.0), ECC_Pawn, Params);
}

bool AShiftStack::TryMove(const FVector& Delta)
{
    const FVector Extent = Box->GetScaledBoxExtent();
    const FVector Centre = Box->GetComponentLocation();
    const FVector Dir = Delta.GetSafeNormal2D();
    if (Dir.IsNearlyZero())
    {
        return false;
    }
    // the floor under its leading edge, where it would then stand
    const double HalfAlong = FMath::Abs(Dir.X) * Extent.X + FMath::Abs(Dir.Y) * Extent.Y;
    const FVector Foot(Centre.X + Delta.X, Centre.Y + Delta.Y, Centre.Z - Extent.Z);
    if (!HasFloorAt(Foot + Dir * (HalfAlong + EdgeProbe)))
    {
        return false;
    }
    // nothing solid in the way: a little smaller than itself and clear of the floor, so that only what stands in its way counts
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ShiftStackPush), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(FMath::Max(Extent.X - 1.0, 1.0), FMath::Max(Extent.Y - 1.0, 1.0), FMath::Max(Extent.Z - 4.0, 1.0)));
    const FVector From = Centre + FVector(0.0, 0.0, 3.0);
    // Use the shifter's physical collision channel. A low lamp's Visibility-only click sphere is not a wall.
    if (GetWorld()->SweepSingleByChannel(Hit, From, From + Delta, FQuat::Identity, ECC_Pawn, Shape, Params))
    {
        return false;
    }
    SetActorLocation(GetActorLocation() + Delta);
    return true;
}

void AShiftStack::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (!IsSolid())
    {
        return;
    }

    // ---- what it stands on. A box a little smaller than its footprint is swept down from above its feet: where that
    //      comes to rest is where it stands, which also makes it ride a lift up and down.
    const FVector Extent = Box->GetScaledBoxExtent();
    const FVector Centre = Box->GetComponentLocation();
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ShiftStackStand), false, this);
    const FCollisionShape Foot = FCollisionShape::MakeBox(FVector(FMath::Max(Extent.X - 2.0, 1.0), FMath::Max(Extent.Y - 2.0, 1.0), 2.0));
    const FVector Feet(Centre.X, Centre.Y, Centre.Z - Extent.Z);
    const double Drop = 6.0 + FallSpeed * DeltaSeconds;
    const FVector From = Feet + FVector(0.0, 0.0, 22.0);
    const bool bStands = World->SweepSingleByChannel(Hit, From, Feet - FVector(0.0, 0.0, Drop - 2.0), FQuat::Identity, ECC_Pawn, Foot, Params) && !Hit.bStartPenetrating;
    if (bStands)
    {
        const double Lift = (Hit.Location.Z - 2.0) - Feet.Z;       // the swept box is 2 high above its own middle
        if (FMath::Abs(Lift) > 0.01)
        {
            SetActorLocation(GetActorLocation() + FVector(0.0, 0.0, Lift));
        }
        if (FallSpeed > 0.f)
        {
            if (bFell)
            {
                UE_LOG(LogTemp, Log, TEXT("Shift: %s has come down on %s."), *GetActorNameOrLabel(), Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("something"));
                if (LandEvent)
                {
                    UAkGameplayStatics::PostEvent(LandEvent, this, 0, FOnAkPostEventCallback(), false);
                }
            }
            FallSpeed = 0.f;
        }
        RestingOn = Hit.GetActor();
    }
    else
    {
        if (FallSpeed <= 0.f)
        {
            UE_LOG(LogTemp, Log, TEXT("Shift: nothing holds %s any more: it falls."), *GetActorNameOrLabel());
        }
        FallSpeed += 980.f * DeltaSeconds;
        SetActorLocation(GetActorLocation() - FVector(0.0, 0.0, FallSpeed * DeltaSeconds));
        RestingOn = nullptr;
        if (GetActorLocation().Z < StartLocation.Z - 20.0)
        {
            bFell = true;
        }
        if (GetActorLocation().Z < StartLocation.Z - 3000.0)       // out of the world: stay put, lost
        {
            FallSpeed = 0.f;
            bFell = true;
            SetActorTickEnabled(false);
        }
        return;
    }

    if (bParked)
    {
        return; // parked stacks still obey gravity and ride their supporting lift
    }

    // ---- pushed by whoever walks into it
    for (AShiftFixer* Pusher : Pushers)
    {
        if (!Pusher || !Pusher->IsWalking() || Pusher->HasFallen())
        {
            continue;
        }
        const FVector Heading = Pusher->GetHeading().GetSafeNormal2D();
        if (Heading.IsNearlyZero())
        {
            continue;
        }
        FVector To = Centre - Pusher->GetActorLocation();
        To.Z = 0.0;
        const double Along = FVector::DotProduct(To, Heading);
        const double Across = (To - Heading * Along).Size();
        const double HalfAlong = FMath::Abs(Heading.X) * Extent.X + FMath::Abs(Heading.Y) * Extent.Y;
        const double HalfAcross = FMath::Abs(Heading.Y) * Extent.X + FMath::Abs(Heading.X) * Extent.Y;
        const double Radius = Pusher->GetCapsuleComponent() ? Pusher->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0;
        const double Gap = Along - HalfAlong - Radius;
        const double FeetApart = FMath::Abs((Pusher->GetActorLocation().Z - (Pusher->GetCapsuleComponent() ? Pusher->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 100.0)) - Feet.Z);
        if (Along <= 0.0 || Across > HalfAcross * 0.6 || Gap < -8.0 || Gap > PushReach || FeetApart > 40.0)
        {
            continue;
        }
        const double Wanted = FMath::Clamp(HoldGap - Gap + Pusher->GetVelocity().Size2D() * DeltaSeconds, 0.0, static_cast<double>(MaxPushSpeed * DeltaSeconds));
        if (Wanted > 0.01 && TryMove(Heading * Wanted))
        {
            Pusher->NotePushing();
        }
        else if (Gap <= HoldGap + 2.0)
        {
            Pusher->NoteBraced();       // he is at it and it does not move: an edge, a solid door
        }
        break;
    }
}
