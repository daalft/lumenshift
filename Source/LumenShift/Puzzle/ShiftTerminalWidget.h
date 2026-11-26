#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShiftHue.h"
#include "ShiftTerminalWidget.generated.h"

class UTextBlock;

/**
 * The little screen on the booth's console: green monospace text, the way a lighting desk reports on itself.
 * Drawn by the ShiftBoothConsole actor on the console's left bay.
 *
 * The top rows are real: the radio's battery, and one row per stage light with its color, its angle on the hue
 * wheel and whether it is free, held by the script, jammed or sweeping. The rows under them are a log: every color
 * change is written there, between idle lines that mean nothing in particular (Idle Lines).
 * While the Fixer's words are on screen the dialogue panel covers the lower half of the bay, so then only the top
 * rows are shown.
 */
UCLASS()
class UShiftTerminalWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UShiftTerminalWidget(const FObjectInitializer& ObjectInitializer);

    /** A monospace font asset. Empty = the engine's own monospace face. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    TSoftObjectPtr<UObject> MonoFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal", meta = (ClampMin = "6.0"))
    float FontSize = 23.f;

    /** How many rows and characters the screen has room for at that size. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal", meta = (ClampMin = "4"))
    int32 Rows = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal", meta = (ClampMin = "20"))
    int32 Columns = 58;

    /** Rows shown while the dialogue panel is up. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal", meta = (ClampMin = "1"))
    int32 RowsBesideDialogue = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    FLinearColor TextColor = FLinearColor(0.30f, 1.f, 0.42f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    FLinearColor DimColor = FLinearColor(0.12f, 0.50f, 0.20f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    FLinearColor WarnColor = FLinearColor(1.f, 0.62f, 0.12f, 1.f);

    /** Lines the log types out between real events, in turn. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    TArray<FString> IdleLines;

    /** Seconds between idle lines, shortest and longest. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal")
    FVector2D IdleEvery = FVector2D(4.0, 9.0);

    /** Characters a second the log types. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Terminal", meta = (ClampMin = "1.0"))
    float TypeSpeed = 45.f;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void BuildTree();
    void SetRow(int32 Row, const FString& Text, const FLinearColor& Color);
    void Say(const FString& Line);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> RowTexts;

    TArray<FString> ShownText;          // what each row says now, so a row is only touched when it changes
    TArray<FLinearColor> ShownColor;

    TArray<FString> Log;                // finished lines, oldest first
    TArray<FString> Waiting;            // lines still to be typed
    FString Typing;
    float Typed = 0.f;
    float NextIdle = 3.f;
    int32 IdleIndex = 0;
    float Clock = 0.f;
    TMap<int32, EShiftHue> LastHue;     // light number -> the color it was last sent to
};
