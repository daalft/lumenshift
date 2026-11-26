#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShiftHue.h"
#include "ShiftHuePickerWidget.generated.h"

class UCanvasPanel;
class UImage;
class UTexture2D;

/**
 * The prism hue bar from the LumenshiftColorPicker art kit. The whole rainbow stays
 * visible; clicks snap to the nearest stop the level allows. Geometry follows the
 * kit's layout.json: a 1600 x 256 canvas, hue running magenta -> blue -> cyan ->
 * green -> yellow -> red -> magenta from x = 48 to x = 1552, top edge on a shallow arc.
 */
UCLASS()
class UShiftHuePickerWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    DECLARE_DELEGATE_OneParam(FOnPickHue, EShiftHue);
    DECLARE_DELEGATE_TwoParams(FOnHoverHue, bool /*bHovering*/, EShiftHue);

    /** Fired when the player clicks or drags onto a stop. */
    FOnPickHue OnPickHue;

    /** Fired as the pointer moves over the bar, and once with false when it leaves. */
    FOnHoverHue OnHoverHue;

    void SetTextures(UTexture2D* Spectrum, UTexture2D* Border, UTexture2D* Indicator);

    /** The stops that get a notch and can be picked. */
    void SetStops(const TArray<EShiftHue>& InStops);

    /** Moves the diamond to a hue (it follows the light while it glides). */
    void SetShownHue(float Degrees);

    /** A held picker ignores clicks and dims the diamond. */
    void SetHeld(bool bInHeld);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void BuildTree();
    void LayoutParts(const FVector2D& Size);
    bool StopUnderPointer(const FGeometry& Geometry, const FPointerEvent& MouseEvent, EShiftHue& OutStop) const;

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> Canvas;

    UPROPERTY(Transient)
    TObjectPtr<UImage> SpectrumImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> BorderImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> IndicatorImage;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UImage>> Notches;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> SpectrumTexture;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> BorderTexture;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> IndicatorTexture;

    TArray<EShiftHue> Stops;
    float ShownHue = 120.f;
    bool bHeld = false;
    FVector2D LaidOutSize = FVector2D::ZeroVector;
    bool bLayoutDirty = true;
};
