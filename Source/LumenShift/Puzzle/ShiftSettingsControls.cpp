#include "ShiftSettingsControls.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "ShiftSettingsLook.h"
#include "Styling/CoreStyle.h"

namespace
{
    // ---- a row's parts, in pixels of a 1080-high screen. The art is drawn for these (make_settings_ui.py).
    constexpr float SettingsRailWidth = 320.f;          // a slider's groove
    constexpr float SettingsRailHeight = 10.f;
    constexpr float SettingsRailReach = 14.f;           // a click this far beyond either end of the groove still takes the bead
    constexpr float SettingsNumberWidth = 44.f;         // the number right of the groove, and the gap before it
    constexpr float SettingsNumberGap = 16.f;
    constexpr float SettingsLightPad = 8.f;             // the glow round the light in the groove
    constexpr float SettingsKnobSize = 48.f;            // the bead's picture; the bead in it is 24 across
    constexpr float SettingsHaloSize = 64.f;
    constexpr float SettingsStep = 0.05f;               // Left and Right move a slider this far
    constexpr float SettingsArrowSize = 20.f;
    constexpr float SettingsSwitchWidth = 46.f;         // a switch's bed
    constexpr float SettingsSwitchHeight = 24.f;
    constexpr float SettingsSwitchKnob = 40.f;          // the bead on a switch: the slider's, smaller
    constexpr float SettingsButtonReach = 24.f;         // a button's halo reaches this far beyond its plate
    constexpr float SettingsLitSeconds = 0.16f;         // from resting to lit

    const FAnchors SettingsAnchorFill(0.f, 0.f, 1.f, 1.f);
    const FAnchors SettingsAnchorLeft(0.f, 0.5f, 0.f, 0.5f);
    const FAnchors SettingsAnchorRight(1.f, 0.5f, 1.f, 0.5f);
    const FAnchors SettingsAnchorCentre(0.5f, 0.5f, 0.5f, 0.5f);
}

// ------------------------------------------------------------------------------------------------ what they share
UTexture2D* ShiftSettingsLook::LoadPicture(const TCHAR* Name)
{
    const FString Path = FString::Printf(TEXT("/Game/UI/Settings/%s.%s"), Name, Name);
    UTexture2D* Picture = LoadObject<UTexture2D>(nullptr, *Path);
    if (!Picture)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the settings screen has no %s (run the setup script: it imports SourceAssets/UI/Settings)."), *Path);
    }
    return Picture;
}

void ShiftSettingsLook::SetPicture(UImage* Image, UTexture2D* Picture, const FVector2D& Units)
{
    if (Image && Picture)
    {
        Image->SetBrush(UWidgetBlueprintLibrary::MakeBrushFromTexture(Picture, FMath::RoundToInt(static_cast<float>(Units.X)), FMath::RoundToInt(static_cast<float>(Units.Y))));
    }
}

void ShiftSettingsLook::SetBox(UImage* Image, UTexture2D* Picture, const FVector2D& Units, const FMargin& Cut)
{
    if (Image && Picture)
    {
        // the brush at the picture's own size: that is the size Slate takes the cut from (see Frame Box)
        FSlateBrush Brush = UWidgetBlueprintLibrary::MakeBrushFromTexture(Picture, 0, 0);
        Brush.DrawAs = ESlateBrushDrawType::Box;
        Brush.Margin = Cut;
        Image->SetBrush(Brush);
        if (FMath::Abs(Picture->GetSizeX() - ArtScale * Units.X) > 1.0 || FMath::Abs(Picture->GetSizeY() - ArtScale * Units.Y) > 1.0)
        {
            UE_LOG(LogTemp, Warning, TEXT("Shift: %s is %d x %d, and the settings screen takes it for %.0f x %.0f at %.0f to the unit: its cut will be off."),
                *Picture->GetName(), Picture->GetSizeX(), Picture->GetSizeY(), Units.X, Units.Y, ArtScale);
        }
    }
}

UWidget* ShiftSettingsLook::FrameBox(UWidgetTree* Tree, UImage* Image)
{
    if (!Tree || !Image)
    {
        return Image;
    }
    UCanvasPanel* Frame = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(*(Image->GetName() + TEXT("Frame"))));
    Frame->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (UCanvasPanelSlot* ImageSlot = Frame->AddChildToCanvas(Image))
    {
        // from the frame's upper left corner to Art Scale times its width and height
        ImageSlot->SetAnchors(FAnchors(0.f, 0.f, ArtScale, ArtScale));
        ImageSlot->SetOffsets(FMargin(0.f));
    }
    // and drawn that much smaller, from the same corner: it shows exactly as large as the frame
    Image->SetRenderTransformPivot(FVector2D::ZeroVector);
    Image->SetRenderScale(FVector2D(1.0 / ArtScale, 1.0 / ArtScale));
    return Frame;
}

FSlateFontInfo ShiftSettingsLook::MakeFont(const TCHAR* Face, float Size, int32 LetterSpacing)
{
    FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(Size));
    const FString Path = FString::Printf(TEXT("/Game/Fonts/%s_Font.%s_Font"), Face, Face);
    if (const UObject* Asset = LoadObject<UObject>(nullptr, *Path))
    {
        Font = FSlateFontInfo(Asset, Size);
    }
    Font.LetterSpacing = LetterSpacing;
    return Font;
}

float ShiftSettingsLook::Ease(float Value)
{
    const float T = FMath::Clamp(Value, 0.f, 1.f);
    return T * T * (3.f - 2.f * T);
}

// ------------------------------------------------------------------------------------------------ a button
void UShiftSettingsButton::Setup(bool bInBare, const FVector2D& InSize)
{
    bBare = bInBare;
    WantedSize = InSize;
}

TSharedRef<SWidget> UShiftSettingsButton::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftSettingsButton::BuildTree()
{
    USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ButtonFrame"));
    if (WantedSize.X > 0.0)
    {
        Frame->SetWidthOverride(static_cast<float>(WantedSize.X));
    }
    if (WantedSize.Y > 0.0)
    {
        Frame->SetHeightOverride(static_cast<float>(WantedSize.Y));
    }
    WidgetTree->RootWidget = Frame;

    Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ButtonStack"));
    Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Frame->AddChild(Stack);

    // a layer as large as the button, or larger by Outset all round. In a frame when its picture is cut in nine.
    auto AddLayer = [this](const TCHAR* LayerName, float Outset, bool bCut) -> UImage*
    {
        UImage* Layer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(LayerName));
        Layer->SetVisibility(ESlateVisibility::HitTestInvisible);
        UWidget* Laid = bCut ? ShiftSettingsLook::FrameBox(WidgetTree, Layer) : Layer;
        if (UOverlaySlot* LayerSlot = Stack->AddChildToOverlay(Laid))
        {
            LayerSlot->SetHorizontalAlignment(HAlign_Fill);
            LayerSlot->SetVerticalAlignment(VAlign_Fill);
            LayerSlot->SetPadding(FMargin(-Outset));
        }
        return Layer;
    };

    if (bBare)
    {
        // nothing is drawn of it (its color has no opacity): it is what the cursor meets, the word's own box
        Fill = AddLayer(TEXT("ButtonHit"), 0.f, false);
        Fill->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.f));
    }
    else
    {
        // T_SettingsButton and its border are drawn 120 x 56 and cut in nine: 24 from either end, 14 from the top and
        // the foot. So the corners keep their shape on a plate of any size from 48 x 28 up; a plate lower than the
        // picture only loses some of the middle. The halo is drawn 24 larger all round: 168 x 104, cut 48 and 38.
        Halo = AddLayer(TEXT("ButtonHalo"), SettingsButtonReach, true);
        if (UTexture2D* HaloArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsButton_Hover")))
        {
            ShiftSettingsLook::SetBox(Halo, HaloArt, FVector2D(168.0, 104.0), FMargin(48.f / 168.f, 38.f / 104.f, 48.f / 168.f, 38.f / 104.f));
            Halo->SetColorAndOpacity(ShiftSettingsLook::LightColor);
        }
        else
        {
            Halo->SetVisibility(ESlateVisibility::Collapsed);
        }
        Fill = AddLayer(TEXT("ButtonFill"), 0.f, true);
        if (UTexture2D* FillArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsButton")))
        {
            ShiftSettingsLook::SetBox(Fill, FillArt, FVector2D(120.0, 56.0), FMargin(0.2f, 0.25f, 0.2f, 0.25f));
            bFillArt = true;
        }
        Rim = AddLayer(TEXT("ButtonRim"), 0.f, true);
        if (UTexture2D* RimArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsButton_Rim")))
        {
            ShiftSettingsLook::SetBox(Rim, RimArt, FVector2D(120.0, 56.0), FMargin(0.2f, 0.25f, 0.2f, 0.25f));
            Rim->SetColorAndOpacity(ShiftSettingsLook::LightColor);
        }
        else
        {
            Rim->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    Fill->SetVisibility(ESlateVisibility::Visible);        // the one layer the cursor meets: not the halo, which is larger

    WordText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ButtonWord"));
    WordText->SetFont(ShiftSettingsLook::MakeFont(TEXT("Syne-SemiBold"), bBare ? 13.5f : 10.5f, 260));
    WordText->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UOverlaySlot* WordSlot = Stack->AddChildToOverlay(WordText))
    {
        WordSlot->SetHorizontalAlignment(HAlign_Center);
        WordSlot->SetVerticalAlignment(VAlign_Center);
    }

    if (bBare)
    {
        // the line under the chosen heading: two pixels at the foot, as wide as the word
        USizeBox* LineBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ButtonLineBox"));
        LineBox->SetHeightOverride(2.f);
        LineBox->SetVisibility(ESlateVisibility::HitTestInvisible);
        Underline = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ButtonLine"));
        Underline->SetColorAndOpacity(ShiftSettingsLook::LightColor);
        LineBox->AddChild(Underline);
        if (UOverlaySlot* LineSlot = Stack->AddChildToOverlay(LineBox))
        {
            LineSlot->SetHorizontalAlignment(HAlign_Fill);
            LineSlot->SetVerticalAlignment(VAlign_Bottom);
        }
    }

    ApplyWord();
    ApplyLit(0.f);
    bLookDirty = true;
}

void UShiftSettingsButton::SetWord(const FText& InWord)
{
    Word = InWord;
    ApplyWord();
}

void UShiftSettingsButton::SetWordColor(const FLinearColor& InColor)
{
    WordColor = InColor;
    bLookDirty = true;
}

void UShiftSettingsButton::SetChosen(bool bNowChosen)
{
    bChosen = bNowChosen;
    bLookDirty = true;
}

void UShiftSettingsButton::SetKeyed(bool bNowKeyed)
{
    bKeyed = bNowKeyed;
}

void UShiftSettingsButton::ApplyWord()
{
    if (WordText)
    {
        WordText->SetText(Word);
    }
}

void UShiftSettingsButton::ApplyLit(float Eased)
{
    if (!Stack || !WordText)
    {
        return;
    }
    if (bBare)
    {
        // the chosen heading is bright; the other comes up under the cursor
        const float Shown = bChosen ? 1.f : FMath::Lerp(0.42f, 0.82f, Eased);
        WordText->SetColorAndOpacity(FSlateColor(FLinearColor(WordColor.R, WordColor.G, WordColor.B, WordColor.A * Shown)));
        if (Underline)
        {
            Underline->SetRenderOpacity(bChosen ? 0.9f : 0.f);
        }
        return;
    }
    const float Scale = 1.f + 0.02f * Eased;
    Stack->SetRenderScale(FVector2D(Scale, Scale));
    if (Fill)
    {
        const float Bright = FMath::Lerp(0.75f, 1.f, Eased);
        Fill->SetColorAndOpacity(bFillArt ? FLinearColor(Bright, Bright, Bright, 0.88f)
                                          : FLinearColor(0.012f * Bright, 0.016f * Bright, 0.03f * Bright, 0.88f));       // no picture: plain dark glass
    }
    if (Halo)
    {
        Halo->SetRenderOpacity(0.75f * Eased);
    }
    if (Rim)
    {
        Rim->SetRenderOpacity(FMath::Lerp(0.62f, 1.f, Eased));
    }
    WordText->SetColorAndOpacity(FSlateColor(FLinearColor(WordColor.R, WordColor.G, WordColor.B, WordColor.A * FMath::Lerp(0.88f, 1.f, Eased))));
}

void UShiftSettingsButton::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    const float Wanted = IsLit() ? 1.f : 0.f;
    if (LitNow != Wanted || bLookDirty)
    {
        LitNow = FMath::FInterpConstantTo(LitNow, Wanted, InDeltaTime, 1.f / SettingsLitSeconds);
        bLookDirty = false;
        ApplyLit(ShiftSettingsLook::Ease(LitNow));
    }
}

void UShiftSettingsButton::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    bPointed = true;
    OnPointed.ExecuteIfBound();
}

void UShiftSettingsButton::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    bPointed = false;
}

FReply UShiftSettingsButton::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        Press();
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UShiftSettingsButton::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    // Slate hands over the second of two quick clicks as a double click: here it is a click like the first
    return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UShiftSettingsButton::Press()
{
    OnPressed.ExecuteIfBound();
}

// ------------------------------------------------------------------------------------------------ a row
TSharedRef<SWidget> UShiftSettingsRow::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

float UShiftSettingsRow::AreaLeft(float RowWidth) const
{
    return RowWidth - ShiftSettingsLook::RowInset - AreaWidth();
}

UImage* UShiftSettingsRow::AddPart(UCanvasPanel* To, const TCHAR* PartName, const TCHAR* PictureName, const FVector2D& Units,
                                   const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position)
{
    UImage* Part = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(PartName));
    Part->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UTexture2D* Picture = PictureName ? ShiftSettingsLook::LoadPicture(PictureName) : nullptr)
    {
        ShiftSettingsLook::SetPicture(Part, Picture, Units);
    }
    else if (PictureName)
    {
        Part->SetVisibility(ESlateVisibility::Collapsed);       // better nothing than a white box
    }
    if (UCanvasPanelSlot* PartSlot = To->AddChildToCanvas(Part))
    {
        PartSlot->SetAnchors(Anchors);
        PartSlot->SetAlignment(Alignment);
        PartSlot->SetPosition(Position);
        PartSlot->SetSize(Units);
        PartSlot->SetAutoSize(false);
    }
    return Part;
}

UTextBlock* UShiftSettingsRow::AddWriting(UCanvasPanel* To, const TCHAR* PartName, const FSlateFontInfo& Font,
                                          const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position)
{
    UTextBlock* Writing = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(PartName));
    Writing->SetFont(Font);
    Writing->SetColorAndOpacity(FSlateColor(ShiftSettingsLook::WritingColor));
    Writing->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* WritingSlot = To->AddChildToCanvas(Writing))
    {
        WritingSlot->SetAnchors(Anchors);
        WritingSlot->SetAlignment(Alignment);
        WritingSlot->SetPosition(Position);
        WritingSlot->SetAutoSize(true);
    }
    return Writing;
}

void UShiftSettingsRow::BuildTree()
{
    USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RowFrame"));
    Frame->SetHeightOverride(ShiftSettingsLook::RowHeight);
    WidgetTree->RootWidget = Frame;

    RowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RowCanvas"));
    RowCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Frame->AddChild(RowCanvas);

    // ---- the bar of light behind a lit row. It is the one part the cursor meets: the whole row.
    Glow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("RowGlow"));
    if (UTexture2D* GlowArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsRow")))
    {
        ShiftSettingsLook::SetPicture(Glow, GlowArt, FVector2D(256.0, 52.0));
        bGlowArt = true;
    }
    Glow->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.f));
    Glow->SetVisibility(ESlateVisibility::Visible);
    if (UCanvasPanelSlot* GlowSlot = RowCanvas->AddChildToCanvas(Glow))
    {
        GlowSlot->SetAnchors(SettingsAnchorFill);
        GlowSlot->SetOffsets(FMargin(0.f));
    }

    LabelText = AddWriting(RowCanvas, TEXT("RowLabel"), ShiftSettingsLook::MakeFont(TEXT("Syne-Medium"), 13.5f),
                           SettingsAnchorLeft, FVector2D(0.0, 0.5), FVector2D(ShiftSettingsLook::RowInset, 0.0));
    LabelText->SetText(Label);

    // ---- what the row sets, at its right end: as high as the row, Area Width wide
    ControlArea = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RowArea"));
    ControlArea->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (UCanvasPanelSlot* AreaSlot = RowCanvas->AddChildToCanvas(ControlArea))
    {
        AreaSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 1.f));
        AreaSlot->SetAlignment(FVector2D(1.0, 0.0));
        AreaSlot->SetOffsets(FMargin(-ShiftSettingsLook::RowInset, 0.f, AreaWidth(), 0.f));     // where, top, how wide, foot
    }
    BuildControl(ControlArea);
    ShownLit = -1.f;
    TickControl(0.f, 0.f);      // its parts as they are at rest
}

void UShiftSettingsRow::SetLabel(const FText& InLabel)
{
    Label = InLabel;
    if (LabelText)
    {
        LabelText->SetText(Label);
    }
}

void UShiftSettingsRow::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!RowCanvas || !Glow)
    {
        return;
    }
    LitNow = FMath::FInterpConstantTo(LitNow, IsLit() ? 1.f : 0.f, InDeltaTime, 1.f / SettingsLitSeconds);
    const float Eased = ShiftSettingsLook::Ease(LitNow);
    if (LitNow != ShownLit)
    {
        ShownLit = LitNow;
        const FLinearColor& Light = ShiftSettingsLook::LightColor;
        // Its color's opacity, not its render opacity: the row must go on meeting the cursor when the bar is not seen.
        Glow->SetColorAndOpacity(FLinearColor(Light.R, Light.G, Light.B, (bGlowArt ? 0.22f : 0.05f) * Eased));
        if (LabelText)
        {
            const FLinearColor& Ink = ShiftSettingsLook::WritingColor;
            LabelText->SetColorAndOpacity(FSlateColor(FLinearColor(Ink.R, Ink.G, Ink.B, Ink.A * FMath::Lerp(0.9f, 1.f, Eased))));
        }
    }
    TickControl(InDeltaTime, Eased);
}

void UShiftSettingsRow::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    bPointed = true;
    OnPointed.ExecuteIfBound();
}

void UShiftSettingsRow::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    bPointed = false;
}

FReply UShiftSettingsRow::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    // Slate hands over the second of two quick clicks as a double click: on a row it is a click like the first, or
    // every other click on an arrowhead would be lost
    return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

// ------------------------------------------------------------------------------------------------ a slider
float UShiftSliderRow::AreaWidth() const
{
    return SettingsRailWidth + SettingsNumberGap + SettingsNumberWidth;
}

void UShiftSliderRow::BuildControl(UCanvasPanel* InArea)
{
    // ---- the rail: as wide as the groove, as high as the row, at the area's left end. Everything of the slider but
    // its number stands in it, placed by how far along the bead is.
    UCanvasPanel* Rail = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SliderRail"));
    Rail->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* RailSlot = InArea->AddChildToCanvas(Rail))
    {
        RailSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
        RailSlot->SetAlignment(FVector2D::ZeroVector);
        RailSlot->SetOffsets(FMargin(0.f, 0.f, SettingsRailWidth, 0.f));
    }

    // ---- the groove: T_SettingsSlider_Track, 64 x 10, cut in three 16 from either end
    UImage* Groove = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SliderGroove"));
    if (UTexture2D* GrooveArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsSlider_Track")))
    {
        ShiftSettingsLook::SetBox(Groove, GrooveArt, FVector2D(64.0, SettingsRailHeight), FMargin(0.25f, 0.f, 0.25f, 0.f));
    }
    else
    {
        Groove->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f));
    }
    if (UCanvasPanelSlot* GrooveSlot = Rail->AddChildToCanvas(ShiftSettingsLook::FrameBox(WidgetTree, Groove)))
    {
        GrooveSlot->SetAnchors(FAnchors(0.f, 0.5f, 1.f, 0.5f));
        GrooveSlot->SetAlignment(FVector2D(0.5, 0.5));
        GrooveSlot->SetOffsets(FMargin(0.f, 0.f, 0.f, SettingsRailHeight));       // left, where, right, how high
    }

    // ---- the light in it: T_SettingsSlider_Fill, 64 x 26 with its glow, cut in three 20 from either end. It is as
    // long as the whole groove and stands behind a window that ends at the bead, so it is never squeezed.
    LightClip = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SliderLightClip"));
    LightClip->SetClipping(EWidgetClipping::ClipToBounds);
    if (UCanvasPanelSlot* ClipSlot = Rail->AddChildToCanvas(LightClip))
    {
        ClipSlot->SetAnchors(FAnchors(0.f, 0.f, Value, 1.f));
        ClipSlot->SetOffsets(FMargin(-SettingsLightPad, 0.f, 0.f, 0.f));        // the glow round its left end is inside the window
    }
    UImage* LightBar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SliderLight"));
    if (UTexture2D* LightArt = ShiftSettingsLook::LoadPicture(TEXT("T_SettingsSlider_Fill")))
    {
        ShiftSettingsLook::SetBox(LightBar, LightArt, FVector2D(64.0, 26.0), FMargin(20.f / 64.f, 0.f, 20.f / 64.f, 0.f));
        LightBar->SetColorAndOpacity(ShiftSettingsLook::LightColor);
    }
    else
    {
        LightBar->SetColorAndOpacity(FLinearColor(ShiftSettingsLook::LightColor.R, ShiftSettingsLook::LightColor.G, ShiftSettingsLook::LightColor.B, 0.5f));
    }
    if (UCanvasPanelSlot* LightSlot = LightClip->AddChildToCanvas(ShiftSettingsLook::FrameBox(WidgetTree, LightBar)))
    {
        LightSlot->SetAnchors(SettingsAnchorLeft);
        LightSlot->SetAlignment(FVector2D(0.0, 0.5));
        LightSlot->SetPosition(FVector2D::ZeroVector);
        LightSlot->SetSize(FVector2D(SettingsRailWidth + 2.f * SettingsLightPad, SettingsRailHeight + 2.f * SettingsLightPad));
        LightSlot->SetAutoSize(false);
    }

    // ---- the bead and the halo round it while the cursor is on the row or the bead is held
    const FAnchors AtBead(Value, 0.5f);
    KnobHalo = AddPart(Rail, TEXT("SliderHalo"), TEXT("T_SettingsSlider_Halo"), FVector2D(SettingsHaloSize, SettingsHaloSize), AtBead, FVector2D(0.5, 0.5), FVector2D::ZeroVector);
    KnobHalo->SetColorAndOpacity(ShiftSettingsLook::LightColor);
    KnobHalo->SetRenderOpacity(0.f);
    Knob = AddPart(Rail, TEXT("SliderKnob"), TEXT("T_SettingsSlider_Knob"), FVector2D(SettingsKnobSize, SettingsKnobSize), AtBead, FVector2D(0.5, 0.5), FVector2D::ZeroVector);

    // ---- the number, at the area's right end
    ValueText = AddWriting(InArea, TEXT("SliderNumber"), ShiftSettingsLook::MakeFont(TEXT("Syne-Medium"), 13.5f),
                           SettingsAnchorRight, FVector2D(1.0, 0.5), FVector2D::ZeroVector);
    ApplyValue();
}

void UShiftSliderRow::SetValue(float InValue)
{
    Value = FMath::Clamp(InValue, 0.f, 1.f);
    ApplyValue();
}

void UShiftSliderRow::ApplyValue()
{
    if (LightClip)
    {
        if (UCanvasPanelSlot* ClipSlot = Cast<UCanvasPanelSlot>(LightClip->Slot))
        {
            ClipSlot->SetAnchors(FAnchors(0.f, 0.f, Value, 1.f));
        }
    }
    for (UImage* Part : { Knob.Get(), KnobHalo.Get() })
    {
        if (Part)
        {
            if (UCanvasPanelSlot* PartSlot = Cast<UCanvasPanelSlot>(Part->Slot))
            {
                PartSlot->SetAnchors(FAnchors(Value, 0.5f));
            }
        }
    }
    if (ValueText)
    {
        ValueText->SetText(FText::AsNumber(FMath::RoundToInt(Value * 100.f)));
    }
}

void UShiftSliderRow::TakeValue(float NewValue)
{
    // whole hundredths: the number shown is the number kept
    const float Rounded = FMath::RoundToFloat(FMath::Clamp(NewValue, 0.f, 1.f) * 100.f) / 100.f;
    if (Rounded != Value)
    {
        Value = Rounded;
        ApplyValue();
        OnChanged.ExecuteIfBound();
    }
}

void UShiftSliderRow::Nudge(int32 Direction)
{
    if (Direction != 0)
    {
        // onto the next multiple of the step
        const float Steps = Value / SettingsStep;
        const float Next = Direction > 0 ? FMath::FloorToFloat(Steps + 1.001f) : FMath::CeilToFloat(Steps - 1.001f);
        TakeValue(Next * SettingsStep);
        OnReleased.ExecuteIfBound();
    }
}

float UShiftSliderRow::PlaceOf(const FGeometry& Geometry, const FPointerEvent& MouseEvent) const
{
    const FVector2D Local = Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    const FVector2D RowSize = Geometry.GetLocalSize();
    return (static_cast<float>(Local.X) - AreaLeft(static_cast<float>(RowSize.X))) / SettingsRailWidth;
}

FReply UShiftSliderRow::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        const float Place = PlaceOf(InGeometry, InMouseEvent);
        const float Reach = SettingsRailReach / SettingsRailWidth;
        if (Place >= -Reach && Place <= 1.f + Reach)
        {
            // on the groove: the bead comes to the cursor and follows it until the button is let go, wherever it goes
            bDragging = true;
            TakeValue(Place);
            return FReply::Handled().CaptureMouse(TakeWidget());
        }
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UShiftSliderRow::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bDragging)
    {
        if (!InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
        {
            EndDrag();      // the button was let go where this row did not hear of it
            return FReply::Handled().ReleaseMouseCapture();
        }
        TakeValue(PlaceOf(InGeometry, InMouseEvent));
        return FReply::Handled();
    }
    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UShiftSliderRow::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bDragging && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        EndDrag();
        return FReply::Handled().ReleaseMouseCapture();
    }
    return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

void UShiftSliderRow::EndDrag()
{
    if (bDragging)
    {
        bDragging = false;
        OnReleased.ExecuteIfBound();
    }
}

void UShiftSliderRow::TickControl(float DeltaSeconds, float Lit)
{
    HeldNow = FMath::FInterpConstantTo(HeldNow, bDragging ? 1.f : 0.f, DeltaSeconds, 1.f / 0.12f);
    const float GlowWanted = FMath::Max(0.55f * Lit, HeldNow);
    if (GlowWanted != ShownGlow)
    {
        ShownGlow = GlowWanted;
        if (KnobHalo)
        {
            KnobHalo->SetRenderOpacity(GlowWanted);
        }
        if (Knob)
        {
            const float Scale = 1.f + 0.10f * ShiftSettingsLook::Ease(HeldNow);
            Knob->SetRenderScale(FVector2D(Scale, Scale));
        }
    }
}

// ------------------------------------------------------------------------------------------------ a choice
void UShiftChoiceRow::BuildControl(UCanvasPanel* InArea)
{
    // T_SettingsArrow points left; the other one is the same picture turned round
    ArrowBack = AddPart(InArea, TEXT("ChoiceBack"), TEXT("T_SettingsArrow"), FVector2D(SettingsArrowSize, SettingsArrowSize), SettingsAnchorLeft, FVector2D(0.0, 0.5), FVector2D::ZeroVector);
    ArrowOn = AddPart(InArea, TEXT("ChoiceOn"), TEXT("T_SettingsArrow"), FVector2D(SettingsArrowSize, SettingsArrowSize), SettingsAnchorRight, FVector2D(1.0, 0.5), FVector2D::ZeroVector);
    ArrowOn->SetRenderScale(FVector2D(-1.0, 1.0));
    ChoiceText = AddWriting(InArea, TEXT("ChoiceWord"), ShiftSettingsLook::MakeFont(TEXT("Syne-SemiBold"), 10.5f, 200),
                            SettingsAnchorCentre, FVector2D(0.5, 0.5), FVector2D::ZeroVector);
    ApplyChoice();
}

void UShiftChoiceRow::SetOptions(const TArray<FText>& InOptions)
{
    Options = InOptions;
    Choice = Options.Num() > 0 ? FMath::Clamp(Choice, 0, Options.Num() - 1) : 0;
    ApplyChoice();
}

void UShiftChoiceRow::SetChoice(int32 InChoice)
{
    Choice = Options.Num() > 0 ? FMath::Clamp(InChoice, 0, Options.Num() - 1) : 0;
    ApplyChoice();
}

void UShiftChoiceRow::ApplyChoice()
{
    if (ChoiceText)
    {
        ChoiceText->SetText(Options.IsValidIndex(Choice) ? Options[Choice].ToUpper() : FText::GetEmpty());
    }
}

void UShiftChoiceRow::Nudge(int32 Direction)
{
    if (Direction == 0 || Options.Num() < 2)
    {
        return;
    }
    Choice = (Choice + (Direction > 0 ? 1 : -1) + Options.Num()) % Options.Num();
    ApplyChoice();
    OnChanged.ExecuteIfBound();
}

FReply UShiftChoiceRow::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        // the left third of the area is the arrowhead that goes back; everything else goes on
        const FVector2D Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
        const FVector2D RowSize = InGeometry.GetLocalSize();
        const float Along = static_cast<float>(Local.X) - AreaLeft(static_cast<float>(RowSize.X));
        Nudge(Along >= -8.f && Along < AreaWidth() / 3.f ? -1 : 1);
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UShiftChoiceRow::TickControl(float DeltaSeconds, float Lit)
{
    if (Lit != ShownArrows)
    {
        ShownArrows = Lit;
        const float Shown = Options.Num() > 1 ? FMath::Lerp(0.5f, 1.f, Lit) : 0.f;     // one choice is no choice: no arrowheads
        if (ArrowBack)
        {
            ArrowBack->SetRenderOpacity(Shown);
        }
        if (ArrowOn)
        {
            ArrowOn->SetRenderOpacity(Shown);
        }
    }
}

// ------------------------------------------------------------------------------------------------ a switch
void UShiftSwitchRow::BuildControl(UCanvasPanel* InArea)
{
    // the bed at the area's right end; its light is drawn 8 larger all round; the bead on top
    AddPart(InArea, TEXT("SwitchBed"), TEXT("T_SettingsSwitch"), FVector2D(SettingsSwitchWidth, SettingsSwitchHeight), SettingsAnchorRight, FVector2D(1.0, 0.5), FVector2D::ZeroVector);
    Lamp = AddPart(InArea, TEXT("SwitchLamp"), TEXT("T_SettingsSwitch_On"), FVector2D(SettingsSwitchWidth + 16.f, SettingsSwitchHeight + 16.f), SettingsAnchorRight, FVector2D(1.0, 0.5), FVector2D(8.0, 0.0));
    Lamp->SetColorAndOpacity(ShiftSettingsLook::LightColor);
    Knob = AddPart(InArea, TEXT("SwitchKnob"), TEXT("T_SettingsSlider_Knob"), FVector2D(SettingsSwitchKnob, SettingsSwitchKnob), SettingsAnchorRight, FVector2D(0.5, 0.5), FVector2D::ZeroVector);
    OnNow = bOn ? 1.f : 0.f;
    ShownOn = -1.f;
}

void UShiftSwitchRow::SetOn(bool bNowOn)
{
    bOn = bNowOn;
}

void UShiftSwitchRow::Press()
{
    bOn = !bOn;
    OnChanged.ExecuteIfBound();
}

void UShiftSwitchRow::Nudge(int32 Direction)
{
    const bool bWanted = Direction > 0;
    if (Direction != 0 && bWanted != bOn)
    {
        Press();
    }
}

FReply UShiftSwitchRow::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        Press();
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UShiftSwitchRow::TickControl(float DeltaSeconds, float Lit)
{
    OnNow = FMath::FInterpConstantTo(OnNow, bOn ? 1.f : 0.f, DeltaSeconds, 1.f / 0.14f);
    if (OnNow != ShownOn)
    {
        ShownOn = OnNow;
        const float Eased = ShiftSettingsLook::Ease(OnNow);
        if (Lamp)
        {
            Lamp->SetRenderOpacity(Eased);
        }
        if (Knob)
        {
            if (UCanvasPanelSlot* KnobSlot = Cast<UCanvasPanelSlot>(Knob->Slot))
            {
                // the bead's middle: half the bed's height in from the end it lies at
                const float Inset = SettingsSwitchHeight * 0.5f;
                KnobSlot->SetPosition(FVector2D(FMath::Lerp(-(SettingsSwitchWidth - Inset), -Inset, Eased), 0.0));
            }
        }
    }
}

// ------------------------------------------------------------------------------------------------ a button in a row
void UShiftActionRow::BuildControl(UCanvasPanel* InArea)
{
    Button = WidgetTree->ConstructWidget<UShiftSettingsButton>(UShiftSettingsButton::StaticClass(), TEXT("ActionButton"));
    Button->Setup(false, FVector2D(AreaWidth(), 40.0));
    Button->SetWord(Word);
    Button->SetWordColor(WordColor);
    Button->OnPressed.BindUObject(this, &UShiftActionRow::Press);
    if (UCanvasPanelSlot* ButtonSlot = InArea->AddChildToCanvas(Button))
    {
        ButtonSlot->SetAnchors(SettingsAnchorRight);
        ButtonSlot->SetAlignment(FVector2D(1.0, 0.5));
        ButtonSlot->SetPosition(FVector2D::ZeroVector);
        ButtonSlot->SetSize(FVector2D(AreaWidth(), 40.0));
        ButtonSlot->SetAutoSize(false);
    }
}

void UShiftActionRow::SetWord(const FText& InWord)
{
    Word = InWord;
    if (Button)
    {
        Button->SetWord(Word);
    }
}

void UShiftActionRow::SetWordColor(const FLinearColor& InColor)
{
    WordColor = InColor;
    if (Button)
    {
        Button->SetWordColor(WordColor);
    }
}

void UShiftActionRow::Press()
{
    OnChanged.ExecuteIfBound();
}

void UShiftActionRow::TickControl(float DeltaSeconds, float Lit)
{
    // with the keys on the row its button is lit: Enter presses it
    if (Button)
    {
        Button->SetKeyed(IsKeyed());
    }
}
