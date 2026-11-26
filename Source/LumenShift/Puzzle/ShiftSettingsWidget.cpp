#include "ShiftSettingsWidget.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BackgroundBlur.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "ShiftProgress.h"
#include "ShiftSettings.h"
#include "ShiftSettingsControls.h"
#include "ShiftSettingsLook.h"

namespace
{
    // ---- the plate, in pixels of a 1080-high screen
    const FMargin SettingsPlateInside(48.f, 34.f, 48.f, 34.f);      // from the plate's border to what is on it
    constexpr float SettingsHeadingHeight = 44.f;
    constexpr float SettingsHeadingGap = 40.f;          // between the two headings
    constexpr float SettingsRise = 16.f;                // the plate comes up this far as it opens
    constexpr float SettingsResetSeconds = 3.f;         // how long RESET waits for its second press
    constexpr int32 SettingsZOrder = 100;               // over the title screen and anything else on the screen

    // ---- the credits page
    constexpr float SettingsCreditsRight = 430.f;       // the width of its right half: the logo and the notices
    constexpr float SettingsNoticeSize = 11.5f;         // the notices: small print, but print that is read

    // ---- the samples the loudness sliders play. One is not started again before it has died away and a little longer.
    constexpr float SettingsEffectsSampleGap = 0.12f;
    constexpr float SettingsVoiceSampleGap = 0.6f;
    constexpr float SettingsEffectsSampleLength = 0.3f; // what a sample is taken to last when its event does not say
    constexpr float SettingsVoiceSampleLength = 2.5f;
    const FVector2D SettingsCardSize(300.0, 156.0);     // the white card the logo stands on
    const FVector2D SettingsLogoSize(135.0, 122.0);     // T_PoweredByWwise is drawn for this: the logo 120 high, 1 clear all round
}

// ------------------------------------------------------------------------------------------------ coming and going
UShiftSettingsWidget* UShiftSettingsWidget::OpenSettings(const UObject* WorldContextObject, bool bOnCredits)
{
    UWorld* World = (GEngine && WorldContextObject) ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
    if (!Player)
    {
        return nullptr;
    }
    UShiftSettingsWidget* Screen = CreateWidget<UShiftSettingsWidget>(Player, UShiftSettingsWidget::StaticClass());
    if (Screen)
    {
        Screen->ShowCredits(bOnCredits);
        Screen->AddToViewport(SettingsZOrder);
    }
    return Screen;
}

void UShiftSettingsWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);       // the screen itself has the keyboard while it is up
}

TSharedRef<SWidget> UShiftSettingsWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftSettingsWidget::NativeDestruct()
{
    // taken away without Close (a level opened under it): what was set is still kept
    if (!bKept)
    {
        if (UShiftSettings* Settings = UShiftSettings::Get(this))
        {
            Settings->Keep();
            bKept = true;
        }
    }
    Super::NativeDestruct();
}

void UShiftSettingsWidget::Close()
{
    if (bClosing)
    {
        return;
    }
    bClosing = true;
    DisarmReset();
    ClearKeys();
    if (Plate)
    {
        Plate->SetVisibility(ESlateVisibility::HitTestInvisible);       // nothing more is set on the way out: it would not be kept
    }
    if (UShiftSettings* Settings = UShiftSettings::Get(this))
    {
        Settings->Keep();
        bKept = true;
    }
}

void UShiftSettingsWidget::Finish()
{
    if (bFinished)
    {
        return;
    }
    bFinished = true;
    RemoveFromParent();
    OnClosed.ExecuteIfBound();
    OnSettingsClosed.Broadcast();
}

void UShiftSettingsWidget::ShowCredits(bool bNowCredits)
{
    bCredits = bNowCredits;
    DisarmReset();
    ClearKeys();
    KeyStop = INDEX_NONE;
    if (Pages)
    {
        Pages->SetActiveWidgetIndex(bCredits ? 1 : 0);
    }
    if (SettingsHeading)
    {
        SettingsHeading->SetChosen(!bCredits);
    }
    if (CreditsHeading)
    {
        CreditsHeading->SetChosen(bCredits);
    }
}

// ------------------------------------------------------------------------------------------------ what it is made of
UTextBlock* UShiftSettingsWidget::MakeWriting(const TCHAR* PartName, const TCHAR* Face, float Size, int32 LetterSpacing, const FLinearColor& Color, const FText& Words)
{
    UTextBlock* Writing = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(PartName));
    Writing->SetFont(ShiftSettingsLook::MakeFont(Face, Size, LetterSpacing));
    Writing->SetColorAndOpacity(FSlateColor(Color));
    Writing->SetText(Words);
    Writing->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Writing;
}

UImage* UShiftSettingsWidget::MakeRule(const TCHAR* PartName, float Length)
{
    // T_SettingsRule: a hairline that fades toward both ends, two pixels high
    UImage* Rule = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(PartName));
    if (UTexture2D* RuleArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsRule")))
    {
        ShiftSettingsLook::SetPicture(Rule, RuleArt, FVector2D(Length, 2.0));
        const FLinearColor& Light = ShiftSettingsLook::LightColor;
        Rule->SetColorAndOpacity(FLinearColor(Light.R, Light.G, Light.B, 0.9f));
        Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    else
    {
        Rule->SetVisibility(ESlateVisibility::Collapsed);
    }
    return Rule;
}

void UShiftSettingsWidget::AddCaption(UVerticalBox* To, const TCHAR* PartName, const FText& Words)
{
    const FLinearColor& Light = ShiftSettingsLook::LightColor;
    UTextBlock* Caption = MakeWriting(PartName, TEXT("Syne-SemiBold"), 9.5f, 320, FLinearColor(Light.R, Light.G, Light.B, 0.85f), Words);
    if (UVerticalBoxSlot* CaptionSlot = To->AddChildToVerticalBox(Caption))
    {
        CaptionSlot->SetPadding(FMargin(ShiftSettingsLook::RowInset, 4.f, 0.f, 8.f));
    }
}

void UShiftSettingsWidget::AddRow(UVerticalBox* To, UShiftSettingsRow* Row, const FText& RowLabel)
{
    Row->SetLabel(RowLabel);
    const int32 Stop = Rows.Add(Row);
    Row->OnPointed.BindUObject(this, &UShiftSettingsWidget::HandleRowPointed, Stop);
    if (UVerticalBoxSlot* RowSlot = To->AddChildToVerticalBox(Row))
    {
        RowSlot->SetHorizontalAlignment(HAlign_Fill);
    }
}

void UShiftSettingsWidget::AddGap(UVerticalBox* To, const TCHAR* PartName, float Height)
{
    USpacer* Gap = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), FName(PartName));
    Gap->SetSize(FVector2D(1.0, Height));
    To->AddChildToVerticalBox(Gap);
}

void UShiftSettingsWidget::BuildTree()
{
    UCanvasPanel* Screen = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsScreen"));
    Screen->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = Screen;
    const FAnchors Whole(0.f, 0.f, 1.f, 1.f);

    // ---- what is behind the screen goes soft ...
    Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("SettingsBlur"));
    Blur->SetVisibility(ESlateVisibility::HitTestInvisible);
    Blur->SetBlurStrength(0.f);
    if (UCanvasPanelSlot* BlurSlot = Screen->AddChildToCanvas(Blur))
    {
        BlurSlot->SetAnchors(Whole);
        BlurSlot->SetOffsets(FMargin(0.f));
    }

    // ---- ... and dark. This is also what a click beside the plate meets, so nothing under the screen is clicked.
    Scrim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SettingsScrim"));
    Scrim->SetColorAndOpacity(FLinearColor(ScrimColor.R, ScrimColor.G, ScrimColor.B, 0.f));
    Scrim->SetVisibility(ESlateVisibility::Visible);
    if (UCanvasPanelSlot* ScrimSlot = Screen->AddChildToCanvas(Scrim))
    {
        ScrimSlot->SetAnchors(Whole);
        ScrimSlot->SetOffsets(FMargin(0.f));
    }

    // ---- the plate: in the middle of the screen, as large as what is on it
    Plate = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SettingsPlate"));
    Plate->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Plate->SetRenderOpacity(0.f);       // it comes up: Native Tick
    if (UCanvasPanelSlot* PlateSlot = Screen->AddChildToCanvas(Plate))
    {
        PlateSlot->SetAnchors(FAnchors(0.5f, 0.5f));
        PlateSlot->SetAlignment(FVector2D(0.5, 0.5));
        PlateSlot->SetPosition(FVector2D::ZeroVector);
        PlateSlot->SetAutoSize(true);
    }
    auto AddPlateLayer = [this](const TCHAR* LayerName) -> UImage*
    {
        UImage* Layer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(LayerName));
        Layer->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* LayerSlot = Plate->AddChildToOverlay(ShiftSettingsLook::FrameBox(WidgetTree, Layer)))
        {
            LayerSlot->SetHorizontalAlignment(HAlign_Fill);
            LayerSlot->SetVerticalAlignment(VAlign_Fill);
        }
        return Layer;
    };
    // T_SettingsPanel is drawn 240 x 240 and cut in nine: 40 from the left, the right and the foot, 150 from the top
    // (its sheen lies in the upper part and keeps its height). Its border is cut 40 from every side.
    UImage* Glass = AddPlateLayer(TEXT("SettingsGlass"));
    if (UTexture2D* GlassArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsPanel")))
    {
        ShiftSettingsLook::SetBox(Glass, GlassArt, FVector2D(240.0, 240.0), FMargin(40.f / 240.f, 150.f / 240.f, 40.f / 240.f, 40.f / 240.f));
        Glass->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, PlateAlpha));
    }
    else
    {
        Glass->SetColorAndOpacity(FLinearColor(0.012f, 0.016f, 0.03f, PlateAlpha));     // no picture: plain dark glass
    }
    Glass->SetVisibility(ESlateVisibility::Visible);        // a click on the plate is not a click beside it
    UImage* Border = AddPlateLayer(TEXT("SettingsBorder"));
    if (UTexture2D* BorderArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsPanel_Rim")))
    {
        ShiftSettingsLook::SetBox(Border, BorderArt, FVector2D(240.0, 240.0), FMargin(40.f / 240.f));
        const FLinearColor& Light = ShiftSettingsLook::LightColor;
        Border->SetColorAndOpacity(FLinearColor(Light.R, Light.G, Light.B, 0.8f));
    }
    else
    {
        Border->SetVisibility(ESlateVisibility::Collapsed);
    }

    UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsBody"));
    Body->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (UOverlaySlot* BodySlot = Plate->AddChildToOverlay(Body))
    {
        BodySlot->SetHorizontalAlignment(HAlign_Fill);
        BodySlot->SetVerticalAlignment(VAlign_Fill);
        BodySlot->SetPadding(SettingsPlateInside);
    }

    // ---- at the top: the two pages by name. The one that shows is bright and has a line under it.
    UHorizontalBox* Head = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SettingsHead"));
    Head->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto AddHeading = [this, Head](const TCHAR* PartName, const FText& Words, float GapBefore) -> UShiftSettingsButton*
    {
        UShiftSettingsButton* Heading = WidgetTree->ConstructWidget<UShiftSettingsButton>(UShiftSettingsButton::StaticClass(), FName(PartName));
        Heading->Setup(true, FVector2D(0.0, SettingsHeadingHeight));
        Heading->SetWord(Words);
        Heading->OnPointed.BindUObject(this, &UShiftSettingsWidget::HandleButtonPointed);
        if (UHorizontalBoxSlot* HeadingSlot = Head->AddChildToHorizontalBox(Heading))
        {
            HeadingSlot->SetPadding(FMargin(GapBefore, 0.f, 0.f, 0.f));
        }
        return Heading;
    };
    SettingsHeading = AddHeading(TEXT("HeadingSettings"), NSLOCTEXT("Shift", "SettingsHeading", "SETTINGS"), 0.f);
    SettingsHeading->OnPressed.BindUObject(this, &UShiftSettingsWidget::HandleSettingsHeading);
    CreditsHeading = AddHeading(TEXT("HeadingCredits"), NSLOCTEXT("Shift", "CreditsHeading", "CREDITS"), SettingsHeadingGap);
    CreditsHeading->OnPressed.BindUObject(this, &UShiftSettingsWidget::HandleCreditsHeading);
    if (UVerticalBoxSlot* HeadSlot = Body->AddChildToVerticalBox(Head))
    {
        HeadSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
    }
    if (UVerticalBoxSlot* RuleSlot = Body->AddChildToVerticalBox(MakeRule(TEXT("SettingsRuleTop"), PageWidth)))
    {
        RuleSlot->SetHorizontalAlignment(HAlign_Fill);
        RuleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
    }

    // ---- the pages: one shows. Both get the same room, so the plate keeps its size when the page turns.
    USizeBox* PageFrame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SettingsPageFrame"));
    PageFrame->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    PageFrame->SetWidthOverride(PageWidth);
    PageFrame->SetMinDesiredHeight(PageHeight);
    Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("SettingsPages"));
    Pages->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Pages->AddChild(BuildSettingsPage());
    Pages->AddChild(BuildCreditsPage());
    PageFrame->AddChild(Pages);
    Body->AddChildToVerticalBox(PageFrame);

    // ---- at the foot: which keys do what, and BACK
    if (UVerticalBoxSlot* RuleSlot = Body->AddChildToVerticalBox(MakeRule(TEXT("SettingsRuleFoot"), PageWidth)))
    {
        RuleSlot->SetHorizontalAlignment(HAlign_Fill);
        RuleSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 16.f));
    }
    UHorizontalBox* Foot = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SettingsFoot"));
    Foot->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    UTextBlock* Keys = MakeWriting(TEXT("SettingsKeys"), TEXT("Syne-SemiBold"), 9.5f, 300, FLinearColor(1.f, 1.f, 1.f, 0.42f),
                                   NSLOCTEXT("Shift", "SettingsKeys", "ESC  BACK        TAB  PAGE"));
    if (UHorizontalBoxSlot* KeysSlot = Foot->AddChildToHorizontalBox(Keys))
    {
        KeysSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        KeysSlot->SetVerticalAlignment(VAlign_Center);
        KeysSlot->SetPadding(FMargin(ShiftSettingsLook::RowInset, 0.f, 0.f, 0.f));
    }
    BackButton = WidgetTree->ConstructWidget<UShiftSettingsButton>(UShiftSettingsButton::StaticClass(), TEXT("SettingsBack"));
    BackButton->Setup(false, FVector2D(160.0, 48.0));
    BackButton->SetWord(NSLOCTEXT("Shift", "SettingsBack", "BACK"));
    BackButton->OnPressed.BindUObject(this, &UShiftSettingsWidget::HandleBackPressed);
    BackButton->OnPointed.BindUObject(this, &UShiftSettingsWidget::HandleButtonPointed);
    if (UHorizontalBoxSlot* BackSlot = Foot->AddChildToHorizontalBox(BackButton))
    {
        BackSlot->SetVerticalAlignment(VAlign_Center);
        BackSlot->SetPadding(FMargin(0.f, 0.f, ShiftSettingsLook::RowInset, 0.f));
    }
    Body->AddChildToVerticalBox(Foot);

    // ---- its sounds: the title screen's own, which are in the game's SoundBanks already
    PointSound = LoadObject<UAkAudioEvent>(nullptr, TEXT("/Game/WwiseAudio/Play_ui_hover.Play_ui_hover"));
    PressSound = LoadObject<UAkAudioEvent>(nullptr, TEXT("/Game/WwiseAudio/Play_ui_click_settings.Play_ui_click_settings"));

    // ---- and what the Effects and the Voice slider let the player hear. Loaded now, so that the SoundBank a sample
    // is in has come by the time a slider is moved.
    EffectsSampleSound = LoadSample(EffectsSample);
    VoiceSampleSound = LoadSample(VoiceSample);

    // ---- the page it opens on
    Pages->SetActiveWidgetIndex(bCredits ? 1 : 0);
    SettingsHeading->SetChosen(!bCredits);
    CreditsHeading->SetChosen(bCredits);
    ShownBefore = -1.f;
}

UWidget* UShiftSettingsWidget::BuildSettingsPage()
{
    UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsPage"));
    Page->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    const UShiftSettings* Settings = UShiftSettings::Get(this);

    // ---- loudness
    AddCaption(Page, TEXT("CaptionAudio"), NSLOCTEXT("Shift", "SettingsAudio", "AUDIO"));
    auto AddSlider = [this, Page, Settings](const TCHAR* PartName, const FText& RowLabel, EShiftVolume Which) -> UShiftSliderRow*
    {
        UShiftSliderRow* Slider = WidgetTree->ConstructWidget<UShiftSliderRow>(UShiftSliderRow::StaticClass(), FName(PartName));
        Slider->SetValue(Settings ? Settings->GetVolume(Which) : 1.f);
        Slider->OnChanged.BindUObject(this, &UShiftSettingsWidget::HandleVolumeChanged, Which);
        Slider->OnReleased.BindUObject(this, &UShiftSettingsWidget::HandleVolumeReleased, Which);
        AddRow(Page, Slider, RowLabel);
        return Slider;
    };
    MusicRow = AddSlider(TEXT("RowMusic"), NSLOCTEXT("Shift", "SettingsMusic", "Music"), EShiftVolume::Music);
    EffectsRow = AddSlider(TEXT("RowEffects"), NSLOCTEXT("Shift", "SettingsEffects", "Effects"), EShiftVolume::Effects);
    VoiceRow = AddSlider(TEXT("RowVoice"), NSLOCTEXT("Shift", "SettingsVoice", "Voice"), EShiftVolume::Voice);

    // ---- the picture
    AddGap(Page, TEXT("GapDisplay"), 16.f);
    AddCaption(Page, TEXT("CaptionDisplay"), NSLOCTEXT("Shift", "SettingsDisplay", "DISPLAY"));
    WindowRow = WidgetTree->ConstructWidget<UShiftChoiceRow>(UShiftChoiceRow::StaticClass(), TEXT("RowWindow"));
    WindowRow->SetOptions({ NSLOCTEXT("Shift", "SettingsFullscreen", "Fullscreen"), NSLOCTEXT("Shift", "SettingsWindowed", "Window") });
    WindowRow->SetChoice((Settings && !Settings->IsFullscreen()) ? 1 : 0);
    WindowRow->OnChanged.BindUObject(this, &UShiftSettingsWidget::HandleWindowChanged);
    AddRow(Page, WindowRow.Get(), NSLOCTEXT("Shift", "SettingsWindow", "Window"));

    QualityRow = WidgetTree->ConstructWidget<UShiftChoiceRow>(UShiftChoiceRow::StaticClass(), TEXT("RowQuality"));
    QualityRow->SetOptions({ NSLOCTEXT("Shift", "SettingsLow", "Low"), NSLOCTEXT("Shift", "SettingsMedium", "Medium"),
                             NSLOCTEXT("Shift", "SettingsHigh", "High"), NSLOCTEXT("Shift", "SettingsEpic", "Epic") });
    const int32 Quality = Settings ? Settings->GetQuality() : 3;
    QualityRow->SetChoice(Quality < 0 ? 3 : Quality);      // levels set apart by hand show as the highest until one is picked
    QualityRow->OnChanged.BindUObject(this, &UShiftSettingsWidget::HandleQualityChanged);
    AddRow(Page, QualityRow.Get(), NSLOCTEXT("Shift", "SettingsQuality", "Quality"));

    VSyncRow = WidgetTree->ConstructWidget<UShiftSwitchRow>(UShiftSwitchRow::StaticClass(), TEXT("RowVSync"));
    VSyncRow->SetOn(Settings && Settings->IsVSync());
    VSyncRow->OnChanged.BindUObject(this, &UShiftSettingsWidget::HandleVSyncChanged);
    AddRow(Page, VSyncRow.Get(), NSLOCTEXT("Shift", "SettingsVSync", "Vertical sync"));

    // ---- what is saved
    AddGap(Page, TEXT("GapProgress"), 16.f);
    AddCaption(Page, TEXT("CaptionProgress"), NSLOCTEXT("Shift", "SettingsProgress", "PROGRESS"));
    ProgressRow = WidgetTree->ConstructWidget<UShiftActionRow>(UShiftActionRow::StaticClass(), TEXT("RowProgress"));
    ProgressRow->SetWord(NSLOCTEXT("Shift", "SettingsReset", "RESET"));
    ProgressRow->OnChanged.BindUObject(this, &UShiftSettingsWidget::HandleResetPressed);
    AddRow(Page, ProgressRow.Get(), UShiftProgress::Describe());
    return Page;
}

UWidget* UShiftSettingsWidget::BuildCreditsPage()
{
    const UShiftCredits* Credits = GetDefault<UShiftCredits>();
    const FString Game = Credits->GameName.IsEmpty() ? FString(TEXT("Lumen Shift")) : Credits->GameName;
    const int32 Year = Credits->ReleaseYear > 0 ? Credits->ReleaseYear : 2026;
    const FLinearColor& Light = ShiftSettingsLook::LightColor;
    const FLinearColor RoleColor(Light.R, Light.G, Light.B, 0.85f);

    UHorizontalBox* Page = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CreditsPage"));
    Page->SetVisibility(ESlateVisibility::HitTestInvisible);

    // ---- left: the game, and who made it (DefaultGame.ini, see ShiftCredits)
    UVerticalBox* Makers = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CreditsMakers"));
    if (UVerticalBoxSlot* GameSlot = Makers->AddChildToVerticalBox(
            MakeWriting(TEXT("CreditsGame"), TEXT("Italiana-Regular"), 27.f, 0, ShiftSettingsLook::WritingColor, FText::FromString(Game.ToUpper()))))
    {
        GameSlot->SetPadding(FMargin(ShiftSettingsLook::RowInset, 2.f, 0.f, 10.f));
    }
    if (UVerticalBoxSlot* RuleSlot = Makers->AddChildToVerticalBox(MakeRule(TEXT("CreditsRule"), 300.f)))
    {
        RuleSlot->SetHorizontalAlignment(HAlign_Left);
        RuleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
    }
    for (int32 Entry = 0; Entry < Credits->People.Num(); ++Entry)
    {
        const FShiftCredit& Person = Credits->People[Entry];
        if (!Person.Role.IsEmpty())
        {
            UTextBlock* Role = MakeWriting(*FString::Printf(TEXT("CreditsRole%d"), Entry), TEXT("Syne-SemiBold"), 9.5f, 300, RoleColor, FText::FromString(Person.Role.ToUpper()));
            if (UVerticalBoxSlot* RoleSlot = Makers->AddChildToVerticalBox(Role))
            {
                RoleSlot->SetPadding(FMargin(ShiftSettingsLook::RowInset, 0.f, 0.f, 5.f));
            }
        }
        UTextBlock* Who = MakeWriting(*FString::Printf(TEXT("CreditsName%d"), Entry), TEXT("Syne-Medium"), 15.f, 0, ShiftSettingsLook::WritingColor, FText::FromString(Person.Name));
        if (UVerticalBoxSlot* WhoSlot = Makers->AddChildToVerticalBox(Who))
        {
            WhoSlot->SetPadding(FMargin(ShiftSettingsLook::RowInset, 0.f, 0.f, 18.f));
        }
    }
    if (UHorizontalBoxSlot* MakersSlot = Page->AddChildToHorizontalBox(Makers))
    {
        MakersSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }

    // ---- right: what the game is made with. The notices are the wording their owners ask for; only the year and the
    // game's name are filled in.
    USizeBox* MadeWithFrame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CreditsMadeWithFrame"));
    MadeWithFrame->SetWidthOverride(SettingsCreditsRight);
    UVerticalBox* MadeWith = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CreditsMadeWith"));
    MadeWithFrame->AddChild(MadeWith);
    Page->AddChildToHorizontalBox(MadeWithFrame);

    // The Powered by Wwise logo, as Audiokinetic gives it out: black lettering, so it stands on a white card and is
    // not recolored. T_PoweredByWwise is their picture scaled to the size it is shown at.
    if (UTexture2D* LogoArt = ShiftSettingsLook::LoadPicture(TEXT("T_PoweredByWwise")))
    {
        USizeBox* CardFrame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CreditsCardFrame"));
        CardFrame->SetWidthOverride(static_cast<float>(SettingsCardSize.X));
        CardFrame->SetHeightOverride(static_cast<float>(SettingsCardSize.Y));
        UOverlay* Card = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CreditsCard"));
        CardFrame->AddChild(Card);
        UImage* Paper = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CreditsPaper"));
        if (UTexture2D* PaperArt = ShiftSettingsLook::LoadPicture(TEXT("T_CreditsPlate")))
        {
            ShiftSettingsLook::SetBox(Paper, PaperArt, FVector2D(64.0, 64.0), FMargin(0.25f));       // cut in nine, 16 from every side
        }
        if (UOverlaySlot* PaperSlot = Card->AddChildToOverlay(ShiftSettingsLook::FrameBox(WidgetTree, Paper)))
        {
            PaperSlot->SetHorizontalAlignment(HAlign_Fill);
            PaperSlot->SetVerticalAlignment(VAlign_Fill);
        }
        UImage* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CreditsWwise"));
        ShiftSettingsLook::SetPicture(Logo, LogoArt, SettingsLogoSize);
        if (UOverlaySlot* LogoSlot = Card->AddChildToOverlay(Logo))
        {
            LogoSlot->SetHorizontalAlignment(HAlign_Center);
            LogoSlot->SetVerticalAlignment(VAlign_Center);
        }
        if (UVerticalBoxSlot* CardSlot = MadeWith->AddChildToVerticalBox(CardFrame))
        {
            CardSlot->SetHorizontalAlignment(HAlign_Left);
            CardSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 14.f));
        }
    }

    auto AddNotice = [this, MadeWith](const TCHAR* PartName, const FString& Words, float Strength, float GapAfter)
    {
        // In the face and nearly the size of the settings page's rows. (They were Tenor Sans at 9.5: too thin and too
        // small to read on a screen that is not full size.)
        UTextBlock* Notice = MakeWriting(PartName, TEXT("Syne-Medium"), SettingsNoticeSize, 0, FLinearColor(1.f, 1.f, 1.f, Strength), FText::FromString(Words));
        Notice->SetAutoWrapText(true);
        if (UVerticalBoxSlot* NoticeSlot = MadeWith->AddChildToVerticalBox(Notice))
        {
            NoticeSlot->SetHorizontalAlignment(HAlign_Fill);
            NoticeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, GapAfter));
        }
    };
    // Audiokinetic (audiokinetic.com/resources/credits): this line, its last year the year the game comes out
    AddNotice(TEXT("CreditsWwiseLine"),
              FString::Printf(TEXT("Powered by Wwise \u00A9 2006 \u2013 %d Audiokinetic Inc. All rights reserved."), Year), 0.95f, 14.f);
    // Epic Games (the Unreal Engine EULA, for a product that has credits): these notices, with the game's name and the year
    AddNotice(TEXT("CreditsUnrealLine"),
              FString::Printf(TEXT("%s uses Unreal\u00AE Engine. Unreal\u00AE is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere."), *Game), 0.8f, 6.f);
    AddNotice(TEXT("CreditsUnrealCopyright"),
              FString::Printf(TEXT("Unreal\u00AE Engine, Copyright 1998 \u2013 %d, Epic Games, Inc. All rights reserved."), Year), 0.8f, 14.f);
    // the type faces, all three under the SIL Open Font License
    AddNotice(TEXT("CreditsFaces"),
              TEXT("Set in Italiana by Santiago Orozco, Syne by Bonjour Monde and Lucas Descroix, and Tenor Sans by Denis Masharov, used under the SIL Open Font License 1.1."), 0.8f, 0.f);
    return Page;
}

// ------------------------------------------------------------------------------------------------ every frame
void UShiftSettingsWidget::ApplyShown(float Eased)
{
    if (Blur)
    {
        Blur->SetBlurStrength(BlurStrength * Eased);
    }
    if (Scrim)
    {
        Scrim->SetColorAndOpacity(FLinearColor(ScrimColor.R, ScrimColor.G, ScrimColor.B, ScrimColor.A * Eased));
    }
    if (Plate)
    {
        Plate->SetRenderOpacity(Eased);
        Plate->SetRenderTranslation(FVector2D(0.f, (1.f - Eased) * SettingsRise));
    }
}

void UShiftSettingsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!Plate || bFinished)
    {
        return;
    }
    const float Step = FMath::Min(InDeltaTime, 0.1f);        // a hitch must not swallow the way in

    // ---- it comes up, and goes the same way
    Shown = FMath::FInterpConstantTo(Shown, bClosing ? 0.f : 1.f, Step, 1.f / FMath::Max(OpenSeconds, 0.02f));
    if (Shown != ShownBefore)
    {
        ShownBefore = Shown;
        ApplyShown(ShiftSettingsLook::Ease(Shown));
    }
    if (bClosing)
    {
        if (Shown <= 0.f)
        {
            Finish();
        }
        return;
    }

    // ---- RESET takes its question back after a while
    if (ResetArmed > 0.f)
    {
        ResetArmed -= Step;
        if (ResetArmed <= 0.f)
        {
            DisarmReset();
        }
    }

    if (!FSlateApplication::IsInitialized())
    {
        return;
    }
    FSlateApplication& App = FSlateApplication::Get();

    // ---- the mouse takes over from the keys as soon as it moves
    const FVector2D Mouse = App.GetCursorPos();
    if (bCursorKnown && bByKeys && FVector2D::DistSquared(Mouse, LastCursor) > 4.0)
    {
        ClearKeys();
    }
    LastCursor = Mouse;
    bCursorKnown = true;

    // ---- the keyboard is this screen's for as long as it is up
    if (App.IsActive() && !HasAnyUserFocus() && !HasFocusedDescendants())
    {
        SetKeyboardFocus();
    }
}

// ------------------------------------------------------------------------------------------------ the mouse
FReply UShiftSettingsWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    // What gets here was taken by nothing on the plate. Beside the plate it means: back.
    if (!bClosing && Plate && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        const FVector2D Where = InMouseEvent.GetScreenSpacePosition();
        if (!Plate->GetCachedGeometry().IsUnderLocation(Where))
        {
            HandleBackPressed();
        }
    }
    return FReply::Handled();       // never on to what is under the screen
}

FReply UShiftSettingsWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ the keys
int32 UShiftSettingsWidget::NumStops() const
{
    return Rows.Num() + 1;      // the rows, then BACK
}

int32 UShiftSettingsWidget::FirstStop() const
{
    return bCredits ? Rows.Num() : 0;       // the credits page has nothing to set: only BACK
}

UShiftSettingsRow* UShiftSettingsWidget::RowAt(int32 Stop) const
{
    return Rows.IsValidIndex(Stop) ? Rows[Stop].Get() : nullptr;
}

void UShiftSettingsWidget::SetKeys(int32 Stop)
{
    for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
    {
        if (Rows[RowIndex])
        {
            Rows[RowIndex]->SetKeyed(RowIndex == Stop);
        }
    }
    if (BackButton)
    {
        BackButton->SetKeyed(Stop == Rows.Num());
    }
    KeyStop = Stop;
    bByKeys = Stop != INDEX_NONE;
}

void UShiftSettingsWidget::ClearKeys()
{
    // the rows go dark; where the keys were is remembered, so they go on from there
    const int32 Remembered = KeyStop;
    SetKeys(INDEX_NONE);
    KeyStop = Remembered;
}

void UShiftSettingsWidget::MoveKeys(int32 Direction)
{
    const int32 First = FirstStop();
    const int32 Last = NumStops() - 1;
    int32 Next = Direction > 0 ? First : Last;
    if (KeyStop >= First && KeyStop <= Last)
    {
        const int32 Count = Last - First + 1;
        Next = First + (KeyStop - First + (Direction > 0 ? 1 : -1) + Count) % Count;
    }
    DisarmReset();
    SetKeys(Next);
    Sound(PointSound);
}

FReply UShiftSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    const bool bBack = Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right;
    const bool bTurn = Key == EKeys::Tab || Key == EKeys::Q || Key == EKeys::E || Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder;
    const bool bDown = Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down;
    const bool bUp = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up;
    const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left;
    const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right;
    const bool bPress = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
    if (!(bBack || bTurn || bDown || bUp || bLeft || bRight || bPress))
    {
        return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
    }
    if (bClosing)
    {
        return FReply::Handled();
    }
    const bool bHeld = InKeyEvent.IsRepeat();
    if (bBack)
    {
        if (!bHeld)
        {
            HandleBackPressed();
        }
    }
    else if (bTurn)
    {
        if (!bHeld)
        {
            ShowCredits(!bCredits);
            Sound(PressSound);
        }
    }
    else if (bDown || bUp)
    {
        MoveKeys(bDown ? 1 : -1);
    }
    else if (bLeft || bRight)
    {
        // on the row the keys are on, or the one under the cursor. A held key goes on moving a slider.
        UShiftSettingsRow* Row = RowAt(KeyStop);
        if (Row && (bByKeys || Row->IsPointed()))
        {
            Row->Nudge(bRight ? 1 : -1);
        }
    }
    else if (!bHeld)
    {
        if (!bByKeys)
        {
            MoveKeys(1);        // the keys were on nothing yet: now they are on the first row
        }
        else if (KeyStop == Rows.Num())
        {
            HandleBackPressed();
        }
        else if (UShiftSettingsRow* Row = RowAt(KeyStop))
        {
            Row->Press();
        }
    }
    return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ what the rows say
void UShiftSettingsWidget::Sound(UAkAudioEvent* Event) const
{
    APlayerController* Player = GetOwningPlayer();
    if (!Event || !Player)
    {
        return;
    }
    // At the camera, and on no actor. The Wwise integration traces from the camera to an actor that sounds and takes
    // loudness off for what stands in between (see Begin Line in ShiftLevelDirector.cpp). The player's controller
    // stays where the level started, so in a room a sound posted on it could come out muffled or not at all.
    const FVector Ear = Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : Player->GetFocalLocation();
    UAkGameplayStatics::PostEventAtLocation(Event, Ear, FRotator::ZeroRotator, Player);
}

UAkAudioEvent* UShiftSettingsWidget::LoadSample(const FSoftObjectPath& Path) const
{
    if (Path.IsNull())
    {
        return nullptr;
    }
    UAkAudioEvent* Sample = Cast<UAkAudioEvent>(Path.TryLoad());
    if (!Sample)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the settings screen finds no Wwise event at %s, so that slider plays no sample."), *Path.ToString());
    }
    else if (Sample->IsInfinite)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: %s never ends, so the settings screen does not use it as a slider's sample."), *Sample->GetName());
        Sample = nullptr;
    }
    return Sample;
}

void UShiftSettingsWidget::PlaySample(EShiftVolume Which)
{
    // Music has none: it is playing, and is heard at its new loudness as the slider moves.
    const bool bVoice = Which == EShiftVolume::Voice;
    UAkAudioEvent* Sample = bVoice ? VoiceSampleSound.Get() : Which == EShiftVolume::Effects ? EffectsSampleSound.Get() : nullptr;
    if (!Sample)
    {
        return;
    }
    // One at a time. A sample that is still sounding is itself heard at the new loudness, so it is left to finish:
    // a line is not begun again at every step of the slider.
    double& Over = bVoice ? VoiceSampleOver : EffectsSampleOver;
    const double Now = FPlatformTime::Seconds();
    if (Now < Over)
    {
        return;
    }
    Sound(Sample);
    const float Length = Sample->MaximumDuration > 0.f ? Sample->MaximumDuration : (bVoice ? SettingsVoiceSampleLength : SettingsEffectsSampleLength);
    Over = Now + Length + (bVoice ? SettingsVoiceSampleGap : SettingsEffectsSampleGap);
}

void UShiftSettingsWidget::HandleRowPointed(int32 Stop)
{
    if (bByKeys)
    {
        ClearKeys();
    }
    KeyStop = Stop;
    Sound(PointSound);
}

void UShiftSettingsWidget::HandleButtonPointed()
{
    if (bByKeys)
    {
        ClearKeys();
    }
    Sound(PointSound);
}

void UShiftSettingsWidget::HandleVolumeChanged(EShiftVolume Which)
{
    const UShiftSliderRow* Slider = Which == EShiftVolume::Music ? MusicRow.Get() : Which == EShiftVolume::Effects ? EffectsRow.Get() : VoiceRow.Get();
    UShiftSettings* Settings = UShiftSettings::Get(this);
    if (Slider && Settings)
    {
        Settings->SetVolume(Which, Slider->GetValue());
    }
    PlaySample(Which);      // heard while the slider moves ...
}

void UShiftSettingsWidget::HandleVolumeReleased(EShiftVolume Which)
{
    PlaySample(Which);      // ... and once more where it is let go, if the sample has ended by then
}

void UShiftSettingsWidget::HandleWindowChanged()
{
    UShiftSettings* Settings = UShiftSettings::Get(this);
    if (Settings && WindowRow)
    {
        Settings->SetFullscreen(WindowRow->GetChoice() == 0);
    }
    Sound(PressSound);
}

void UShiftSettingsWidget::HandleQualityChanged()
{
    UShiftSettings* Settings = UShiftSettings::Get(this);
    if (Settings && QualityRow)
    {
        Settings->SetQuality(QualityRow->GetChoice());
    }
    Sound(PressSound);
}

void UShiftSettingsWidget::HandleVSyncChanged()
{
    UShiftSettings* Settings = UShiftSettings::Get(this);
    if (Settings && VSyncRow)
    {
        Settings->SetVSync(VSyncRow->IsOn());
    }
    Sound(PressSound);
}

void UShiftSettingsWidget::DisarmReset()
{
    ResetArmed = 0.f;
    if (ProgressRow)
    {
        ProgressRow->SetWord(NSLOCTEXT("Shift", "SettingsReset", "RESET"));
        ProgressRow->SetWordColor(ShiftSettingsLook::WritingColor);
    }
}

void UShiftSettingsWidget::HandleResetPressed()
{
    if (!ProgressRow || !UShiftProgress::HasProgress())
    {
        return;     // nothing to throw away
    }
    Sound(PressSound);
    if (ResetArmed <= 0.f)
    {
        // the first press only asks
        ResetArmed = SettingsResetSeconds;
        ProgressRow->SetWord(NSLOCTEXT("Shift", "SettingsSure", "SURE?"));
        ProgressRow->SetWordColor(ShiftSettingsLook::AmberColor);
        return;
    }
    UShiftProgress::ForgetEverything();
    bProgressReset = true;
    DisarmReset();
    ProgressRow->SetLabel(UShiftProgress::Describe());
}

void UShiftSettingsWidget::HandleSettingsHeading()
{
    if (bCredits)
    {
        ShowCredits(false);
        Sound(PressSound);
    }
}

void UShiftSettingsWidget::HandleCreditsHeading()
{
    if (!bCredits)
    {
        ShowCredits(true);
        Sound(PressSound);
    }
}

void UShiftSettingsWidget::HandleBackPressed()
{
    if (!bClosing)
    {
        Sound(PressSound);
        Close();
    }
}
