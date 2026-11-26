#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "ShiftHue.h"
#include "ShiftConsoleWidget.generated.h"

class AShiftBoothController;
class UCanvasPanel;
class UCanvasPanelSlot;
class UHorizontalBox;
class UImage;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UShiftHuePickerWidget;

/** A button that knows its own number, so one handler can serve all light buttons. */
UCLASS()
class UShiftIndexButton : public UButton
{
    GENERATED_BODY()

public:
    DECLARE_DELEGATE_OneParam(FOnIndexClicked, int32);

    int32 Index = 0;
    FOnIndexClicked OnIndexClicked;

    UFUNCTION()
    void HandleClicked();
};

/**
 * The console along the bottom of the screen: dialogue on the left, one button per
 * stage light, the hue picker and its preview lens on the right. The layout is built
 * in code; the textures, fonts and sizes below can be changed on a Blueprint child.
 */
UCLASS(Blueprintable)
class UShiftConsoleWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UShiftConsoleWidget(const FObjectInitializer& ObjectInitializer);

    // ---------------------------------------------------------------- look
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> SpectrumTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> BorderTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> IndicatorTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> LensMaskTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> LensGlassTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> DialoguePanelTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> PortraitFrameTexture;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UTexture2D> PortraitTexture;

    /** A Font asset for the bold labels: the light numbers and the LIGHT JAMMED note. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UObject> NameFont;

    /** A Font asset for the spoken line and the button numbers. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Art")
    TSoftObjectPtr<UObject> LineFont;

    /** Width of the hue bar on a 1080p screen. Its height follows from the art (1600 : 256). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    float PickerWidth = 620.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    float LensSize = 110.f;

    /** The round lens beside the hue bar, in the color of the selected light. Off: the light buttons already show that. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    bool bShowLens = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    float LightButtonSize = 60.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    FVector2D DialogueSize = FVector2D(820.0, 150.0);

    /** Distance from the screen edges. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    FVector2D Margin = FVector2D(40.0, 36.0);

    /** How far above the bottom of the screen the plain hint line sits, on a 1080p screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    float HintHeight = 330.f;

    // ---------------------------------------------------------------- use
    void SetBooth(AShiftBoothController* InBooth);

    /** False once the level has the modelled controls (a ShiftBoothConsole): the hue bar and the light buttons go away. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Console")
    void SetOnScreenControls(bool bShow);

    /** Where the LIGHT JAMMED note sits when the controls are on the modelled console: from the screen's bottom right corner, at 1080p. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Layout")
    FVector2D HeldNoteOverConsole = FVector2D(-467.0, -291.0);

    /** Shows a line in the dialogue box. The box has the portrait and the line only: Speaker is not shown. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Console")
    void ShowLine(const FText& Speaker, const FText& Text);

    UFUNCTION(BlueprintCallable, Category = "Shift|Console")
    void HideLine();

    /** True while a line is up (and for the moment it takes to fade). */
    bool IsLineShown() const { return bLineWanted; }

    /** One line of plain text over the room. Not the Fixer talking: it has no speaker and needs no radio. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Console")
    void ShowHint(const FText& Text);

    UFUNCTION(BlueprintCallable, Category = "Shift|Console")
    void HideHint();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void BuildTree();
    void BuildDialogue(UCanvasPanel* RootCanvas);
    void BuildControls(UCanvasPanel* RootCanvas);
    void HandleLightClicked(int32 Index);
    void HandlePickHue(EShiftHue Hue);
    void HandleHoverHue(bool bHovering, EShiftHue Hue);
    UFUNCTION()
    void HandleBackToTitle();
    FSlateFontInfo MakeFont(const TSoftObjectPtr<UObject>& FontAsset, float Size) const;

    TWeakObjectPtr<AShiftBoothController> Booth;

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> DialogueRoot;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LineText;

    UPROPERTY(Transient)
    TObjectPtr<UHorizontalBox> LightRow;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USizeBox>> LightSlots;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UShiftIndexButton>> LightButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> LightLabels;

    UPROPERTY(Transient)
    TObjectPtr<UShiftHuePickerWidget> Picker;

    UPROPERTY(Transient)
    TObjectPtr<UImage> LensTint;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HeldText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HintLabel;

    UPROPERTY(Transient)
    TObjectPtr<UButton> BackToTitleButton;

    bool bLineWanted = false;
    bool bOnScreenControls = true;
    FVector2D LineArea = FVector2D(600.0, 68.0);       // the room the line has on the panel
    float DialogueOpacity = 0.f;
    bool bHintWanted = false;
    float HintOpacity = 0.f;
    float PulseClock = 0.f;
    bool bHoveringPicker = false;
    EShiftHue HoverHue = EShiftHue::Red;
    TArray<EShiftHue> ShownPalette;
};
