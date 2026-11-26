#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftMenuDirector.generated.h"

class ALight;
class AShiftChapterPane;
class AShiftFixer;
class UAkStateValue;
class UShiftChapterMenuWidget;

/** How a pane looks when a widget draws it (ShiftChapterMenuWidget): what it is at rest, and what hover adds. */
USTRUCT(BlueprintType)
struct FShiftPaneLook
{
    GENERATED_BODY()

    /** How bright the glass is at rest: 1 = as it is painted. Hovered it is 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float FillRest = 0.75f;

    /** How much the glass covers what is behind it: 1 = all of it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float FillAlpha = 0.88f;

    /** The light of the border at rest. Hovered it is 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float RimRest = 0.62f;

    /** The glow toward the border and the halo outside it that hover adds: 0 = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float HoverLight = 0.75f;

    /** How large a hovered pane is: 1 = as at rest. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float HoverScale = 1.025f;

    /** How far a hovered pane moves up, in pixels of a 1080-high screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float HoverLift = 3.f;

    /** Seconds from resting to hovered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.02"))
    float HoverSeconds = 0.2f;

    /** How bright the writing is at rest. Hovered it is 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float WritingRest = 0.86f;

    /** The gleam that crosses a pane once when it is hovered: how strong at its strongest (0 = no gleam) ... */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float Gleam = 0.16f;

    /** ... and how long it takes to cross. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.05"))
    float GleamSeconds = 0.55f;

    /** All of a pane that is not Built is this much of a built one's. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float NotBuilt = 0.6f;

    /** The border's light and the halo are the pane's color, paled this far toward white (0 = the color itself). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float Pale = 0.5f;

    /** A tab (TITLE SCREEN, QUIT) is this wide and this tall, in pixels of a 1080-high screen. Its art is drawn for 280 x 64. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "1.0"))
    float TabWidth = 280.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "1.0"))
    float TabHeight = 64.f;

    /** Between two tabs ... */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float TabGap = 32.f;

    /** ... and from the foot of the panes down to the tabs. The tabs stand in the middle under the row of panes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float TabsBelow = 56.f;

    /** The size of the word on a tab: its letters' size in pixels of a 1080-high screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "1.0"))
    float TabWord = 20.f;
};

/**
 * Runs the chapter menu. One of these stands in the level.
 *
 * When the level starts it gives the player the mouse cursor, puts the picture on Camera, brings it up from black and
 * sets the music state. After that it watches the cursor: the ShiftChapterPane under it is hovered, a left click picks
 * it. Left and Right (or A and D, or Up and Down) move along the panes in the order of their numbers, Enter or Space
 * picks. Escape or Backspace picks the pane whose Kind is Back: the way to the title screen.
 * It also sways every actor tagged Sway Tag a few degrees to and fro, slowly: the lamps in the background.
 * And it keeps a secret: a click on an actor tagged Egg Tag (the ghost light) sends Dancer dancing across the back of
 * the stage, from Dance From to Dance To, with Follow Spot on him and the music on Egg Music State until he is across.
 *
 * A widget (UMG) can draw the panes instead of their glass (ShiftChapterPane, Set Drawn By Widget). The cursor is then
 * not looked for on those panes: the widget says which one it is on (Set Pointed), and everything else goes on as
 * before. Get Menu Fade tells such a widget how black the picture is, so it can come and go with it.
 * With Panes In Widget on, the director puts such a widget on the screen itself: a ShiftChapterMenuWidget.
 */
UCLASS(Blueprintable)
class AShiftMenuDirector : public AActor
{
    GENERATED_BODY()

public:
    AShiftMenuDirector();

    /** The camera the menu is seen through. Empty = the first actor in the level tagged Camera Tag. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    TObjectPtr<AActor> Camera;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    FName CameraTag = TEXT("MenuCamera");

    /** Seconds the picture takes to come up from black. 0 = no fade. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "0.0"))
    float FadeInSeconds = 1.2f;

    /** Set when the level starts. Empty = the music is left as it is. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    TObjectPtr<UAkStateValue> MusicState;

    /** Actors with this tag are turned to and fro about the vertical: Sway Degrees either way, once in Sway Seconds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    FName SwayTag = TEXT("MenuShaft");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu")
    float SwayDegrees = 5.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu", meta = (ClampMin = "1.0"))
    float SwaySeconds = 19.f;

    // ---------------------------------------------------------------- the panes on the screen
    /** On: the panes and tabs are drawn on the screen by a ShiftChapterMenuWidget, which the director makes when the
        level starts, and their glass and 3D writing are not drawn. Off: they stand on the stage as glass. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Widget")
    bool bPanesInWidget = false;

    /** How that widget's panes look. Read once, when the level starts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Widget")
    FShiftPaneLook PaneLook;

    // ---------------------------------------------------------------- the secret
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    FName EggTag = TEXT("MenuEgg");

    /** How near the cursor has to be to the tagged thing, in pixels of a picture 1080 high. It is a thin thing to hit. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    float EggClickPixels = 34.f;

    /** The Fixer who dances. He is hidden until the click. Empty = no secret. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    TObjectPtr<AShiftFixer> Dancer;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    FVector DanceFrom = FVector(330.0, -560.0, 108.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    FVector DanceTo = FVector(330.0, 560.0, 108.0);

    /** A light that is switched on for the dance and turned to follow him. It stays where it hangs. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    TObjectPtr<ALight> FollowSpot;

    /** Set while he dances; Music State is set again when he is across. Empty = the music stays as it is. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Menu|Secret")
    TObjectPtr<UAkStateValue> EggMusicState;

    /** How black the picture is, 0 = clear .. 1 = black: the fade at the start of the menu, and the fade after a pane
        was picked. Both are camera fades, and those do not cover widgets. A widget that should come and go with the
        picture sets its Render Opacity to 1 minus this, every tick. 0 where the level has no ShiftMenuDirector. */
    UFUNCTION(BlueprintPure, Category = "Shift|Menu", meta = (WorldContext = "WorldContextObject"))
    static float GetMenuFade(const UObject* WorldContextObject);

    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    float GetPictureFade() const;
    void Select(AShiftChapterPane* Pane);
    bool IsCursorOnEgg(APlayerController* Player) const;
    void StartDance();
    void EndDance();

    /** The panes of the level, in the order of their numbers. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<AShiftChapterPane>> Panes;

    UPROPERTY(Transient)
    TObjectPtr<AShiftChapterPane> Selected;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> Swaying;

    TArray<FRotator> SwayBase;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> Eggs;

    bool bDancing = false;

    bool bByKeys = false;       // the selection was made with the keys, so a resting cursor does not take it away
    bool bDone = false;         // a chapter is opening
    bool bHadHit = false;
    FVector LastImpact = FVector::ZeroVector;
    float Clock = 0.f;

    /** The pane a widget said the cursor was on, the frame before. */
    UPROPERTY(Transient)
    TObjectPtr<AShiftChapterPane> PointedBefore;

    /** The widget that draws the panes, while Panes In Widget is on. */
    UPROPERTY(Transient)
    TObjectPtr<UShiftChapterMenuWidget> MenuWidget;

    FVector2D LastMouse = FVector2D::ZeroVector;
};
