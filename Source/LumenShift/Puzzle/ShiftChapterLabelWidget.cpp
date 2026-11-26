#include "ShiftChapterLabelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"

UShiftChapterLabelWidget::UShiftChapterLabelWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    CaptionFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Fonts/Syne-SemiBold_Font.Syne-SemiBold_Font")));
    NumeralFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Fonts/Italiana-Regular_Font.Italiana-Regular_Font")));
    TitleFont = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Fonts/Syne-Medium_Font.Syne-Medium_Font")));
    Caption = FText::FromString(TEXT("CHAPTER"));
}

FSlateFontInfo UShiftChapterLabelWidget::MakeFont(const TSoftObjectPtr<UObject>& FontAsset, float Size, int32 LetterSpacing) const
{
    FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(Size));
    if (const UObject* Asset = FontAsset.LoadSynchronous())
    {
        Font = FSlateFontInfo(Asset, Size);
    }
    Font.LetterSpacing = LetterSpacing;
    return Font;
}

TSharedRef<SWidget> UShiftChapterLabelWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftChapterLabelWidget::BuildTree()
{
    SetVisibility(ESlateVisibility::HitTestInvisible);

    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LabelRoot"));
    WidgetTree->RootWidget = RootCanvas;

    const FAnchors TopLeft(0.f, 0.f, 0.f, 0.f);
    const FAnchors BottomLeft(0.f, 1.f, 0.f, 1.f);
    const FAnchors Middle(0.5f, 0.5f, 0.5f, 0.5f);

    auto Place = [this, RootCanvas](const TCHAR* Name, const FSlateFontInfo& Font, const FLinearColor& Color, const FAnchors& Anchors,
                                    const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size, bool bAutoSize) -> UTextBlock*
    {
        UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(Name));
        Text->SetFont(Font);
        Text->SetColorAndOpacity(FSlateColor(Color));
        Text->SetText(FText::GetEmpty());
        if (UCanvasPanelSlot* TextSlot = RootCanvas->AddChildToCanvas(Text))
        {
            TextSlot->SetAnchors(Anchors);
            TextSlot->SetAlignment(Alignment);
            TextSlot->SetPosition(Position);
            TextSlot->SetSize(Size);
            TextSlot->SetAutoSize(bAutoSize);
        }
        return Text;
    };

    // from the top: the word, the numeral. From the foot: the status or the note, and on it the title (it may wrap: it
    // grows upward from its last line, so it always sits on the line under it).
    CaptionText = Place(TEXT("Caption"), MakeFont(CaptionFont, 30.f, 320), TextColor, TopLeft, FVector2D(0.0, 0.0), FVector2D(54.0, 60.0), FVector2D(450.0, 40.0), true);
    NumeralText = Place(TEXT("Numeral"), MakeFont(NumeralFont, 250.f), TextColor, TopLeft, FVector2D(0.0, 0.0), FVector2D(46.0, 80.0), FVector2D(450.0, 300.0), true);
    TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
    TitleText->SetFont(MakeFont(TitleFont, 36.f));
    TitleText->SetColorAndOpacity(FSlateColor(TextColor));
    TitleText->SetAutoWrapText(true);
    USizeBox* TitleBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TitleBox"));
    TitleBox->SetWidthOverride(452.f);
    TitleBox->AddChild(TitleText);
    if (UCanvasPanelSlot* TitleSlot = RootCanvas->AddChildToCanvas(TitleBox))
    {
        TitleSlot->SetAnchors(BottomLeft);
        TitleSlot->SetAlignment(FVector2D(0.0, 1.0));
        TitleSlot->SetPosition(FVector2D(54.0, -104.0));
        TitleSlot->SetAutoSize(true);
    }
    NoteText = Place(TEXT("Note"), MakeFont(CaptionFont, 24.f, 200), NoteColor, BottomLeft, FVector2D(0.0, 1.0), FVector2D(54.0, -58.0), FVector2D(452.0, 36.0), true);
    // a small tab: one word, in the middle
    WordText = Place(TEXT("Word"), MakeFont(CaptionFont, 46.f, 260), TextColor, Middle, FVector2D(0.5, 0.5), FVector2D(0.0, 0.0), FVector2D(600.0, 60.0), true);

    Apply();
}

void UShiftChapterLabelWidget::Apply()
{
    auto Show = [](UWidget* Widget, bool bOn)
    {
        Widget->SetVisibility(bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    };
    const bool bChapter = !bWordOnly;
    if (CaptionText)
    {
        CaptionText->SetText(Caption);
        Show(CaptionText, bChapter);
    }
    if (NumeralText)
    {
        NumeralText->SetText(FText::AsNumber(Number));
        Show(NumeralText, bChapter);
    }
    if (TitleText)
    {
        TitleText->SetText(Title);
        Show(TitleText, bChapter && !Title.IsEmpty());
    }
    if (NoteText)
    {
        // the note, while there is one; else the status
        const bool bNote = !Note.IsEmpty();
        const FText& Line = bNote ? Note : Status;
        NoteText->SetText(Line);
        NoteText->SetColorAndOpacity(FSlateColor(bNote ? NoteColor : StatusColor));
        Show(NoteText, bChapter && !Line.IsEmpty());
    }
    if (WordText)
    {
        WordText->SetText(Word);
        Show(WordText, bWordOnly);
    }
}

void UShiftChapterLabelWidget::SetChapter(int32 InNumber, const FText& InTitle)
{
    bWordOnly = false;
    Number = InNumber;
    Title = InTitle;
    Apply();
}

void UShiftChapterLabelWidget::SetWord(const FText& InWord)
{
    bWordOnly = true;
    Word = InWord;
    Apply();
}

void UShiftChapterLabelWidget::SetStatus(const FText& InStatus)
{
    Status = InStatus;
    Apply();
}

void UShiftChapterLabelWidget::SetNote(const FText& InNote)
{
    Note = InNote;
    Apply();
}
