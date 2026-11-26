#include "ShiftHue.h"

namespace
{
    // Below this length the averaged beams count as white. Two beams 180 degrees apart
    // give 0; two beams 150 degrees apart give 0.26 and stay (pale) colored.
    constexpr double WhiteBelow = 0.2;

    // A mix within this many degrees of a stop is that stop.
    constexpr float MatchTolerance = 8.f;

    // The ghost starts to brighten when the mix is this close to its color.
    constexpr float GlowRange = 60.f;
}

float UShiftHueLibrary::HueToDegrees(EShiftHue Hue)
{
    return Hue == EShiftHue::White ? 0.f : 30.f * static_cast<float>(static_cast<uint8>(Hue));
}

int32 UShiftHueLibrary::HueToWheelIndex(EShiftHue Hue)
{
    return static_cast<int32>(static_cast<uint8>(Hue));
}

float UShiftHueLibrary::WrapDegrees(float Degrees)
{
    const float Wrapped = FMath::Fmod(Degrees, 360.f);
    return Wrapped < 0.f ? Wrapped + 360.f : Wrapped;
}

FLinearColor UShiftHueLibrary::DegreesToColor(float Degrees)
{
    // FLinearColor::HSVToLinearRGB reads R as hue (0..360), G as saturation, B as value.
    return FLinearColor(WrapDegrees(Degrees), 1.f, 1.f, 1.f).HSVToLinearRGB();
}

FLinearColor UShiftHueLibrary::HueToColor(EShiftHue Hue)
{
    return Hue == EShiftHue::White ? FLinearColor::White : DegreesToColor(HueToDegrees(Hue));
}

float UShiftHueLibrary::DeltaDegrees(float FromDegrees, float ToDegrees)
{
    float Delta = FMath::Fmod(ToDegrees - FromDegrees, 360.f);
    if (Delta > 180.f)
    {
        Delta -= 360.f;
    }
    else if (Delta < -180.f)
    {
        Delta += 360.f;
    }
    return Delta;
}

FText UShiftHueLibrary::HueName(EShiftHue Hue)
{
    switch (Hue)
    {
    case EShiftHue::Red:        return NSLOCTEXT("Shift", "HueRed", "Red");
    case EShiftHue::Orange:     return NSLOCTEXT("Shift", "HueOrange", "Orange");
    case EShiftHue::Yellow:     return NSLOCTEXT("Shift", "HueYellow", "Yellow");
    case EShiftHue::Chartreuse: return NSLOCTEXT("Shift", "HueChartreuse", "Chartreuse");
    case EShiftHue::Green:      return NSLOCTEXT("Shift", "HueGreen", "Green");
    case EShiftHue::Spring:     return NSLOCTEXT("Shift", "HueSpring", "Spring green");
    case EShiftHue::Cyan:       return NSLOCTEXT("Shift", "HueCyan", "Cyan");
    case EShiftHue::Azure:      return NSLOCTEXT("Shift", "HueAzure", "Azure");
    case EShiftHue::Blue:       return NSLOCTEXT("Shift", "HueBlue", "Blue");
    case EShiftHue::Violet:     return NSLOCTEXT("Shift", "HueViolet", "Violet");
    case EShiftHue::Magenta:    return NSLOCTEXT("Shift", "HueMagenta", "Magenta");
    case EShiftHue::Rose:       return NSLOCTEXT("Shift", "HueRose", "Rose");
    default:                    return NSLOCTEXT("Shift", "HueWhite", "White");
    }
}

FLinearColor UShiftHueLibrary::MixToColor(const FShiftMix& InMix)
{
    if (InMix.NumBeams <= 0)
    {
        return FLinearColor::Black;
    }
    return InMix.bWhite ? FLinearColor::White : DegreesToColor(InMix.HueDegrees);
}

FShiftMix UShiftHueLibrary::Mix(const TArray<float>& HuesDegrees, bool bAllSettled)
{
    FShiftMix Out;
    Out.NumBeams = HuesDegrees.Num();
    Out.bSettled = bAllSettled;
    if (HuesDegrees.Num() == 0)
    {
        return Out;
    }

    double X = 0.0;
    double Y = 0.0;
    for (const float Hue : HuesDegrees)
    {
        const double Radians = FMath::DegreesToRadians(static_cast<double>(Hue));
        X += FMath::Cos(Radians);
        Y += FMath::Sin(Radians);
    }
    X /= HuesDegrees.Num();
    Y /= HuesDegrees.Num();

    if (FMath::Sqrt(X * X + Y * Y) < WhiteBelow)
    {
        Out.bWhite = true;
        return Out;
    }

    Out.HueDegrees = WrapDegrees(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Y, X))));
    return Out;
}

float UShiftHueLibrary::MatchAmount(const FShiftMix& InMix, EShiftHue Wanted)
{
    if (InMix.NumBeams <= 0)
    {
        return 0.f;
    }
    if (Wanted == EShiftHue::White)
    {
        return InMix.bWhite ? 1.f : 0.f;
    }
    if (InMix.bWhite)
    {
        return 0.f;
    }
    const float Distance = FMath::Abs(DeltaDegrees(InMix.HueDegrees, HueToDegrees(Wanted)));
    return FMath::Clamp(1.f - Distance / GlowRange, 0.f, 1.f);
}

bool UShiftHueLibrary::Matches(const FShiftMix& InMix, EShiftHue Wanted)
{
    if (InMix.NumBeams <= 0)
    {
        return false;
    }
    if (Wanted == EShiftHue::White)
    {
        return InMix.bWhite;
    }
    if (InMix.bWhite)
    {
        return false;
    }
    return FMath::Abs(DeltaDegrees(InMix.HueDegrees, HueToDegrees(Wanted))) <= MatchTolerance;
}
