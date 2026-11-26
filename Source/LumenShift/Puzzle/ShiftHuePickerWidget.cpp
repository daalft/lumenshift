#include "ShiftHuePickerWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"

namespace
{
    // layout.json of the art kit, in the kit's own pixels
    constexpr float KitWidth = 1600.f;
    constexpr float KitHeight = 256.f;
    constexpr float KitXMin = 48.f;
    constexpr float KitXSpan = 1504.f;
    constexpr float KitIndicatorWidth = 80.f;
    constexpr float KitIndicatorHeight = 240.f;
    constexpr float KitIndicatorPivotX = 40.f;
    constexpr float KitIndicatorPivotY = 60.f;
    constexpr int32 MaxNotches = 12;

    /** 0..1 along the bar for a hue. Magenta (300) is at 0; the hue falls as you go right. */
    float BarT(float HueDegrees)
    {
        return UShiftHueLibrary::WrapDegrees(300.f - HueDegrees) / 360.f;
    }

    float KitX(float T)
    {
        return KitXMin + KitXSpan * T;
    }

    /** Height of the bar's top edge at T, from the kit's arc. */
    float KitTopY(float T)
    {
        return 56.f + 152.f * T * (1.f - T);
    }

    void PlacePickerPart(UWidget* Widget, const FVector2D& Position, const FVector2D& Size)
    {
        if (!Widget)
        {
            return;
        }
        if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
        {
            Slot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            Slot->SetAlignment(FVector2D::ZeroVector);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
        }
    }
}

TSharedRef<SWidget> UShiftHuePickerWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftHuePickerWidget::BuildTree()
{
    Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PickerCanvas"));
    WidgetTree->RootWidget = Canvas;

    SpectrumImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Spectrum"));
    Canvas->AddChildToCanvas(SpectrumImage);

    BorderImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Border"));
    BorderImage->SetVisibility(ESlateVisibility::HitTestInvisible);
    Canvas->AddChildToCanvas(BorderImage);

    for (int32 Index = 0; Index < MaxNotches; ++Index)
    {
        UImage* Notch = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*FString::Printf(TEXT("Notch%02d"), Index)));
        Notch->SetVisibility(ESlateVisibility::Collapsed);
        Notch->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.9f));
        Canvas->AddChildToCanvas(Notch);
        Notches.Add(Notch);
    }

    IndicatorImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Indicator"));
    IndicatorImage->SetVisibility(ESlateVisibility::HitTestInvisible);
    Canvas->AddChildToCanvas(IndicatorImage);

    SetTextures(SpectrumTexture, BorderTexture, IndicatorTexture);
    bLayoutDirty = true;
}

void UShiftHuePickerWidget::SetTextures(UTexture2D* Spectrum, UTexture2D* Border, UTexture2D* Indicator)
{
    SpectrumTexture = Spectrum;
    BorderTexture = Border;
    IndicatorTexture = Indicator;

    if (SpectrumImage && SpectrumTexture)
    {
        SpectrumImage->SetBrushFromTexture(SpectrumTexture, false);
    }
    if (BorderImage)
    {
        if (BorderTexture)
        {
            BorderImage->SetBrushFromTexture(BorderTexture, false);
        }
        else
        {
            BorderImage->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    if (IndicatorImage && IndicatorTexture)
    {
        IndicatorImage->SetBrushFromTexture(IndicatorTexture, false);
    }
}

void UShiftHuePickerWidget::SetStops(const TArray<EShiftHue>& InStops)
{
    Stops.Reset();
    for (const EShiftHue Stop : InStops)
    {
        if (Stop != EShiftHue::White)
        {
            Stops.AddUnique(Stop);
        }
    }
    bLayoutDirty = true;
}

void UShiftHuePickerWidget::SetShownHue(float Degrees)
{
    if (!FMath::IsNearlyEqual(ShownHue, Degrees, 0.01f))
    {
        ShownHue = Degrees;
        bLayoutDirty = true;
    }
}

void UShiftHuePickerWidget::SetHeld(bool bInHeld)
{
    if (bHeld != bInHeld)
    {
        bHeld = bInHeld;
        if (IndicatorImage)
        {
            IndicatorImage->SetColorAndOpacity(bHeld ? FLinearColor(1.f, 1.f, 1.f, 0.45f) : FLinearColor::White);
        }
    }
}

void UShiftHuePickerWidget::LayoutParts(const FVector2D& Size)
{
    if (!Canvas || Size.X < 1.0)
    {
        return;
    }
    const float Scale = static_cast<float>(Size.X) / KitWidth;

    PlacePickerPart(SpectrumImage, FVector2D::ZeroVector, FVector2D(KitWidth * Scale, KitHeight * Scale));
    PlacePickerPart(BorderImage, FVector2D::ZeroVector, FVector2D(KitWidth * Scale, KitHeight * Scale));

    for (int32 Index = 0; Index < Notches.Num(); ++Index)
    {
        UImage* Notch = Notches[Index];
        if (!Stops.IsValidIndex(Index))
        {
            Notch->SetVisibility(ESlateVisibility::Collapsed);
            continue;
        }
        const float T = BarT(UShiftHueLibrary::HueToDegrees(Stops[Index]));
        Notch->SetVisibility(ESlateVisibility::HitTestInvisible);
        PlacePickerPart(Notch, FVector2D(KitX(T) * Scale - 1.5f, (KitTopY(T) - 6.f) * Scale), FVector2D(3.f, 30.f * Scale));
    }

    const float T = BarT(ShownHue);
    PlacePickerPart(IndicatorImage,
        FVector2D((KitX(T) - KitIndicatorPivotX) * Scale, (KitTopY(T) - KitIndicatorPivotY) * Scale),
        FVector2D(KitIndicatorWidth * Scale, KitIndicatorHeight * Scale));
}

void UShiftHuePickerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    const FVector2D Size = MyGeometry.GetLocalSize();
    if (bLayoutDirty || !Size.Equals(LaidOutSize, 0.5))
    {
        LaidOutSize = Size;
        bLayoutDirty = false;
        LayoutParts(Size);
    }
}

bool UShiftHuePickerWidget::StopUnderPointer(const FGeometry& Geometry, const FPointerEvent& MouseEvent, EShiftHue& OutStop) const
{
    if (Stops.Num() == 0)
    {
        return false;
    }
    const FVector2D Size = Geometry.GetLocalSize();
    if (Size.X < 1.0)
    {
        return false;
    }
    const FVector2D Local = Geometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    const float Scale = static_cast<float>(Size.X) / KitWidth;
    const float T = FMath::Clamp((static_cast<float>(Local.X) / Scale - KitXMin) / KitXSpan, 0.f, 1.f);
    const float Hue = UShiftHueLibrary::WrapDegrees(300.f - 360.f * T);

    float Best = TNumericLimits<float>::Max();
    for (const EShiftHue Stop : Stops)
    {
        const float Distance = FMath::Abs(UShiftHueLibrary::DeltaDegrees(Hue, UShiftHueLibrary::HueToDegrees(Stop)));
        if (Distance < Best)
        {
            Best = Distance;
            OutStop = Stop;
        }
    }
    return true;
}

FReply UShiftHuePickerWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        EShiftHue Stop = EShiftHue::Red;
        if (!bHeld && StopUnderPointer(InGeometry, InMouseEvent, Stop))
        {
            OnPickHue.ExecuteIfBound(Stop);
        }
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UShiftHuePickerWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    EShiftHue Stop = EShiftHue::Red;
    if (StopUnderPointer(InGeometry, InMouseEvent, Stop))
    {
        OnHoverHue.ExecuteIfBound(true, Stop);
        // dragging along the bar picks as it goes
        if (!bHeld && InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
        {
            OnPickHue.ExecuteIfBound(Stop);
        }
    }
    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UShiftHuePickerWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    OnHoverHue.ExecuteIfBound(false, EShiftHue::Red);
}
