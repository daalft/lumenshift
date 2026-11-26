#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UObject/SoftObjectPath.h"
#include "ShiftSettingsWidget.generated.h"

class UAkAudioEvent;
class UBackgroundBlur;
class UImage;
class UOverlay;
class UShiftActionRow;
class UShiftChoiceRow;
class UShiftSettingsButton;
class UShiftSettingsRow;
class UShiftSliderRow;
class UShiftSwitchRow;
class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;
enum class EShiftVolume : uint8;

/** One entry of the credits: what somebody did (the small line) and who it was. */
USTRUCT()
struct FShiftCredit
{
    GENERATED_BODY()

    UPROPERTY()
    FString Role;

    UPROPERTY()
    FString Name;
};

/**
 * Who made the game, for the credits page. It is read from Config/DefaultGame.ini, so names are changed there and
 * not in the code:
 *
 *     [/Script/LumenShift.ShiftCredits]
 *     GameName=Lumen Shift
 *     ReleaseYear=2026
 *     +People=(Role="A GAME BY",Name="...")
 *     +People=(Role="THE FIXER",Name="...")
 *
 * Release Year is the last year in the notices of Wwise and Unreal, which both ask for the year the game comes out.
 * The notices themselves are in ShiftSettingsWidget.cpp: their wording is not ours to change.
 */
UCLASS(Config = Game, DefaultConfig)
class UShiftCredits : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(Config)
    FString GameName = TEXT("Lumen Shift");

    UPROPERTY(Config)
    int32 ReleaseYear = 2026;

    UPROPERTY(Config)
    TArray<FShiftCredit> People;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FShiftSettingsClosed);

/**
 * The settings screen: a plate of glass in the middle of the screen, over whatever is there. What is behind it goes
 * soft and dark while it is up. Open Settings makes it and puts it on the screen; it takes itself away again.
 *
 * It has two pages, named at its top: SETTINGS and CREDITS.
 *   SETTINGS   Audio: Music, Effects, Voice (sliders, 0 to 100; heard at once: the music as it plays, the other two by
 *              a sample each, Effects Sample and Voice Sample).
 *              Display: Window (full screen or a window), Quality (low to epic), Vertical sync.
 *              Progress: what is saved, and RESET, which wants a second press and then throws the save away.
 *   CREDITS    The game and who made it (ShiftCredits, from DefaultGame.ini), the Powered by Wwise logo with
 *              Audiokinetic's line, Unreal Engine's notices, the type faces.
 * At the foot: BACK.
 *
 * The mouse works everything. So do the keys: Up and Down (W, S, the D-pad) move along the rows and on to BACK,
 * Left and Right (A, D) change the row they are on, Enter or Space presses it, Tab (or Q, E, the shoulder buttons)
 * turns the page, Escape or Backspace (or the right face button) goes back. A click beside the plate goes back too.
 * (In the editor Escape stops Play before the game sees it: Backspace does the same thing.)
 *
 * The values are the game's ShiftSettings (loudness, which it passes on to Wwise) and the engine's user settings
 * (the picture). They are written to disk as the screen closes.
 */
UCLASS(Config = Game)
class UShiftSettingsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    /** Makes the screen and puts it over everything. On Credits = it opens on that page. None when there is no player. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Settings", meta = (WorldContext = "WorldContextObject"))
    static UShiftSettingsWidget* OpenSettings(const UObject* WorldContextObject, bool bOnCredits = false);

    /** Fired once the screen has gone. */
    UPROPERTY(BlueprintAssignable, Category = "Shift|Settings")
    FShiftSettingsClosed OnSettingsClosed;

    /** The same for C++. */
    DECLARE_DELEGATE(FOnClosed);
    FOnClosed OnClosed;

    /** Turns to the credits page, or back to the settings. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void ShowCredits(bool bNowCredits);

    /** Writes the settings and takes the screen away (it fades first). */
    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void Close();

    /** RESET was pressed twice while this screen was up: the save is gone. */
    UFUNCTION(BlueprintPure, Category = "Shift|Settings")
    bool WasProgressReset() const { return bProgressReset; }

    // ---------------------------------------------------------------- how it looks
    /** How strongly what is behind the screen is blurred: 0 = not at all. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings")
    float BlurStrength = 14.f;

    /** What is laid over the blurred picture, and how much of it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings")
    FLinearColor ScrimColor = FLinearColor(0.002f, 0.004f, 0.012f, 0.58f);

    /** How much the plate's glass covers what is behind it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PlateAlpha = 0.9f;

    /** The width of a page, in pixels of a 1080-high screen, and the least height it is given. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings")
    float PageWidth = 764.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings")
    float PageHeight = 470.f;

    /** Seconds the screen takes to come and to go. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift|Settings", meta = (ClampMin = "0.02"))
    float OpenSeconds = 0.26f;

    // ---------------------------------------------------------------- what the loudness sliders let the player hear
    /** Heard while the Effects slider is moved, at the loudness it is being set to: a Wwise event of the game that
        goes to the effects' buses and ends by itself. Config/DefaultGame.ini names another one under
        [/Script/LumenShift.ShiftSettingsWidget]. None = the slider is silent. */
    UPROPERTY(Config, EditAnywhere, Category = "Shift|Settings")
    FSoftObjectPath EffectsSample = FSoftObjectPath(TEXT("/Game/WwiseAudio/Play_Console_Button.Play_Console_Button"));

    /** The same for the Voice slider: a short line that goes to the Voice bus. (Music needs none: it is playing.) */
    UPROPERTY(Config, EditAnywhere, Category = "Shift|Settings")
    FSoftObjectPath VoiceSample = FSoftObjectPath(TEXT("/Game/WwiseAudio/Play_Fixer_2S.Play_Fixer_2S"));

protected:
    virtual void NativeOnInitialized() override;
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void BuildTree();
    UWidget* BuildSettingsPage();
    UWidget* BuildCreditsPage();
    UTextBlock* MakeWriting(const TCHAR* PartName, const TCHAR* Face, float Size, int32 LetterSpacing, const FLinearColor& Color, const FText& Words);
    UImage* MakeRule(const TCHAR* PartName, float Length);
    void AddCaption(UVerticalBox* To, const TCHAR* PartName, const FText& Words);
    void AddRow(UVerticalBox* To, UShiftSettingsRow* Row, const FText& RowLabel);
    void AddGap(UVerticalBox* To, const TCHAR* PartName, float Height);

    void ApplyShown(float Eased);
    void Finish();
    void Sound(UAkAudioEvent* Event) const;
    UAkAudioEvent* LoadSample(const FSoftObjectPath& Path) const;
    void PlaySample(EShiftVolume Which);

    // ---- the keys: a stop is a row of the settings page, or (the last stop) BACK
    int32 NumStops() const;
    int32 FirstStop() const;
    UShiftSettingsRow* RowAt(int32 Stop) const;
    void MoveKeys(int32 Direction);
    void SetKeys(int32 Stop);
    void ClearKeys();

    void DisarmReset();

    void HandleRowPointed(int32 Stop);
    void HandleButtonPointed();
    void HandleVolumeChanged(EShiftVolume Which);
    void HandleVolumeReleased(EShiftVolume Which);
    void HandleWindowChanged();
    void HandleQualityChanged();
    void HandleVSyncChanged();
    void HandleResetPressed();
    void HandleSettingsHeading();
    void HandleCreditsHeading();
    void HandleBackPressed();

    UPROPERTY(Transient)
    TObjectPtr<UBackgroundBlur> Blur;

    UPROPERTY(Transient)
    TObjectPtr<UImage> Scrim;

    /** The plate and everything on it: what comes up and fades. */
    UPROPERTY(Transient)
    TObjectPtr<UOverlay> Plate;

    UPROPERTY(Transient)
    TObjectPtr<UWidgetSwitcher> Pages;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSettingsButton> SettingsHeading;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSettingsButton> CreditsHeading;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSettingsButton> BackButton;

    /** The rows of the settings page, from the top. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UShiftSettingsRow>> Rows;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSliderRow> MusicRow;

    UPROPERTY(Transient)
    TObjectPtr<UAkAudioEvent> EffectsSampleSound;

    UPROPERTY(Transient)
    TObjectPtr<UAkAudioEvent> VoiceSampleSound;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSliderRow> EffectsRow;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSliderRow> VoiceRow;

    UPROPERTY(Transient)
    TObjectPtr<UShiftChoiceRow> WindowRow;

    UPROPERTY(Transient)
    TObjectPtr<UShiftChoiceRow> QualityRow;

    UPROPERTY(Transient)
    TObjectPtr<UShiftSwitchRow> VSyncRow;

    UPROPERTY(Transient)
    TObjectPtr<UShiftActionRow> ProgressRow;

    /** The title screen's own two sounds: the cursor comes onto something, something is pressed. */
    UPROPERTY(Transient)
    TObjectPtr<UAkAudioEvent> PointSound;

    UPROPERTY(Transient)
    TObjectPtr<UAkAudioEvent> PressSound;

    bool bCredits = false;
    bool bClosing = false;
    bool bFinished = false;
    bool bKept = false;             // the settings were written
    bool bProgressReset = false;
    bool bByKeys = false;           // a row or BACK is lit by the keys just now
    bool bCursorKnown = false;
    int32 KeyStop = INDEX_NONE;     // where the keys are, or where the cursor last was
    float Shown = 0.f;              // 0 gone .. 1 fully up
    float ShownBefore = -1.f;
    float ResetArmed = 0.f;         // seconds RESET still waits for its second press; 0 = it does not
    double EffectsSampleOver = 0.0; // when the Effects slider's sample has died away and may sound again (FPlatformTime::Seconds)
    double VoiceSampleOver = 0.0;
    FVector2D LastCursor = FVector2D::ZeroVector;
};
