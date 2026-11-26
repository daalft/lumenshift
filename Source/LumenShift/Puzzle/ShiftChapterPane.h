#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftChapterPane.generated.h"

class APlayerController;
class UAkAudioEvent;
class UAkComponent;
class UBoxComponent;
class UMaterialInterface;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UWidgetComponent;

/** What a pane of the chapter menu is. */
UENUM(BlueprintType)
enum class EShiftPaneKind : uint8
{
    Chapter,    // a chapter: the word CHAPTER, its number, its title. Picked, it opens Level To Open
    Back,       // a small tab with one word on it (its Title). Picked, it opens Level To Open: the title screen
    Quit,       // a small tab with one word on it. Picked, the game ends
};

/**
 * One pane of the chapter menu: a standing slab of glass in the chapter's color, with its number and title on the
 * face and its own stage light shining through it onto the floor behind.
 *
 * The ShiftMenuDirector in the level tells it when the cursor is on it (Set Hovered) and when it is picked (Choose).
 * Hovered, it slides out of the row a little, its edge and its lamp come up. Picked, the picture goes black and Level
 * To Open opens. A pane that is not Built still answers: it shows Not Built Text for a moment and opens nothing.
 * A chapter that has been finished (the save says so, see ShiftProgress) says so under its title: Completed Text.
 * Kind makes it one of the two small tabs instead: back to the title screen, or quit.
 *
 * A widget (UMG) can draw the pane in its place: Set Drawn By Widget takes the glass and the writing away and leaves
 * the lamp, the sounds and everything the pane does. The widget then says when the cursor is on it (Set Pointed) and
 * reads from the pane what to show: Is Hovered, Get Line.
 */
UCLASS(Blueprintable)
class AShiftChapterPane : public AActor
{
    GENERATED_BODY()

public:
    AShiftChapterPane();

    // ---------------------------------------------------------------- components
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<USceneComponent> Root;

    /** What moves when the pane is hovered: the glass and its label. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<USceneComponent> Slide;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<UStaticMeshComponent> Pane;

    /** What the cursor is tested against. It does not move with the glass, so the hover cannot flicker at its edge. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<UBoxComponent> Hit;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<UWidgetComponent> Label;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<USpotLightComponent> Lamp;

    /** The click (Choose Event or Denied Event) sounds from here, at Click Volume. The hover sound comes from the actor itself. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    TObjectPtr<UAkComponent> ClickVoice;

    // ---------------------------------------------------------------- what it stands for
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    EShiftPaneKind Kind = EShiftPaneKind::Chapter;

    /** A chapter's number. It is also the pane's place in the row for the arrow keys, so give the tabs high numbers. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    int32 Number = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FText Title;

    /** Opened when the pane is picked, for example /Game/Maps/L_Tutorial_1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FName LevelToOpen;

    /** The color of the glass, its edge and its lamp. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FLinearColor Hue = FLinearColor(1.f, 0.10f, 0.07f, 1.f);

    /** Off: the pane is dim, and picking it only shows Not Built Text. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    bool bBuilt = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FText NotBuiltText;

    /** Under the title of a chapter the player has finished: picking it plays it again. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    FText CompletedText;

    /** Only in the editor's Play: the chapter is shown as finished whatever the save says, so the menu can be looked at
        without playing the chapter through. A built game goes by the save alone. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter")
    bool bPreviewCompleted = false;

    // ---------------------------------------------------------------- assets
    /** The slab, standing on its origin, thin along X, its faces toward -X and +X. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    TObjectPtr<UStaticMesh> PaneMesh;

    /** For the faces. Parameters: Tint (vector), Hover and Dim (scalars). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    TObjectPtr<UMaterialInterface> GlassMaterial;

    /** For the rim. Parameters: Color (vector), Strength (scalar). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    TObjectPtr<UMaterialInterface> EdgeMaterial;

    /** The mesh's material slots by name: the importer does not promise their order. Not found = slot 0 and slot 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    FName GlassSlotName = TEXT("ChapterGlassMat");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    FName EdgeSlotName = TEXT("ChapterEdgeMat");

    /** The size of the mesh, in cm: the click area and the label follow it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    FVector2D PaneSize = FVector2D(140.0, 250.0);

    /** The radius of the mesh's corners, in cm. With Pane Size it goes to the glass material (its parameter PaneSize),
        which draws the light edge just inside the border from it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    float CornerRadius = 6.f;

    /** The label is laid out for this many pixels and stretched over the face. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Assets")
    FVector2D LabelPixels = FVector2D(560.0, 1000.0);

    // ---------------------------------------------------------------- the lamp
    /** Where the lamp hangs and what it is aimed at, in this actor's space. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Lamp")
    FVector LampOffset = FVector(-150.0, 0.0, 380.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Lamp")
    FVector LampTarget = FVector(170.0, 0.0, 0.0);

    /** 0 = this pane has no lamp. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Lamp")
    float LampCandelas = 2500.f;

    /** Half the cone's angle, in degrees. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Lamp")
    float LampConeDegrees = 13.f;

    /** How strongly the lamp shows in the haze (its Volumetric Scattering Intensity). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Lamp")
    float LampHaze = 4.f;

    // ---------------------------------------------------------------- how it behaves
    /** Seconds from resting to fully hovered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look", meta = (ClampMin = "0.02"))
    float HoverSeconds = 0.25f;

    /** How far the glass moves when hovered, in this actor's space (-X is out of its front face). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look")
    FVector HoverSlide = FVector(-24.0, 0.0, 8.0);

    /** The lamp is this many times brighter when the pane is hovered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look")
    float HoverLampBoost = 2.5f;

    /** Strength of the rim's glow, resting and hovered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look")
    float EdgeGlow = 3.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look")
    float EdgeHoverGlow = 10.f;

    /** How bright the writing is (a tint above 1, because the picture is exposed for a dark stage). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look")
    float LabelGlow = 3.f;

    /** Everything about a pane that is not Built is this much of a built one's. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float UnbuiltDim = 0.3f;

    /** Seconds the picture takes to go black once the pane is picked. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look", meta = (ClampMin = "0.0"))
    float FadeSeconds = 0.8f;

    /** Seconds Not Built Text stays. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Look", meta = (ClampMin = "0.1"))
    float NoteSeconds = 2.2f;

    // ---------------------------------------------------------------- sounds
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Audio")
    TObjectPtr<UAkAudioEvent> HoverEvent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Audio")
    TObjectPtr<UAkAudioEvent> ChooseEvent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Audio")
    TObjectPtr<UAkAudioEvent> DeniedEvent;

    /** How loud this pane's click is (Choose Event or Denied Event): 1 = as the event is mixed in Wwise, 0.25 = 12 dB quieter. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Chapter|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float ClickVolume = 1.f;

    // ---------------------------------------------------------------- use
    UFUNCTION(BlueprintCallable, Category = "Shift|Chapter")
    void SetHovered(bool bNowHovered);

    UFUNCTION(BlueprintPure, Category = "Shift|Chapter")
    bool IsHovered() const { return bHovered; }

    /** The pane is picked. True when it is now opening its level or ending the game: nothing else should be picked after that. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Chapter")
    bool Choose(APlayerController* Player);

    // ---------------------------------------------------------------- for a widget that draws the pane (UMG)
    /** The pane with this number in this level: a chapter's number, or a tab's. None = there is no such pane. */
    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget", meta = (WorldContext = "WorldContextObject"))
    static AShiftChapterPane* FindPane(const UObject* WorldContextObject, int32 PaneNumber);

    /** On: a widget draws this pane. Its glass and the writing on it are not drawn any more, and the cursor is not
        looked for on its click box: the widget says where the cursor is, with Set Pointed. The lamp, the sounds and
        all the pane does when it is hovered or picked stay as they are. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Chapter|Widget")
    void SetDrawnByWidget(bool bNowDrawnByWidget);

    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    bool IsDrawnByWidget() const { return bDrawnByWidget; }

    /** The widget that draws this pane says whether the cursor is on it. The ShiftMenuDirector then hovers the pane,
        and a click picks it, as with a pane the cursor is found on. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Chapter|Widget")
    void SetPointed(bool bNowPointed);

    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    bool IsPointed() const { return bPointed; }

    /** A chapter the player has finished (in the editor's Play also one with Preview Completed). Known from Begin Play on. */
    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    bool IsCompleted() const { return bCompleted; }

    /** The line under the title as it is now: Not Built Text for Note Seconds after the pane was picked in vain
        (Is Note is then true), else Completed Text for a finished chapter, else nothing. */
    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    FText GetLine(bool& bIsNote) const;

    /** True from the moment the pane is picked and the picture starts to go black. */
    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    bool IsChosen() const { return bChosen; }

    /** How black the picture has gone since this pane was picked: 0 = it was not picked, 1 = black. */
    UFUNCTION(BlueprintPure, Category = "Shift|Chapter|Widget")
    float GetFadeOut() const;

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void ApplyAssets();
    void ApplyLook();
    void ApplyDrawn();
    void ShowNote(const FText& Note);
    void PostClick(UAkAudioEvent* Event);

    bool bLabelWritten = false;
    bool bCompleted = false;    // a chapter the player has finished
    bool bHovered = false;
    float Hover = 0.f;          // 0 resting .. 1 fully hovered
    bool bChosen = false;
    float OpenIn = 0.f;
    float NoteLeft = 0.f;
    FText ShownNote;            // what Show Note was last given: empty when there is no note
    bool bDrawnByWidget = false;
    bool bPointed = false;      // the widget that draws the pane says the cursor is on it
};
