#include "ShiftMirrorBall.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "AkStateValue.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ShiftFixer.h"
#include "ShiftHue.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"

AShiftMirrorBall::AShiftMirrorBall()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Hanger = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hanger"));
    Hanger->SetupAttachment(Root);
    Hanger->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
    Ball->SetupAttachment(Root);
    Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ball->SetMobility(EComponentMobility::Movable);

    Broken = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Broken"));
    Broken->SetupAttachment(Root);
    Broken->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Broken->SetMobility(EComponentMobility::Movable);
    Broken->SetVisibility(false);

    Sparkle = CreateDefaultSubobject<UPointLightComponent>(TEXT("Sparkle"));
    Sparkle->SetupAttachment(Ball);
    Sparkle->SetMobility(EComponentMobility::Movable);
    Sparkle->SetCastShadows(false);
    Sparkle->SetVisibility(false);

    Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
    Glint->SetupAttachment(Root);
    Glint->SetMobility(EComponentMobility::Movable);
    Glint->SetCastShadows(false);
    Glint->SetVisibility(false);

    // The dots: narrow beams out of the ball in every direction but straight up, on a pivot that keeps its own slow turn.
    DotPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DotPivot"));
    DotPivot->SetupAttachment(Ball);
    DotPivot->SetUsingAbsoluteRotation(true);
    for (int32 Index = 0; Index < NumDots; ++Index)
    {
        USpotLightComponent* Dot = CreateDefaultSubobject<USpotLightComponent>(FName(*FString::Printf(TEXT("Dot%02d"), Index)));
        Dot->SetupAttachment(DotPivot);
        Dot->SetMobility(EComponentMobility::Movable);
        Dot->SetCastShadows(false);
        Dot->SetVisibility(false);

        const double Up = FMath::Lerp(-0.97, 0.3, (Index + 0.5) / NumDots);        // from nearly straight down to a little above level
        const double Around = Index * 2.39996;                                     // the golden angle spreads them evenly
        const double Flat = FMath::Sqrt(1.0 - Up * Up);
        Dot->SetRelativeRotation(FVector(Flat * FMath::Cos(Around), Flat * FMath::Sin(Around), Up).Rotation());
        Dots.Add(Dot);
    }

    DotTints = { FLinearColor(1.f, 1.f, 1.f), FLinearColor(1.f, 0.78f, 0.9f), FLinearColor(0.75f, 0.95f, 1.f), FLinearColor(1.f, 0.95f, 0.7f) };
}

void AShiftMirrorBall::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    if (HangerMesh)
    {
        Hanger->SetStaticMesh(HangerMesh);
    }
    if (BallMesh)
    {
        Ball->SetStaticMesh(BallMesh);
    }
    if (BrokenMesh)
    {
        Broken->SetStaticMesh(BrokenMesh);
    }
    Ball->SetRelativeLocation(FVector(0.0, 0.0, -HangLength));
    Broken->SetVisibility(false);

    Sparkle->SetIntensityUnits(ELightUnits::Candelas);
    Sparkle->SetIntensity(SparkleCandelas);
    Sparkle->SetAttenuationRadius(1200.f);
    Sparkle->SetLightColor(FLinearColor::White);
    Sparkle->SetVisibility(false);

    Glint->SetRelativeLocation(FVector(0.0, 0.0, -HangLength) + GlintOffset);
    Glint->SetIntensityUnits(ELightUnits::Candelas);
    Glint->SetIntensity(GlintCandelas);
    Glint->SetAttenuationRadius(220.f);
    Glint->SetLightColor(FLinearColor::White);
    Glint->SetVisibility(GlintCandelas > 0.f);

    ApplyDots();
}

void AShiftMirrorBall::ApplyDots()
{
    for (int32 Index = 0; Index < Dots.Num(); ++Index)
    {
        if (USpotLightComponent* Dot = Dots[Index])
        {
            Dot->SetIntensityUnits(ELightUnits::Candelas);
            Dot->SetIntensity(DotCandelas);
            Dot->SetOuterConeAngle(DotConeDegrees);
            Dot->SetInnerConeAngle(DotConeDegrees * 0.5f);
            Dot->SetAttenuationRadius(2000.f);
            Dot->SetLightColor(DotTints.Num() > 0 ? DotTints[Index % DotTints.Num()] : FLinearColor::White);
            Dot->SetVisibility(false);
        }
    }
}

void AShiftMirrorBall::ShowDots(bool bShow)
{
    for (USpotLightComponent* Dot : Dots)
    {
        if (Dot)
        {
            Dot->SetVisibility(bShow && DotCandelas > 0.f);
        }
    }
}

void AShiftMirrorBall::BeginPlay()
{
    Super::BeginPlay();

    if (BallMesh && Ball->GetStaticMesh() != BallMesh)
    {
        Ball->SetStaticMesh(BallMesh);
    }
    Ball->SetRelativeLocation(FVector(0.0, 0.0, -HangLength));
    ApplyDots();

    for (int32 Slot = 0; Slot < Ball->GetNumMaterials(); ++Slot)
    {
        SavedMaterials.Add(Ball->GetMaterial(Slot));
    }
    ShowAsGhost(true);
}

void AShiftMirrorBall::ShowAsGhost(bool bGhost)
{
    Glint->SetVisibility(bGhost && GlintCandelas > 0.f);
    if (!GhostMaterial)
    {
        return;
    }

    if (bSolidWhileHanging)
    {
        // The ball itself hangs there and turns; the ghost material goes over it as a white outline, like any
        // other thing that is waiting for its color.
        if (bGhost && !Outline)
        {
            Outline = UMaterialInstanceDynamic::Create(GhostMaterial, this);
        }
        if (Outline)
        {
            Outline->SetVectorParameterValue(TEXT("PhaseColor"), FLinearColor::White);
            Outline->SetScalarParameterValue(TEXT("Glow"), Glow);
        }
        Ball->SetOverlayMaterial(bGhost ? Outline.Get() : nullptr);
        return;
    }

    for (int32 Slot = 0; Slot < SavedMaterials.Num(); ++Slot)
    {
        Ball->SetMaterial(Slot, bGhost ? GhostMaterial.Get() : SavedMaterials[Slot].Get());
    }
    Ball->SetCastShadow(!bGhost);
    if (bGhost)
    {
        Ball->SetVectorParameterValueOnMaterials(TEXT("PhaseColor"), FVector(1.0, 1.0, 1.0));
        Ball->SetScalarParameterValueOnMaterials(TEXT("Glow"), Glow);
    }
}

UAkStateValue* AShiftMirrorBall::MusicAfterDance() const
{
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        if (const AShiftLevelDirector* Director = Puzzle->GetDirector())
        {
            if (Director->MusicState)
            {
                return Director->MusicState.Get();
            }
        }
    }
    return AfterMusicState.Get();
}

void AShiftMirrorBall::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ReleaseOverride();
    Super::EndPlay(EndPlayReason);
}

void AShiftMirrorBall::ReleaseOverride()
{
    if (bHoldsOverride)
    {
        bHoldsOverride = false;
        if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
        {
            Puzzle->PopNothingSolid();
        }
    }
}

void AShiftMirrorBall::SpinUp()
{
    // Lit white. The music is told now, because the disco track needs a moment to come in; the ball spins up while
    // it does, and nothing else changes until the track is there.
    BallState = EBallState::SpinningUp;
    LeadLeft = MusicLeadSeconds;
    bMusicSetBack = false;

    if (DanceMusicState)
    {
        UAkGameplayStatics::SetState(DanceMusicState);
    }
    if (WakeEvent)
    {
        UAkGameplayStatics::PostEvent(WakeEvent, this, 0, FOnAkPostEventCallback(), false);
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: %s is lit white and spins up."), *GetActorNameOrLabel());
}

void AShiftMirrorBall::Wake()
{
    BallState = EBallState::Awake;
    TimeLeft = Duration;
    Age = 0.f;
    ShowAsGhost(false);
    Sparkle->SetVisibility(true);
    ShowDots(true);

    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        UMaterialInterface* ThingLook = ThingGhostMaterial ? ThingGhostMaterial.Get() : GhostMaterial.Get();
        Puzzle->PushNothingSolid(bGhostThings ? ThingLook : nullptr, ThingTint, ThingFlare);
        bHoldsOverride = true;
        if (AShiftLevelDirector* Director = Puzzle->GetDirector())
        {
            Director->HandleBallWoke(this);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: %s is awake: nothing is solid for %.1f s."), *GetActorNameOrLabel(), Duration);
    OnWoke.Broadcast(this);
}

bool AShiftMirrorBall::IsHeInTheWay() const
{
    if (!bWaitsForHimToBeClear)
    {
        return false;
    }
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    const AShiftLevelDirector* Director = Puzzle ? Puzzle->GetDirector() : nullptr;
    const AShiftFixer* Fixer = Director ? Director->Fixer.Get() : nullptr;
    return Fixer && Fixer->IsOnPhaseObject();
}

bool AShiftMirrorBall::FloorUnder(double X, const FVector& From, double& OutZ) const
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }
    FHitResult Hit;
    FCollisionQueryParams Params(FName(TEXT("ShiftBallFall")), false, this);
    const FVector Start(X, From.Y, From.Z);
    if (World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.0, 0.0, 3000.0), ECC_Visibility, Params))
    {
        OutZ = Hit.ImpactPoint.Z;
        return true;
    }
    return false;
}

void AShiftMirrorBall::StartFall()
{
    BallState = EBallState::Falling;
    FallSpeed = 0.f;

    // Whatever is under the ball right now. Ghosts have no collision, so a ball over a pit lands in the pit.
    const FVector Start = Ball->GetComponentLocation();
    LandX = Start.X;
    FloorZ = Start.Z - 600.0;

    double Middle = 0.0;
    double Left = 0.0;
    double Right = 0.0;
    const bool bMiddle = FloorUnder(Start.X, Start, Middle);
    if (bMiddle)
    {
        FloorZ = Middle;
    }
    // The pits run right across the room, so an edge is a line of constant X: look to both sides along X.
    if (bMiddle && SettleRadius > 0.f && FloorUnder(Start.X - SettleRadius, Start, Left) && FloorUnder(Start.X + SettleRadius, Start, Right))
    {
        constexpr double Edge = 30.0;       // a height difference bigger than this is the lip of a pit
        const double Lowest = FMath::Min3(Middle, Left, Right);
        if (Middle - Lowest > Edge)
        {
            // It would land on the lip with half of it over the drop: it goes over the edge instead.
            LandX = Start.X + (Left <= Right ? -1.0 : 1.0) * SettleRadius * 1.25;
            FloorZ = Lowest;
        }
        else if (FMath::Max(Left, Right) - Middle > Edge)
        {
            // Down in a pit, hard against its wall: it lands clear of the wall.
            LandX = Start.X + (Left > Right ? 1.0 : -1.0) * SettleRadius;
        }
    }

    const double Drop = FMath::Max(Start.Z - FloorZ, 1.0);
    SlideSpeed = (LandX - Start.X) / FMath::Sqrt(2.0 * Drop / 980.0);
}

void AShiftMirrorBall::Shatter()
{
    BallState = EBallState::Broken;

    const FVector Landed = Ball->GetComponentLocation();
    Ball->SetVisibility(false);
    Sparkle->SetVisibility(false);
    ShowDots(false);
    Broken->SetWorldLocation(FVector(LandX, Landed.Y, FloorZ));
    Broken->SetVisibility(true);

    ReleaseOverride();
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        if (AShiftLevelDirector* Director = Puzzle->GetDirector())
        {
            Director->HandleBallBroke(this);
        }
    }

    if (!bMusicSetBack)
    {
        bMusicSetBack = true;
        if (UAkStateValue* After = MusicAfterDance())
        {
            UAkGameplayStatics::SetState(After);
        }
    }
    const bool bFar = FloorZ < FarBelowZ;
    if (UAkAudioEvent* Crash = (bFar && FarBreakEvent) ? FarBreakEvent.Get() : BreakEvent.Get())
    {
        UAkGameplayStatics::PostEvent(Crash, this, 0, FOnAkPostEventCallback(), false);
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: %s broke at X %.0f, Z %.0f%s."), *GetActorNameOrLabel(), LandX, FloorZ, bFar ? TEXT(" (down in a pit)") : TEXT(""));
    OnBroke.Broadcast(this);
}

void AShiftMirrorBall::ResetBall()
{
    const bool bMusicIsDisco = (IsAwake() || IsSpinningUp()) && !bMusicSetBack;
    ReleaseOverride();
    if (bMusicIsDisco)
    {
        if (UAkStateValue* After = MusicAfterDance())
        {
            UAkGameplayStatics::SetState(After);
        }
    }
    bMusicSetBack = false;
    ShowDots(false);

    BallState = EBallState::Hanging;
    WhiteTime = 0.f;
    bWaitForDark = true;        // the beams that woke it are probably still on it
    Ball->SetRelativeLocation(FVector(0.0, 0.0, -HangLength));
    Ball->SetVisibility(true);
    Broken->SetVisibility(false);
    Sparkle->SetVisibility(false);
    ShowAsGhost(true);
}

void AShiftMirrorBall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    switch (BallState)
    {
    case EBallState::Hanging:
    {
        Ball->AddLocalRotation(FRotator(0.f, 25.f * DeltaSeconds, 0.f));

        bool bWhite = false;
        bool bLit = false;
        if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
        {
            const FShiftMix Mix = Puzzle->MixAt(Ball->GetComponentLocation());
            bLit = Mix.NumBeams > 0;
            bWhite = bLit && Mix.bWhite && Mix.bSettled && !Puzzle->IsNothingSolid();
        }

        // Like any ghost, its outline brightens as the light on it gets closer to its color.
        Glow = FMath::FInterpConstantTo(Glow, static_cast<float>(bWhite ? OutlineGlow.Z : (bLit ? OutlineGlow.Y : OutlineGlow.X)), DeltaSeconds, 3.f);
        if (Outline)
        {
            Outline->SetScalarParameterValue(TEXT("Glow"), Glow);
        }
        else if (GhostMaterial)
        {
            Ball->SetScalarParameterValueOnMaterials(TEXT("Glow"), Glow);
        }
        if (GlintCandelas > 0.f)
        {
            Glint->SetIntensity(GlintCandelas * (0.8f + 0.2f * FMath::Sin(GetGameTimeSinceCreation() * 1.7f)));
        }
        if (bWaitForDark)
        {
            bWaitForDark = bWhite;
            WhiteTime = 0.f;
            break;
        }
        WhiteTime = bWhite ? WhiteTime + DeltaSeconds : 0.f;
        if (bWhite && WhiteTime >= WakeDelay && !IsHeInTheWay())
        {
            SpinUp();       // lit white while he is out on a span: it waits here until he has stepped off
        }
        break;
    }
    case EBallState::SpinningUp:
    {
        // Faster and brighter until the music is there.
        LeadLeft -= DeltaSeconds;
        const float Done = MusicLeadSeconds > 0.f ? FMath::Clamp(1.f - LeadLeft / MusicLeadSeconds, 0.f, 1.f) : 1.f;
        Ball->AddLocalRotation(FRotator(0.f, FMath::Lerp(25.f, 220.f, Done * Done) * DeltaSeconds, 0.f));
        if (GlintCandelas > 0.f)
        {
            Glint->SetIntensity(GlintCandelas * (1.f + 5.f * Done));
        }
        if (Outline)
        {
            Outline->SetScalarParameterValue(TEXT("Glow"), static_cast<float>(OutlineGlow.Z) * (1.f + Done));
        }
        if (LeadLeft <= 0.f && !IsHeInTheWay())
        {
            Wake();
        }
        break;
    }
    case EBallState::Awake:
        Age += DeltaSeconds;
        TimeLeft -= DeltaSeconds;
        Ball->AddLocalRotation(FRotator(0.f, 220.f * DeltaSeconds, 0.f));
        Sparkle->SetIntensity(SparkleCandelas * (0.65f + 0.35f * FMath::Sin(Age * 14.f)));
        DotYaw += DotSpeed * DeltaSeconds;
        DotPivot->SetWorldRotation(FRotator(0.f, DotYaw, 0.f));

        // The things in the room flared when it let go; they settle to outlines.
        if (bGhostThings && bHoldsOverride)
        {
            if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
            {
                Puzzle->SetThingGlow(FMath::Lerp(ThingFlare, ThingGlow, FMath::Clamp(Age / FMath::Max(ThingSettleSeconds, 0.05f), 0.f, 1.f)));
            }
        }

        // The disco track announces its end before it goes: it is told early, so its whoosh meets the drop.
        if (!bMusicSetBack && TimeLeft <= MusicTailSeconds)
        {
            bMusicSetBack = true;
            if (UAkStateValue* After = MusicAfterDance())
            {
                UAkGameplayStatics::SetState(After);
            }
        }
        if (TimeLeft <= 0.f)
        {
            StartFall();
        }
        break;
    case EBallState::Falling:
    {
        FallSpeed += 980.f * DeltaSeconds;
        DotYaw += DotSpeed * DeltaSeconds;
        DotPivot->SetWorldRotation(FRotator(0.f, DotYaw, 0.f));
        FVector Where = Ball->GetComponentLocation();
        Where.Z -= FallSpeed * DeltaSeconds;
        if (SlideSpeed != 0.0)
        {
            Where.X += SlideSpeed * DeltaSeconds;
            if ((SlideSpeed > 0.0) == (Where.X > LandX))
            {
                Where.X = LandX;        // it has got there
            }
        }
        const double Radius = Ball->Bounds.BoxExtent.Z;
        if (Where.Z - Radius <= FloorZ)
        {
            Where.Z = FloorZ + Radius;
            Ball->SetWorldLocation(Where);
            Shatter();
        }
        else
        {
            Ball->SetWorldLocation(Where);
        }
        break;
    }
    case EBallState::Broken:
    default:
        break;
    }
}
