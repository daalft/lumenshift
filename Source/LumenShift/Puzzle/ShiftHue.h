#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ShiftHue.generated.h"

/**
 * The hue wheel: 12 stops, 30 degrees apart, numbered like the light-shift sounds
 * (0 = red ... 10 = magenta, 11 = rose), plus white. A light can be set to any of
 * the twelve; white only appears where beams mix.
 */
UENUM(BlueprintType)
enum class EShiftHue : uint8
{
    Red = 0,
    Orange,
    Yellow,
    Chartreuse,
    Green,
    Spring,
    Cyan,
    Azure,
    Blue,
    Violet,
    Magenta,
    Rose,
    White
};

/** What the beams covering one point add up to. */
USTRUCT(BlueprintType)
struct FShiftMix
{
    GENERATED_BODY()

    /** How many beams cover the point. Zero means the point is in the dark. */
    UPROPERTY(BlueprintReadOnly, Category = "Shift|Hue")
    int32 NumBeams = 0;

    /** The beams cancel each other out (opposite hues, or red + green + blue). */
    UPROPERTY(BlueprintReadOnly, Category = "Shift|Hue")
    bool bWhite = false;

    /** The mixed hue, 0..360. Only meaningful when NumBeams > 0 and not white. */
    UPROPERTY(BlueprintReadOnly, Category = "Shift|Hue")
    float HueDegrees = 0.f;

    /** False while any of the covering lights is still gliding to its target. */
    UPROPERTY(BlueprintReadOnly, Category = "Shift|Hue")
    bool bSettled = true;
};

UCLASS()
class UShiftHueLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** 0, 30, 60 ... 330. White returns 0. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static float HueToDegrees(EShiftHue Hue);

    /** 0..11, the index the light-shift sound uses for its pitch. White returns 12. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static int32 HueToWheelIndex(EShiftHue Hue);

    /** Full-saturation color of a hue angle. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static FLinearColor DegreesToColor(float Degrees);

    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static FLinearColor HueToColor(EShiftHue Hue);

    /** Signed shortest way round the wheel from one hue to another, -180..180. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static float DeltaDegrees(float FromDegrees, float ToDegrees);

    /** Keeps an angle in 0..360. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static float WrapDegrees(float Degrees);

    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static FText HueName(EShiftHue Hue);

    /** Color to draw for a mix (white, the mixed hue, or black when no beam covers the point). */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static FLinearColor MixToColor(const FShiftMix& InMix);

    /**
     * Mixes beams the way light adds up: the result is the average direction on the
     * wheel. Two beams give the hue halfway between them; opposites cancel to white.
     */
    static FShiftMix Mix(const TArray<float>& HuesDegrees, bool bAllSettled);

    /** 0..1: how close the mix is to the wanted color. 1 = on it. Used for the ghost's glow. */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static float MatchAmount(const FShiftMix& InMix, EShiftHue Wanted);

    /** True when the mix is the wanted color (lights may still be moving; check bSettled too). */
    UFUNCTION(BlueprintPure, Category = "Shift|Hue")
    static bool Matches(const FShiftMix& InMix, EShiftHue Wanted);
};
