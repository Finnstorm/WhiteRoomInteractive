#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProgressEnemyAnimationPlaytest.generated.h"
class AProgressEnemyCharacter;
class ACharacter;
class ACameraActor;
class UTextRenderComponent;
UCLASS(Transient,NotBlueprintable)
class PROGRESSENEMY_API AProgressEnemyAnimationPlaytest : public AActor
{
    GENERATED_BODY()
public:
    AProgressEnemyAnimationPlaytest();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TArray<TObjectPtr<AProgressEnemyCharacter>> Enemies;
    UPROPERTY() TArray<TObjectPtr<ACharacter>> Targets;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Labels;
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    TArray<float> PreviousHP;
    float Age=0,PhaseAge=0,CaptureAge=0;
    int32 Phase=-1,Frame=0;
    FString Samples,Events;
    bool Ready=false,Finished=false,PhaseEventDone=false;
    void Setup();
    void StartPhase();
    void Finish();
};
