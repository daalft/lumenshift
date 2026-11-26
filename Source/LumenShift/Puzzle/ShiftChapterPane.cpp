#include "ShiftChapterPane.h"

#include "AkAudioEvent.h"
#include "AkComponent.h"
#include "AkGameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "ShiftChapterLabelWidget.h"
#include "ShiftProgress.h"

AShiftChapterPane::AShiftChapterPane()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Slide = CreateDefaultSubobject<USceneComponent>(TEXT("Slide"));
    Slide->SetupAttachment(Root);
    Slide->SetMobility(EComponentMobility::Movable);

    Pane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pane"));
    Pane->SetupAttachment(Slide);
    Pane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pane->SetMobility(EComponentMobility::Movable);
    Pane->SetCastShadow(false);

    Label = CreateDefaultSubobject<UWidgetComponent>(TEXT("Label"));
    Label->SetupAttachment(Slide);
    Label->SetWidgetSpace(EWidgetSpace::World);
    Label->SetWidgetClass(UShiftChapterLabelWidget::StaticClass());
    Label->SetDrawAtDesiredSize(false);
    Label->SetBlendMode(EWidgetBlendMode::Transparent);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Label->SetCastShadow(false);
    Label->SetTranslucentSortPriority(10);       // in front of the glass it lies on

    // Only the cursor's trace (the Visibility channel) meets this box.
    Hit = CreateDefaultSubobject<UBoxComponent>(TEXT("Hit"));
    Hit->SetupAttachment(Root);
    Hit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hit->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Hit->SetCastShadow(false);

    Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
    Lamp->SetupAttachment(Root);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetCastShadows(false);

    ClickVoice = CreateDefaultSubobject<UAkComponent>(TEXT("ClickVoice"));
    ClickVoice->SetupAttachment(Root);

    NotBuiltText = FText::FromString(TEXT("NOT BUILT YET"));
    CompletedText = FText::FromString(TEXT("COMPLETED \u00B7 REPLAY"));
}

void AShiftChapterPane::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftChapterPane::BeginPlay()
{
    Super::BeginPlay();

    const UWorld* World = GetWorld();
    bCompleted = Kind == EShiftPaneKind::Chapter && bBuilt
        && ((bPreviewCompleted && World && World->IsPlayInEditor()) || UShiftProgress::IsChapterDone(Number));

    ApplyAssets();
    bLabelWritten = false;      // written in Tick, as soon as the widget component has made its widget
}

void AShiftChapterPane::ApplyAssets()
{
    if (PaneMesh)
    {
        Pane->SetStaticMesh(PaneMesh);
    }
    int32 GlassSlot = Pane->GetMaterialIndex(GlassSlotName);
    int32 EdgeSlot = Pane->GetMaterialIndex(EdgeSlotName);
    if (GlassSlot == INDEX_NONE)
    {
        GlassSlot = 0;
    }
    if (EdgeSlot == INDEX_NONE)
    {
        EdgeSlot = 1;
    }
    if (GlassMaterial)
    {
        Pane->SetMaterial(GlassSlot, GlassMaterial);
    }
    if (EdgeMaterial)
    {
        Pane->SetMaterial(EdgeSlot, EdgeMaterial);
    }

    const double Width = FMath::Max(PaneSize.X, 1.0);
    const double Height = FMath::Max(PaneSize.Y, 1.0);
    Hit->SetBoxExtent(FVector(6.0, Width * 0.5, Height * 0.5));
    Hit->SetRelativeLocation(FVector(0.0, 0.0, Height * 0.5));

    // The label lies just off the front face (-X) and looks out of it.
    Label->SetDrawSize(LabelPixels);
    Label->SetRelativeLocation(FVector(-2.0, 0.0, Height * 0.5));
    Label->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
    Label->SetRelativeScale3D(FVector(Width / FMath::Max(LabelPixels.X, 1.0)));

    Lamp->SetRelativeLocation(LampOffset);
    const FVector Aim = LampTarget - LampOffset;
    if (!Aim.IsNearlyZero())
    {
        Lamp->SetRelativeRotation(Aim.Rotation());
    }
    Lamp->SetIntensityUnits(ELightUnits::Candelas);
    Lamp->SetOuterConeAngle(LampConeDegrees);
    Lamp->SetInnerConeAngle(LampConeDegrees * 0.55f);
    Lamp->SetAttenuationRadius(1600.f);
    Lamp->SetVolumetricScatteringIntensity(LampHaze);
    Lamp->SetVisibility(LampCandelas > 0.f);

    ApplyLook();
}

void AShiftChapterPane::ApplyLook()
{
    const float Dim = bBuilt ? 1.f : UnbuiltDim;

    Pane->SetVectorParameterValueOnMaterials(TEXT("Tint"), FVector(Hue.R, Hue.G, Hue.B));
    Pane->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Hue.R, Hue.G, Hue.B));
    Pane->SetScalarParameterValueOnMaterials(TEXT("Hover"), Hover);
    Pane->SetScalarParameterValueOnMaterials(TEXT("Dim"), Dim);
    Pane->SetVectorParameterValueOnMaterials(TEXT("PaneSize"), FVector(PaneSize.X, PaneSize.Y, CornerRadius));
    Pane->SetScalarParameterValueOnMaterials(TEXT("Strength"), FMath::Lerp(EdgeGlow, EdgeHoverGlow, Hover) * Dim);

    Lamp->SetLightColor(Hue);
    Lamp->SetIntensity(LampCandelas * Dim * FMath::Lerp(1.f, HoverLampBoost, Hover));

    Slide->SetRelativeLocation(HoverSlide * Hover);

    const float Writing = LabelGlow * FMath::Lerp(FMath::Max(Dim, 0.45f), 1.f, Hover);
    Label->SetTintColorAndOpacity(FLinearColor(Writing, Writing, Writing, 1.f));
}

void AShiftChapterPane::SetHovered(bool bNowHovered)
{
    if (bHovered == bNowHovered || bChosen)
    {
        return;
    }
    bHovered = bNowHovered;
    if (bHovered && HoverEvent)
    {
        UAkGameplayStatics::PostEvent(HoverEvent, this, 0, FOnAkPostEventCallback(), false);
    }
}

void AShiftChapterPane::PostClick(UAkAudioEvent* Event)
{
    if (!Event || !ClickVoice)
    {
        return;
    }
    // Its own voice, so the level set here does not touch the hover sound or a click that is still ringing on another pane.
    ClickVoice->SetOutputBusVolume(FMath::Clamp(ClickVolume, 0.f, 1.f));
    ClickVoice->PostAkEvent(Event, 0, FOnAkPostEventCallback());
}

void AShiftChapterPane::ShowNote(const FText& Note)
{
    ShownNote = Note;
    if (UShiftChapterLabelWidget* Text = Cast<UShiftChapterLabelWidget>(Label->GetUserWidgetObject()))
    {
        Text->SetNote(Note);
    }
}

AShiftChapterPane* AShiftChapterPane::FindPane(const UObject* WorldContextObject, int32 PaneNumber)
{
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
    if (World)
    {
        for (TActorIterator<AShiftChapterPane> It(World); It; ++It)
        {
            if (It->Number == PaneNumber)
            {
                return *It;
            }
        }
    }
    return nullptr;
}

void AShiftChapterPane::SetDrawnByWidget(bool bNowDrawnByWidget)
{
    if (bDrawnByWidget == bNowDrawnByWidget)
    {
        return;
    }
    bDrawnByWidget = bNowDrawnByWidget;
    if (!bDrawnByWidget)
    {
        bPointed = false;
    }
    ApplyDrawn();
}

void AShiftChapterPane::ApplyDrawn()
{
    // The glass and its writing go; the click box goes with them, so the cursor's trace cannot find a pane that is
    // drawn somewhere else on the screen. The lamp stays.
    Pane->SetVisibility(!bDrawnByWidget);
    Label->SetVisibility(!bDrawnByWidget);
    Hit->SetCollisionEnabled(bDrawnByWidget ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

void AShiftChapterPane::SetPointed(bool bNowPointed)
{
    bPointed = bNowPointed;
}

FText AShiftChapterPane::GetLine(bool& bIsNote) const
{
    bIsNote = !ShownNote.IsEmpty();
    if (bIsNote)
    {
        return ShownNote;
    }
    return bCompleted ? CompletedText : FText::GetEmpty();
}

float AShiftChapterPane::GetFadeOut() const
{
    if (!bChosen)
    {
        return 0.f;
    }
    // Choose starts the fade and sets Open In to Fade Seconds + 0.15: the picture is black 0.15 s before the level opens
    return FadeSeconds > 0.f ? FMath::Clamp(1.f - (OpenIn - 0.15f) / FadeSeconds, 0.f, 1.f) : 1.f;
}

bool AShiftChapterPane::Choose(APlayerController* Player)
{
    if (bChosen)
    {
        return false;
    }

    const bool bQuit = Kind == EShiftPaneKind::Quit;
    if (!bQuit && (!bBuilt || LevelToOpen.IsNone()))
    {
        ShowNote(NotBuiltText);
        NoteLeft = NoteSeconds;
        PostClick(DeniedEvent);
        UE_LOG(LogTemp, Log, TEXT("Shift: pane %d was picked; it is not built."), Number);
        return false;
    }

    bChosen = true;
    bHovered = true;        // it stays out and lit while the picture goes
    OpenIn = FadeSeconds + 0.15f;
    PostClick(ChooseEvent);
    if (Player && Player->PlayerCameraManager && FadeSeconds > 0.f)
    {
        Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, false, true);
    }
    if (bQuit)
    {
        UE_LOG(LogTemp, Log, TEXT("Shift: Quit was picked; the game ends after the fade."));
    }
    else
    {
        UE_LOG(LogTemp, Log, TEXT("Shift: pane %d was picked%s; opening %s."), Number, bCompleted ? TEXT(" (a replay)") : TEXT(""), *LevelToOpen.ToString());
    }
    return true;
}

void AShiftChapterPane::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bLabelWritten)
    {
        if (UShiftChapterLabelWidget* Text = Cast<UShiftChapterLabelWidget>(Label->GetUserWidgetObject()))
        {
            if (Kind == EShiftPaneKind::Chapter)
            {
                Text->SetChapter(Number, Title);
                Text->SetStatus(bCompleted ? CompletedText : FText::GetEmpty());
            }
            else
            {
                Text->SetWord(Title);
            }
            Text->SetNote(FText::GetEmpty());
            bLabelWritten = true;
        }
    }

    const float Before = Hover;
    Hover = FMath::FInterpConstantTo(Hover, bHovered ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(HoverSeconds, 0.02f));
    if (Hover != Before)
    {
        ApplyLook();
    }

    if (NoteLeft > 0.f)
    {
        NoteLeft -= DeltaSeconds;
        if (NoteLeft <= 0.f)
        {
            ShowNote(FText::GetEmpty());
        }
    }

    if (bChosen && OpenIn > 0.f)
    {
        OpenIn -= DeltaSeconds;
        if (OpenIn <= 0.f)
        {
            if (Kind == EShiftPaneKind::Quit)
            {
                const UWorld* World = GetWorld();
                UKismetSystemLibrary::QuitGame(this, World ? World->GetFirstPlayerController() : nullptr, EQuitPreference::Quit, false);
            }
            else
            {
                UGameplayStatics::OpenLevel(this, LevelToOpen);
            }
        }
    }
}
