#include "ShiftLift.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "ShiftPuzzleSubsystem.h"

AShiftLift::AShiftLift()
{
    PrimaryActorTick.bCanEverTick = true;
    Tags.Add(TEXT("ShiftShade"));

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Platform = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Platform"));
    Platform->SetupAttachment(Root);
    Platform->SetMobility(EComponentMobility::Movable);
    Platform->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Deck = CreateDefaultSubobject<UBoxComponent>(TEXT("Deck"));
    Deck->SetupAttachment(Platform);
    Deck->SetMobility(EComponentMobility::Movable);
    Deck->SetCollisionProfileName(TEXT("BlockAll"));
    Deck->SetCanEverAffectNavigation(false);

    Mast = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mast"));
    Mast->SetupAttachment(Root);
    Mast->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    ColorBadge = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ColorBadge"));
    ColorBadge->SetupAttachment(Root);
    ColorBadge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ColorBadge->SetCastShadow(false);
    ColorBadge->SetRelativeLocation(FVector(-120.0, 78.0, 200.0));
    ColorBadge->SetRelativeScale3D(FVector(0.80, 0.04, 0.36));

    BadgeBracket = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BadgeBracket"));
    BadgeBracket->SetupAttachment(Root);
    BadgeBracket->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BadgeBracket->SetCastShadow(false);
    BadgeBracket->SetRelativeLocation(FVector(-90.0, 78.0, 200.0));
    BadgeBracket->SetRelativeScale3D(FVector(0.60, 0.05, 0.05));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        ColorBadge->SetStaticMesh(Cube.Object);
        BadgeBracket->SetStaticMesh(Cube.Object);
    }

    ColorLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ColorLabel"));
    ColorLabel->SetupAttachment(Root);
    ColorLabel->SetRelativeLocation(FVector(-120.0, 75.5, 200.0));
    ColorLabel->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
    ColorLabel->SetHorizontalAlignment(EHTA_Center);
    ColorLabel->SetVerticalAlignment(EVRTA_TextCenter);
    ColorLabel->SetWorldSize(18.f);
    ColorLabel->SetTextRenderColor(FColor::White);
    ColorLabel->SetCastShadow(false);
}

void AShiftLift::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftLift::BeginPlay()
{
    Super::BeginPlay();
    ApplyAssets();
    Height = 0.f;
    bLit = false;
    bGoingUp = false;
    bMoving = false;
    Disagree = 0.f;
    Platform->SetRelativeLocation(FVector::ZeroVector);
    ApplyGlow();
}

void AShiftLift::ApplyAssets()
{
    if (PlatformMesh)
    {
        Platform->SetStaticMesh(PlatformMesh);
        const FBoxSphereBounds Bounds = PlatformMesh->GetBounds();
        Deck->SetBoxExtent(Bounds.BoxExtent);
        Deck->SetRelativeLocation(Bounds.Origin);
    }
    if (MastMesh)
    {
        Mast->SetStaticMesh(MastMesh);
        BadgeBracket->SetMaterial(0, Mast->GetMaterial(0));
    }
    if (GlowMaterial)
    {
        ColorBadge->SetMaterial(0, GlowMaterial);
        const int32 Slot = Platform->GetMaterialIndex(GlowSlotName);
        if (Slot != INDEX_NONE)
        {
            Platform->SetMaterial(Slot, GlowMaterial);
        }
    }
    ColorLabel->SetText(FText::FromString(UShiftHueLibrary::HueName(Hue).ToString().ToUpper()));
    ApplyGlow();
}

void AShiftLift::ApplyGlow()
{
    const FLinearColor Color = UShiftHueLibrary::HueToColor(Hue);
    Platform->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R, Color.G, Color.B));
    Platform->SetScalarParameterValueOnMaterials(TEXT("Strength"), FMath::Lerp(GlowRest, GlowLit, Glow));
    ColorBadge->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R, Color.G, Color.B));
    ColorBadge->SetScalarParameterValueOnMaterials(TEXT("Strength"), 2.5f);
}

FVector AShiftLift::GetSensePoint() const
{
    return Platform->GetComponentTransform().TransformPosition(SenseOffset);
}

void AShiftLift::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // ---- what the light on the platform says. The lift does not stand in its own light.
    bool bNowLit = false;
    if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
    {
        const FShiftMix Mix = Puzzle->MixAt(GetSensePoint(), this);
        bNowLit = Mix.NumBeams > 0 && Mix.bSettled && UShiftHueLibrary::Matches(Mix, Hue) && !Puzzle->IsNothingSolid();
    }
    bLit = bNowLit;

    // ---- it changes its mind only when the light has said so for a moment
    Disagree = (bLit != bGoingUp) ? Disagree + DeltaSeconds : 0.f;
    if (Disagree >= SettleSeconds)
    {
        bGoingUp = bLit;
        Disagree = 0.f;
        UE_LOG(LogTemp, Log, TEXT("Shift: %s goes %s."), *GetActorNameOrLabel(), bGoingUp ? TEXT("up") : TEXT("down"));
    }

    // ---- moving
    const float Before = Height;
    Height = FMath::FInterpConstantTo(Height, bGoingUp ? Rise : 0.f, DeltaSeconds, Speed);
    if (Height != Before)
    {
        Platform->SetRelativeLocation(FVector(0.0, 0.0, Height));
        if (!bMoving)
        {
            bMoving = true;
            if (MoveEvent)
            {
                UAkGameplayStatics::PostEvent(MoveEvent, this, 0, FOnAkPostEventCallback(), false);
            }
        }
    }
    else if (bMoving)
    {
        bMoving = false;
        if (ArriveEvent)
        {
            UAkGameplayStatics::PostEvent(ArriveEvent, this, 0, FOnAkPostEventCallback(), false);
        }
    }

    const float GlowBefore = Glow;
    Glow = FMath::FInterpConstantTo(Glow, bLit ? 1.f : 0.f, DeltaSeconds, 4.f);
    if (Glow != GlowBefore)
    {
        ApplyGlow();
    }
}
