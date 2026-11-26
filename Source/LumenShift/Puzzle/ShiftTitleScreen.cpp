#include "ShiftTitleScreen.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "ShiftGlassButton.h"
#include "ShiftProgress.h"
#include "ShiftSettingsWidget.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "Widgets/SViewport.h"

namespace
{
    float TitleScreenEase(float Value)
    {
        const float T = FMath::Clamp(Value, 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }
}

UShiftTitleScreen::UShiftTitleScreen(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    // drawn by textures/TitleUI/make_title_ui.py (in D:\lumenshift), imported into /Game/UI/Title by the setup script
    GlowArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleGlow.T_TitleGlow")));
    RuleArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleRule.T_TitleRule")));
}

// ------------------------------------------------------------------------------------------------ what is found and added
void UShiftTitleScreen::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (!bDress || !WidgetTree)
    {
        return;
    }
    // the buttons, in the order they stand in
    WidgetTree->ForEachWidget([this](UWidget* Widget)
    {
        if (UShiftGlassButton* Glass = Cast<UShiftGlassButton>(Widget))
        {
            GlassButtons.Add(Glass);
        }
    });
    FindTitle();
    AddTitleLight();
    if (bKeys)
    {
        SetIsFocusable(true);
    }
    // what three of the buttons do, once they have dissolved after a click
    WhenDissolved(FindGlassButton(SettingsButtonName), GET_FUNCTION_NAME_CHECKED(UShiftTitleScreen, HandleSettingsDissolved));
    WhenDissolved(FindGlassButton(CreditsButtonName), GET_FUNCTION_NAME_CHECKED(UShiftTitleScreen, HandleCreditsDissolved));
    WhenDissolved(FindGlassButton(ContinueButtonName), GET_FUNCTION_NAME_CHECKED(UShiftTitleScreen, HandleContinueDissolved));
	WhenDissolved(FindGlassButton(MusicButtonName), GET_FUNCTION_NAME_CHECKED(UShiftTitleScreen, HandleMusicDissolved));

    UE_LOG(LogTemp, Log, TEXT("Shift: the title screen has %d glass buttons%s."), GlassButtons.Num(),
        TitleText ? (GlowImage || RuleImage ? TEXT(" and light round its title") : TEXT(" and a title without light")) : TEXT(" and no title"));
}

void UShiftTitleScreen::FindTitle()
{
    UTextBlock* Found = nullptr;
    float Largest = 0.f;
    const FName Wanted = TitleName;
    WidgetTree->ForEachWidget([&Found, &Largest, Wanted](UWidget* Widget)
    {
        UTextBlock* Text = Cast<UTextBlock>(Widget);
        if (!Text)
        {
            return;
        }
        if (!Wanted.IsNone())
        {
            if (Text->GetFName() == Wanted)
            {
                Found = Text;
            }
            return;
        }
        const float LetterSize = static_cast<float>(Text->GetFont().Size);
        if (LetterSize > Largest)
        {
            Largest = LetterSize;
            Found = Text;
        }
    });
    TitleText = Found;
}

void UShiftTitleScreen::AddTitleLight()
{
    if (!TitleText)
    {
        return;
    }
    UCanvasPanel* Canvas = Cast<UCanvasPanel>(TitleText->GetParent());
    UCanvasPanelSlot* TitleSlot = Cast<UCanvasPanelSlot>(TitleText->Slot);
    if (!Canvas || !TitleSlot)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the title %s does not stand in a Canvas Panel, so it gets no light and no hairline."), *TitleText->GetName());
        return;
    }
    const FAnchors Anchors = TitleSlot->GetAnchors();
    if (!Anchors.Minimum.Equals(Anchors.Maximum))
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the title %s is stretched between two anchors, so it gets no light and no hairline."), *TitleText->GetName());
        return;
    }

    auto AddPicture = [this, Canvas, &Anchors](const TCHAR* PictureName, UTexture2D* Art, int32 Order) -> UImage*
    {
        if (!Art)
        {
            return nullptr;
        }
        UImage* Picture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(PictureName));
        Picture->SetBrushFromTexture(Art, false);
        Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
        Picture->SetRenderOpacity(0.f);         // until it is placed: Place Title Light
        if (UCanvasPanelSlot* PictureSlot = Canvas->AddChildToCanvas(Picture))
        {
            PictureSlot->SetAnchors(Anchors);
            PictureSlot->SetAlignment(FVector2D::ZeroVector);
            PictureSlot->SetAutoSize(false);
            PictureSlot->SetZOrder(Order);
        }
        return Picture;
    };
    GlowImage = AddPicture(TEXT("Title_Glow"), GlowArt.LoadSynchronous(), TitleSlot->GetZOrder() - 1);
    RuleImage = AddPicture(TEXT("Title_Rule"), RuleArt.LoadSynchronous(), TitleSlot->GetZOrder());
    if (RuleImage)
    {
        RuleImage->SetColorAndOpacity(RuleColor);
        RuleImage->SetRenderTransformPivot(FVector2D(0.0, 0.5));
    }
    if (!GlowImage && !RuleImage)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the title screen has no title art (%s). Run the setup script: it imports SourceAssets/UI/Title."), *GlowArt.ToString());
    }
}

void UShiftTitleScreen::PlaceTitleLight()
{
    if (!TitleText || (!GlowImage && !RuleImage))
    {
        return;
    }
    // the title sizes itself to its words: its size is known once it has been laid out
    const FVector2D TitleSize = TitleText->GetDesiredSize();
    if (TitleSize.X < 1.0 || TitleSize.Y < 1.0 || (bPlaced && TitleSize.Equals(PlacedFor, 0.5)))
    {
        return;
    }
    const UCanvasPanelSlot* TitleSlot = Cast<UCanvasPanelSlot>(TitleText->Slot);
    if (!TitleSlot)
    {
        return;
    }
    const FVector2D Corner = TitleSlot->GetPosition() - TitleSlot->GetAlignment() * TitleSize;     // the title's upper left
    if (GlowImage)
    {
        const FVector2D Margin(GlowMargin * TitleSize.X / FMath::Max(GlowDrawnFor.X, 1.0), GlowMargin * TitleSize.Y / FMath::Max(GlowDrawnFor.Y, 1.0));
        if (UCanvasPanelSlot* GlowSlot = Cast<UCanvasPanelSlot>(GlowImage->Slot))
        {
            GlowSlot->SetPosition(Corner - Margin);
            GlowSlot->SetSize(TitleSize + Margin * 2.0);
        }
    }
    if (RuleImage)
    {
        if (UCanvasPanelSlot* RuleSlot = Cast<UCanvasPanelSlot>(RuleImage->Slot))
        {
            RuleSlot->SetPosition(Corner + FVector2D(RuleOffset.X, TitleSize.Y + RuleOffset.Y));
            RuleSlot->SetSize(FVector2D(TitleSize.X * RuleLength, RuleThickness));
        }
    }
    PlacedFor = TitleSize;
    bPlaced = true;
    ShowTitle(TitleShown);
    if (!bEntering)
    {
        ShowRule(1.f);
    }
}

void UShiftTitleScreen::ShowTitle(float Shown)
{
    TitleShown = Shown;
    if (TitleText)
    {
        TitleText->SetRenderOpacity(Shown);
    }
    if (GlowImage)
    {
        GlowImage->SetRenderOpacity(bPlaced ? Shown * GlowOpacity : 0.f);
    }
}

void UShiftTitleScreen::ShowRule(float Shown)
{
    if (RuleImage)
    {
        RuleImage->SetRenderOpacity(bPlaced ? Shown : 0.f);
        RuleImage->SetRenderScale(FVector2D(FMath::Max(Shown, 0.001f), 1.f));
    }
}

// ------------------------------------------------------------------------------------------------ the entrance
void UShiftTitleScreen::NativeConstruct()
{
    Super::NativeConstruct();       // the Blueprint's Construct first: it decides which buttons show
    if (bDress)
    {
        ShowContinue();             // ... and CONTINUE goes by the save
        ShowMusicRoom();
    }
    if (!bDress || !bEntrance)
    {
        return;
    }
    bEntering = true;
    EntranceAge = 0.f;
    ShowTitle(0.f);
    ShowRule(0.f);
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (Glass)
        {
            Glass->SetRenderOpacity(0.f);
        }
    }
    // Should this widget not tick, the screen must not stay dark: the clock ends the entrance by itself.
    if (UWorld* World = GetWorld())
    {
        const float Longest = FMath::Max3(TitleDelay + TitleSeconds, RuleDelay + RuleSeconds, ButtonsDelay + 8.f * ButtonStagger + ButtonSeconds) + 1.f;
        World->GetTimerManager().SetTimer(EntranceGuard, this, &UShiftTitleScreen::FinishEntrance, Longest, false);
    }
}

void UShiftTitleScreen::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(EntranceGuard);
    }
    Super::NativeDestruct();
}

void UShiftTitleScreen::RunEntrance(float DeltaSeconds)
{
    if (!bEntering)
    {
        return;
    }
    EntranceAge += DeltaSeconds;
    const float TitleNow = TitleScreenEase((EntranceAge - TitleDelay) / FMath::Max(TitleSeconds, 0.01f));
    const float RuleNow = TitleScreenEase((EntranceAge - RuleDelay) / FMath::Max(RuleSeconds, 0.01f));
    ShowTitle(TitleNow);
    ShowRule(RuleNow);
    bool bAllIn = TitleNow >= 1.f && RuleNow >= 1.f;
    int32 Place = 0;
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (!Glass || Glass->GetVisibility() == ESlateVisibility::Collapsed || Glass->GetVisibility() == ESlateVisibility::Hidden)
        {
            continue;
        }
        const float Shown = TitleScreenEase((EntranceAge - ButtonsDelay - Place * ButtonStagger) / FMath::Max(ButtonSeconds, 0.01f));
        Glass->SetRenderOpacity(Shown);
        Glass->SetRenderTranslation(FVector2D(0.f, (1.f - Shown) * ButtonRise));
        bAllIn = bAllIn && Shown >= 1.f;
        ++Place;
    }
    if (bAllIn)
    {
        FinishEntrance();
    }
}

void UShiftTitleScreen::FinishEntrance()
{
    if (!bEntering)
    {
        return;
    }
    bEntering = false;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(EntranceGuard);
    }
    ShowTitle(1.f);
    ShowRule(1.f);
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (Glass)
        {
            Glass->SetRenderOpacity(1.f);
            Glass->SetRenderTranslation(FVector2D::ZeroVector);
        }
    }
}

// ------------------------------------------------------------------------------------------------ every frame
void UShiftTitleScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!bDress)
    {
        return;
    }
    PlaceTitleLight();
    RunEntrance(FMath::Min(InDeltaTime, 0.1f));     // a hitch while the level loads must not swallow the entrance
    RunLeaving(InDeltaTime);
    if (bKeys && !SettingsScreen && !bLeaving)     // while the settings screen is up the keyboard is its own
    {
        WatchKeys();
    }
}

// ------------------------------------------------------------------------------------------------ the keys
void UShiftTitleScreen::WatchKeys()
{
    if (!FSlateApplication::IsInitialized())
    {
        return;
    }
    FSlateApplication& App = FSlateApplication::Get();

    // the mouse takes over again as soon as it moves
    const FVector2D Mouse = App.GetCursorPos();
    if (bCursorKnown && FVector2D::DistSquared(Mouse, LastCursor) > 4.0)
    {
        TakeKeysBack();
    }
    LastCursor = Mouse;
    bCursorKnown = true;

    // Keys go to whatever has the keyboard. When that is nothing, or the game's own picture (after a click beside the
    // buttons), this screen takes it.
    if (App.IsActive() && !HasAnyUserFocus() && !HasFocusedDescendants())
    {
        const TSharedPtr<SWidget> Focused = App.GetKeyboardFocusedWidget();
        const TSharedPtr<SViewport> GamePicture = App.GetGameViewport();
        if (!Focused.IsValid() || Focused == GamePicture)
        {
            SetKeyboardFocus();
        }
    }
}

FReply UShiftTitleScreen::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (bDress && bKeys && GlassButtons.Num() > 0 && !SettingsScreen && !bLeaving)
    {
        const FKey Key = InKeyEvent.GetKey();
        const bool bDown = Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down;
        const bool bUp = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up;
        const bool bPress = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
        if (bDown || bUp || bPress)
        {
            if (bEntering)
            {
                FinishEntrance();       // the first key only brings everything up
            }
            else if (bPress)
            {
                if (!InKeyEvent.IsRepeat())
                {
                    PressKeyed();
                }
            }
            else
            {
                MoveKeyed(bDown ? 1 : -1);
            }
            return FReply::Handled();
        }
    }
    return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UShiftTitleScreen::MoveKeyed(int32 Direction)
{
    TArray<UShiftGlassButton*> Live;
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (Glass && Glass->CanBePressed())
        {
            Live.Add(Glass);
        }
    }
    if (Live.Num() == 0)
    {
        return;
    }
    // from the one the keys are on; else from the one under the cursor; else from outside the row
    int32 At = INDEX_NONE;
    for (int32 Index = 0; Index < Live.Num() && At == INDEX_NONE; ++Index)
    {
        if (Live[Index]->HasKeys())
        {
            At = Index;
        }
    }
    for (int32 Index = 0; Index < Live.Num() && At == INDEX_NONE; ++Index)
    {
        if (Live[Index]->IsLit())
        {
            At = Index;
        }
    }
    const int32 Next = At == INDEX_NONE ? (Direction > 0 ? 0 : Live.Num() - 1) : (At + Direction + Live.Num()) % Live.Num();
    Live[Next]->TakeKeys();
}

void UShiftTitleScreen::PressKeyed()
{
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (Glass && Glass->HasKeys() && Glass->CanBePressed())
        {
            Glass->Press();
            return;
        }
    }
    MoveKeyed(1);       // the keys were on nothing yet: now they are on the first button
}

void UShiftTitleScreen::TakeKeysBack()
{
    for (UShiftGlassButton* Glass : GlassButtons)
    {
        if (Glass && Glass->HasKeys())
        {
            SetKeyboardFocus();     // the screen itself has the keyboard again, and the button goes dark
            return;
        }
    }
}

// ------------------------------------------------------------------------------------------------ what three of the buttons do
UShiftGlassButton* UShiftTitleScreen::FindGlassButton(FName ButtonName) const
{
    if (!ButtonName.IsNone())
    {
        for (UShiftGlassButton* Glass : GlassButtons)
        {
            if (Glass && Glass->GetFName() == ButtonName)
            {
                return Glass;
            }
        }
    }
    return nullptr;
}

void UShiftTitleScreen::WhenDissolved(UShiftGlassButton* Glass, FName Handler)
{
    if (!Glass || DissolvedEvent.IsNone())
    {
        return;
    }
    // The dispatcher is the button Blueprint's own, so it is found by name. PLAY's work hangs on the same one, in the
    // title screen's Blueprint; this adds to whatever is bound there and takes nothing away.
    const FMulticastDelegateProperty* Dispatcher = FindFProperty<FMulticastDelegateProperty>(Glass->GetClass(), DissolvedEvent);
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: %s has no event dispatcher called %s, so the title screen does not hear of its click."), *Glass->GetName(), *DissolvedEvent.ToString());
        return;
    }
    FScriptDelegate Call;
    Call.BindUFunction(this, Handler);
    Dispatcher->AddDelegate(MoveTemp(Call), Glass);
}

void UShiftTitleScreen::MakeWhole(UShiftGlassButton* Glass)
{
    if (!Glass || ResetFunction.IsNone())
    {
        return;
    }
    UFunction* Reset = Glass->FindFunction(ResetFunction);
    if (Reset && Reset->NumParms == 0)
    {
        Glass->ProcessEvent(Reset, nullptr);
    }
}

void UShiftTitleScreen::OpenScreen(bool bOnCredits, UShiftGlassButton* From)
{
    if (SettingsScreen || bLeaving)
    {
        return;
    }
    SettingsScreen = UShiftSettingsWidget::OpenSettings(this, bOnCredits);
    if (!SettingsScreen)
    {
        MakeWhole(From);
        return;
    }
    OpenedBy = From;
    SettingsScreen->OnClosed.BindUObject(this, &UShiftTitleScreen::HandleScreenClosed);
}

void UShiftTitleScreen::HandleSettingsDissolved()
{
    OpenScreen(false, FindGlassButton(SettingsButtonName));
}

void UShiftTitleScreen::HandleCreditsDissolved()
{
    OpenScreen(true, FindGlassButton(CreditsButtonName));
}

void UShiftTitleScreen::HandleMusicDissolved()
{
    if (bLeaving || SettingsScreen)
    {
        return;
    }
    if (!UShiftProgress::IsChapterDone(1) || MusicLevelName.IsNone())
    {
        MakeWhole(FindGlassButton(MusicButtonName));
        ShowMusicRoom();
        return;
    }
    UGameplayStatics::OpenLevel(this, MusicLevelName);
}

void UShiftTitleScreen::HandleScreenClosed()
{
    SettingsScreen = nullptr;
    MakeWhole(OpenedBy);
    OpenedBy = nullptr;
    ShowContinue();             // RESET may have thrown the save away
    ShowMusicRoom();
    bCursorKnown = false;       // the cursor moved while the screen was up: that is not the mouse taking over from the keys
}

void UShiftTitleScreen::ShowContinue()
{
    if (UShiftGlassButton* Glass = FindGlassButton(ContinueButtonName))
    {
        Glass->SetVisibility(UShiftProgress::HasContinue() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Glass->SetIsEnabled(UShiftProgress::HasContinue());
    }
}

void UShiftTitleScreen::ShowMusicRoom()
{
    if (UShiftGlassButton* Glass = FindGlassButton(MusicButtonName))
    {
        const bool bUnlocked = UShiftProgress::IsChapterDone(1);
        Glass->SetVisibility(bUnlocked ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        Glass->SetIsEnabled(bUnlocked);
    }
}

void UShiftTitleScreen::HandleContinueDissolved()
{
    if (bLeaving || SettingsScreen)
    {
        return;
    }
    const FName Level = UShiftProgress::GetContinueLevel();
    if (Level.IsNone())
    {
        MakeWhole(FindGlassButton(ContinueButtonName));
        ShowContinue();
        return;
    }
    // The picture goes black and this screen with it (a camera fade does not cover widgets); then the level opens.
    bLeaving = true;
    LeavingFor = Level;
    LeavingAge = 0.f;
    SetVisibility(ESlateVisibility::HitTestInvisible);      // nothing else is clicked on the way out
    const APlayerController* Player = GetOwningPlayer();
    if (Player && Player->PlayerCameraManager && ContinueFadeSeconds > 0.f)
    {
        Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, ContinueFadeSeconds, FLinearColor::Black, false, true);
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: CONTINUE opens %s."), *Level.ToString());
}

void UShiftTitleScreen::RunLeaving(float DeltaSeconds)
{
    if (!bLeaving)
    {
        return;
    }
    LeavingAge += DeltaSeconds;
    const float Gone = ContinueFadeSeconds > 0.f ? FMath::Clamp(LeavingAge / ContinueFadeSeconds, 0.f, 1.f) : 1.f;
    SetRenderOpacity(1.f - TitleScreenEase(Gone));
    if (LeavingAge >= ContinueFadeSeconds + 0.15f && !LeavingFor.IsNone())
    {
        const FName Level = LeavingFor;
        LeavingFor = NAME_None;
        UGameplayStatics::OpenLevel(this, Level);
    }
}
