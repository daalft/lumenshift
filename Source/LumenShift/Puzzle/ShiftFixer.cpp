#include "ShiftFixer.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ShiftFixerAnimInstance.h"
#include "ShiftPhaseComponent.h"
#include "ShiftPuzzleSubsystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float CapsuleRadius = 34.f;
    constexpr float CapsuleHalfHeight = 104.f;

    UAnimSequence* FindClip(const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UAnimSequence> Finder(Path);
        UAnimSequence* Clip = Finder.Object;      // null when the asset is missing
        return Clip;
    }

    /** The gestures were animated after the first import. They are looked up by name when the game starts, quietly. */
    void LoadMissingClip(TObjectPtr<UAnimSequence>& Slot, const TCHAR* Name)
    {
        if (!Slot)
        {
            const FString PackagePath = FString::Printf(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixer%s"), Name);
            if (FPackageName::DoesPackageExist(PackagePath))
            {
                const FString ObjectPath = FString::Printf(TEXT("%s.fixer%s"), *PackagePath, Name);
                Slot = LoadObject<UAnimSequence>(nullptr, *ObjectPath);
            }
        }
    }
}

AShiftFixer::AShiftFixer()
{
    PrimaryActorTick.bCanEverTick = true;

    GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bCanWalkOffLedges = false;              // he stops at an edge by himself
    Move->PerchRadiusThreshold = 26.f;            // and with his feet on the floor, not with half of him hanging over the pit
    Move->bOrientRotationToMovement = true;
    Move->RotationRate = FRotator(0.f, 300.f, 0.f);
    Move->MaxAcceleration = 500.f;
    Move->BrakingDecelerationWalking = 800.f;
    Move->bRunPhysicsWithNoController = true;      // walks and falls even without a controller
    Move->MaxWalkSpeed = WalkSpeed * LocomotionRate;

    USkeletalMeshComponent* Skel = GetMesh();
    Skel->SetRelativeLocation(FVector(0.0, 0.0, -CapsuleHalfHeight));
    Skel->SetRelativeRotation(FRotator(0.f, MeshYawOffset, 0.f));
    Skel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skel->SetAnimationMode(EAnimationMode::AnimationSingleNode);

    // The model and clips exported from fixer.glb. A Blueprint child can swap any of them.
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixer.fixer"));
    if (MeshFinder.Succeeded())
    {
        Skel->SetSkeletalMeshAsset(MeshFinder.Object);
    }

    IdleClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerIdle.fixerIdle"));
    WalkClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerWalk.fixerWalk"));
    RunClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerRun.fixerRun"));
    PointClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerPoint.fixerPoint"));
    WalkieRaiseClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerWalkie_Raise.fixerWalkie_Raise"));
    WalkieTalkClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerWalkie_Talk.fixerWalkie_Talk"));
    WalkieLowerClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerWalkie_Lower.fixerWalkie_Lower"));
    DanceClip = FindClip(TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerDisco_Dance.fixerDisco_Dance"));
    for (const TCHAR* Path : {
            TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerIdle_LookAround.fixerIdle_LookAround"),
            TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerIdle_AdjustGlasses.fixerIdle_AdjustGlasses"),
            TEXT("/Game/Meshes/fixer/SkeletalMeshes/fixerIdle_StrokeBeard.fixerIdle_StrokeBeard") })
    {
        if (UAnimSequence* Clip = FindClip(Path))
        {
            IdleVariations.Add(Clip);
        }
    }
}

void AShiftFixer::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (BodyMesh)
    {
        GetMesh()->SetSkeletalMeshAsset(BodyMesh);
    }
    GetMesh()->SetRelativeRotation(FRotator(0.f, MeshYawOffset, 0.f));
    GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * LocomotionRate;
}

void AShiftFixer::BeginPlay()
{
    Super::BeginPlay();
    if (BodyMesh && GetMesh()->GetSkeletalMeshAsset() != BodyMesh)
    {
        GetMesh()->SetSkeletalMeshAsset(BodyMesh);
    }

    LoadMissingClip(PointAheadClip, TEXT("Point_Ahead"));
    LoadMissingClip(PointUpClip, TEXT("Point_Up"));
    LoadMissingClip(ShrugClip, TEXT("Shrug"));
    LoadMissingClip(ImpatientClip, TEXT("Impatient"));
    LoadMissingClip(CatchBreathClip, TEXT("Catch_Breath"));
    LoadMissingClip(WalkieDeadClip, TEXT("Walkie_Dead"));
    LoadMissingClip(DoorRattleClip, TEXT("Door_Rattle"));
    LoadMissingClip(FistPumpClip, TEXT("Fist_Pump"));
    LoadMissingClip(ThrowBreakerClip, TEXT("Throw_Breaker"));
    LoadMissingClip(FallClip, TEXT("Fall_Flail"));
    LoadMissingClip(StrutClip, TEXT("Disco_Strut"));

    // The fading player takes the mesh over from the single-clip player. If it cannot be made, clips cut as before.
    if (ClipBlendTime > 0.f)
    {
        USkeletalMeshComponent* Skel = GetMesh();
        Skel->SetAnimInstanceClass(UShiftFixerAnimInstance::StaticClass());
        Fader = Cast<UShiftFixerAnimInstance>(Skel->GetAnimInstance());
    }

    HomeZ = GetActorLocation().Z;
    NextVariationIn = FMath::FRandRange(static_cast<float>(IdleVariationEvery.X), static_cast<float>(IdleVariationEvery.Y));
    EnterLocomotion();
}

float AShiftFixer::ClipLength(const UAnimSequence* Clip, float Rate) const
{
    return Clip ? Clip->GetPlayLength() / FMath::Max(Rate, 0.01f) : 0.f;
}

void AShiftFixer::NoteBraced()
{
    if (const UWorld* World = GetWorld())
    {
        BracedUntil = World->GetTimeSeconds() + 0.2f;
    }
}

void AShiftFixer::NotePushing()
{
    if (const UWorld* World = GetWorld())
    {
        PushingUntil = World->GetTimeSeconds() + 0.2f;
    }
}

float AShiftFixer::GroundSpeed() const
{
    return (bRunning ? RunSpeed : WalkSpeed) * LocomotionRate;
}

void AShiftFixer::PlayClip(UAnimSequence* Clip, bool bLoop, float Rate)
{
    CurrentClip = Clip;
    if (!Clip)
    {
        return;
    }
    if (Fader)
    {
        Fader->PlayFading(Clip, bLoop, Rate, ClipBlendTime);
        return;
    }
    USkeletalMeshComponent* Skel = GetMesh();
    Skel->PlayAnimation(Clip, bLoop);
    Skel->SetPlayRate(Rate);
}

void AShiftFixer::EnterLocomotion()
{
    State = EFixerState::Locomotion;
    CurrentClip = nullptr;      // makes the next tick pick idle or walk afresh
}

void AShiftFixer::WalkTo(const FVector& WorldPoint, bool bRun)
{
    WalkTarget = WorldPoint;
    PreviousWalkDistance = BIG_NUMBER;
    bHasTarget = true;
    bRunning = bRun;
    StuckTime = 0.f;
    bFacing = false;
    if (State == EFixerState::OneShot)
    {
        EnterLocomotion();      // an idle variation does not hold up an order to walk
    }
    if (State != EFixerState::Strut)
    {
        GetCharacterMovement()->MaxWalkSpeed = GroundSpeed();
    }
}

void AShiftFixer::StopWalking()
{
    bHasTarget = false;
    StuckTime = 0.f;
    PushingUntil = -1.f;
    BracedUntil = -1.f;
    bSlowedForPush = false;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->MaxWalkSpeed = GroundSpeed();
}

float AShiftFixer::PlayOneShot(UAnimSequence* Clip)
{
    if (!Clip || bFallPose || State == EFixerState::Dance || State == EFixerState::Strut)
    {
        return 0.f;
    }
    State = EFixerState::OneShot;
    StateTimeLeft = ClipLength(Clip, 1.f);
    PlayClip(Clip, false, 1.f);
    return StateTimeLeft;
}

UAnimSequence* AShiftFixer::GetGestureClip(EShiftGesture Gesture) const
{
    switch (Gesture)
    {
    case EShiftGesture::PointAhead:   return PointAheadClip ? PointAheadClip.Get() : PointClip.Get();
    case EShiftGesture::PointUp:      return PointUpClip ? PointUpClip.Get() : PointClip.Get();
    case EShiftGesture::Shrug:        return ShrugClip.Get();
    case EShiftGesture::Impatient:    return ImpatientClip.Get();
    case EShiftGesture::CatchBreath:  return CatchBreathClip.Get();
    case EShiftGesture::WalkieDead:   return WalkieDeadClip.Get();
    case EShiftGesture::DoorRattle:   return DoorRattleClip.Get();
    case EShiftGesture::FistPump:     return FistPumpClip.Get();
    case EShiftGesture::ThrowBreaker: return ThrowBreakerClip.Get();
    case EShiftGesture::LookUp:       return LookUpClip.Get();
    case EShiftGesture::Bow:          return BowClip.Get();
    case EShiftGesture::LookAtHands:  return LookAtHandsClip.Get();
    default:                          return nullptr;
    }
}

float AShiftFixer::PlayGesture(EShiftGesture Gesture)
{
    return PlayOneShot(GetGestureClip(Gesture));
}

float AShiftFixer::PointAt(const FVector& WorldPoint)
{
    const FVector Location = GetActorLocation();
    FVector Flat = WorldPoint - Location;
    Flat.Z = 0.0;

    const double FeetZ = Location.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const bool bOverhead = WorldPoint.Z - FeetZ > 260.0;

    // Turn only when it is clearly off to one side: the gestures already include a glance up at the booth.
    if (Flat.Size() > 80.0)
    {
        const float WantedYaw = static_cast<float>(Flat.Rotation().Yaw);
        const float NowYaw = static_cast<float>(GetActorRotation().Yaw);
        if (FMath::Abs(FMath::FindDeltaAngleDegrees(NowYaw, WantedYaw)) > 20.f)
        {
            FaceYaw = WantedYaw;
            bFacing = true;
        }
    }

    UAnimSequence* Clip = bOverhead ? PointUpClip.Get() : PointAheadClip.Get();
    if (!Clip)
    {
        Clip = PointClip.Get();
    }
    return PlayOneShot(Clip);
}

void AShiftFixer::Face(float WorldYaw)
{
    FaceYaw = WorldYaw;
    bFacing = true;
}

void AShiftFixer::StartTalking()
{
    if (State == EFixerState::Dance || State == EFixerState::Strut)
    {
        return;
    }
    if (State == EFixerState::TalkRaise || State == EFixerState::TalkLoop)
    {
        bStopTalkRequested = false;
        return;
    }
    bStopTalkRequested = false;
    if (WalkieRaiseClip)
    {
        State = EFixerState::TalkRaise;
        StateTimeLeft = ClipLength(WalkieRaiseClip, 1.f);
        PlayClip(WalkieRaiseClip, false, 1.f);
    }
    else
    {
        State = EFixerState::TalkLoop;
        PlayClip(WalkieTalkClip, true, 1.f);
    }
}

void AShiftFixer::StopTalking()
{
    bStopTalkRequested = true;
}

bool AShiftFixer::IsTalking() const
{
    return State == EFixerState::TalkRaise || State == EFixerState::TalkLoop || State == EFixerState::TalkLower;
}

void AShiftFixer::StartDancing()
{
    StopStrut();
    bHasTarget = false;
    State = EFixerState::Dance;
    PlayClip(DanceClip, true, 1.f);
}

void AShiftFixer::StartStrut()
{
    if (State == EFixerState::Strut || bFell)
    {
        return;
    }
    State = EFixerState::Strut;
    bStrutOnSpot = false;
    bStopTalkRequested = false;
    bFacing = false;

    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bCanWalkOffLedges = true;         // nothing holds while the ball spins, and neither does his caution
    Move->MaxWalkSpeed = StrutSpeed;

    PlayClip(StrutClip ? StrutClip.Get() : DanceClip.Get(), true, 1.f);
}

void AShiftFixer::StopStrut()
{
    if (State != EFixerState::Strut)
    {
        return;
    }
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bCanWalkOffLedges = false;
    Move->MaxWalkSpeed = GroundSpeed();
    EnterLocomotion();
}

void AShiftFixer::PlaceAt(const FVector& FeetPoint, float Yaw)
{
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bCanWalkOffLedges = false;
    Move->MaxWalkSpeed = GroundSpeed();

    const FVector Location = FeetPoint + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
    SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
    Move->StopMovementImmediately();
    HomeZ = Location.Z;
    bFell = false;
    bHasTarget = false;
    bFacing = false;
    bFallPose = false;
    bStrutOnSpot = false;
    AirTime = 0.f;
    StuckTime = 0.f;
    EnterLocomotion();
}

void AShiftFixer::SetGhost(bool bNewGhost)
{
    if (bGhost == bNewGhost || !GhostMaterial)
    {
        return;
    }

    USkeletalMeshComponent* Skel = GetMesh();
    const int32 NumSlots = Skel->GetNumMaterials();
    if (bNewGhost)
    {
        GhostGlowNow = GhostFlare;
        OwnMaterials.Reset(NumSlots);
        GhostLooks.SetNum(NumSlots);
        for (int32 Slot = 0; Slot < NumSlots; ++Slot)
        {
            UMaterialInterface* Own = Skel->GetMaterial(Slot);
            OwnMaterials.Add(Own);
            if (!GhostLooks[Slot])
            {
                GhostLooks[Slot] = UMaterialInstanceDynamic::Create(GhostMaterial, this);
            }
            UMaterialInstanceDynamic* Look = GhostLooks[Slot].Get();
            if (!Look)
            {
                continue;
            }

            // He keeps his own colors: each part's ghost takes the color of the material it stands in for.
            FLinearColor OwnColor(0.5f, 0.5f, 0.5f, 1.f);
            if (Own)
            {
                for (const TCHAR* Name : { TEXT("BaseColorFactor"), TEXT("BaseColor"), TEXT("Color") })
                {
                    FLinearColor Found;
                    if (Own->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(Name)), Found))
                    {
                        OwnColor = Found;
                        break;
                    }
                }
            }
            Look->SetVectorParameterValue(TEXT("OwnColor"), OwnColor);
            Look->SetVectorParameterValue(TEXT("RimColor"), GhostTint);
            Look->SetVectorParameterValue(TEXT("PhaseColor"), GhostTint);      // if he is given the plain phase ghost material
            Look->SetScalarParameterValue(TEXT("Opacity"), GhostOpacity);
            Look->SetScalarParameterValue(TEXT("Glow"), GhostGlowNow);
            Skel->SetMaterial(Slot, Look);
        }
        bOwnShadow = Skel->CastShadow ? true : false;
        Skel->SetCastShadow(false);
    }
    else
    {
        for (int32 Slot = 0; Slot < NumSlots && Slot < OwnMaterials.Num(); ++Slot)
        {
            Skel->SetMaterial(Slot, OwnMaterials[Slot].Get());
        }
        OwnMaterials.Reset();
        Skel->SetCastShadow(bOwnShadow);
    }
    bGhost = bNewGhost;
    UE_LOG(LogTemp, Log, TEXT("Shift: the Fixer is %s."), bGhost ? TEXT("a ghost while the mirror ball has the room") : TEXT("himself again"));
}

void AShiftFixer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // ---- a mirror ball has the room: nothing is solid, and he is a ghost with the rest of it
    if (GhostMaterial)
    {
        const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
        SetGhost(Puzzle && Puzzle->IsNothingSolid());
        if (bGhost && GhostGlowNow != GhostGlow)
        {
            const float Rate = FMath::Abs(GhostFlare - GhostGlow) / FMath::Max(GhostSettleSeconds, 0.05f);
            GhostGlowNow = FMath::FInterpConstantTo(GhostGlowNow, GhostGlow, DeltaSeconds, Rate);
            for (UMaterialInstanceDynamic* Look : GhostLooks)
            {
                if (Look)
                {
                    Look->SetScalarParameterValue(TEXT("Glow"), GhostGlowNow);
                }
            }
        }
    }

    const FVector Location = GetActorLocation();
    const UCharacterMovementComponent* Move = GetCharacterMovement();

    // ---- the thing he stands on has turned to a ghost. A character who may not walk off ledges is not dropped by the
    //      engine while he pushes on: it takes each step back instead, so he hung in the air over the pit until the
    //      bridge came back and then walked on. He falls, and the level director takes it from there.
    if (Move->IsMovingOnGround())
    {
        const UPrimitiveComponent* Base = GetMovementBase();
        if (Base && Base->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
        {
            UE_LOG(LogTemp, Log, TEXT("Shift: %s under the Fixer is a ghost now: he falls."),
                   Base->GetOwner() ? *Base->GetOwner()->GetActorNameOrLabel() : TEXT("the floor"));
            GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        }
    }

    // ---- pushing a stack of crates: slower, for as long as the stack says it is being pushed
    {
        const bool bPushNow = GetWorld() && GetWorld()->GetTimeSeconds() < PushingUntil;
        if (bPushNow != bSlowedForPush && State == EFixerState::Locomotion)
        {
            bSlowedForPush = bPushNow;
            GetCharacterMovement()->MaxWalkSpeed = bPushNow ? FMath::Min(GroundSpeed(), PushSpeed * LocomotionRate) : GroundSpeed();
        }
    }

    // ---- moving: walking, or dancing forward while the mirror ball has him
    bool bPushing = false;
    if (bHasTarget && (State == EFixerState::Locomotion || State == EFixerState::Strut))
    {
        FVector ToTarget = WalkTarget - Location;
        ToTarget.Z = 0.0;
        const float Distance = static_cast<float>(ToTarget.Size());
        const float Step = GetVelocity().Size2D() * DeltaSeconds;
        const bool bPassedTarget = Distance > PreviousWalkDistance && PreviousWalkDistance < FMath::Max(ArriveDistance, Step * 1.5f);
        if (Distance <= ArriveDistance || bPassedTarget)
        {
            bHasTarget = false;
            GetCharacterMovement()->StopMovementImmediately();
            bStrutOnSpot = true;        // if the ball still has him, he dances where he stands
            OnArrived.Broadcast(this);
        }
        else
        {
            LastHeading = ToTarget.GetSafeNormal();
            const float Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, LastHeading.Rotation().Yaw));
            if (State == EFixerState::Locomotion && GetVelocity().Size2D() < 5.f && Turn > 55.f)
            {
                SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), LastHeading.Rotation(), DeltaSeconds, TurnSpeed));
            }
            else
            {
                if (!bSlowedForPush && State == EFixerState::Locomotion)
                {
                    GetCharacterMovement()->MaxWalkSpeed = FMath::Min(GroundSpeed(), FMath::Max(25.f, Distance / 0.25f));
                }
                AddMovementInput(LastHeading, 1.f);
                bPushing = true;
            }
        }
        PreviousWalkDistance = Distance;
    }
    else if (State == EFixerState::Strut && !bStrutOnSpot)
    {
        // on along the way he was going, even if he has just turned round to point at something
        AddMovementInput(LastHeading.IsNearlyZero() ? GetActorForwardVector() : LastHeading, 1.f);
    }

    const float Speed = GetVelocity().Size2D();
    StuckTime = (bPushing && Speed < 5.f && !Move->IsFalling()) ? StuckTime + DeltaSeconds : 0.f;

    // ---- turning on the spot toward something he points at or lays his hands on. Only walking on calls it off:
    //      he is often still coming to a stop when he is told to turn (more so since he runs).
    if (bFacing)
    {
        if (bPushing || State == EFixerState::Strut)
        {
            bFacing = false;
        }
        else
        {
            const float NowYaw = static_cast<float>(GetActorRotation().Yaw);
            const float Delta = FMath::FindDeltaAngleDegrees(NowYaw, FaceYaw);
            const float Step = TurnSpeed * DeltaSeconds;
            if (FMath::Abs(Delta) <= Step)
            {
                SetActorRotation(FRotator(0.f, FaceYaw, 0.f));
                bFacing = false;
            }
            else
            {
                SetActorRotation(FRotator(0.f, NowYaw + FMath::Sign(Delta) * Step, 0.f));
            }
        }
    }

    // ---- falling
    AirTime = Move->IsFalling() ? AirTime + DeltaSeconds : 0.f;
    if (!bFell && Move->IsMovingOnGround())
    {
        HomeZ = Location.Z;         // the level he stands on: a lift or an upper deck moves it, and a fall is measured from there
    }
    if (!bFell && Location.Z < HomeZ - FallDepth)
    {
        bFell = true;
        bHasTarget = false;
        UE_LOG(LogTemp, Log, TEXT("Shift: the Fixer fell at X %.0f."), Location.X);
        OnFell.Broadcast(this);
    }

    if (FallClip && AirTime > 0.15f)
    {
        if (!bFallPose)
        {
            bFallPose = true;
            PlayClip(FallClip, true, 1.f);
        }
        return;     // nothing else chooses a clip while he drops
    }
    if (bFallPose)
    {
        bFallPose = false;
        if (State == EFixerState::Strut)
        {
            PlayClip(StrutClip ? StrutClip.Get() : DanceClip.Get(), true, 1.f);
        }
        else if (State == EFixerState::Dance)
        {
            PlayClip(DanceClip, true, 1.f);
        }
        else
        {
            EnterLocomotion();
        }
    }

    // ---- which clip
    switch (State)
    {
    case EFixerState::Locomotion:
    {
        const bool bMoving = Speed > 8.f;
        UAnimSequence* Wanted = bMoving ? (bRunning && RunClip ? RunClip.Get() : WalkClip.Get()) : IdleClip.Get();
        const float NowSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
        if (bMoving && NowSeconds < PushingUntil && PushClip)
        {
            Wanted = PushClip.Get();            // behind a stack of crates that rolls
        }
        else if (!bMoving && NowSeconds < BracedUntil && PushHoldClip)
        {
            Wanted = PushHoldClip.Get();        // leaning on one that does not
        }
        if (Wanted != CurrentClip)
        {
            PlayClip(Wanted, true, bMoving ? LocomotionRate : 1.f);
        }
        if (!bMoving && !bHasTarget && !bFacing && IdleVariations.Num() > 0)
        {
            NextVariationIn -= DeltaSeconds;
            if (NextVariationIn <= 0.f)
            {
                NextVariationIn = FMath::FRandRange(static_cast<float>(IdleVariationEvery.X), static_cast<float>(IdleVariationEvery.Y));
                PlayOneShot(IdleVariations[FMath::RandRange(0, IdleVariations.Num() - 1)]);
            }
        }
        break;
    }
    case EFixerState::OneShot:
        StateTimeLeft -= DeltaSeconds;
        if (StateTimeLeft <= 0.f)
        {
            EnterLocomotion();
        }
        break;
    case EFixerState::TalkRaise:
        StateTimeLeft -= DeltaSeconds;
        if (StateTimeLeft <= 0.f)
        {
            State = EFixerState::TalkLoop;
            PlayClip(WalkieTalkClip, true, 1.f);
        }
        break;
    case EFixerState::TalkLoop:
        if (bStopTalkRequested)
        {
            bStopTalkRequested = false;
            if (WalkieLowerClip)
            {
                State = EFixerState::TalkLower;
                StateTimeLeft = ClipLength(WalkieLowerClip, 1.f);
                PlayClip(WalkieLowerClip, false, 1.f);
            }
            else
            {
                EnterLocomotion();
            }
        }
        break;
    case EFixerState::TalkLower:
        StateTimeLeft -= DeltaSeconds;
        if (StateTimeLeft <= 0.f)
        {
            EnterLocomotion();
        }
        break;
    case EFixerState::Dance:
    case EFixerState::Strut:
    default:
        break;
    }
}

bool AShiftFixer::IsOnPhaseObject() const
{
    const UPrimitiveComponent* Base = GetMovementBase();
    const AActor* Under = Base ? Base->GetOwner() : nullptr;
    return Under && Under->FindComponentByClass<UShiftPhaseComponent>() != nullptr;
}
