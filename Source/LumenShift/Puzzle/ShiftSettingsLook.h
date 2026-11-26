#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"

class UImage;
class UTexture2D;
class UWidget;
class UWidgetTree;

/**
 * What the widgets of the settings screen share: its art, its faces, its colors and sizes.
 *
 * The art is drawn by SourceAssets/UI/Settings/make_settings_ui.py at twice its size on the screen and imported into
 * /Game/UI/Settings by the setup script. Sizes are pixels of a 1080-high screen. A font's size is in points at 96 to
 * the inch, as everywhere in Unreal: its letters come out a third larger in pixels.
 */
namespace ShiftSettingsLook
{
    /** The border's light, a slider's lit part, a switch that is on: the title screen's pale blue. */
    inline const FLinearColor LightColor(0.61f, 0.71f, 1.f, 1.f);

    /** Writing. */
    inline const FLinearColor WritingColor(1.f, 1.f, 1.f, 0.92f);

    /** A question that wants a second press ("SURE?"): the chapter menu's amber. */
    inline const FLinearColor AmberColor(1.f, 0.72f, 0.2f, 1.f);

    /** A row of the settings page is this high, and what it holds stands this far in from either end. */
    inline constexpr float RowHeight = 48.f;
    inline constexpr float RowInset = 16.f;

    /** The art is drawn at this many pixels to a unit of a 1080-high screen (S in make_settings_ui.py). */
    inline constexpr float ArtScale = 2.f;

    /** A picture of /Game/UI/Settings by its name. None, and a line in the log, when it is not in the project. */
    UTexture2D* LoadPicture(const TCHAR* Name);

    /** Puts a picture on an image at Units (the size it is drawn for, half its pixels) and lets the image stretch it. */
    void SetPicture(UImage* Image, UTexture2D* Picture, const FVector2D& Units);

    /** The same, cut in nine: Cut is how much of the picture each side keeps unstretched, as a part of the picture.
        Slate draws what is kept one pixel of the picture to the unit, whatever size the brush names. So an image with a
        cut picture goes into a Frame Box, or its corners and ends come out Art Scale times as large as they were drawn. */
    void SetBox(UImage* Image, UTexture2D* Picture, const FVector2D& Units, const FMargin& Cut);

    /** The frame for an image whose picture is cut in nine. Put the frame where the image was to go: the image fills
        it. Inside the frame the image is laid out Art Scale times as large as the frame and drawn that much smaller
        again, which brings the corners back to the size they were drawn for. The image is still the thing to tint,
        to hide and to make meet the cursor. */
    UWidget* FrameBox(UWidgetTree* Tree, UImage* Image);

    /** A face of /Game/Fonts by its file's name (Syne-Medium). The engine's own when it is not in the project. */
    FSlateFontInfo MakeFont(const TCHAR* Face, float Size, int32 LetterSpacing = 0);

    /** Slow at both ends. */
    float Ease(float Value);
}
