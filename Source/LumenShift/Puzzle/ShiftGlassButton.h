#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Info.h"
#include "ShiftGlassButton.generated.h"

class FNumericProperty;
class UButton;
class UCanvasPanel;
class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UOverlay;
class UTexture2D;

/** Where a glass button's own content (its lettering) stands on the plate. */
UENUM(BlueprintType)
enum class EShiftGlassLabel : uint8
{
    /** Where the Blueprint has it. */
    Leave,
    /** In the middle of the plate. */
    Center,
};

/** How a glass button's plate goes when the button dissolves. Every way runs on the same number: 0 whole .. 1 gone. */
UENUM(BlueprintType)
enum class EShiftGlassVanish : uint8
{
    /** The plate flattens into a line of light, and the line draws in to its middle: a lamp switched off. */
    LightsOut,
    /** It goes from the middle out to both ends, a line of light at each edge: a curtain opening. */
    Wipe,
    /** It rises a little and fades. */
    Lift,
    /** It fades where it stands. */
    Fade,
    /** It breaks up grain by grain, from the middle out. (The first way. David, 2026-11-12: "not a fan".) */
    Grain,
};

/**
 * Stands in a level and tells every ShiftGlassButton made there how to look, in place of what the buttons' own
 * Blueprint says. The setup script places one in the title level, so a look can be changed by running the script,
 * without opening a Blueprint.
 */
UCLASS()
class AShiftGlassLook : public AInfo
{
    GENERATED_BODY()

public:
    /** How a plate goes when its button dissolves. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    EShiftGlassVanish Vanish = EShiftGlassVanish::LightsOut;
};

/**
 * A parent class for a button made as a Widget Blueprint (WBP_LightButton): it lays a plate of black glass behind the
 * button, the glass of the chapter menu's tabs, and lights it while the cursor is on the button.
 *
 * Nothing of the Blueprint has to change for it. When the game makes the widget, this class finds the first Button of
 * its tree and puts a stack in the Button's place: the plate (the glass, what hover adds, the border's light) and on it
 * the Button itself, with everything the Blueprint put in it. The Button's events, its lettering and whatever the
 * Blueprint does with them stay as they are. The designer shows the Blueprint without the glass.
 *
 * The plate is lit while the cursor is on the Button or the Button has the keyboard (WBP_LightButton lights its
 * lettering by the same two). For a screen that is worked with the keys: Take Keys gives the Button the keyboard,
 * Press does what a click does.
 *
 * When the button dissolves, the plate goes with it. It reads the Blueprint's own number for that (Dissolve Variable:
 * WBP_LightButton's Fade Progress, 0 to 1 over its Fade Duration after a click) and goes by it, in the way Vanish
 * says. When the Blueprint sets the number back (Reset Button), the plate comes back the same way.
 */
UCLASS()
class UShiftGlassButton : public UUserWidget
{
    GENERATED_BODY()

public:
    UShiftGlassButton(const FObjectInitializer& ObjectInitializer);

    /** Off = the Blueprint as it was made: no plate, nothing moved. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    bool bGlass = true;

    /** The plate's size, in pixels of a 1080-high screen. The widget's outermost Size Box is set to it, so the button is
        the plate. The art is drawn for 400 x 72; another shape stretches it. A 0 leaves the Blueprint's own number.
        (WBP_LightButton's lettering is 48 px tall there, and CONTINUE 305 wide: a font size of 36 is 48 pixels.) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    FVector2D PlateSize = FVector2D(400.0, 72.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    EShiftGlassLabel LabelPlace = EShiftGlassLabel::Center;

    /** The glass ... */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Art")
    TSoftObjectPtr<UTexture2D> FillArt;

    /** ... the light of its border (a white picture, drawn in Light Color) ... */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Art")
    TSoftObjectPtr<UTexture2D> RimArt;

    /** ... and what hover adds (white, larger than the plate by Halo Reach all round). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Art")
    TSoftObjectPtr<UTexture2D> HoverArt;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Art")
    float HaloReach = 32.f;

    /** The border's light and the halo: the chapter panes' blue, paled. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    FLinearColor LightColor = FLinearColor(0.61f, 0.71f, 1.f, 1.f);

    /** How bright the glass is at rest: 1 = as it is painted. Hovered it is 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    float FillRest = 0.75f;

    /** How much the glass covers what is behind it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float FillAlpha = 0.88f;

    /** The light of the border at rest. Hovered it is 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    float RimRest = 0.62f;

    /** The glow toward the border and the halo outside it that hover adds: 0 = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    float HoverLight = 0.75f;

    /** How large a hovered button is (plate and lettering): 1 = as at rest. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    float HoverScale = 1.025f;

    /** How far a hovered button moves up, in pixels of a 1080-high screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass")
    float HoverLift = 3.f;

    /** Seconds from resting to hovered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass", meta = (ClampMin = "0.02"))
    float HoverSeconds = 0.2f;

    /** The plate of a button that is not enabled is this much of an enabled one's. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DisabledLook = 0.5f;

    // ---------------------------------------------------------------- the dissolve
    /** A number of the Blueprint that runs from 0 to 1 while the button dissolves. The plate goes by it, and comes
        back when it is back at 0. None, or no such number: the plate goes only when Set Dissolve says so. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    FName DissolveVariable = TEXT("FadeProgress");

    /** The way the plate goes. A ShiftGlassLook in the level says it instead, when there is one. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    EShiftGlassVanish Vanish = EShiftGlassVanish::LightsOut;

    /** Lights Out: the line of light (a white picture, drawn in Line Color), how far it reaches beyond the plate at
        either end and how tall its picture is drawn, in pixels of a 1080-high screen. Without the picture the plate fades. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    TSoftObjectPtr<UTexture2D> LineArt;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    FLinearColor LineColor = FLinearColor(0.85f, 0.91f, 1.f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    float LineReach = 20.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    float LineHeight = 28.f;

    /** Lift: how far the plate rises while it fades, in pixels of a 1080-high screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    float LiftRise = 14.f;

    /** Wipe and Grain: what the plate is drawn with while it goes: a material for widgets with the parameters Art (the
        picture), Grain (the order it goes in), Dissolve (0 .. 1), EdgeColor, Soft and EdgeLight. The setup script makes
        it. Without it the plate fades. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    TSoftObjectPtr<UMaterialInterface> DissolveMaterial;

    /** ... and the two orders: grey pictures the size of the plate; where one is dark the plate goes first. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    TSoftObjectPtr<UTexture2D> WipeArt;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve")
    TSoftObjectPtr<UTexture2D> GrainArt;

    /** Seconds the plate takes to come back once the number is back at 0. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Glass|Dissolve", meta = (ClampMin = "0.02"))
    float ReformSeconds = 0.35f;

    /** Makes the plate go by hand: 0 = whole .. 1 = gone. A negative number hands it back to Dissolve Variable. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Glass|Dissolve")
    void SetDissolve(float Amount);

    /** Gives the Button the keyboard: the keys are on this button now. It also calls the Button's On Hovered, so what
        the Blueprint does on hover (its sound) happens for the keys too. The keys leave it when something else takes
        the keyboard. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Glass")
    void TakeKeys();

    /** The Button has the keyboard. */
    UFUNCTION(BlueprintPure, Category = "Shift|Glass")
    bool HasKeys() const;

    /** The keys are on it, or the cursor is. */
    UFUNCTION(BlueprintPure, Category = "Shift|Glass")
    bool IsLit() const;

    /** Shown and enabled. */
    UFUNCTION(BlueprintPure, Category = "Shift|Glass")
    bool CanBePressed() const;

    /** What a click does: calls the Button's On Clicked. Nothing when the button cannot be pressed. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Glass")
    void Press();

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void AddGlass();
    void ApplyHover(float Eased);
    void ApplyVanish(float Amount);
    float ReadDissolve() const;
    UImage* AddLayer(const TCHAR* LayerName, UTexture2D* Art, float Outset);

    /** The Blueprint's Button. */
    UPROPERTY(Transient)
    TObjectPtr<UButton> GlassButton;

    /** The plate and the Button on it: what grows and lifts on hover. */
    UPROPERTY(Transient)
    TObjectPtr<UOverlay> GlassStack;

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> Plate;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Fill;

    UPROPERTY(Transient)
    TObjectPtr<UImage> HoverImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Rim;

    /** The line of light of Lights Out, and what holds it: over the plate, under the Button. */
    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> Flare;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Line;

    /** The two pictures a material can take away, and what they are drawn with while it does. */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FillTexture;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> RimTexture;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> FillDissolve;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RimDissolve;

    const FNumericProperty* DissolveNumber = nullptr;       // the Blueprint's number, found once
    bool bFillArt = false;
    bool bBreaking = false;         // the two pictures are drawn with the material just now
    bool bNoDissolveMaterial = false;
    bool bLookRead = false;         // the level's ShiftGlassLook has been asked
    float PlateShown = 1.f;         // how much of the plate the way it goes leaves to see
    float HoverNow = 0.f;           // 0 resting .. 1 fully hovered
    float ShownHover = -1.f;
    float ShownDim = -1.f;
    float HandDissolve = -1.f;      // Set Dissolve's number; below 0 = none
    float DissolveNow = 0.f;        // 0 whole .. 1 gone
    float ShownDissolve = 0.f;
};
