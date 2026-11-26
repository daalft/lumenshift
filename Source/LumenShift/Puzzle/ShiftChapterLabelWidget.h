#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "ShiftChapterLabelWidget.generated.h"

class UTextBlock;

/**
 * What is written on a chapter pane: the word CHAPTER, a large numeral, and at the foot the chapter's title with one
 * line under it. That line is the status, which stays ("COMPLETED . REPLAY"), or a note that is only there for a moment
 * ("NOT BUILT YET") and takes the status's place while it shows. Laid out for 560 x 1000 pixels.
 * Set Word makes it the label of a small tab instead: one word in the middle and nothing else.
 * Drawn by a ShiftChapterPane on the face of its glass.
 */
UCLASS()
class UShiftChapterLabelWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UShiftChapterLabelWidget(const FObjectInitializer& ObjectInitializer);

    /** Font assets. Empty or missing = the engine's own face. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TSoftObjectPtr<UObject> CaptionFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TSoftObjectPtr<UObject> NumeralFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TSoftObjectPtr<UObject> TitleFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FText Caption;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FLinearColor TextColor = FLinearColor(1.f, 1.f, 1.f, 0.92f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FLinearColor NoteColor = FLinearColor(1.f, 0.72f, 0.2f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FLinearColor StatusColor = FLinearColor(1.f, 1.f, 1.f, 0.62f);

    void SetChapter(int32 InNumber, const FText& InTitle);

    /** One word in the middle and nothing else: the label of a small tab. */
    void SetWord(const FText& InWord);

    /** The line under the title that stays. Empty takes it away. */
    void SetStatus(const FText& InStatus);

    /** A line that takes the status's place for a moment. Empty brings the status back. */
    void SetNote(const FText& InNote);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    void BuildTree();
    void Apply();
    FSlateFontInfo MakeFont(const TSoftObjectPtr<UObject>& FontAsset, float Size, int32 LetterSpacing = 0) const;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CaptionText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> NumeralText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> TitleText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> NoteText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> WordText;

    int32 Number = 1;
    FText Title;
    FText Status;
    FText Note;
    FText Word;
    bool bWordOnly = false;
};
