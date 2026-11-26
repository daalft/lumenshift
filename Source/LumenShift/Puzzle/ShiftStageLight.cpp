#include "ShiftStageLight.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "AkRtpc.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ShiftPuzzleSubsystem.h"

AShiftStageLight::AShiftStageLight()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Holder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Holder"));
    Holder->SetupAttachment(Root);
    Holder->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
    HeadPivot->SetupAttachment(Root);

    Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
    Head->SetupAttachment(HeadPivot);
    Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Spot = CreateDefaultSubobject<USpotLightComponent>(TEXT("Spot"));
    Spot->SetupAttachment(HeadPivot);
    Spot->SetMobility(EComponentMobility::Movable);

    Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
    Beam->SetupAttachment(HeadPivot);
    Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Beam->SetCastShadow(false);

    ClickSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ClickSphere"));
    ClickSphere->SetupAttachment(HeadPivot);
    ClickSphere->InitSphereRadius(32.f);
    ClickSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ClickSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    ClickSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    SelectGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("SelectGlow"));
    SelectGlow->SetupAttachment(Root);
    SelectGlow->SetMobility(EComponentMobility::Movable);
    SelectGlow->SetCastShadows(false);
    SelectGlow->SetVisibility(false);
}

void AShiftStageLight::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    CurrentHue = UShiftHueLibrary::HueToDegrees(StartHue);
    TargetHue = StartHue;
    bGliding = false;
    TiltTarget = HeadPitch;

    ApplyAssets();
    ApplyGeometry();
    ApplyColor();
}

void AShiftStageLight::BeginPlay()
{
    Super::BeginPlay();

    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        Puzzle->RegisterLight(this);
    }

    // Once more from the properties as they stand: the hue it starts with is not saved with the level,
    // and the editor may not have rebuilt the actor after a script set its properties.
    CurrentHue = UShiftHueLibrary::HueToDegrees(StartHue);
    TargetHue = StartHue;
    bGliding = false;
    TiltTarget = HeadPitch;
    ApplyAssets();
    ApplyGeometry();
    ApplyTilt();
    ApplyColor();
}

void AShiftStageLight::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        Puzzle->UnregisterLight(this);
    }
    Super::EndPlay(EndPlayReason);
}

void AShiftStageLight::ApplyAssets()
{
    if (HolderMesh)
    {
        Holder->SetStaticMesh(HolderMesh);
    }
    if (HeadMesh)
    {
        Head->SetStaticMesh(HeadMesh);
        if (LensMaterial)
        {
            const int32 LensSlot = Head->GetMaterialIndex(LensSlotName);
            if (LensSlot != INDEX_NONE)
            {
                Head->SetMaterial(LensSlot, LensMaterial);
            }
        }
    }
    if (BeamMesh)
    {
        Beam->SetStaticMesh(BeamMesh);
        if (BeamMaterial)
        {
            Beam->SetMaterial(0, BeamMaterial);
        }
    }
}

void AShiftStageLight::ApplyGeometry()
{
    HeadPivot->SetRelativeLocation(HeadPivotOffset);
    HeadPivot->SetRelativeRotation(FRotator(HeadPitch, 0.f, 0.f));

    Spot->SetRelativeLocation(LensOffset);
    Beam->SetRelativeLocation(LensOffset);
    ClickSphere->SetRelativeLocation(FVector(8.0, 0.0, 2.0));

    // BeamLength is in world units; the cone mesh and the spot radius live under the actor's scale.
    const float ActorScale = FMath::Max(static_cast<float>(GetActorScale3D().GetAbsMax()), 0.0001f);
    const float LocalLength = BeamLength / ActorScale;
    const float LocalRadius = LocalLength * FMath::Tan(FMath::DegreesToRadians(ConeHalfAngle));
    Beam->SetRelativeScale3D(FVector(LocalLength / 100.f, LocalRadius / 100.f, LocalRadius / 100.f));

    Spot->SetIntensityUnits(ELightUnits::Candelas);
    Spot->SetIntensity(Intensity);

    SelectGlow->SetRelativeLocation(SelectGlowOffset);
    SelectGlow->SetIntensityUnits(ELightUnits::Candelas);
    SelectGlow->SetIntensity(SelectGlowCandelas);
    SelectGlow->SetAttenuationRadius(140.f);
    SelectGlow->SetLightColor(FLinearColor(1.f, 0.96f, 0.88f));
    SelectGlow->SetVisibility(bHighlighted && SelectGlowCandelas > 0.f);
    Spot->SetOuterConeAngle(ConeHalfAngle);
    Spot->SetInnerConeAngle(ConeHalfAngle * 0.85f);
    Spot->SetAttenuationRadius(BeamLength * 1.25f);
    Spot->SetCastShadows(bThrowShadows);
}

FLinearColor AShiftStageLight::GetCurrentColor() const
{
    return UShiftHueLibrary::DegreesToColor(CurrentHue);
}

void AShiftStageLight::ApplyColor()
{
    const FLinearColor Color = GetCurrentColor();
    const FVector ColorVector(Color.R, Color.G, Color.B);

    Spot->SetLightColor(Color);
    Beam->SetVectorParameterValueOnMaterials(TEXT("Color"), ColorVector);
    Beam->SetScalarParameterValueOnMaterials(TEXT("Intensity"), BeamBrightness * (bHighlighted ? SelectedBeamBoost : 1.f));
    Head->SetVectorParameterValueOnMaterials(TEXT("Color"), ColorVector);

    // The selected light: a hotter lens, a stronger beam, and its fixture lit by the little lamp beside it.
    Head->SetScalarParameterValueOnMaterials(TEXT("Strength"), bHighlighted ? SelectedLensStrength : LensStrength);
    SelectGlow->SetVisibility(bHighlighted && SelectGlowCandelas > 0.f);
}

void AShiftStageLight::SetTargetHue(EShiftHue NewHue)
{
    if (IsLocked() || NewHue == EShiftHue::White)
    {
        return;
    }
    if (NewHue == TargetHue)
    {
        return;
    }

    TargetHue = NewHue;
    bGliding = true;
    UE_LOG(LogTemp, Log, TEXT("Shift: light %d goes to %s."), LightNumber, *StaticEnum<EShiftHue>()->GetNameStringByValue(static_cast<int64>(TargetHue)));
    OnGlideStarted.Broadcast(this, TargetHue);

    if (HueIndexRtpc)
    {
        UAkGameplayStatics::SetRTPCValue(HueIndexRtpc, static_cast<float>(UShiftHueLibrary::HueToWheelIndex(TargetHue)), 0, this);
    }
    if (ShiftEvent)
    {
        UAkGameplayStatics::PostEvent(ShiftEvent, this, 0, FOnAkPostEventCallback(), false);
    }
}

void AShiftStageLight::SnapToHue(EShiftHue NewHue)
{
    if (NewHue == EShiftHue::White)
    {
        return;
    }
    TargetHue = NewHue;
    CurrentHue = UShiftHueLibrary::HueToDegrees(NewHue);
    bGliding = false;
    ApplyColor();
    OnSettled.Broadcast(this, TargetHue);
}

FVector AShiftStageLight::GetBeamOrigin() const
{
    return Spot->GetComponentLocation();
}

bool AShiftStageLight::Covers(const FVector& WorldPoint) const
{
    const FVector Origin = Spot->GetComponentLocation();
    const FVector Direction = Spot->GetForwardVector();
    const FVector ToPoint = WorldPoint - Origin;

    const double Along = FVector::DotProduct(ToPoint, Direction);
    if (Along <= 0.0 || Along > BeamLength)
    {
        return false;
    }
    const double Distance = ToPoint.Size();
    if (Distance < 0.0001)
    {
        return true;
    }
    const double AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Along / Distance, -1.0, 1.0)));
    return AngleDegrees <= ConeHalfAngle + 0.5;
}

void AShiftStageLight::SetLocked(bool bInLocked)
{
    bLocked = bInLocked;
}

void AShiftStageLight::SetHighlighted(bool bInHighlighted)
{
    if (bHighlighted != bInHighlighted)
    {
        bHighlighted = bInHighlighted;
        ApplyColor();
    }
}

void AShiftStageLight::TiltTo(float NewPitch, float Seconds)
{
    TiltFrom = HeadPitch;
    TiltTarget = NewPitch;
    TiltElapsed = 0.f;
    TiltDuration = FMath::Max(Seconds, 0.f);
    if (TiltDuration <= 0.f)
    {
        HeadPitch = NewPitch;
        ApplyTilt();
    }
}

void AShiftStageLight::ApplyTilt()
{
    float Pitch = HeadPitch;
    if (SwingDegrees > 0.f && SwingPeriod > 0.f)
    {
        // A sine slows down by itself at both ends, so the beam rests a moment where the objects are.
        Pitch += SwingDegrees * FMath::Sin(2.f * UE_PI * (SwingTime / SwingPeriod + SwingStart));
    }
    HeadPivot->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
}

void AShiftStageLight::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bGliding)
    {
        const float Target = UShiftHueLibrary::HueToDegrees(TargetHue);
        const float Remaining = UShiftHueLibrary::DeltaDegrees(CurrentHue, Target);
        const float Step = GlideSpeed * DeltaSeconds;
        if (FMath::Abs(Remaining) <= Step)
        {
            CurrentHue = Target;
            bGliding = false;
            ApplyColor();
            OnSettled.Broadcast(this, TargetHue);
        }
        else
        {
            CurrentHue = UShiftHueLibrary::WrapDegrees(CurrentHue + FMath::Sign(Remaining) * Step);
            ApplyColor();
        }
    }

    if (TiltDuration > 0.f && TiltElapsed < TiltDuration)
    {
        TiltElapsed = FMath::Min(TiltElapsed + DeltaSeconds, TiltDuration);
        const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, TiltElapsed / TiltDuration, 2.f);
        HeadPitch = FMath::Lerp(TiltFrom, TiltTarget, Alpha);
        ApplyTilt();
    }

    if (SwingDegrees > 0.f && SwingPeriod > 0.f)
    {
        SwingTime += DeltaSeconds;
        ApplyTilt();
    }

    if (bThrowShadows)
    {
        UpdateBeamShadow();
    }
}
