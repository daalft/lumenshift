#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "ShiftTitleScreen.generated.h"

class UImage;
class UShiftGlassButton;
class UShiftSettingsWidget;
class UTextBlock;
class UTexture2D;

/**
 * A parent class for the title screen made as a Widget Blueprint (WBP_MainMenu). It adds, without the Blueprint having
 * to change:
 *
 *   - light round the title and a hairline under it. The title is the Text Block with the largest letters (or the one
 *     called Title Name). Both pictures are put into the Canvas Panel the title stands in, behind it and under it,
 *     and follow its size;
 *   - an entrance: when the screen opens the title comes up, then the hairline grows from the left, then the buttons
 *     come one after another, each rising a little. Any key ends it at once;
 *   - the keys: Up and Down (or W and S, or the D-pad) move along the buttons, Enter or Space (or the bottom face
 *     button) presses the one they are on. "On" is the keyboard itself: the button's Button has it, so everything that
 *     lights a Button with the keyboard lights. The mouse goes on working; moving it takes the keyboard off the button.
 *
 * The buttons are the ShiftGlassButtons in the tree (WBP_LightButton, once that Blueprint has ShiftGlassButton for a
 * parent), in the order they stand in. What PLAY and QUIT do stays in the Blueprint.
 * The designer shows the Blueprint as it was made.
 *
 * Three buttons are given their work here, by the name they have in the Blueprint. Each does it once it has dissolved
 * after a click, as PLAY does in the Blueprint (WBP_LightButton's event dispatcher On Dissolve Finished):
 *   - Settings Button opens the settings screen (ShiftSettingsWidget) over the title screen. When that screen has
 *     gone, the button is made whole again (WBP_LightButton's Reset Button);
 *   - Credits Button, if the Blueprint has one, opens the same screen on its credits page;
 *   - Continue Button is shown only while there is something to continue (ShiftProgress). Clicked, the picture goes
 *     black and the level the save names opens: the room the player was last in.
 */
UCLASS()
class UShiftTitleScreen : public UUserWidget
{
    GENERATED_BODY()

public:
    UShiftTitleScreen(const FObjectInitializer& ObjectInitializer);

    /** Off = the Blueprint as it was made: nothing added, no entrance, no keys. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title")
    bool bDress = true;

    // ---------------------------------------------------------------- the title's light
    /** The Text Block that is the title. None = the one with the largest letters. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    FName TitleName;

    /** The light round the title: a picture of the title's own words, blurred, without the letters. It is drawn for the
        words LUMEN SHIFT in Italiana; for other words draw a new one (textures/TitleUI/make_title_ui.py). Empty = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    TSoftObjectPtr<UTexture2D> GlowArt;

    /** The size of the title's Text Block that picture is drawn for, and how far the picture reaches beyond it all
        round. A title of another size gets the picture stretched to fit. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    FVector2D GlowDrawnFor = FVector2D(992.5, 176.7);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    float GlowMargin = 128.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float GlowOpacity = 1.f;

    /** The hairline under the title (a white picture that fades toward its right end, drawn in Rule Color). Empty = none. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    TSoftObjectPtr<UTexture2D> RuleArt;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    FLinearColor RuleColor = FLinearColor(0.61f, 0.71f, 1.f, 1.f);

    /** How long the hairline is, as a part of the title's width, and how thick, in pixels of a 1080-high screen. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    float RuleLength = 0.72f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    float RuleThickness = 2.f;

    /** Where the hairline starts, from the lower left corner of the title's Text Block. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Light")
    FVector2D RuleOffset = FVector2D(4.0, -4.0);

    // ---------------------------------------------------------------- the entrance
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    bool bEntrance = true;

    /** Seconds after the screen opens at which the title starts to come up, and how long it takes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    float TitleDelay = 0.3f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance", meta = (ClampMin = "0.01"))
    float TitleSeconds = 0.9f;

    /** The same for the hairline, which grows from its left end. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    float RuleDelay = 0.8f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance", meta = (ClampMin = "0.01"))
    float RuleSeconds = 0.7f;

    /** When the first button starts, how long after it each next one starts, how long one takes, and how many pixels
        it rises while it comes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    float ButtonsDelay = 1.1f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    float ButtonStagger = 0.12f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance", meta = (ClampMin = "0.01"))
    float ButtonSeconds = 0.45f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Entrance")
    float ButtonRise = 10.f;

    // ---------------------------------------------------------------- the keys
    /** Off = the mouse only, as the Blueprint was made. On, the screen takes the keyboard whenever nothing else has it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title")
    bool bKeys = true;

    // ---------------------------------------------------------------- what three of the buttons do
    /** The names the three buttons have in the Blueprint. None, or no such button: nothing is done for it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
    FName SettingsButtonName = TEXT("SettingsButton");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
    FName CreditsButtonName = TEXT("CreditsButton");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
    FName ContinueButtonName = TEXT("ContinueButton");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
	FName MusicButtonName = TEXT("MusicButton");

    /** The button Blueprint's event dispatcher that fires once a clicked button has dissolved, and its function that
        makes the button whole again. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
    FName DissolvedEvent = TEXT("OnDissolveFinished");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
    FName ResetFunction = TEXT("ResetButton");

    /** Seconds the picture takes to go black before CONTINUE opens its level. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons", meta = (ClampMin = "0.0"))
    float ContinueFadeSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Title|Buttons")
	FName MusicLevelName = TEXT("L_Music");

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
    void FindTitle();
    void AddTitleLight();
    void PlaceTitleLight();
    void ShowTitle(float Shown);
    void ShowRule(float Shown);
    void RunEntrance(float DeltaSeconds);
    void FinishEntrance();
    void WatchKeys();
    void MoveKeyed(int32 Direction);
    void PressKeyed();
    void TakeKeysBack();

    UShiftGlassButton* FindGlassButton(FName ButtonName) const;
    void WhenDissolved(UShiftGlassButton* Glass, FName Handler);
    void MakeWhole(UShiftGlassButton* Glass);
    void OpenScreen(bool bOnCredits, UShiftGlassButton* From);
    void ShowContinue();
    void ShowMusicRoom();
    void RunLeaving(float DeltaSeconds);
    void HandleScreenClosed();

    UFUNCTION()
    void HandleSettingsDissolved();

    UFUNCTION()
    void HandleCreditsDissolved();

    UFUNCTION()
    void HandleContinueDissolved();

	UFUNCTION()
	void HandleMusicDissolved();

    UPROPERTY(Transient)
    TArray<TObjectPtr<UShiftGlassButton>> GlassButtons;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> TitleText;

    UPROPERTY(Transient)
    TObjectPtr<UImage> GlowImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> RuleImage;

    /** The settings screen, while it is up. */
    UPROPERTY(Transient)
    TObjectPtr<UShiftSettingsWidget> SettingsScreen;

    /** The button that opened it. */
    UPROPERTY(Transient)
    TObjectPtr<UShiftGlassButton> OpenedBy;

    FTimerHandle EntranceGuard;
    FVector2D PlacedFor = FVector2D::ZeroVector;    // the title's size the pictures were last placed for
    FVector2D LastCursor = FVector2D::ZeroVector;
    bool bPlaced = false;
    bool bEntering = false;
    bool bCursorKnown = false;
    float EntranceAge = 0.f;
    float TitleShown = 1.f;
    FName LeavingFor;           // the level CONTINUE is about to open
    bool bLeaving = false;      // the picture is going black for it
    float LeavingAge = 0.f;
};
