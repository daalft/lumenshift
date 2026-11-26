#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Widgets/Layout/Anchors.h"
#include "ShiftSettingsControls.generated.h"

class UCanvasPanel;
class UImage;
class UOverlay;
class UTextBlock;

/**
 * A button of the settings screen, in one of two shapes.
 *
 * On a plate: a word on black glass (BACK, RESET), the title screen's buttons in small. From the back: the halo hover
 * adds, the glass, the border's light, the word. The plate is drawn at whatever size Setup names: its picture is cut
 * in three, so its ends keep their shape.
 * Bare: a word and nothing else (the screen's two headings, SETTINGS and CREDITS). The chosen one is bright and has a
 * line of light under it; the other is dim until the cursor is on it.
 *
 * It only says when it is pressed and when the cursor comes onto it. The screen decides what follows.
 */
UCLASS()
class UShiftSettingsButton : public UUserWidget
{
    GENERATED_BODY()

public:
    DECLARE_DELEGATE(FOnButtonEvent);

    /** A click on it, or Press. */
    FOnButtonEvent OnPressed;

    /** The cursor came onto it. */
    FOnButtonEvent OnPointed;

    /** Before the button is first shown: bare or on a plate, and its size on a 1080-high screen. A 0 leaves that side
        to the word (a plate wants both). */
    void Setup(bool bInBare, const FVector2D& InSize);

    void SetWord(const FText& InWord);

    /** The word's color: white unless it warns. */
    void SetWordColor(const FLinearColor& InColor);

    /** A bare button: this is the page that shows. */
    void SetChosen(bool bNowChosen);

    /** The keys are on it (the screen says so): it lights as under the cursor. */
    void SetKeyed(bool bNowKeyed);

    bool IsLit() const { return bKeyed || bPointed; }

    /** What a click does. */
    void Press();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void BuildTree();
    void ApplyWord();
    void ApplyLit(float Eased);

    /** Everything of the button: what grows a little when it is lit. */
    UPROPERTY(Transient)
    TObjectPtr<UOverlay> Stack;

    /** The glass. On a bare button nothing is drawn of it: it is only what the cursor meets. */
    UPROPERTY(Transient)
    TObjectPtr<UImage> Fill;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Halo;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Rim;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Underline;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> WordText;

    FText Word;
    FLinearColor WordColor = FLinearColor(1.f, 1.f, 1.f, 0.92f);
    FVector2D WantedSize = FVector2D::ZeroVector;
    bool bBare = false;
    bool bFillArt = false;
    bool bChosen = false;
    bool bKeyed = false;
    bool bPointed = false;
    bool bLookDirty = true;
    float LitNow = 0.f;         // 0 resting .. 1 fully lit
};

/**
 * One row of the settings page: what it is called at its left end, what it sets at its right. This class is the part
 * all rows share: the name, and the bar of light that lies behind the row while the cursor or the keys are on it.
 * The whole row is what the cursor meets. The four kinds follow below.
 *
 * A row holds a value and says when the player changes it. It does not know what the value is for: the screen
 * (ShiftSettingsWidget) reads it and passes it on.
 */
UCLASS(Abstract)
class UShiftSettingsRow : public UUserWidget
{
    GENERATED_BODY()

public:
    DECLARE_DELEGATE(FOnRowEvent);

    /** The player changed what the row holds, or pressed it. Not fired by the Set functions. */
    FOnRowEvent OnChanged;

    /** The cursor came onto the row. */
    FOnRowEvent OnPointed;

    void SetLabel(const FText& InLabel);

    /** Left (-1) or Right (+1) while the keys are on the row. */
    virtual void Nudge(int32 Direction) {}

    /** Enter while the keys are on the row. */
    virtual void Press() {}

    /** The keys are on this row (the screen says so). */
    void SetKeyed(bool bNowKeyed) { bKeyed = bNowKeyed; }

    bool IsKeyed() const { return bKeyed; }
    bool IsPointed() const { return bPointed; }
    bool IsLit() const { return bKeyed || bPointed; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

    /** What the row sets: built into InArea, which lies at the row's right end, as high as the row and Area Width wide. */
    virtual void BuildControl(UCanvasPanel* InArea) {}

    virtual float AreaWidth() const { return 240.f; }

    /** Every frame. Lit is 0 resting .. 1 with the cursor or the keys on the row, eased. */
    virtual void TickControl(float DeltaSeconds, float Lit) {}

    /** Where the area starts, in a row this wide. */
    float AreaLeft(float RowWidth) const;

    /** A picture laid into a canvas. Anchors, alignment, position and size as a canvas slot has them. */
    UImage* AddPart(UCanvasPanel* To, const TCHAR* PartName, const TCHAR* PictureName, const FVector2D& Units,
                    const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position);

    UTextBlock* AddWriting(UCanvasPanel* To, const TCHAR* PartName, const FSlateFontInfo& Font,
                           const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position);

private:
    void BuildTree();

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> RowCanvas;

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> ControlArea;

    /** The bar of light behind a lit row. Also what the cursor meets. */
    UPROPERTY(Transient)
    TObjectPtr<UImage> Glow;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LabelText;

    FText Label;
    bool bGlowArt = false;
    bool bKeyed = false;
    bool bPointed = false;
    float LitNow = 0.f;
    float ShownLit = -1.f;
};

/** A row with a slider: a groove, the light that fills it up to a bead of glass, and the number, 0 to 100. The bead is
    dragged, or the groove clicked; Left and Right move it five at a time. */
UCLASS()
class UShiftSliderRow : public UShiftSettingsRow
{
    GENERATED_BODY()

public:
    /** The bead was let go, or moved a step by key: the moment to let the player hear the new loudness. */
    FOnRowEvent OnReleased;

    /** 0 .. 1. */
    void SetValue(float InValue);

    float GetValue() const { return Value; }

    virtual void Nudge(int32 Direction) override;

protected:
    virtual void BuildControl(UCanvasPanel* InArea) override;
    virtual float AreaWidth() const override;
    virtual void TickControl(float DeltaSeconds, float Lit) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    /** Where the cursor is along the groove: 0 its left end .. 1 its right, and beyond. */
    float PlaceOf(const FGeometry& Geometry, const FPointerEvent& MouseEvent) const;
    void TakeValue(float NewValue);
    void ApplyValue();
    void EndDrag();

    /** What the light is cut off by: it reaches from the groove's left end to the bead. */
    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> LightClip;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Knob;

    UPROPERTY(Transient)
    TObjectPtr<UImage> KnobHalo;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ValueText;

    float Value = 1.f;
    bool bDragging = false;
    float HeldNow = 0.f;        // 0 .. 1 while the bead is held
    float ShownGlow = -1.f;
};

/** A row with a few choices, one of which shows between two arrowheads (FULLSCREEN, WINDOW). A click on the left
    arrowhead goes back one, a click anywhere else on the row goes on one; so do Left, Right and Enter. Past the last
    comes the first again. */
UCLASS()
class UShiftChoiceRow : public UShiftSettingsRow
{
    GENERATED_BODY()

public:
    void SetOptions(const TArray<FText>& InOptions);

    void SetChoice(int32 InChoice);

    int32 GetChoice() const { return Choice; }

    virtual void Nudge(int32 Direction) override;
    virtual void Press() override { Nudge(1); }

protected:
    virtual void BuildControl(UCanvasPanel* InArea) override;
    virtual void TickControl(float DeltaSeconds, float Lit) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void ApplyChoice();

    UPROPERTY(Transient)
    TObjectPtr<UImage> ArrowBack;

    UPROPERTY(Transient)
    TObjectPtr<UImage> ArrowOn;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceText;

    TArray<FText> Options;
    int32 Choice = 0;
    float ShownArrows = -1.f;
};

/** A row with a switch: a bed with a bead that lies at its right end, in light, when the switch is on. A click anywhere
    on the row turns it over; so does Enter. Left turns it off, Right on. */
UCLASS()
class UShiftSwitchRow : public UShiftSettingsRow
{
    GENERATED_BODY()

public:
    void SetOn(bool bNowOn);

    bool IsOn() const { return bOn; }

    virtual void Nudge(int32 Direction) override;
    virtual void Press() override;

protected:
    virtual void BuildControl(UCanvasPanel* InArea) override;
    virtual float AreaWidth() const override { return 62.f; }
    virtual void TickControl(float DeltaSeconds, float Lit) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UImage> Lamp;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Knob;

    bool bOn = false;
    float OnNow = 0.f;          // 0 off .. 1 on: the bead on its way
    float ShownOn = -1.f;
};

/** A row with a button: the row's name says how things stand, the button changes them (RESET). On Changed fires when
    the button is pressed, by click or by Enter. */
UCLASS()
class UShiftActionRow : public UShiftSettingsRow
{
    GENERATED_BODY()

public:
    void SetWord(const FText& InWord);

    /** The button's word in another color: a word that warns. */
    void SetWordColor(const FLinearColor& InColor);

    virtual void Press() override;

protected:
    virtual void BuildControl(UCanvasPanel* InArea) override;
    virtual float AreaWidth() const override { return 150.f; }
    virtual void TickControl(float DeltaSeconds, float Lit) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UShiftSettingsButton> Button;

    FText Word;
    FLinearColor WordColor = FLinearColor(1.f, 1.f, 1.f, 0.92f);
};
