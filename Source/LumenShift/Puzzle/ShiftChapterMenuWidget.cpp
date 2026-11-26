#include "ShiftChapterMenuWidget.h"

#include "Algo/Sort.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ShiftChapterLabelWidget.h"
#include "ShiftChapterPane.h"

namespace
{
    // The art is drawn by textures/ChapterMenuUI/make_chapter_menu_ui.py (in D:\lumenshift) at twice these sizes and
    // imported into /Game/UI/ChapterMenu by the setup script.
    constexpr float HaloReach = 32.f;       // the hover picture is this much larger than the pane all round
    constexpr float GleamWidth = 240.f;     // how wide the gleam's picture is drawn
    // How large ShiftChapterLabelWidget writes a tab's word, in pixels: its font's size is 46 (its Build Tree), and a
    // font size is points at 96 to the inch, so Slate draws it a third larger. (Until 2026-11-12 this stood at 46, and
    // a tab's word came out 26.7 px for a Tab Word of 20: TITLE SCREEN was as wide as its tab.)
    constexpr float WordDrawn = 46.f * 4.f / 3.f;

    const FAnchors AnchorFill(0.f, 0.f, 1.f, 1.f);
    const FAnchors AnchorLeftEdge(0.f, 0.f, 0.f, 1.f);
    const FAnchors AnchorMiddle(0.5f, 0.5f, 0.5f, 0.5f);

    float EaseInOut(float Value)
    {
        const float T = FMath::Clamp(Value, 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }

    UTexture2D* LoadArt(const FString& Path)
    {
        UTexture2D* Art = LoadObject<UTexture2D>(nullptr, *Path);
        if (!Art)
        {
            UE_LOG(LogTemp, Warning, TEXT("Shift: the chapter menu has no %s (run the setup script: it imports SourceAssets/UI/ChapterMenu)."), *Path);
        }
        return Art;
    }
}

// ------------------------------------------------------------------------------------------------ one card
void UShiftChapterCardWidget::Setup(AShiftChapterPane* InPane, const FShiftPaneLook& InLook, const FVector2D& InSize)
{
    Pane = InPane;
    Look = InLook;
    CardSize = InSize;
    bTab = Pane && Pane->Kind != EShiftPaneKind::Chapter;
    if (Pane)
    {
        const float Pale = FMath::Clamp(Look.Pale, 0.f, 1.f);
        LightColor = FLinearColor(FMath::Lerp(Pane->Hue.R, 1.f, Pale), FMath::Lerp(Pane->Hue.G, 1.f, Pale), FMath::Lerp(Pane->Hue.B, 1.f, Pale), 1.f);
    }
}

TSharedRef<SWidget> UShiftChapterCardWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

UImage* UShiftChapterCardWidget::AddLayer(const TCHAR* LayerName, UTexture2D* Art, float Outset)
{
    UImage* Layer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(LayerName));
    if (Art)
    {
        Layer->SetBrushFromTexture(Art, false);
    }
    // only the glass itself meets the cursor (Build Tree makes it Visible): not the halo, which is larger than the pane
    Layer->SetVisibility(Art ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* LayerSlot = Glass->AddChildToCanvas(Layer))
    {
        LayerSlot->SetAnchors(AnchorFill);
        LayerSlot->SetOffsets(FMargin(-Outset));
    }
    return Layer;
}

void UShiftChapterCardWidget::BuildTree()
{
    Glass = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Glass"));
    Glass->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = Glass;

    const int32 PaneNumber = Pane ? Pane->Number : 0;
    UTexture2D* FillArt = bTab ? LoadArt(TEXT("/Game/UI/ChapterMenu/T_MenuTab.T_MenuTab"))
                               : LoadArt(FString::Printf(TEXT("/Game/UI/ChapterMenu/T_ChapterPane_%d.T_ChapterPane_%d"), PaneNumber, PaneNumber));
    UTexture2D* HoverArt = bTab ? LoadArt(TEXT("/Game/UI/ChapterMenu/T_MenuTab_Hover.T_MenuTab_Hover"))
                                : LoadArt(TEXT("/Game/UI/ChapterMenu/T_ChapterPane_Hover.T_ChapterPane_Hover"));
    UTexture2D* RimArt = bTab ? LoadArt(TEXT("/Game/UI/ChapterMenu/T_MenuTab_Rim.T_MenuTab_Rim"))
                              : LoadArt(TEXT("/Game/UI/ChapterMenu/T_ChapterPane_Rim.T_ChapterPane_Rim"));
    bFillArt = FillArt != nullptr;

    // ---- the glass. It is what the cursor meets, with or without its picture.
    Fill = AddLayer(TEXT("Fill"), FillArt, 0.f);
    Fill->SetVisibility(ESlateVisibility::Visible);

    // ---- what hover adds, and the border's light, both in the pane's color
    HoverLight = AddLayer(TEXT("HoverLight"), HoverArt, HaloReach);
    HoverLight->SetColorAndOpacity(LightColor);
    HoverLight->SetRenderOpacity(0.f);
    Rim = AddLayer(TEXT("Rim"), RimArt, 0.f);
    Rim->SetColorAndOpacity(LightColor);

    // ---- the gleam: panes only. It is cut off at the pane's border; its picture fades out before the corners.
    if (!bTab)
    {
        if (UTexture2D* GlintArt = LoadArt(TEXT("/Game/UI/ChapterMenu/T_Glass_Glint.T_Glass_Glint")))
        {
            UCanvasPanel* GlintClip = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GlintClip"));
            GlintClip->SetVisibility(ESlateVisibility::HitTestInvisible);
            GlintClip->SetClipping(EWidgetClipping::ClipToBounds);
            if (UCanvasPanelSlot* ClipSlot = Glass->AddChildToCanvas(GlintClip))
            {
                ClipSlot->SetAnchors(AnchorFill);
                ClipSlot->SetOffsets(FMargin(0.f));
            }
            Glint = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Glint"));
            Glint->SetBrushFromTexture(GlintArt, false);
            Glint->SetRenderOpacity(0.f);
            if (UCanvasPanelSlot* GlintSlot = GlintClip->AddChildToCanvas(Glint))
            {
                // at the left border, as tall as the pane: left, top, width, bottom
                GlintSlot->SetAnchors(AnchorLeftEdge);
                GlintSlot->SetOffsets(FMargin(0.f, 0.f, GleamWidth, 0.f));
            }
        }
    }

    // ---- the writing: the 3D pane's own label, laid out for as many pixels as it is there and scaled to the card
    Writing = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Writing"));
    Writing->SetVisibility(ESlateVisibility::HitTestInvisible);
    Writing->SetStretch(EStretch::ScaleToFit);
    USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LabelBox"));
    FVector2D LabelPixels = Pane ? Pane->LabelPixels : FVector2D(560.0, 1000.0);
    if (bTab)
    {
        // A tab's word is always written Word Drawn large. Its box has the card's shape and is as much larger than the
        // card as it takes for the word to come out Tab Word large once the box is scaled to the card.
        LabelPixels = CardSize * static_cast<double>(WordDrawn / FMath::Max(Look.TabWord, 1.f));
    }
    LabelBox->SetWidthOverride(static_cast<float>(LabelPixels.X));
    LabelBox->SetHeightOverride(static_cast<float>(LabelPixels.Y));
    Label = WidgetTree->ConstructWidget<UShiftChapterLabelWidget>(UShiftChapterLabelWidget::StaticClass(), TEXT("Label"));
    LabelBox->AddChild(Label);
    Writing->AddChild(LabelBox);
    if (UCanvasPanelSlot* WritingSlot = Glass->AddChildToCanvas(Writing))
    {
        WritingSlot->SetAnchors(AnchorFill);
        WritingSlot->SetOffsets(FMargin(0.f));
    }
    if (Pane)
    {
        if (bTab)
        {
            Label->SetWord(Pane->Title);
        }
        else
        {
            Label->SetChapter(Pane->Number, Pane->Title);
        }
        // a chapter that is not built: the whole pane fainter
        Glass->SetRenderOpacity(Pane->bBuilt ? 1.f : FMath::Clamp(Look.NotBuilt, 0.f, 1.f));
    }

    ShownHover = 0.f;
    ApplyHover(0.f);
}

void UShiftChapterCardWidget::ApplyHover(float Eased)
{
    if (!Glass)
    {
        return;
    }
    const float Scale = 1.f + (Look.HoverScale - 1.f) * Eased;
    Glass->SetRenderScale(FVector2D(Scale, Scale));
    Glass->SetRenderTranslation(FVector2D(0.f, -Look.HoverLift * Eased));
    if (Fill)
    {
        const float Bright = FMath::Lerp(Look.FillRest, 1.f, Eased);
        if (bFillArt)
        {
            Fill->SetColorAndOpacity(FLinearColor(Bright, Bright, Bright, Look.FillAlpha));
        }
        else
        {
            // no picture in the project: plain dark glass in the pane's color
            Fill->SetColorAndOpacity(FLinearColor(LightColor.R * 0.12f * Bright, LightColor.G * 0.12f * Bright, LightColor.B * 0.12f * Bright, Look.FillAlpha));
        }
    }
    if (HoverLight)
    {
        HoverLight->SetRenderOpacity(Look.HoverLight * Eased);
    }
    if (Rim)
    {
        Rim->SetRenderOpacity(FMath::Lerp(Look.RimRest, 1.f, Eased));
    }
    if (Writing)
    {
        Writing->SetRenderOpacity(FMath::Lerp(Look.WritingRest, 1.f, Eased));
    }
}

void UShiftChapterCardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!IsValid(Pane) || !Glass)
    {
        return;
    }

    // ---- the look follows the pane, so one chosen with the keys lights up too
    const bool bLit = Pane->IsHovered();
    if (bLit && !bWasLit && Glint)
    {
        GleamTime = 0.f;        // the gleam sets out
    }
    bWasLit = bLit;
    HoverNow = FMath::FInterpConstantTo(HoverNow, bLit ? 1.f : 0.f, InDeltaTime, 1.f / FMath::Max(Look.HoverSeconds, 0.02f));
    if (HoverNow != ShownHover)
    {
        ShownHover = HoverNow;
        ApplyHover(EaseInOut(HoverNow));
    }

    // ---- the gleam crosses once: in over the first quarter of its way, out over the last
    if (Glint && GleamTime >= 0.f)
    {
        GleamTime += InDeltaTime;
        const float Way = GleamTime / FMath::Max(Look.GleamSeconds, 0.05f);
        if (Way >= 1.f)
        {
            GleamTime = -1.f;
            Glint->SetRenderOpacity(0.f);
        }
        else
        {
            const float Strength = FMath::Clamp(FMath::Min(Way, 1.f - Way) / 0.27f, 0.f, 1.f);
            Glint->SetRenderOpacity(Look.Gleam * Strength);
            Glint->SetRenderTranslation(FVector2D(FMath::Lerp(-GleamWidth, static_cast<float>(CardSize.X), Way), 0.f));
        }
    }

    // ---- the line under the title: the pane says what stands there now
    if (Label && !bTab)
    {
        bool bIsNote = false;
        const FText Line = Pane->GetLine(bIsNote);
        if (!bLineShown || bIsNote != bShownNote || !Line.EqualTo(ShownLine))
        {
            bLineShown = true;
            bShownNote = bIsNote;
            ShownLine = Line;
            if (bIsNote)
            {
                Label->SetNote(Line);
            }
            else
            {
                Label->SetNote(FText::GetEmpty());
                Label->SetStatus(Line);
            }
        }
    }
}

void UShiftChapterCardWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    if (IsValid(Pane))
    {
        Pane->SetPointed(true);
    }
}

void UShiftChapterCardWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    if (IsValid(Pane))
    {
        Pane->SetPointed(false);
    }
}

FReply UShiftChapterCardWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (IsValid(Pane) && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        APlayerController* Player = GetOwningPlayer();
        if (!Player && GetWorld())
        {
            Player = GetWorld()->GetFirstPlayerController();
        }
        // Handled: the same click must not reach the director as well, or the pane is picked twice
        Pane->Choose(Player);
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

// ------------------------------------------------------------------------------------------------ the screen
TSharedRef<SWidget> UShiftChapterMenuWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftChapterMenuWidget::BuildTree()
{
    // It covers the screen and must not swallow a click meant for the stage (the ghost light).
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);

    MenuRoot = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MenuRoot"));
    MenuRoot->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    MenuRoot->SetRenderOpacity(0.f);        // it comes up with the picture: Native Tick
    ShownOpacity = 0.f;
    WidgetTree->RootWidget = MenuRoot;

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    TArray<AShiftChapterPane*> Chapters;
    TArray<AShiftChapterPane*> Tabs;
    for (TActorIterator<AShiftChapterPane> It(World); It; ++It)
    {
        if (It->Kind == EShiftPaneKind::Chapter)
        {
            Chapters.Add(*It);
        }
        else
        {
            Tabs.Add(*It);
        }
    }
    Algo::Sort(Chapters, [](const AShiftChapterPane* A, const AShiftChapterPane* B) { return A->Number < B->Number; });
    Algo::Sort(Tabs, [](const AShiftChapterPane* A, const AShiftChapterPane* B) { return A->Number < B->Number; });

    // ---- the page: a row of panes, under its middle the small tabs, all of it in the middle of the screen
    const float PaneWidth = static_cast<float>(PaneSize.X);
    const float PaneHeight = static_cast<float>(PaneSize.Y);
    const float TabWide = FMath::Max(Look.TabWidth, 1.f);
    const float TabTall = FMath::Max(Look.TabHeight, 1.f);
    const int32 PaneCount = Chapters.Num();
    const int32 TabCount = Tabs.Num();
    const float RowWidth = PaneCount > 0 ? PaneCount * PaneWidth + (PaneCount - 1) * Gap : 0.f;
    const float RowHeight = PaneCount > 0 ? PaneHeight : 0.f;
    const float TabsWidth = TabCount > 0 ? TabCount * TabWide + (TabCount - 1) * Look.TabGap : 0.f;
    const float TabsTop = PaneCount > 0 ? RowHeight + Look.TabsBelow : 0.f;
    const float PageHeight = TabCount > 0 ? TabsTop + TabTall : RowHeight;
    const float Top = -0.5f * PageHeight;

    auto Place = [this](AShiftChapterPane* ForPane, const FVector2D& At, const FVector2D& CardSize)
    {
        UShiftChapterCardWidget* Card = WidgetTree->ConstructWidget<UShiftChapterCardWidget>(
            UShiftChapterCardWidget::StaticClass(), FName(*FString::Printf(TEXT("Card_%d"), ForPane->Number)));
        Card->Setup(ForPane, Look, CardSize);
        if (UCanvasPanelSlot* CardSlot = MenuRoot->AddChildToCanvas(Card))
        {
            CardSlot->SetAnchors(AnchorMiddle);
            CardSlot->SetAlignment(FVector2D::ZeroVector);
            CardSlot->SetPosition(At);
            CardSlot->SetSize(CardSize);
            CardSlot->SetAutoSize(false);
        }
        // from here on the card draws the pane and says where the cursor is
        ForPane->SetDrawnByWidget(true);
        Cards.Add(Card);
    };
    for (int32 Index = 0; Index < PaneCount; ++Index)
    {
        Place(Chapters[Index], FVector2D(-0.5f * RowWidth + Index * (PaneWidth + Gap), Top), FVector2D(PaneWidth, PaneHeight));
    }
    for (int32 Index = 0; Index < TabCount; ++Index)
    {
        Place(Tabs[Index], FVector2D(-0.5f * TabsWidth + Index * (TabWide + Look.TabGap), Top + TabsTop), FVector2D(TabWide, TabTall));
    }
    UE_LOG(LogTemp, Log, TEXT("Shift: the chapter menu's widget draws %d panes and %d tabs."), PaneCount, TabCount);
}

void UShiftChapterMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!MenuRoot)
    {
        return;
    }
    // The fade at the start and the fade after a pick are camera fades, which do not cover widgets.
    const float Opacity = 1.f - FMath::Clamp(AShiftMenuDirector::GetMenuFade(this), 0.f, 1.f);
    if (Opacity != ShownOpacity)
    {
        ShownOpacity = Opacity;
        MenuRoot->SetRenderOpacity(Opacity);
    }
}
