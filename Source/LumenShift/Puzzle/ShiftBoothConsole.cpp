#include "ShiftBoothConsole.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "AkStateValue.h"
#include "Engine/GameInstance.h"
#include "../ShiftMusicSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ShiftBoothController.h"
#include "ShiftHue.h"
#include "ShiftLevelDirector.h"
#include "ShiftStageLight.h"
#include "ShiftTerminalWidget.h"

AShiftBoothConsole::AShiftBoothConsole()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    auto MakePiece = [this](const FName Name) -> UStaticMeshComponent*
    {
        UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Piece->SetupAttachment(Root);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCastShadow(false);
        return Piece;
    };

    for (int32 Index = 0; Index < NumButtons; ++Index)
    {
        Buttons.Add(MakePiece(FName(*FString::Printf(TEXT("Button%d"), Index + 1))));
    }
    Strip = MakePiece(TEXT("Strip"));
    Knob = MakePiece(TEXT("Knob"));

    Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
    Screen->SetupAttachment(Root);
    Screen->SetWidgetSpace(EWidgetSpace::World);
    Screen->SetWidgetClass(UShiftTerminalWidget::StaticClass());
    Screen->SetDrawAtDesiredSize(false);
    Screen->SetBlendMode(EWidgetBlendMode::Transparent);
    Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Screen->SetCastShadow(false);
}

void AShiftBoothConsole::ApplyAssets()
{
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
    {
        if (Buttons[Index] && ButtonMeshes.IsValidIndex(Index) && ButtonMeshes[Index])
        {
            Buttons[Index]->SetStaticMesh(ButtonMeshes[Index]);
        }
    }
    if (StripMesh)
    {
        Strip->SetStaticMesh(StripMesh);
    }
    if (KnobMesh)
    {
        Knob->SetStaticMesh(KnobMesh);
    }
    Knob->SetRelativeLocation((StripRight - StripLeft) * KnobT);

    // The screen lies in the panel: its face out of the panel, its top up the slope, its left at the panel's left.
    const FVector Normal = PanelNormal.GetSafeNormal();
    const FVector Along = (StripRight - StripLeft).GetSafeNormal();
    const FVector UpSlope = FVector::CrossProduct(Along, Normal);
    Screen->SetDrawSize(ScreenPixels);
    Screen->SetRelativeLocation(ScreenCentre);
    Screen->SetRelativeRotation(FRotationMatrix::MakeFromXZ(Normal, UpSlope).Rotator());
    Screen->SetRelativeScale3D(FVector(ScreenWidth / FMath::Max(ScreenPixels.X, 1.0)));
    Screen->SetTintColorAndOpacity(FLinearColor(ScreenGlow, ScreenGlow, ScreenGlow, 1.f));
}

void AShiftBoothConsole::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftBoothConsole::BeginPlay()
{
    Super::BeginPlay();
    ApplyAssets();

    Glows.Reset();
    PlainCaps.Reset();
    for (UStaticMeshComponent* Button : Buttons)
    {
        if (Button && DigitMaterial && Button->GetNumMaterials() > 1)
        {
            Button->SetMaterial(1, DigitMaterial);
        }
        if (Button && DeadCapMaterial)
        {
            Button->SetMaterial(0, DeadCapMaterial);
        }
        PlainCaps.Add(Button ? Button->GetMaterial(0) : nullptr);
        Glows.Add((Button && LitMaterial) ? UMaterialInstanceDynamic::Create(LitMaterial, this) : nullptr);
    }
}

int32 AShiftBoothConsole::LightIndexForButton(const AShiftBoothController* Booth, int32 Button)
{
    // Button 1 belongs to the light numbered 1, wherever that light is in the controller's list.
    for (int32 Index = 0; Booth && Index < Booth->GetNumLights(); ++Index)
    {
        const AShiftStageLight* Light = Booth->GetLight(Index);
        if (Light && Light->LightNumber == Button + 1)
        {
            return Index;
        }
    }
    return INDEX_NONE;
}

void AShiftBoothConsole::SelectTrack(int32 Index)
{
    if (!bMusicRoom || !MusicTracks.IsValidIndex(Index) || !MusicTracks[Index] || Index == SelectedTrack)
    {
        return;
    }
    UAkGameplayStatics::SetState(MusicTracks[Index]);
    if (UGameInstance* Game = GetGameInstance())
    {
        if (UShiftMusicSubsystem* Music = Game->GetSubsystem<UShiftMusicSubsystem>())
        {
            Music->EnsureMusicPlaying(LoadObject<UAkAudioEvent>(nullptr, TEXT("/Game/WwiseAudio/Play_Music.Play_Music")));
        }
    }
    if (SelectedTrack != INDEX_NONE && ButtonSound)
    {
        UAkGameplayStatics::PostEvent(ButtonSound, this, 0, FOnAkPostEventCallback(), false);
    }
    SelectedTrack = Index;
}

void AShiftBoothConsole::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;

    // After the copied level Blueprint has started its music, select the first track.
    if (bMusicRoom && SelectedTrack == INDEX_NONE)
    {
        SelectTrack(0);
    }

    const UWorld* World = GetWorld();
    const AShiftBoothController* Booth = World ? Cast<AShiftBoothController>(World->GetFirstPlayerController()) : nullptr;
    if (!Booth)
    {
        return;
    }
    const AShiftLevelDirector* Director = Booth->GetDirector();
    const AShiftStageLight* Selected = Booth->GetSelectedLight();
    const FVector Sink = -PanelNormal.GetSafeNormal() * PressDepth;
    int32 NowDown = INDEX_NONE;

    // ---- the buttons
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
    {
        UStaticMeshComponent* Button = Buttons[Index];
        if (!Button)
        {
            continue;
        }
        if (bMusicRoom)
        {
            const bool bAvailable = MusicTracks.IsValidIndex(Index) && MusicTracks[Index];
            const bool bSelected = bAvailable && Index == SelectedTrack;
            if (UMaterialInstanceDynamic* Glow = Glows.IsValidIndex(Index) ? Glows[Index].Get() : nullptr)
            {
                Button->SetMaterial(0, Glow);
                Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.65f, 1.f));
                Glow->SetScalarParameterValue(TEXT("Strength"), bAvailable ? (bSelected ? SelectedStrength : IdleStrength) : 0.f);
            }
            Button->SetRelativeLocation(bSelected ? Sink : FVector::ZeroVector);
            continue;
        }
        const int32 LightIndex = LightIndexForButton(Booth, Index);
        const AShiftStageLight* Light = LightIndex != INDEX_NONE ? Booth->GetLight(LightIndex) : nullptr;
        UMaterialInstanceDynamic* Glow = Glows.IsValidIndex(Index) ? Glows[Index].Get() : nullptr;

        if (!Light || !Glow)
        {
            // no light with this number in the room: a plain, dead cap
            if (PlainCaps.IsValidIndex(Index) && PlainCaps[Index] && Button->GetMaterial(0) != PlainCaps[Index])
            {
                Button->SetMaterial(0, PlainCaps[Index]);
            }
            Button->SetRelativeLocation(FVector::ZeroVector);
            continue;
        }

        if (Button->GetMaterial(0) != Glow)
        {
            Button->SetMaterial(0, Glow);
        }
        const bool bSelected = Light == Selected;
        if (bSelected)
        {
            NowDown = Index;
        }
        float Strength = bSelected ? SelectedStrength : IdleStrength;
        if (Director && Director->IsLightPulsing(Light))
        {
            Strength *= 1.f + 0.8f * (0.5f + 0.5f * FMath::Sin(Age * 6.f));     // the hint: try this one
        }
        if (Light->IsJammed())
        {
            Strength *= FMath::Fmod(Age, 1.6f) < 0.12f ? 0.15f : 1.f;           // a jammed light's button stutters
        }
        const FLinearColor Color = Light->GetCurrentColor();
        Glow->SetVectorParameterValue(TEXT("Color"), Color);
        Glow->SetScalarParameterValue(TEXT("Strength"), Strength);
        Button->SetRelativeLocation(bSelected ? Sink : FVector::ZeroVector);
    }

    // ---- the click of a button going down. Heard here and not where the click lands, so that a number key and a
    // click on a fixture sound the same: whatever moved the button, it moved. The first button seen down is the light
    // the room starts with, and is silent.
    if (NowDown != INDEX_NONE)
    {
        if (bSeenButtonDown && NowDown != DownButton && ButtonSound)
        {
            UAkGameplayStatics::PostEvent(ButtonSound, this, 0, FOnAkPostEventCallback(), false);
        }
        DownButton = NowDown;
        bSeenButtonDown = true;
    }

    // ---- the knob rides the strip at the selected light's color
    if (Selected)
    {
        float Target = UShiftHueLibrary::WrapDegrees(300.f - Selected->GetCurrentHueDegrees()) / 360.f;
        if (Target < 0.02f || Target > 0.98f)
        {
            Target = KnobT > 0.5f ? 1.f : 0.f;      // magenta is at both ends: stay at the end it is nearer to
        }
        KnobT = FMath::FInterpConstantTo(KnobT, Target, DeltaSeconds, KnobSpeed);
    }
    Knob->SetRelativeLocation((StripRight - StripLeft) * KnobT);
}

bool AShiftBoothConsole::PanelPointUnderCursor(const APlayerController* Player, FVector& OutPoint) const
{
    FVector WorldOrigin;
    FVector WorldDirection;
    if (!Player || !Player->DeprojectMousePositionToWorld(WorldOrigin, WorldDirection))
    {
        return false;
    }

    // The ray, in this actor's space, against the plane the strip lies in.
    const FTransform& Space = GetActorTransform();
    const FVector Origin = Space.InverseTransformPosition(WorldOrigin);
    const FVector Direction = Space.InverseTransformVector(WorldDirection);
    const FVector Normal = PanelNormal.GetSafeNormal();
    const double Facing = FVector::DotProduct(Direction, Normal);
    if (FMath::Abs(Facing) < 1e-4)
    {
        return false;
    }
    const double Distance = FVector::DotProduct(StripLeft - Origin, Normal) / Facing;
    if (Distance <= 0.0)
    {
        return false;
    }
    OutPoint = Origin + Direction * Distance;
    return true;
}

bool AShiftBoothConsole::HandleClick(AShiftBoothController* Booth)
{
    FVector Point;
    if (!Booth || !PanelPointUnderCursor(Booth, Point))
    {
        return false;
    }

    const FVector Normal = PanelNormal.GetSafeNormal();
    const FVector Along = (StripRight - StripLeft).GetSafeNormal();
    const double Length = (StripRight - StripLeft).Size();

    // Sideways and up-or-down distance of the click from a point on the panel.
    auto Offset = [&](const FVector& From, double& OutAlong, double& OutAcross)
    {
        FVector Delta = Point - From;
        Delta -= Normal * FVector::DotProduct(Delta, Normal);
        OutAlong = FVector::DotProduct(Delta, Along);
        OutAcross = (Delta - Along * OutAlong).Size();
    };

    // ---- a button
    for (int32 Index = 0; Index < NumButtons; ++Index)
    {
        double Sideways = 0.0;
        double Across = 0.0;
        Offset(FirstButton + Along * (ButtonSpacing * Index), Sideways, Across);
        if (FMath::Abs(Sideways) <= ButtonReach && Across <= ButtonReach)
        {
            if (bMusicRoom)
            {
                SelectTrack(Index);
                return true;
            }
            const int32 LightIndex = LightIndexForButton(Booth, Index);
            if (LightIndex != INDEX_NONE && LightIndex != Booth->GetSelectedIndex())
            {
                Booth->SelectLight(LightIndex);     // Tick hears the button go down
            }
            else if (DeadButtonSound)
            {
                // no light behind it, or it is down already: the cap gives a little and nothing happens
                UAkGameplayStatics::PostEvent(DeadButtonSound, this, 0, FOnAkPostEventCallback(), false);
            }
            return true;        // a dead button still takes the click
        }
    }

    // ---- the strip
    double Sideways = 0.0;
    double Across = 0.0;
    Offset(StripLeft, Sideways, Across);
    if (Length > 1.0 && Sideways >= -1.5 && Sideways <= Length + 1.5 && Across <= StripReach)
    {
        if (bMusicRoom)
        {
            return true;
        }
        const float T = static_cast<float>(FMath::Clamp(Sideways / Length, 0.0, 1.0));
        const float Hue = UShiftHueLibrary::WrapDegrees(300.f - 360.f * T);

        bool bFound = false;
        EShiftHue Best = EShiftHue::Red;
        float BestDistance = 1000.f;
        for (const EShiftHue Stop : Booth->GetPalette())
        {
            if (Stop == EShiftHue::White)
            {
                continue;
            }
            const float Distance = FMath::Abs(UShiftHueLibrary::DeltaDegrees(Hue, UShiftHueLibrary::HueToDegrees(Stop)));
            if (Distance < BestDistance)
            {
                BestDistance = Distance;
                Best = Stop;
                bFound = true;
            }
        }
        if (bFound)
        {
            Booth->PickHue(Best);
        }
        return true;
    }
    return false;
}
