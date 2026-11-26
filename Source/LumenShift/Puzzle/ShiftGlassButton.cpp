#include "ShiftGlassButton.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ContentWidget.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

namespace
{
    // The art is drawn by textures/TitleUI/make_title_ui.py (in D:\lumenshift) at twice its size on the screen and
    // imported into /Game/UI/Title by the setup script.
    const FAnchors GlassButtonFill(0.f, 0.f, 1.f, 1.f);

    float GlassButtonEase(float Value)
    {
        const float T = FMath::Clamp(Value, 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }
}

UShiftGlassButton::UShiftGlassButton(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    FillArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleButton.T_TitleButton")));
    RimArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleButton_Rim.T_TitleButton_Rim")));
    HoverArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleButton_Hover.T_TitleButton_Hover")));
    DissolveMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Materials/M_UI_GlassDissolve.M_UI_GlassDissolve")));
    LineArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleLine.T_TitleLine")));
    WipeArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleWipe.T_TitleWipe")));
    GrainArt = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Title/T_TitleGrain.T_TitleGrain")));
}

void UShiftGlassButton::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    AddGlass();
}

UImage* UShiftGlassButton::AddLayer(const TCHAR* LayerName, UTexture2D* Art, float Outset)
{
    UImage* Layer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(LayerName));
    if (Art)
    {
        Layer->SetBrushFromTexture(Art, false);
    }
    Layer->SetVisibility(Art ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* LayerSlot = Plate->AddChildToCanvas(Layer))
    {
        LayerSlot->SetAnchors(GlassButtonFill);
        LayerSlot->SetOffsets(FMargin(-Outset));
    }
    return Layer;
}

void UShiftGlassButton::AddGlass()
{
    if (!bGlass || !WidgetTree || GlassStack)
    {
        return;
    }

    // ---- the Blueprint's Button: the first one of the tree
    UButton* Found = nullptr;
    WidgetTree->ForEachWidget([&Found](UWidget* Widget)
    {
        if (!Found)
        {
            Found = Cast<UButton>(Widget);
        }
    });
    if (!Found)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: %s has no Button, so it gets no glass."), *GetName());
        return;
    }

    // ---- where the Button stands: in a box that holds one thing (a Size Box), or as the root of the tree
    UContentWidget* Frame = Cast<UContentWidget>(Found->GetParent());
    const bool bIsRoot = WidgetTree->RootWidget == Found;
    if (!Frame && !bIsRoot)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: the Button of %s stands in a panel with other things, so it gets no glass (put it in a Size Box)."), *GetName());
        return;
    }
    GlassButton = Found;

    // ---- the plate, from the back: the glass, what hover adds, the border's light
    Plate = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Glass_Plate"));
    Plate->SetVisibility(ESlateVisibility::HitTestInvisible);
    FillTexture = FillArt.LoadSynchronous();
    RimTexture = RimArt.LoadSynchronous();
    bFillArt = FillTexture != nullptr;
    if (!bFillArt)
    {
        UE_LOG(LogTemp, Warning, TEXT("Shift: %s has no glass art (%s). Run the setup script: it imports SourceAssets/UI/Title."), *GetName(), *FillArt.ToString());
    }
    Fill = AddLayer(TEXT("Glass_Fill"), FillTexture, 0.f);
    Fill->SetVisibility(ESlateVisibility::HitTestInvisible);        // without its picture: plain dark glass
    HoverImage = AddLayer(TEXT("Glass_Hover"), HoverArt.LoadSynchronous(), HaloReach);
    HoverImage->SetColorAndOpacity(LightColor);
    HoverImage->SetRenderOpacity(0.f);
    Rim = AddLayer(TEXT("Glass_Rim"), RimTexture, 0.f);
    Rim->SetColorAndOpacity(LightColor);

    // ---- the line of light the plate can flatten into (Lights Out): as wide as the plate and Line Reach more at
    // either end, across the plate's middle
    if (UTexture2D* LineTexture = LineArt.LoadSynchronous())
    {
        Flare = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Glass_Flare"));
        Flare->SetVisibility(ESlateVisibility::HitTestInvisible);
        Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Glass_Line"));
        Line->SetBrushFromTexture(LineTexture, false);
        Line->SetColorAndOpacity(LineColor);
        Line->SetVisibility(ESlateVisibility::HitTestInvisible);
        Line->SetRenderOpacity(0.f);
        if (UCanvasPanelSlot* LineSlot = Flare->AddChildToCanvas(Line))
        {
            LineSlot->SetAnchors(FAnchors(0.f, 0.5f, 1.f, 0.5f));
            LineSlot->SetAlignment(FVector2D(0.5, 0.5));
            LineSlot->SetOffsets(FMargin(-LineReach, 0.f, -LineReach, LineHeight));     // left, where, right, how tall
        }
    }

    // ---- the stack takes the Button's place, and the Button goes on top of the plate
    GlassStack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Glass_Stack"));
    GlassStack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (Frame)
    {
        Frame->SetContent(GlassStack);
    }
    else
    {
        WidgetTree->RootWidget = GlassStack;
    }
    if (UOverlaySlot* PlateSlot = GlassStack->AddChildToOverlay(Plate))
    {
        PlateSlot->SetHorizontalAlignment(HAlign_Fill);
        PlateSlot->SetVerticalAlignment(VAlign_Fill);
    }
    if (Flare)
    {
        if (UOverlaySlot* FlareSlot = GlassStack->AddChildToOverlay(Flare))
        {
            FlareSlot->SetHorizontalAlignment(HAlign_Fill);
            FlareSlot->SetVerticalAlignment(VAlign_Fill);
        }
    }
    if (UOverlaySlot* ButtonSlot = GlassStack->AddChildToOverlay(GlassButton))
    {
        ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
        ButtonSlot->SetVerticalAlignment(VAlign_Fill);
    }

    // ---- the button is the plate: the outermost Size Box takes the plate's size
    if (USizeBox* Outer = Cast<USizeBox>(WidgetTree->RootWidget))
    {
        if (PlateSize.X > 0.0)
        {
            Outer->SetWidthOverride(static_cast<float>(PlateSize.X));
        }
        if (PlateSize.Y > 0.0)
        {
            Outer->SetHeightOverride(static_cast<float>(PlateSize.Y));
        }
    }

    // ---- the lettering on the plate
    if (LabelPlace == EShiftGlassLabel::Center)
    {
        if (UWidget* Lettering = GlassButton->GetContent())
        {
            if (UButtonSlot* LetteringSlot = Cast<UButtonSlot>(Lettering->Slot))
            {
                LetteringSlot->SetHorizontalAlignment(HAlign_Center);
                LetteringSlot->SetVerticalAlignment(VAlign_Center);
            }
        }
    }

    // ---- the Blueprint's number for its dissolve
    if (!DissolveVariable.IsNone())
    {
        DissolveNumber = CastField<FNumericProperty>(GetClass()->FindPropertyByName(DissolveVariable));
        if (!DissolveNumber || !DissolveNumber->IsFloatingPoint())
        {
            DissolveNumber = nullptr;
            UE_LOG(LogTemp, Warning, TEXT("Shift: %s has no number called %s, so its glass does not dissolve by itself."), *GetName(), *DissolveVariable.ToString());
        }
    }

    ShownHover = 0.f;
    ApplyHover(0.f);
}

void UShiftGlassButton::ApplyHover(float Eased)
{
    if (!GlassStack)
    {
        return;
    }
    const float Scale = 1.f + (HoverScale - 1.f) * Eased;
    GlassStack->SetRenderScale(FVector2D(Scale, Scale));
    GlassStack->SetRenderTranslation(FVector2D(0.f, -HoverLift * Eased));
    if (Fill)
    {
        const float Bright = FMath::Lerp(FillRest, 1.f, Eased);
        if (bFillArt)
        {
            Fill->SetColorAndOpacity(FLinearColor(Bright, Bright, Bright, FillAlpha));
        }
        else
        {
            Fill->SetColorAndOpacity(FLinearColor(0.012f * Bright, 0.016f * Bright, 0.03f * Bright, FillAlpha));
        }
    }
    if (HoverImage)
    {
        HoverImage->SetRenderOpacity(HoverLight * Eased * (1.f - ShownDissolve));      // the halo goes with the plate
    }
    if (Rim)
    {
        Rim->SetRenderOpacity(FMath::Lerp(RimRest, 1.f, Eased));
    }
}

void UShiftGlassButton::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!GlassStack || !GlassButton || !Plate)
    {
        return;
    }
    // ---- once: does the level say how its glass buttons look?
    if (!bLookRead)
    {
        bLookRead = true;
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<AShiftGlassLook> It(World); It; ++It)
            {
                Vanish = It->Vanish;
                break;
            }
        }
    }

    const bool bCan = GetIsEnabled();
    const bool bLit = bCan && (GlassButton->IsHovered() || GlassButton->HasKeyboardFocus());
    HoverNow = FMath::FInterpConstantTo(HoverNow, bLit ? 1.f : 0.f, InDeltaTime, 1.f / FMath::Max(HoverSeconds, 0.02f));

    // ---- the dissolve keeps step with the Blueprint's number; coming back, the plate takes its own time
    const float Wanted = ReadDissolve();
    DissolveNow = Wanted >= DissolveNow ? Wanted : FMath::FInterpConstantTo(DissolveNow, Wanted, InDeltaTime, 1.f / FMath::Max(ReformSeconds, 0.02f));

    const float Dim = bCan ? 1.f : FMath::Clamp(DisabledLook, 0.f, 1.f);
    if (HoverNow != ShownHover || DissolveNow != ShownDissolve || Dim != ShownDim)
    {
        ShownHover = HoverNow;
        ShownDim = Dim;
        ApplyVanish(DissolveNow);
        ApplyHover(GlassButtonEase(HoverNow));
        Plate->SetRenderOpacity(Dim * PlateShown);
    }
}

float UShiftGlassButton::ReadDissolve() const
{
    if (HandDissolve >= 0.f)
    {
        return FMath::Min(HandDissolve, 1.f);
    }
    if (DissolveNumber)
    {
        const double Told = DissolveNumber->GetFloatingPointPropertyValue(DissolveNumber->ContainerPtrToValuePtr<void>(this));
        return FMath::Clamp(static_cast<float>(Told), 0.f, 1.f);
    }
    return 0.f;
}

void UShiftGlassButton::SetDissolve(float Amount)
{
    HandDissolve = Amount;
}

void UShiftGlassButton::ApplyVanish(float Amount)
{
    ShownDissolve = Amount;
    if (!Plate || !Fill || !Rim)
    {
        return;
    }

    // ---- Wipe and Grain take the glass and the border's light away with a material, in the order a picture gives.
    // At the first moment the two change to that material; whole again, they change back to their plain pictures.
    const bool bByOrder = Vanish == EShiftGlassVanish::Wipe || Vanish == EShiftGlassVanish::Grain;
    if (bByOrder && Amount > 0.f && !bBreaking && !bNoDissolveMaterial)
    {
        UMaterialInterface* Breaking = DissolveMaterial.LoadSynchronous();
        UTexture2D* Order = (Vanish == EShiftGlassVanish::Wipe ? WipeArt : GrainArt).LoadSynchronous();
        if (Breaking && Order && FillTexture && RimTexture)
        {
            const bool bWipe = Vanish == EShiftGlassVanish::Wipe;
            auto Make = [this, Breaking, Order, bWipe](UTexture2D* Art) -> UMaterialInstanceDynamic*
            {
                UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Breaking, this);
                Made->SetTextureParameterValue(TEXT("Art"), Art);
                Made->SetTextureParameterValue(TEXT("Grain"), Order);
                Made->SetVectorParameterValue(TEXT("EdgeColor"), LightColor);
                if (bWipe)
                {
                    // a clean edge: narrower and brighter than the grain's
                    Made->SetScalarParameterValue(TEXT("Soft"), 0.06f);
                    Made->SetScalarParameterValue(TEXT("EdgeLight"), 1.4f);
                }
                return Made;
            };
            if (!FillDissolve)
            {
                FillDissolve = Make(FillTexture);
            }
            if (!RimDissolve)
            {
                RimDissolve = Make(RimTexture);
            }
        }
        if (FillDissolve && RimDissolve)
        {
            Fill->SetBrushFromMaterial(FillDissolve);
            Rim->SetBrushFromMaterial(RimDissolve);
            bBreaking = true;
        }
        else
        {
            bNoDissolveMaterial = true;
            UE_LOG(LogTemp, Warning, TEXT("Shift: %s has no material or no order to take its glass away with (%s), so the glass fades. Run the setup script: it makes them."),
                *GetName(), *DissolveMaterial.ToString());
        }
    }
    if (bBreaking)
    {
        FillDissolve->SetScalarParameterValue(TEXT("Dissolve"), Amount);
        RimDissolve->SetScalarParameterValue(TEXT("Dissolve"), Amount);
        if (Amount <= 0.f)
        {
            Fill->SetBrushFromTexture(FillTexture, false);
            Rim->SetBrushFromTexture(RimTexture, false);
            bBreaking = false;
        }
    }

    // ---- where the plate is, how much of it shows, and the line of light
    FVector2D Scale(1.0, 1.0);
    FVector2D Shift(0.0, 0.0);
    float LineShown = 0.f;
    float LineWide = 1.f;
    PlateShown = 1.f;
    switch (Vanish)
    {
    case EShiftGlassVanish::LightsOut:
        if (Line)
        {
            // the first half: the plate flattens and thins out while the line comes up. The second: the line draws in.
            const float Flat = GlassButtonEase(Amount / 0.5f);
            Scale.Y = FMath::Lerp(1.f, 0.04f, Flat);
            PlateShown = 1.f - Flat;
            LineShown = Flat * (1.f - GlassButtonEase((Amount - 0.85f) / 0.15f));
            LineWide = 1.f - GlassButtonEase((Amount - 0.5f) / 0.5f);
        }
        else
        {
            PlateShown = 1.f - Amount;
        }
        break;
    case EShiftGlassVanish::Lift:
    {
        const float Gone = GlassButtonEase(Amount);
        Shift.Y = -LiftRise * Gone;
        Scale = FVector2D(1.f + 0.03f * Gone, 1.f + 0.03f * Gone);
        PlateShown = 1.f - Gone;
        break;
    }
    case EShiftGlassVanish::Wipe:
    case EShiftGlassVanish::Grain:
        PlateShown = bBreaking ? 1.f : 1.f - Amount;        // without the material the plate fades instead
        break;
    case EShiftGlassVanish::Fade:
    default:
        PlateShown = 1.f - Amount;
        break;
    }
    Plate->SetRenderScale(Scale);
    Plate->SetRenderTranslation(Shift);
    if (Line)
    {
        Line->SetRenderOpacity(LineShown);
        Line->SetRenderScale(FVector2D(FMath::Max(LineWide, 0.001f), 1.f));
    }
}

void UShiftGlassButton::TakeKeys()
{
    if (!GlassButton || !CanBePressed() || GlassButton->HasKeyboardFocus())
    {
        return;
    }
    GlassButton->SetKeyboardFocus();
    GlassButton->OnHovered.Broadcast();
}

bool UShiftGlassButton::HasKeys() const
{
    return GlassButton && GlassButton->HasKeyboardFocus();
}

bool UShiftGlassButton::IsLit() const
{
    return GlassButton && (GlassButton->IsHovered() || GlassButton->HasKeyboardFocus());
}

bool UShiftGlassButton::CanBePressed() const
{
    const ESlateVisibility Shown = GetVisibility();
    return GetIsEnabled() && Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

void UShiftGlassButton::Press()
{
    if (GlassButton && CanBePressed())
    {
        GlassButton->OnClicked.Broadcast();
    }
}
