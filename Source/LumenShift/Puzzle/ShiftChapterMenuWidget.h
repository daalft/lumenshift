#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShiftMenuDirector.h"
#include "ShiftChapterMenuWidget.generated.h"

class AShiftChapterPane;
class UCanvasPanel;
class UImage;
class UScaleBox;
class UShiftChapterLabelWidget;
class UTexture2D;

/**
 * One pane or tab of the chapter menu, drawn on the screen in place of the pane's glass.
 *
 * From the back: the glass with the chapter's picture in it (T_ChapterPane_<number>, or T_MenuTab), the light hover
 * adds (it reaches a little outside the pane), the border's light, one gleam that crosses a pane once when it is
 * hovered, and the writing (a ShiftChapterLabelWidget, the same one the 3D pane wears, scaled to fit).
 *
 * It only draws and points. The ShiftChapterPane it stands for goes on doing everything: the card tells it when the
 * cursor is on it (Set Pointed) and when it is clicked (Choose), and reads from it whether it is hovered and what
 * stands under its title.
 */
UCLASS()
class UShiftChapterCardWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    /** Before the card is first shown: the pane it stands for, how it looks, and its size on a 1080-high screen. */
    void Setup(AShiftChapterPane* InPane, const FShiftPaneLook& InLook, const FVector2D& InSize);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void BuildTree();
    void ApplyHover(float Eased);
    UImage* AddLayer(const TCHAR* LayerName, UTexture2D* Art, float Outset);

    UPROPERTY(Transient)
    TObjectPtr<AShiftChapterPane> Pane;

    /** Everything of the card: what grows and lifts when it is hovered. */
    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> Glass;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Fill;

    UPROPERTY(Transient)
    TObjectPtr<UImage> HoverLight;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Rim;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Glint;

    UPROPERTY(Transient)
    TObjectPtr<UScaleBox> Writing;

    UPROPERTY(Transient)
    TObjectPtr<UShiftChapterLabelWidget> Label;

    FShiftPaneLook Look;
    FVector2D CardSize = FVector2D(320.0, 572.0);
    FLinearColor LightColor = FLinearColor::White;      // the pane's color, paled: the rim and the halo
    bool bTab = false;
    bool bFillArt = false;
    bool bWasLit = false;
    float HoverNow = 0.f;       // 0 resting .. 1 fully hovered
    float ShownHover = -1.f;
    float GleamTime = -1.f;     // seconds since the gleam set out; below 0 = none on its way
    FText ShownLine;
    bool bShownNote = false;
    bool bLineShown = false;
};

/**
 * The chapter menu on the screen: a card for every ShiftChapterPane of the level. The chapters stand in a row in the
 * order of their numbers; under them, in the middle, the small tabs (their size and spacing are in the look: Tab Width,
 * Tab Height, Tab Gap, Tabs Below). The whole page stands in the middle of the screen.
 * The ShiftMenuDirector makes it when its Panes In Widget is on. It comes and goes with the picture (Get Menu Fade).
 */
UCLASS()
class UShiftChapterMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    /** Before the widget goes on the screen. */
    void SetLook(const FShiftPaneLook& InLook) { Look = InLook; }

    /** A pane's size on a 1080-high screen. The art is drawn for 320 x 572. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    FVector2D PaneSize = FVector2D(320.0, 572.0);

    /** Between two panes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float Gap = 80.f;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void BuildTree();

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> MenuRoot;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UShiftChapterCardWidget>> Cards;

    FShiftPaneLook Look;
    float ShownOpacity = -1.f;
};
