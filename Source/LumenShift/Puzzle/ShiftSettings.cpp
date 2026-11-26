#include "ShiftSettings.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "UObject/UObjectGlobals.h"
#include "Wwise/API/WwiseSoundEngineAPI.h"

DEFINE_LOG_CATEGORY_STATIC(LogShiftSettings, Log, All);

namespace
{
    // The game parameters of the Wwise project. Their value is the slider's place: 0 = silent .. 100 = as mixed.
    // What a place is in decibels is the curve each has on its bus in Wwise (see ShiftSettings.h), not anything here.
    const char* const SettingsMusicParameter = "Volume_Music";
    const char* const SettingsEffectsParameter = "Volume_SFX";
    const char* const SettingsVoiceParameter = "Volume_Voice";

    /** A loudness of 0 .. 1 as the game parameters take it. */
    float SettingsPlace(float Volume)
    {
        return 100.f * FMath::Clamp(Volume, 0.f, 1.f);
    }
}

UShiftSettings* UShiftSettings::Get(const UObject* WorldContextObject)
{
    if (!GEngine || !WorldContextObject)
    {
        return nullptr;
    }
    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<UShiftSettings>() : nullptr;
}

void UShiftSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // what Keep last wrote (a second game instance in the same editor session gets it this way too)
    LoadConfig();
    MusicVolume = FMath::Clamp(MusicVolume, 0.f, 1.f);
    EffectsVolume = FMath::Clamp(EffectsVolume, 0.f, 1.f);
    VoiceVolume = FMath::Clamp(VoiceVolume, 0.f, 1.f);
    UE_LOG(LogShiftSettings, Log, TEXT("Shift: loudness is music %.2f, effects %.2f, voice %.2f."), MusicVolume, EffectsVolume, VoiceVolume);

    ApplyVolumes();
    FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UShiftSettings::HandleMapLoaded);
}

void UShiftSettings::Deinitialize()
{
    FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
    Super::Deinitialize();
}

void UShiftSettings::HandleMapLoaded(UWorld* /*LoadedWorld*/)
{
    // Wwise keeps them across levels by itself; this is for a sound engine that was not up yet when the game started
    ApplyVolumes();
}

void UShiftSettings::ApplyVolumes() const
{
    IWwiseSoundEngineAPI* SoundEngine = IWwiseSoundEngineAPI::Get();
    if (!SoundEngine || !SoundEngine->IsInitialized())
    {
        return;
    }
    // no game object: they hold for everything that sounds
    SoundEngine->SetRTPCValue(SettingsMusicParameter, SettingsPlace(MusicVolume));
    SoundEngine->SetRTPCValue(SettingsEffectsParameter, SettingsPlace(EffectsVolume));
    SoundEngine->SetRTPCValue(SettingsVoiceParameter, SettingsPlace(VoiceVolume));
}

float UShiftSettings::GetVolume(EShiftVolume Which) const
{
    switch (Which)
    {
    case EShiftVolume::Music:
        return MusicVolume;
    case EShiftVolume::Effects:
        return EffectsVolume;
    case EShiftVolume::Voice:
    default:
        return VoiceVolume;
    }
}

void UShiftSettings::SetVolume(EShiftVolume Which, float Volume)
{
    const float Clamped = FMath::Clamp(Volume, 0.f, 1.f);
    switch (Which)
    {
    case EShiftVolume::Music:
        MusicVolume = Clamped;
        break;
    case EShiftVolume::Effects:
        EffectsVolume = Clamped;
        break;
    case EShiftVolume::Voice:
    default:
        VoiceVolume = Clamped;
        break;
    }
    ApplyVolumes();
}

// ------------------------------------------------------------------------------------------------ the picture
bool UShiftSettings::IsFullscreen() const
{
    const UGameUserSettings* User = UGameUserSettings::GetGameUserSettings();
    return User && User->GetFullscreenMode() != EWindowMode::Windowed;
}

void UShiftSettings::SetFullscreen(bool bFullscreen)
{
    UGameUserSettings* User = UGameUserSettings::GetGameUserSettings();
    if (!User)
    {
        return;
    }
    const FIntPoint Desktop = User->GetDesktopResolution();
    if (bFullscreen)
    {
        // a borderless window over the whole desktop: no change of display mode, and Alt+Tab stays quick
        User->SetFullscreenMode(EWindowMode::WindowedFullscreen);
        User->SetScreenResolution(Desktop);
    }
    else
    {
        // a window of three quarters of the desktop
        User->SetFullscreenMode(EWindowMode::Windowed);
        User->SetScreenResolution(FIntPoint(FMath::Max(960, Desktop.X * 3 / 4), FMath::Max(540, Desktop.Y * 3 / 4)));
    }
    User->ApplyResolutionSettings(false);
}

int32 UShiftSettings::GetQuality() const
{
    const UGameUserSettings* User = UGameUserSettings::GetGameUserSettings();
    return User ? FMath::Min(User->GetOverallScalabilityLevel(), 3) : 3;
}

void UShiftSettings::SetQuality(int32 Level)
{
    if (UGameUserSettings* User = UGameUserSettings::GetGameUserSettings())
    {
        // In the editor this is the editor's quality as well, until it is set back here or under Settings > Engine Scalability.
        User->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
        User->ApplyNonResolutionSettings();
    }
}

bool UShiftSettings::IsVSync() const
{
    const UGameUserSettings* User = UGameUserSettings::GetGameUserSettings();
    return User && User->IsVSyncEnabled();
}

void UShiftSettings::SetVSync(bool bOn)
{
    if (UGameUserSettings* User = UGameUserSettings::GetGameUserSettings())
    {
        User->SetVSyncEnabled(bOn);
        User->ApplyNonResolutionSettings();
    }
}

void UShiftSettings::Keep()
{
    SaveConfig();
    if (UGameUserSettings* User = UGameUserSettings::GetGameUserSettings())
    {
        User->SaveSettings();
    }
    UE_LOG(LogShiftSettings, Log, TEXT("Shift: the settings were written (music %.2f, effects %.2f, voice %.2f)."), MusicVolume, EffectsVolume, VoiceVolume);
}
