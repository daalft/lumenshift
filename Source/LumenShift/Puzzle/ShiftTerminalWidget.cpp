#include "ShiftTerminalWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "ShiftBoothController.h"
#include "ShiftBoothConsole.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"
#include "ShiftStageLight.h"
#include "Styling/CoreStyle.h"

UShiftTerminalWidget::UShiftTerminalWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    IdleLines = {
        TEXT("DMX UNIVERSE 1  OK"),
        TEXT("DIMMER RACK B  38 C"),
        TEXT("HOUSE LIGHTS  0%"),
        TEXT("MAINS  229 V  49.9 HZ"),
        TEXT("RAIL MOTOR  IDLE"),
        TEXT("SAFETY CHAIN  OK"),
        TEXT("CUE STACK  EMPTY"),
        TEXT("SCROLLER TEMP  OK"),
        TEXT("WORK LIGHTS  OFF"),
        TEXT("LAMP HOURS  1482"),
        TEXT("STAGE DOOR  SHUT"),
        TEXT("FLY FLOOR  NO SIGNAL"),
    };
}

TSharedRef<SWidget> UShiftTerminalWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        BuildTree();
    }
    return Super::RebuildWidget();
}

void UShiftTerminalWidget::BuildTree()
{
    SetVisibility(ESlateVisibility::HitTestInvisible);

    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TerminalRoot"));
    WidgetTree->RootWidget = RootCanvas;

    UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
    if (UCanvasPanelSlot* BoxSlot = RootCanvas->AddChildToCanvas(Box))
    {
        BoxSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        BoxSlot->SetOffsets(FMargin(22.f, 12.f, 22.f, 8.f));
    }

    FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Mono", FMath::RoundToInt(FontSize));
    if (const UObject* Asset = MonoFont.LoadSynchronous())
    {
        Font = FSlateFontInfo(Asset, FontSize);
    }

    RowTexts.Reset();
    ShownText.Reset();
    ShownColor.Reset();
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*FString::Printf(TEXT("Row%02d"), Row)));
        Text->SetFont(Font);
        Text->SetColorAndOpacity(FSlateColor(TextColor));
        Text->SetText(FText::GetEmpty());
        Box->AddChildToVerticalBox(Text);
        RowTexts.Add(Text);
        ShownText.Add(FString());
        ShownColor.Add(TextColor);
    }
}

void UShiftTerminalWidget::SetRow(int32 Row, const FString& Text, const FLinearColor& Color)
{
    if (!RowTexts.IsValidIndex(Row) || !RowTexts[Row])
    {
        return;
    }
    const FString Cut = Text.Left(Columns);
    if (ShownText[Row] != Cut)
    {
        ShownText[Row] = Cut;
        RowTexts[Row]->SetText(FText::FromString(Cut));
    }
    if (!ShownColor[Row].Equals(Color))
    {
        ShownColor[Row] = Color;
        RowTexts[Row]->SetColorAndOpacity(FSlateColor(Color));
    }
}

void UShiftTerminalWidget::Say(const FString& Line)
{
    if (Waiting.Num() < 6)      // a player hammering the colors does not queue a minute of typing
    {
        Waiting.Add(Line);
    }
}

void UShiftTerminalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    Clock += InDeltaTime;

    const UWorld* World = GetWorld();
    const AShiftBoothController* Booth = World ? Cast<AShiftBoothController>(World->GetFirstPlayerController()) : nullptr;
    if (!Booth || RowTexts.Num() == 0)
    {
        return;
    }
    if (const AShiftBoothConsole* MusicConsole = Booth->GetMusicConsole())
    {
        SetRow(0, TEXT("NOW PLAYING:"), DimColor);
        const int32 Track = MusicConsole->GetSelectedTrack();
        SetRow(1, MusicConsole->TrackNames.IsValidIndex(Track) ? MusicConsole->TrackNames[Track].ToString() : FString(), TextColor);
        for (int32 Row = 2; Row < Rows; ++Row)
        {
            SetRow(Row, FString(), TextColor);
        }
        return;
    }
    const AShiftLevelDirector* Director = Booth->GetDirector();
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    const AShiftStageLight* Selected = Booth->GetSelectedLight();
    const bool bBesideDialogue = Booth->IsLineShown();
    const int32 Room = FMath::Min(Rows, bBesideDialogue ? RowsBesideDialogue : Rows);
    const bool bBlink = FMath::Fmod(Clock, 0.9f) < 0.55f;
    int32 Row = 0;

    // ---- the heading: which room this is and how long it has been, or the one thing worth shouting about
    if (!bBesideDialogue)
    {
        if (Puzzle && Puzzle->IsNothingSolid())
        {
            SetRow(Row++, bBlink ? TEXT("** PHASE LOCK LOST  ALL CHANNELS **") : TEXT(""), WarnColor);
        }
        else
        {
            FString Map = World->GetMapName();
            Map.RemoveFromStart(World->StreamingLevelsPrefix);
            int32 Underscore = INDEX_NONE;
            const int32 Number = Map.FindLastChar(TEXT('_'), Underscore) ? FCString::Atoi(*Map.Mid(Underscore + 1)) : 0;
            const int32 Seconds = FMath::FloorToInt(Clock);
            SetRow(Row++, FString::Printf(TEXT("LUMEN DESK      ROOM %02d      %02d:%02d:%02d"), Number, Seconds / 3600, (Seconds / 60) % 60, Seconds % 60), DimColor);
        }
    }

    // ---- the radio
    if (Row < Room)
    {
        const int32 Battery = Director ? FMath::RoundToInt(Director->BatteryPercent) : 0;
        FString Bar;
        for (int32 Cell = 0; Cell < 10; ++Cell)
        {
            Bar += (Cell * 10 < Battery) ? TEXT("#") : TEXT(".");
        }
        if (Battery > 0)
        {
            SetRow(Row++, FString::Printf(TEXT("RADIO  %3d%% [%s]  CARRIER OK"), Battery, *Bar), Battery <= 10 ? WarnColor : TextColor);
        }
        else
        {
            SetRow(Row++, FString::Printf(TEXT("RADIO    0%% [%s]  %s"), *Bar, bBlink ? TEXT("NO CARRIER") : TEXT("")), WarnColor);
        }
    }

    // ---- one row for each stage light, and a log line whenever one is sent to a new color
    const UEnum* HueNames = StaticEnum<EShiftHue>();
    for (int32 Index = 0; Index < Booth->GetNumLights(); ++Index)
    {
        const AShiftStageLight* Light = Booth->GetLight(Index);
        if (!Light)
        {
            continue;
        }
        const FString Name = HueNames->GetNameStringByValue(static_cast<int64>(Light->GetTargetHue())).ToUpper();
        if (const EShiftHue* Before = LastHue.Find(Light->LightNumber))
        {
            if (*Before != Light->GetTargetHue())
            {
                Say(FString::Printf(TEXT("CH%d > %s"), Light->LightNumber, *Name));
            }
        }
        LastHue.Add(Light->LightNumber, Light->GetTargetHue());

        if (Row < Room)
        {
            const bool bSweeps = FMath::Abs(Light->SwingDegrees) > 0.f;
            const TCHAR* State = Light->IsJammed() ? TEXT("JAMMED") : (Light->IsLocked() ? TEXT("HELD") : (bSweeps ? TEXT("SWEEP") : TEXT("FREE")));
            const int32 Degrees = ((FMath::RoundToInt(Light->GetCurrentHueDegrees()) % 360) + 360) % 360;
            const FString Line = FString::Printf(TEXT("%sCH%d  %-11s %03d  %s"), Light == Selected ? TEXT(">") : TEXT(" "), Light->LightNumber, *Name, Degrees, State);
            SetRow(Row++, Line, Light->IsJammed() ? (bBlink ? WarnColor : WarnColor * 0.45f) : TextColor);
        }
    }

    // ---- the log
    if (Typing.IsEmpty())
    {
        NextIdle -= InDeltaTime;
        if (Waiting.Num() == 0 && NextIdle <= 0.f && IdleLines.Num() > 0)
        {
            Waiting.Add(IdleLines[IdleIndex % IdleLines.Num()]);
            IdleIndex += 1 + FMath::RandRange(0, 2);
            NextIdle = FMath::FRandRange(static_cast<float>(IdleEvery.X), static_cast<float>(IdleEvery.Y));
        }
        if (Waiting.Num() > 0)
        {
            Typing = Waiting[0];
            Waiting.RemoveAt(0);
            Typed = 0.f;
        }
    }
    else
    {
        Typed += TypeSpeed * InDeltaTime;
        if (Typed >= Typing.Len() + 8.f)        // a short rest on the finished line
        {
            Log.Add(Typing);
            if (Log.Num() > 24)
            {
                Log.RemoveAt(0);
            }
            Typing.Reset();
        }
    }

    if (Row < Room)
    {
        SetRow(Row++, FString::ChrN(Columns, TEXT('-')), DimColor);
    }
    const int32 LogRows = FMath::Max(Room - Row, 0);
    const int32 Old = FMath::Max(LogRows - 1, 0);                   // the last row is the line being typed
    for (int32 Index = FMath::Max(Log.Num() - Old, 0); Index < Log.Num() && Row < Room - 1; ++Index)
    {
        SetRow(Row++, TEXT("> ") + Log[Index], DimColor);
    }
    if (Row < Room)
    {
        const FString Sofar = Typing.Left(FMath::FloorToInt(Typed));
        SetRow(Row++, TEXT("> ") + Sofar + (bBlink ? TEXT("_") : TEXT("")), TextColor);
    }
    for (; Row < Rows; ++Row)
    {
        SetRow(Row, FString(), TextColor);
    }
}
