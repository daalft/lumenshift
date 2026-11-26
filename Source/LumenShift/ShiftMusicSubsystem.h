#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include <atomic>
#include "ShiftMusicSubsystem.generated.h"

class UAkAudioEvent;

// Put both files in the same game runtime module. No project-specific API macro
// is needed for use from that module and its Blueprints.
UCLASS(BlueprintType)
class UShiftMusicSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // Call on the game thread, after setting MusicState. Returns false on error.
    // Repeated calls with the same event leave an active playback untouched.
    UFUNCTION(BlueprintCallable, Category = "Shift|Music")
    bool EnsureMusicPlaying(UAkAudioEvent* InMusicEvent);

    // Stops only this subsystem's music. Do not call during ordinary map travel.
    UFUNCTION(BlueprintCallable, Category = "Shift|Music")
    void StopMusic();

    UFUNCTION(BlueprintPure, Category = "Shift|Music")
    bool IsMusicPlaying() const;

    // Diagnostic ID for comparison before/after Open Level. Zero means stopped.
    UFUNCTION(BlueprintPure, Category = "Shift|Music")
    int64 GetMusicPlayingID() const;

    virtual void Deinitialize() override;

private:
    bool RegisterMusicObjects();

    // Keeps the event asset (and its loaded Wwise data) referenced across travel.
    UPROPERTY(Transient)
    TObjectPtr<UAkAudioEvent> MusicEvent;

    uint64 EmitterID = 0;
    uint64 ListenerID = 0;
    uint32 PlayingID = 0;
    bool bObjectsRegistered = false;

    // Stable, distinct addresses provide IDs for our own registered objects.
    uint8 EmitterToken = 0;
    uint8 ListenerToken = 0;

    // The Wwise callback writes only this atomic; it never accesses a UObject.
    std::atomic<bool> bPlaybackEnded{true};
};
