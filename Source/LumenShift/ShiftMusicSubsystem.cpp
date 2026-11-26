#include "ShiftMusicSubsystem.h"

#include "AkAudioEvent.h"
#include "Wwise/API/WwiseSoundEngineAPI.h"

DEFINE_LOG_CATEGORY_STATIC(LogShiftMusic, Log, All);

namespace
{
    // Matches Wwise 2025.1's AkCallbackFunc (AkEventCallbackFunc): the cookie
    // is now passed as its own argument instead of inside AkCallbackInfo.
    void AKSOUNDENGINE_CALL OnMusicEventEnded(
        AkCallbackType CallbackType,
        AkEventCallbackInfo* /*EventInfo*/,
        void* /*CallbackInfo*/,
        void* Cookie)
    {
        if (CallbackType == AK_EndOfEvent && Cookie)
        {
            auto* Ended = static_cast<std::atomic<bool>*>(Cookie);
            Ended->store(true, std::memory_order_release);
        }
    }
}

bool UShiftMusicSubsystem::RegisterMusicObjects()
{
    check(IsInGameThread());

    if (bObjectsRegistered)
    {
        return true;
    }

    auto* SoundEngine = IWwiseSoundEngineAPI::Get();
    if (!SoundEngine || !SoundEngine->IsInitialized())
    {
        UE_LOG(LogShiftMusic, Error, TEXT("Wwise is not initialized yet."));
        return false;
    }

    EmitterID = static_cast<AkGameObjectID>(
        reinterpret_cast<UPTRINT>(&EmitterToken));
    ListenerID = static_cast<AkGameObjectID>(
        reinterpret_cast<UPTRINT>(&ListenerToken));

    if (SoundEngine->RegisterGameObj(EmitterID, "Shift Music Emitter") != AK_Success)
    {
        UE_LOG(LogShiftMusic, Error, TEXT("Could not register the music emitter."));
        return false;
    }

    if (SoundEngine->RegisterGameObj(ListenerID, "Shift Music Listener") != AK_Success)
    {
        SoundEngine->UnregisterGameObj(EmitterID);
        UE_LOG(LogShiftMusic, Error, TEXT("Could not register the music listener."));
        return false;
    }

    // Route only this emitter to our persistent listener. Do not change the
    // integration's default listeners: spatial scene audio keeps using them.
    const AkGameObjectID Listener = ListenerID;
    if (SoundEngine->SetListeners(EmitterID, &Listener, 1) != AK_Success)
    {
        SoundEngine->UnregisterGameObj(EmitterID);
        SoundEngine->UnregisterGameObj(ListenerID);
        UE_LOG(LogShiftMusic, Error, TEXT("Could not route the music listener."));
        return false;
    }

    bObjectsRegistered = true;
    return true;
}

bool UShiftMusicSubsystem::EnsureMusicPlaying(UAkAudioEvent* InMusicEvent)
{
    check(IsInGameThread());

    if (!IsValid(InMusicEvent))
    {
        UE_LOG(LogShiftMusic, Error, TEXT("Assign Play_Music to the Music Event input."));
        return false;
    }

    if (IsMusicPlaying())
    {
        if (MusicEvent != InMusicEvent)
        {
            UE_LOG(LogShiftMusic, Error,
                TEXT("Another music event is active. Call StopMusic before replacing it."));
            return false;
        }
        return true;
    }

    if (!RegisterMusicObjects())
    {
        return false;
    }

    auto* SoundEngine = IWwiseSoundEngineAPI::Get();
    if (!SoundEngine || !SoundEngine->IsInitialized())
    {
        UE_LOG(LogShiftMusic, Error, TEXT("Wwise became unavailable before posting music."));
        return false;
    }

    // Remove any old callbacks using this cookie before reusing its state.
    SoundEngine->CancelEventCallbackCookie(&bPlaybackEnded);
    PlayingID = AK_INVALID_PLAYING_ID;
    MusicEvent = InMusicEvent;

    // Direct SDK posting does not load an event's resource data for us.
    // The integration's LoadData is used before the direct PostEvent call.
    if (!MusicEvent->IsLoaded())
    {
        MusicEvent->LoadData();
    }
    if (!MusicEvent->IsLoaded())
    {
        UE_LOG(LogShiftMusic, Error,
            TEXT("Music data did not load. Check generated SoundBanks, platform and packaging."));
        return false;
    }

    bPlaybackEnded.store(false, std::memory_order_release);
    PlayingID = SoundEngine->PostEvent(
        static_cast<AkUniqueID>(MusicEvent->GetWwiseShortID()),
        EmitterID,
        AK_EndOfEvent,
        &OnMusicEventEnded,
        &bPlaybackEnded);

    if (PlayingID == AK_INVALID_PLAYING_ID)
    {
        bPlaybackEnded.store(true, std::memory_order_release);
        UE_LOG(LogShiftMusic, Error,
            TEXT("PostEvent failed for %s. Check the Wwise Profiler."),
            *GetNameSafe(MusicEvent));
        return false;
    }

    UE_LOG(LogShiftMusic, Log, TEXT("Started %s, playing ID %u."),
        *GetNameSafe(MusicEvent), PlayingID);
    return true;
}

bool UShiftMusicSubsystem::IsMusicPlaying() const
{
    return PlayingID != 0 && !bPlaybackEnded.load(std::memory_order_acquire);
}

int64 UShiftMusicSubsystem::GetMusicPlayingID() const
{
    return IsMusicPlaying() ? static_cast<int64>(PlayingID) : 0;
}

void UShiftMusicSubsystem::StopMusic()
{
    check(IsInGameThread());

    if (auto* SoundEngine = IWwiseSoundEngineAPI::Get())
    {
        if (SoundEngine->IsInitialized() && bObjectsRegistered)
        {
            // Cancel first: no callback should access this cookie after teardown.
            SoundEngine->CancelEventCallbackCookie(&bPlaybackEnded);
            // Scoped to OUR emitter, not the global StopAll operation.
            SoundEngine->StopAll(EmitterID);
        }
    }

    PlayingID = 0;
    bPlaybackEnded.store(true, std::memory_order_release);
    // Keep the asset referenced so a queued stop does not race data unloading.
}

void UShiftMusicSubsystem::Deinitialize()
{
    StopMusic();

    if (auto* SoundEngine = IWwiseSoundEngineAPI::Get())
    {
        if (SoundEngine->IsInitialized() && bObjectsRegistered)
        {
            SoundEngine->UnregisterGameObj(EmitterID);
            SoundEngine->UnregisterGameObj(ListenerID);
        }
    }

    bObjectsRegistered = false;
    MusicEvent = nullptr;
    Super::Deinitialize();
}
