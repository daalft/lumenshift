#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ShiftHue.h"
#include "ShiftBoothController.generated.h"

class AShiftBoothConsole;
class AShiftLevelDirector;
class AShiftStageLight;
class UShiftConsoleWidget;

/**
 * The player in the light room: a fixed camera, a mouse cursor, and the console.
 * Keys: 1-9 pick a light, A / D or the arrows or the mouse wheel step the hue,
 * Space or Enter ends the line on screen. Clicking a fixture selects it too.
 */
UCLASS(Blueprintable)
class AShiftBoothController : public APlayerController
{
    GENERATED_BODY()

public:
    AShiftBoothController();

    /** Widget to show. Empty = the built-in console. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shift|Booth")
    TSubclassOf<UShiftConsoleWidget> ConsoleClass;

    /** The camera actor carrying this tag becomes the view. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shift|Booth")
    FName CameraTag = TEXT("BoothCamera");

    UFUNCTION(BlueprintCallable, Category = "Shift|Booth")
    void SelectLight(int32 Index);

    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    AShiftStageLight* GetSelectedLight() const;

    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    int32 GetSelectedIndex() const { return SelectedIndex; }

    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    int32 GetNumLights() const { return Lights.Num(); }

    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    AShiftStageLight* GetLight(int32 Index) const;

    /** Sends the selected light gliding to a stop. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Booth")
    void PickHue(EShiftHue Hue);

    /** +1 = one stop to the right on the bar, -1 = one to the left. Wraps at the magenta ends. */
    UFUNCTION(BlueprintCallable, Category = "Shift|Booth")
    void StepHue(int32 Direction);

    /** The stops this level's picker offers. */
    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    TArray<EShiftHue> GetPalette() const;

    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    UShiftConsoleWidget* GetConsole() const { return Console; }

    /** The level's director, if the level has one. */
    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    AShiftLevelDirector* GetDirector() const;

    /** The music room's console, or null in puzzle rooms. */
    UFUNCTION(BlueprintPure, Category = "Shift|Booth")
    AShiftBoothConsole* GetMusicConsole() const;

    UFUNCTION(BlueprintCallable, Category = "Shift|Booth")
    void ReturnToTitle();

    virtual void PlayerTick(float DeltaTime) override;

protected:
    virtual void BeginPlay() override;

private:
    void RefreshLights();

    UPROPERTY(Transient)
    TObjectPtr<UShiftConsoleWidget> Console;

public:
    /** True while the Fixer's words are on screen. */
    bool IsLineShown() const;

private:

    /** The modelled controls on the console, if the level has them. */
    UPROPERTY(Transient)
    TObjectPtr<AShiftBoothConsole> PanelControls;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AShiftStageLight>> Lights;

    int32 SelectedIndex = INDEX_NONE;
};
