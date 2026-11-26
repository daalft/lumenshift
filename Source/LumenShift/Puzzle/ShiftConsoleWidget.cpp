#include "ShiftConsoleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "ShiftBoothController.h"
#include "ShiftHuePickerWidget.h"
#include "ShiftLevelDirector.h"
#include "ShiftStageLight.h"
#include "Styling/CoreStyle.h"

namespace
{
    constexpr int32 MaxLightButtons = 9;
    constexpr float KitAspect = 256.f / 1600.f;      // height / width of the hue bar art

    const FLinearColor ConsoleTextColor(0.86f, 0.93f, 1.f, 1.f);
    const FLinearColor ConsoleNameColor(0.55f, 0.90f, 1.f, 1.f);
    const FLinearColor ConsoleButtonIdle(0.05f, 0.06f, 0.08f, 0.85f);
    const FLinearColor ConsoleAmber(1.f, 0.72f, 0.2f, 1.f);

    // Where the visible box starts and ends inside each piece of dialogue art, as a fraction of the image's height.
    // Measured on the PNGs in SourceAssets/UI/Dialogue; what lies outside is the glow around the box.
    constexpr float FrameArtTop = 9.f / 1055.f;
    constexpr float FrameArtBottom = 1044.f / 1055.f;
    constexpr float PanelArtTop = 12.f / 363.f;
    constexpr float PanelArtBottom = 354.f / 363.f;

    UCanvasPanelSlot* PlaceOnCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size, bool bAutoSize = false)
    {
        UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
        if (Slot)
        {
            Slot->SetAnchors(Anchors);
            Slot->SetAlignment(Alignment);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
            Slot->SetAutoSize(bAutoSize);
        }
        return Slot;
    }

    const FAnchors AnchorTopLeft(0.f, 0.f, 0.f, 0.f);
    const FAnchors AnchorBottomLeft(0.f, 1.f, 0.f, 1.f);
    const FAnchors AnchorBottomRight(1.f, 1.f, 1.f, 1.f);
    const FAnchors AnchorBottomCentre(0.5f, 1.f, 0.5f, 1.f);
}

void UShiftIndexButton::HandleClicked()
{
    OnIndexClicked.ExecuteIfBound(Index);
}

UShiftConsoleWidget::UShiftConsoleWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SpectrumTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HuePicker/T_Hue_Spectrum.T_Hue_Spectrum")));
    BorderTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HuePicker/T_Hue_Border.T_Hue_Border")));
    IndicatorTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HuePicker/T_Hue_Indicator.T_Hue_Indicator")));
    LensMaskTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HuePicker/T_Hue_LensMask.T_Hue_LensMask")));
    LensGlassTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/HuePicker/T_Hue_LensGlass.T_Hue_LensGlass")));
    DialoguePanelTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Dialogue/T_Dialogue_Panel.T_Dialogue_Panel")));
    PortraitFrameTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Dialogue/T_Dialogue_PortraitFrame.T_Dialogue_PortraitFrame")));
    PortraitTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Textures/Distant_speaker_behind_frosted_glass.Distant_speaker_behind_frosted_glass")));
    NameFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Fonts/Syne-Bold_Font.Syne-Bold_Font")));
    LineFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Fonts/Syne-Regular_Font.Syne-Regular_Font")));
}

FSlateFontInfo UShiftConsoleWidget::MakeFont(const TSoftObjectPtr<UObject>& FontAsset, float Size) const
{
    if (const UObject* Font = FontAsset.LoadSynchronous())
    {
        return FSlateFontInfo(Font, Size);
    }
    return FCoreStyle::GetDefaultFontStyle("Regular", static_cast<int32>(Size));
}

void UShiftConsoleWidget::SetBooth(AShiftBoothController* InBooth)
{
    Booth = InBooth;
}

TSharedRef<SWidget> UShiftConsoleWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftConsoleWidget::BuildTree()
{
    // The console covers the screen but must not swallow clicks meant for the room.
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);

    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ConsoleRoot"));
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = RootCanvas;

    BuildDialogue(RootCanvas);
    BuildControls(RootCanvas);

    BackToTitleButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BackToTitle"));
    BackToTitleButton->SetVisibility(ESlateVisibility::Collapsed);
    BackToTitleButton->SetBackgroundColor(ConsoleButtonIdle);
    BackToTitleButton->OnClicked.AddDynamic(this, &UShiftConsoleWidget::HandleBackToTitle);
    UTextBlock* BackText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BackToTitleText"));
    BackText->SetText(NSLOCTEXT("Shift", "MusicRoomBack", "Back to title screen"));
    BackText->SetFont(MakeFont(LineFont, 24.f));
    BackText->SetColorAndOpacity(ConsoleTextColor);
    BackToTitleButton->AddChild(BackText);
    PlaceOnCanvas(RootCanvas, BackToTitleButton, AnchorTopLeft, FVector2D::ZeroVector, Margin, FVector2D(300.f, 54.f));
}

void UShiftConsoleWidget::HandleBackToTitle()
{
    if (Booth.IsValid() && Booth->GetMusicConsole())
    {
        Booth->ReturnToTitle();
    }
}

void UShiftConsoleWidget::BuildDialogue(UCanvasPanel* RootCanvas)
{
    DialogueRoot = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DialogueRoot"));
    DialogueRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
    DialogueRoot->SetRenderOpacity(0.f);
    PlaceOnCanvas(RootCanvas, DialogueRoot, AnchorBottomLeft, FVector2D(0.0, 1.0), FVector2D(Margin.X, -Margin.Y), DialogueSize);

    const float Height = static_cast<float>(DialogueSize.Y);
    const float PortraitSize = Height - 12.f;
    const float FrameY = 6.f;
    const float PanelX = PortraitSize + 12.f;
    const float PanelWidth = static_cast<float>(DialogueSize.X) - PanelX;

    // The panel's box is as tall as the portrait frame's box and level with it. For that the panel art is drawn about a
    // quarter taller than it was painted; its border is two or three pixels wide here, so the stretch does not show.
    const float BoxTop = FrameY + PortraitSize * FrameArtTop;
    const float BoxBottom = FrameY + PortraitSize * FrameArtBottom;
    const float PanelHeight = (BoxBottom - BoxTop) / (PanelArtBottom - PanelArtTop);
    const float PanelY = BoxTop - PanelHeight * PanelArtTop;

    if (UTexture2D* Portrait = PortraitTexture.LoadSynchronous())
    {
        UImage* PortraitImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Portrait"));
        PortraitImage->SetBrushFromTexture(Portrait, false);
        PlaceOnCanvas(DialogueRoot, PortraitImage, AnchorTopLeft, FVector2D::ZeroVector, FVector2D(8.f, FrameY + 8.f), FVector2D(PortraitSize - 16.f, PortraitSize - 16.f));
    }
    if (UTexture2D* Frame = PortraitFrameTexture.LoadSynchronous())
    {
        UImage* FrameImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PortraitFrame"));
        FrameImage->SetBrushFromTexture(Frame, false);
        PlaceOnCanvas(DialogueRoot, FrameImage, AnchorTopLeft, FVector2D::ZeroVector, FVector2D(0.f, FrameY), FVector2D(PortraitSize, PortraitSize));
    }

    UImage* PanelImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DialoguePanel"));
    if (UTexture2D* Panel = DialoguePanelTexture.LoadSynchronous())
    {
        PanelImage->SetBrushFromTexture(Panel, false);
    }
    else
    {
        PanelImage->SetColorAndOpacity(FLinearColor(0.02f, 0.02f, 0.05f, 0.8f));
    }
    PlaceOnCanvas(DialogueRoot, PanelImage, AnchorTopLeft, FVector2D::ZeroVector, FVector2D(PanelX, PanelY), FVector2D(PanelWidth, PanelHeight));

    // The line, and nothing else: no name (the portrait says who) and no battery gauge (that is on the terminal screen).
    // It sits in the middle of the box whatever its length: the slot takes the height of the wrapped text and is
    // centred on the box's centre line.
    LineText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Line"));
    LineText->SetFont(MakeFont(LineFont, 17.f));
    LineText->SetColorAndOpacity(FSlateColor(ConsoleTextColor));
    LineText->SetAutoWrapText(true);
    LineArea = FVector2D(PanelWidth - 72.f, BoxBottom - BoxTop - 36.f);

    USizeBox* LineBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LineBox"));
    LineBox->SetWidthOverride(static_cast<float>(LineArea.X));
    LineBox->AddChild(LineText);
    PlaceOnCanvas(DialogueRoot, LineBox, AnchorTopLeft, FVector2D(0.0, 0.5), FVector2D(PanelX + 36.f, (BoxTop + BoxBottom) * 0.5f), LineArea, true);
}

void UShiftConsoleWidget::BuildControls(UCanvasPanel* RootCanvas)
{
    const float PickerHeight = PickerWidth * KitAspect;
    const float RightEdge = -static_cast<float>(Margin.X);
    const float Bottom = -static_cast<float>(Margin.Y);

    // ---- the lens, far right (off by default: the light buttons carry the same color)
    if (UTexture2D* Mask = bShowLens ? LensMaskTexture.LoadSynchronous() : nullptr)
    {
        LensTint = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LensTint"));
        LensTint->SetBrushFromTexture(Mask, false);
        LensTint->SetVisibility(ESlateVisibility::HitTestInvisible);
        PlaceOnCanvas(RootCanvas, LensTint, AnchorBottomRight, FVector2D(1.0, 1.0), FVector2D(RightEdge, Bottom), FVector2D(LensSize, LensSize));
    }
    if (UTexture2D* Glass = bShowLens ? LensGlassTexture.LoadSynchronous() : nullptr)
    {
        UImage* LensGlass = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LensGlass"));
        LensGlass->SetBrushFromTexture(Glass, false);
        LensGlass->SetVisibility(ESlateVisibility::HitTestInvisible);
        PlaceOnCanvas(RootCanvas, LensGlass, AnchorBottomRight, FVector2D(1.0, 1.0), FVector2D(RightEdge, Bottom), FVector2D(LensSize, LensSize));
    }

    // ---- hue picker, left of the lens
    const float PickerRight = bShowLens ? RightEdge - LensSize - 20.f : RightEdge;
    Picker = WidgetTree->ConstructWidget<UShiftHuePickerWidget>(UShiftHuePickerWidget::StaticClass(), TEXT("HuePicker"));
    Picker->SetTextures(SpectrumTexture.LoadSynchronous(), BorderTexture.LoadSynchronous(), IndicatorTexture.LoadSynchronous());
    Picker->OnPickHue.BindUObject(this, &UShiftConsoleWidget::HandlePickHue);
    Picker->OnHoverHue.BindUObject(this, &UShiftConsoleWidget::HandleHoverHue);
    PlaceOnCanvas(RootCanvas, Picker, AnchorBottomRight, FVector2D(1.0, 1.0), FVector2D(PickerRight, Bottom + 4.f), FVector2D(PickerWidth, PickerHeight));

    HeldText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Held"));
    HeldText->SetFont(MakeFont(NameFont, 14.f));
    HeldText->SetColorAndOpacity(FSlateColor(ConsoleNameColor));
    HeldText->SetText(NSLOCTEXT("Shift", "LightJammed", "LIGHT JAMMED"));
    HeldText->SetVisibility(ESlateVisibility::Collapsed);
    PlaceOnCanvas(RootCanvas, HeldText, AnchorBottomRight, FVector2D(0.5, 1.0), FVector2D(PickerRight - PickerWidth * 0.5f, Bottom - PickerHeight - 6.f), FVector2D(200.f, 20.f), true);

    // ---- the plain hint line, centred over the room just above the console
    HintLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Hint"));
    HintLabel->SetFont(MakeFont(LineFont, 22.f));
    HintLabel->SetColorAndOpacity(FSlateColor(ConsoleTextColor));
    HintLabel->SetShadowOffset(FVector2D(1.5, 1.5));
    HintLabel->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
    HintLabel->SetJustification(ETextJustify::Center);
    HintLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
    HintLabel->SetRenderOpacity(0.f);
    PlaceOnCanvas(RootCanvas, HintLabel, AnchorBottomCentre, FVector2D(0.5, 1.0), FVector2D(0.f, -HintHeight), FVector2D(900.f, 30.f), true);

    // ---- light buttons, left of the picker
    LightRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("LightRow"));
    PlaceOnCanvas(RootCanvas, LightRow, AnchorBottomRight, FVector2D(1.0, 1.0), FVector2D(PickerRight - PickerWidth - 28.f, Bottom - (PickerHeight - LightButtonSize) * 0.5f), FVector2D(100.f, LightButtonSize), true);

    for (int32 Index = 0; Index < MaxLightButtons; ++Index)
    {
        USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("LightSlot%d"), Index)));
        Box->SetWidthOverride(LightButtonSize);
        Box->SetHeightOverride(LightButtonSize);
        Box->SetVisibility(ESlateVisibility::Collapsed);

        UShiftIndexButton* Button = WidgetTree->ConstructWidget<UShiftIndexButton>(UShiftIndexButton::StaticClass(), FName(*FString::Printf(TEXT("LightButton%d"), Index)));
        Button->Index = Index;
        Button->OnClicked.AddDynamic(Button, &UShiftIndexButton::HandleClicked);
        Button->OnIndexClicked.BindUObject(this, &UShiftConsoleWidget::HandleLightClicked);
        Button->SetBackgroundColor(ConsoleButtonIdle);

        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*FString::Printf(TEXT("LightLabel%d"), Index)));
        Label->SetFont(MakeFont(NameFont, 18.f));
        Label->SetColorAndOpacity(FSlateColor(ConsoleTextColor));
        Label->SetText(FText::FromString(FString::Printf(TEXT("%02d"), Index + 1)));
        Label->SetVisibility(ESlateVisibility::HitTestInvisible);

        Button->AddChild(Label);
        Box->AddChild(Button);
        if (UHorizontalBoxSlot* RowSlot = LightRow->AddChildToHorizontalBox(Box))
        {
            RowSlot->SetPadding(FMargin(4.f, 0.f));
        }

        LightSlots.Add(Box);
        LightButtons.Add(Button);
        LightLabels.Add(Label);
    }
}

void UShiftConsoleWidget::ShowLine(const FText& Speaker, const FText& Text)
{
    // Speaker is not shown: the box has the portrait and the line, no name.
    if (LineText)
    {
        // The largest size at which the whole line fits on the panel. A long line is set smaller, never cut off.
        const FString Words = Text.ToString();
        const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        FSlateFontInfo Fits = MakeFont(LineFont, 12.f);
        for (const float Size : { 17.f, 16.f, 15.f, 14.f, 13.f, 12.f })
        {
            const FSlateFontInfo Font = MakeFont(LineFont, Size);
            const FVector2D OneLine = Measure->Measure(Words, Font);
            // Words do not break exactly at the edge, so count a line as a little shorter than the panel is wide.
            const int32 Lines = FMath::Max(1, FMath::CeilToInt(OneLine.X / (LineArea.X * 0.93)));
            if (Lines * OneLine.Y <= LineArea.Y)
            {
                Fits = Font;
                break;
            }
        }
        LineText->SetFont(Fits);
        LineText->SetText(Text);
    }
    bLineWanted = true;
}

void UShiftConsoleWidget::HideLine()
{
    bLineWanted = false;
}

void UShiftConsoleWidget::ShowHint(const FText& Text)
{
    if (HintLabel)
    {
        HintLabel->SetText(Text);
    }
    bHintWanted = true;
}

void UShiftConsoleWidget::HideHint()
{
    bHintWanted = false;
}

void UShiftConsoleWidget::HandleLightClicked(int32 Index)
{
    if (AShiftBoothController* Owner = Booth.Get())
    {
        Owner->SelectLight(Index);
    }
}

void UShiftConsoleWidget::SetOnScreenControls(bool bShow)
{
    bOnScreenControls = bShow;
    const ESlateVisibility Wanted = bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
    if (Picker)
    {
        Picker->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    if (LightRow)
    {
        LightRow->SetVisibility(Wanted);
    }
    if (LensTint)
    {
        LensTint->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (!bShow && HeldText)
    {
        // the LIGHT JAMMED note has lost the bar it sat on: it goes just above the console's edge, over the controls
        if (UCanvasPanelSlot* HeldSlot = Cast<UCanvasPanelSlot>(HeldText->Slot))
        {
            HeldSlot->SetPosition(HeldNoteOverConsole);
        }
    }
}

void UShiftConsoleWidget::HandlePickHue(EShiftHue Hue)
{
    if (AShiftBoothController* Owner = Booth.Get())
    {
        Owner->PickHue(Hue);
    }
}

void UShiftConsoleWidget::HandleHoverHue(bool bHovering, EShiftHue Hue)
{
    bHoveringPicker = bHovering;
    HoverHue = Hue;
}

void UShiftConsoleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (BackToTitleButton)
    {
        BackToTitleButton->SetVisibility(Booth.IsValid() && Booth->GetMusicConsole() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }

    // ---- dialogue fades in and out
    DialogueOpacity = FMath::FInterpConstantTo(DialogueOpacity, bLineWanted ? 1.f : 0.f, InDeltaTime, 4.f);
    if (DialogueRoot)
    {
        DialogueRoot->SetRenderOpacity(DialogueOpacity);
    }

    HintOpacity = FMath::FInterpConstantTo(HintOpacity, bHintWanted ? 1.f : 0.f, InDeltaTime, 2.5f);
    if (HintLabel)
    {
        HintLabel->SetRenderOpacity(HintOpacity);
    }
    PulseClock += InDeltaTime;

    AShiftBoothController* Owner = Booth.Get();
    if (!Owner)
    {
        return;
    }
    const AShiftLevelDirector* Director = Owner->GetDirector();

    // ---- palette
    const TArray<EShiftHue> Palette = Owner->GetPalette();
    if (Picker && Palette != ShownPalette)
    {
        ShownPalette = Palette;
        Picker->SetStops(Palette);
    }

    // ---- light buttons
    const int32 NumLights = Owner->GetNumLights();
    for (int32 Index = 0; Index < LightSlots.Num(); ++Index)
    {
        const AShiftStageLight* Light = Owner->GetLight(Index);
        LightSlots[Index]->SetVisibility(Index < NumLights && Light ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!Light)
        {
            continue;
        }
        const bool bSelected = Index == Owner->GetSelectedIndex();
        FLinearColor Color = Light->GetCurrentColor();
        Color = bSelected ? Color : FLinearColor(Color.R * 0.18f + 0.03f, Color.G * 0.18f + 0.03f, Color.B * 0.18f + 0.03f, 0.9f);

        // A button the stuck-player help points to pulses toward white.
        const bool bPulsing = Director && Director->IsLightPulsing(Light);
        float Lift = 0.f;
        if (bPulsing)
        {
            Lift = 0.8f * (0.5f + 0.5f * FMath::Sin(PulseClock * 5.f));
            Color = FLinearColor(FMath::Lerp(Color.R, 1.f, Lift), FMath::Lerp(Color.G, 1.f, Lift), FMath::Lerp(Color.B, 1.f, Lift), 1.f);
        }
        LightButtons[Index]->SetBackgroundColor(Color);

        // A jammed light's number is amber: its color is not yours to change.
        FLinearColor LabelColor = Light->IsJammed() ? ConsoleAmber : ConsoleTextColor;
        if (bSelected || Lift > 0.4f)
        {
            LabelColor = Light->IsJammed() ? FLinearColor(0.25f, 0.12f, 0.f, 1.f) : FLinearColor(0.02f, 0.02f, 0.03f, 1.f);
        }
        LightLabels[Index]->SetText(FText::FromString(FString::Printf(TEXT("%02d"), Light->LightNumber)));
        LightLabels[Index]->SetColorAndOpacity(FSlateColor(LabelColor));
    }

    // ---- picker and lens follow the selected light
    const AShiftStageLight* Selected = Owner->GetSelectedLight();
    if (Picker)
    {
        if (Selected)
        {
            Picker->SetShownHue(Selected->GetCurrentHueDegrees());
        }
        Picker->SetHeld(Selected && Selected->IsLocked());
    }
    if (HeldText)
    {
        // Only a jammed light gets a note, and only with the on-screen controls: the modelled console says it on its
        // own screen. A light the script holds while he crosses says nothing: it just stays put.
        HeldText->SetVisibility(bOnScreenControls && Selected && Selected->IsJammed() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (LensTint)
    {
        // The color the selected light has right now. Pointing at the hue bar changes nothing; only a pick does.
        LensTint->SetColorAndOpacity(Selected ? Selected->GetCurrentColor() : FLinearColor::Black);
    }
}
