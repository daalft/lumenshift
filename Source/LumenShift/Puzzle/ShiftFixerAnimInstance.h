#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ShiftFixerAnimInstance.generated.h"

class UAnimSequence;

/** What the animation worker needs to draw one frame: the clip, the clip it is fading out of, and where each stands. */
struct FShiftFixerAnimProxy : public FAnimInstanceProxy
{
    FShiftFixerAnimProxy() = default;
    explicit FShiftFixerAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

    virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
    virtual bool Evaluate(FPoseContext& Output) override;

    const UAnimSequence* DrawClip = nullptr;
    const UAnimSequence* DrawFadingClip = nullptr;
    float DrawTime = 0.f;
    float DrawFadingTime = 0.f;
    float DrawFadingWeight = 0.f;
};

/**
 * Plays the Fixer's clips one at a time, like the single-node mode the mesh used
 * before, but fades from the old clip into the new one instead of cutting.
 * There is no Animation Blueprint behind it: the pose is put together in code.
 */
UCLASS(Transient, NotBlueprintable)
class UShiftFixerAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    /** Starts a clip from its first frame, fading out of whatever is showing over BlendSeconds. */
    void PlayFading(UAnimSequence* InClip, bool bInLoop, float InRate, float BlendSeconds);

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
    friend struct FShiftFixerAnimProxy;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> ShownClip;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> FadingClip;

    float ShownTime = 0.f;
    float ShownRate = 1.f;
    bool bShownLoop = true;

    float FadingTime = 0.f;
    float FadingRate = 1.f;
    bool bFadingLoop = true;

    /** 1 = only the old clip shows, 0 = the fade is over. */
    float FadingWeight = 0.f;
    float FadeSeconds = 0.2f;
};
