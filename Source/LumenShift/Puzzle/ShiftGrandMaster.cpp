#include "ShiftGrandMaster.h"

#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "AkStateValue.h"
#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Light.h"
#include "Engine/StaticMesh.h"
#include "ShiftLevelDirector.h"
#include "ShiftPuzzleSubsystem.h"

AShiftGrandMaster::AShiftGrandMaster()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Board = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Board"));
    Board->SetupAttachment(Root);
    Board->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    LeverPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeverPivot"));
    LeverPivot->SetupAttachment(Root);

    Lever = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lever"));
    Lever->SetupAttachment(LeverPivot);
    Lever->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Lever->SetMobility(EComponentMobility::Movable);
}

void AShiftGrandMaster::ApplyAssets()
{
    if (BoardMesh)
    {
        Board->SetStaticMesh(BoardMesh);
    }
    if (LeverMesh)
    {
        Lever->SetStaticMesh(LeverMesh);
    }
    LeverPivot->SetRelativeLocation(LeverPivotOffset);
    LeverPivot->SetRelativeRotation(FRotator(0.f, 0.f, bOn ? OnRoll : OffRoll));
}

void AShiftGrandMaster::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyAssets();
}

void AShiftGrandMaster::BeginPlay()
{
    Super::BeginPlay();
    ApplyAssets();

    // The work lights keep the brightness they were placed with as their target, and start dark.
    LightTargets.Reset();
    for (ALight* WorkLight : WorkLights)
    {
        ULightComponent* Component = WorkLight ? WorkLight->GetLightComponent() : nullptr;
        LightTargets.Add(Component ? Component->Intensity : 0.f);
        if (Component)
        {
            Component->SetIntensity(0.f);
        }
    }
}

void AShiftGrandMaster::HandleBeatEvent(FName EventName)
{
    if (EventName == ThrowEventName)
    {
        Throw();
    }
}

void AShiftGrandMaster::Throw()
{
    if (bOn || bThrowing)
    {
        return;
    }
    bThrowing = true;
    ThrowTime = 0.f;
}

void AShiftGrandMaster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // The director may begin play after this actor does, so the hook-up waits for it here.
    if (!bListening)
    {
        if (const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this))
        {
            if (AShiftLevelDirector* Director = Puzzle->GetDirector())
            {
                Director->OnBeatEvent.AddDynamic(this, &AShiftGrandMaster::HandleBeatEvent);
                bListening = true;
            }
        }
    }

    if (bThrowing)
    {
        ThrowTime += DeltaSeconds;
        const float Alpha = FMath::Clamp((ThrowTime - LeverDelay) / FMath::Max(LeverSeconds, 0.01f), 0.f, 1.f);
        const float Eased = FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f);
        LeverPivot->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Lerp(OffRoll, OnRoll, Eased)));

        if (Alpha >= 1.f)
        {
            bThrowing = false;
            bOn = true;
            LightRise = 0.f;
            if (MusicStateAfter)
            {
                UAkGameplayStatics::SetState(MusicStateAfter);
            }
            if (ThrowSound)
            {
                UAkGameplayStatics::PostEvent(ThrowSound, this, 0, FOnAkPostEventCallback(), false);
            }
            OnThrown.Broadcast();
        }
    }

    if (bOn && LightRise < 1.f)
    {
        LightRise = FMath::Min(LightRise + DeltaSeconds / FMath::Max(WorkLightSeconds, 0.05f), 1.f);
        for (int32 Index = 0; Index < WorkLights.Num() && Index < LightTargets.Num(); ++Index)
        {
            if (ALight* WorkLight = WorkLights[Index])
            {
                if (ULightComponent* Component = WorkLight->GetLightComponent())
                {
                    Component->SetIntensity(LightTargets[Index] * LightRise);
                }
            }
        }
    }
}
