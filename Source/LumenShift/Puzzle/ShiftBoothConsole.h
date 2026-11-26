#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftBoothConsole.generated.h"

class APlayerController;
class AShiftBoothController;
class UAkAudioEvent;
class UAkStateValue;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 * The working controls on the booth's console: nine light buttons, the color shifter's hue strip and its knob.
 *
 * Every mesh it uses is modelled on the booth's shared origin (make_booth.py), so this actor goes exactly where
 * the console mesh is, with the same rotation, and all the pieces sit in their sockets.
 *
 * A button shows the color of the stage light with that number and sinks a little while that light is selected.
 * A click on a button selects its light; a click on the strip sends the selected light to the nearest stop.
 * Clicks are worked out on the panel's plane from the numbers below, so the meshes need no collision.
 * While one of these is in a level, the on-screen hue bar and light buttons stay away.
 */
UCLASS(Blueprintable)
class AShiftBoothConsole : public AActor
{
    GENERATED_BODY()

public:
    AShiftBoothConsole();

    static constexpr int32 NumButtons = 9;

    /** In the music room the nine caps select tracks instead of stage lights. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Music Room")
    bool bMusicRoom = false;

    /** MusicState values for buttons 1-9. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Music Room")
    TArray<TObjectPtr<UAkStateValue>> MusicTracks;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Music Room")
    TArray<FText> TrackNames;

    UFUNCTION(BlueprintCallable, Category = "Shift|Console|Music Room")
    void SelectTrack(int32 Index);

    UFUNCTION(BlueprintPure, Category = "Shift|Console|Music Room")
    int32 GetSelectedTrack() const { return SelectedTrack; }

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Console")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Console")
    TArray<TObjectPtr<UStaticMeshComponent>> Buttons;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Console")
    TObjectPtr<UStaticMeshComponent> Strip;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Console")
    TObjectPtr<UStaticMeshComponent> Knob;

    /** The little screen in the console's left bay: a ShiftTerminalWidget drawn onto the panel. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Console")
    TObjectPtr<UWidgetComponent> Screen;

    // ---------------------------------------------------------------- assets
    /** SM_BoothButton_1 to _9, in that order. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TArray<TObjectPtr<UStaticMesh>> ButtonMeshes;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TObjectPtr<UStaticMesh> StripMesh;

    /** Modelled at the left end of the strip; it is slid toward the right end. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TObjectPtr<UStaticMesh> KnobMesh;

    /** Goes on a button whose light exists. Parameters: Color, Strength. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TObjectPtr<UMaterialInterface> LitMaterial;

    /** The cap of a button with no light behind it: dark, so the lit ones are what the eye finds. Empty = the mesh's own cap. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TObjectPtr<UMaterialInterface> DeadCapMaterial;

    /** The number on every cap (material slot 1). Empty = the mesh's own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Assets")
    TObjectPtr<UMaterialInterface> DigitMaterial;

    // ---------------------------------------------------------------- where things are on the panel (centimetres, this actor's space)
    /** The middle of button 1, and how far apart the buttons are along the strip's direction. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    FVector FirstButton = FVector(-15.5, 10.0, -20.5);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    double ButtonSpacing = 4.8;

    /** Half the size of the square a click on a button may land in. The cap itself is 1.7. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    double ButtonReach = 2.3;

    /** The two ends of the hue strip's centre line: magenta on the left, magenta again on the right. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    FVector StripLeft = FVector(-21.6, 9.0, -24.8);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    FVector StripRight = FVector(-21.6, 44.0, -24.8);

    /** How far above and below the strip's centre line a click still counts. The strip itself is 1.8. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    double StripReach = 3.2;

    /** Out of the panel, toward the player. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Panel")
    FVector PanelNormal = FVector(-0.583, 0.0, 0.813);

    // ---------------------------------------------------------------- the screen
    /** The middle of the left bay, just above its surface. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Screen")
    FVector ScreenCentre = FVector(-19.1, -27.5, -23.2);

    /** The bay is 43 cm wide; the screen is drawn at Screen Pixels and scaled to that width. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Screen", meta = (ClampMin = "1.0"))
    double ScreenWidth = 43.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Screen")
    FVector2D ScreenPixels = FVector2D(860.0, 320.0);

    /** How strongly the screen glows. 1 is the plain text color, which the dark exposure leaves dim. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Screen", meta = (ClampMin = "0.0"))
    float ScreenGlow = 3.f;

    // ---------------------------------------------------------------- look
    /** How far the selected light's button sinks into the panel. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Look", meta = (ClampMin = "0.0"))
    float PressDepth = 0.5f;

    /** Glow of a button whose light is not selected, and of the one that is. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Look", meta = (ClampMin = "0.0"))
    float IdleStrength = 0.8f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Look", meta = (ClampMin = "0.0"))
    float SelectedStrength = 3.f;

    /** Strip lengths per second the knob can travel (it jumps ends when a light glides through magenta). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Look", meta = (ClampMin = "0.1"))
    float KnobSpeed = 4.f;

    // ---------------------------------------------------------------- sound hooks (optional)
    /**
     * Posted on this actor when another light button goes down: by a click on it, by its number key or by a click on
     * its fixture. The button that was down comes up in the same moment, so the sound is both. Not posted for the
     * light a room starts with.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Audio")
    TObjectPtr<UAkAudioEvent> ButtonSound;

    /** Posted when a click lands on a button that does nothing: no light behind it, or it is the one already down. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Console|Audio")
    TObjectPtr<UAkAudioEvent> DeadButtonSound;

    // ---------------------------------------------------------------- use
    /** A click at the mouse cursor. True when it landed on a button or on the strip. */
    bool HandleClick(AShiftBoothController* Booth);

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void ApplyAssets();
    bool PanelPointUnderCursor(const APlayerController* Player, FVector& OutPoint) const;
    static int32 LightIndexForButton(const AShiftBoothController* Booth, int32 Button);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Glows;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> PlainCaps;

    float KnobT = 0.5f;
    float Age = 0.f;

    /** The button that was down on the last tick, and whether any has been seen down yet: the first one makes no sound. */
    int32 DownButton = INDEX_NONE;
    bool bSeenButtonDown = false;
    int32 SelectedTrack = INDEX_NONE;
};
