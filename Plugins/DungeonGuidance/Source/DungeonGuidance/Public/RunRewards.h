#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "RunRewards.generated.h"

/** A fresh world is a fresh run; menu visits cannot reset payout guards. */
UCLASS()
class DUNGEONGUIDANCE_API URunRewardSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
  public:
    bool EnemyKilled(AActor *Enemy);
    bool KeyCollected();
    bool RunCompleted();
    int32 GetRunPoints() const
    {
        return RunPoints;
    }

  private:
    bool Credit(int32 Amount);
    TSet<FObjectKey> PaidEnemies;
    bool bKeyPaid = false;
    bool bRunPaid = false;
    int32 RunPoints = 0;
};

UCLASS()
class DUNGEONGUIDANCE_API URunRewardLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
  public:
    UFUNCTION(BlueprintCallable, Category = "Run|Rewards", meta = (WorldContext = "WorldContextObject"))
    static void RewardEnemyDeath(UObject *WorldContextObject);
    UFUNCTION(BlueprintCallable, Category = "Run|Rewards", meta = (WorldContext = "WorldContextObject"))
    static void RewardKeyPickup(UObject *WorldContextObject);
    UFUNCTION(BlueprintCallable, Category = "Run|Rewards", meta = (WorldContext = "WorldContextObject"))
    static void FinishRunAtExit(UObject *WorldContextObject);
    UFUNCTION(BlueprintCallable, Category = "Run|Editor")
    static FString RunRewardChecks();
};

