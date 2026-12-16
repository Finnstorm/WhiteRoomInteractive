#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProgressEnemyCombatAcceptance.generated.h"
class ACharacter;
class ACameraActor;
class UTextRenderComponent;
class UAnimMontage;
UCLASS(Transient, NotBlueprintable)
class PROGRESSENEMY_API AProgressEnemyCombatAcceptance : public AActor
{
    GENERATED_BODY()
  public:
    AProgressEnemyCombatAcceptance();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

  private:
    UPROPERTY() TArray<TObjectPtr<ACharacter>> Enemies;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Labels;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Heading;
    UPROPERTY() TObjectPtr<ACharacter> Hero;
    UPROPERTY() TObjectPtr<UActorComponent> Combo;
    UPROPERTY() TObjectPtr<UActorComponent> Melee;
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<UAnimMontage> AttackMontage;
    int32 Stage = -1, Hits = 0, CounterHits = 0, Failures = 0;
    float StageTime = 0, NextHit = 0, EnemyBefore = 0, PlayerBefore = 0, PreviousPlayerHP = 0, ComboBefore = 0,
          StacksBefore = 0, StunStart = -1;
    bool Ready = false, Done = false, BlueprintFamily = false, Committed = true, KillDone = false,
         DuplicateDone = false, TaserStarted = false, StunSeen = false, StunReleased = false;
    FString Report, CSV, Folder;
    bool FinisherMode=false, PromptHiddenChecked=false, PromptShownAgain=false;
    bool HealthAmmoMode=false;
    UPROPERTY() TObjectPtr<UActorComponent> Hunter;
    UPROPERTY() TObjectPtr<ACharacter> HealthAmmoTarget;
    float FinisherMaximumGap=0;
    void StartHealthAmmoStage();
    void TickHealthAmmoStage();
    void StartFinisherStage();
    void TickFinisherStage();
    void Setup();
    void StartStage();
    void TickStage(float Delta);
    void EndStage();
    void Finish();
    void Check(bool Passed, const FString &Description);
    void LogEvent(const FString &Event);
    void Punch(ACharacter *Target, float Amount);
    bool Attack(ACharacter *Enemy, int32 Type);
    float Health(ACharacter *Actor) const;
    float Stacks() const;
};
