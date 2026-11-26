#include "ShiftFixerAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"

namespace
{
    float AdvanceClip(const UAnimSequence* Clip, float Time, float Rate, bool bLoop, float DeltaSeconds)
    {
        if (!Clip)
        {
            return 0.f;
        }
        const float Length = Clip->GetPlayLength();
        if (Length <= KINDA_SMALL_NUMBER)
        {
            return 0.f;
        }
        Time += DeltaSeconds * Rate;
        return bLoop ? FMath::Fmod(Time, Length) : FMath::Min(Time, Length);
    }
}

// ------------------------------------------------------------------------------------ game thread
void UShiftFixerAnimInstance::PlayFading(UAnimSequence* InClip, bool bInLoop, float InRate, float BlendSeconds)
{
    // Back to the clip we were just fading out of (walk, idle, walk): turn the fade round where it stands.
    if (FadingClip && InClip == FadingClip && BlendSeconds > 0.f)
    {
        Swap(ShownClip, FadingClip);
        Swap(ShownTime, FadingTime);
        Swap(ShownRate, FadingRate);
        Swap(bShownLoop, bFadingLoop);
        FadingWeight = 1.f - FadingWeight;
        ShownRate = InRate;
        bShownLoop = bInLoop;
        FadeSeconds = BlendSeconds;
        return;
    }

    if (ShownClip && BlendSeconds > 0.f)
    {
        FadingClip = ShownClip;
        FadingTime = ShownTime;
        FadingRate = ShownRate;
        bFadingLoop = bShownLoop;
        FadingWeight = 1.f;
        FadeSeconds = BlendSeconds;
    }
    else
    {
        FadingClip = nullptr;
        FadingWeight = 0.f;
    }

    ShownClip = InClip;
    ShownTime = 0.f;
    ShownRate = InRate;
    bShownLoop = bInLoop;
}

void UShiftFixerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    ShownTime = AdvanceClip(ShownClip, ShownTime, ShownRate, bShownLoop, DeltaSeconds);
    if (FadingClip)
    {
        FadingTime = AdvanceClip(FadingClip, FadingTime, FadingRate, bFadingLoop, DeltaSeconds);
        FadingWeight -= DeltaSeconds / FMath::Max(FadeSeconds, 0.01f);
        if (FadingWeight <= 0.f)
        {
            FadingWeight = 0.f;
            FadingClip = nullptr;
        }
    }
}

FAnimInstanceProxy* UShiftFixerAnimInstance::CreateAnimInstanceProxy()
{
    return new FShiftFixerAnimProxy(this);
}

// ------------------------------------------------------------------------------------ the proxy
void FShiftFixerAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
    FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

    if (const UShiftFixerAnimInstance* FixerInstance = Cast<UShiftFixerAnimInstance>(InAnimInstance))
    {
        DrawClip = FixerInstance->ShownClip;
        DrawTime = FixerInstance->ShownTime;
        DrawFadingClip = FixerInstance->FadingClip;
        DrawFadingTime = FixerInstance->FadingTime;
        DrawFadingWeight = FixerInstance->FadingWeight;
    }
}

bool FShiftFixerAnimProxy::Evaluate(FPoseContext& Output)
{
    if (!DrawClip)
    {
        Output.ResetToRefPose();
        return true;
    }

    if (!DrawFadingClip || DrawFadingWeight <= 0.001f)
    {
        FAnimationPoseData OutData(Output);
        DrawClip->GetAnimationPose(OutData, FAnimExtractContext(static_cast<double>(DrawTime), false));
        return true;
    }

    FPoseContext NewPose(Output);
    FPoseContext OldPose(Output);
    FAnimationPoseData NewData(NewPose);
    FAnimationPoseData OldData(OldPose);
    DrawClip->GetAnimationPose(NewData, FAnimExtractContext(static_cast<double>(DrawTime), false));
    DrawFadingClip->GetAnimationPose(OldData, FAnimExtractContext(static_cast<double>(DrawFadingTime), false));

    // Ease the fade so neither end of it has a visible kink.
    const float OldWeight = FMath::SmoothStep(0.f, 1.f, DrawFadingWeight);
    FAnimationPoseData OutData(Output);
    FAnimationRuntime::BlendTwoPosesTogether(NewData, OldData, 1.f - OldWeight, OutData);
    return true;
}
