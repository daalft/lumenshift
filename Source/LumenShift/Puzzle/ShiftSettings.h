#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ShiftSettings.generated.h"

/** The three things whose loudness the player sets. */
UENUM(BlueprintType)
enum class EShiftVolume : uint8
{
    Music,
    Effects,
    Voice,
};

/**
 * What the player has set on the settings screen, kept between runs of the game. One per game instance: it is there
 * from the first level on and outlives every Open Level.
 *
 * Loudness. Three numbers from 0 (silent) to 1 (as it is mixed in Wwise), kept in GameUserSettings.ini. Each goes to a
 * game parameter of the Wwise project as the slider's place, 0 to 100: Volume_Music, Volume_SFX, Volume_Voice. In Wwise
 * those three stand on the Bus Volume of the Music bus, of the VFX and the Main Audio Bus (the effects go to both), and
 * of the Voice bus, each with a curve that turns the place into decibels: -12 at 50, -24 at 25, -40 at 10, silence at
 * 0. That curve is where the feel of the sliders is set: reshape it in Wwise, there is nothing of it in the code.
 * (It needs its many points. Wwise shows a piece of such a curve as a straight line over decibels but runs along it
 * evenly in amplitude, so one line from silence to full leaves everything above the lowest few places sounding alike.)
 * Until the Wwise project has the parameters, setting them does nothing.
 * They are set when the game starts and again after every level has loaded.
 *
 * The picture. Full screen or a window, the quality level and vertical sync are the engine's own user settings
 * (GameUserSettings): this class only asks for them in the words the settings screen uses.
 *
 * A change is heard and seen at once. Keep writes everything to disk; the settings screen calls it as it closes.
 */
UCLASS(Config = GameUserSettings)
class UShiftSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** The game's settings. None before the game instance is there (in the editor outside Play). */
    static UShiftSettings* Get(const UObject* WorldContextObject);

    // ---------------------------------------------------------------- loudness
    /** 0 = silent .. 1 = as mixed. */
    UFUNCTION(BlueprintPure, Category = "Shift|Settings")
    float GetVolume(EShiftVolume Which) const;

    /** Heard at once. Not written to disk until Keep. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void SetVolume(EShiftVolume Which, float Volume);

    // ---------------------------------------------------------------- the picture
    /** Full screen (a borderless window the size of the desktop) or a window. */
    UFUNCTION(BlueprintPure, Category = "Shift|Settings")
    bool IsFullscreen() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void SetFullscreen(bool bFullscreen);

    /** 0 low, 1 medium, 2 high, 3 epic. -1 when the levels are not all the same (set by hand in the .ini). */
    UFUNCTION(BlueprintPure, Category = "Shift|Settings")
    int32 GetQuality() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void SetQuality(int32 Level);

    UFUNCTION(BlueprintPure, Category = "Shift|Settings")
    bool IsVSync() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void SetVSync(bool bOn);

    /** Writes everything to disk. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Settings")
    void Keep();

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void ApplyVolumes() const;
    void HandleMapLoaded(UWorld* LoadedWorld);

    UPROPERTY(Config)
    float MusicVolume = 1.f;

    UPROPERTY(Config)
    float EffectsVolume = 1.f;

    UPROPERTY(Config)
    float VoiceVolume = 1.f;
};
