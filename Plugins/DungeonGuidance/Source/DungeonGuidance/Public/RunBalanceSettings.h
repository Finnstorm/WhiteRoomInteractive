#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RunBalanceSettings.generated.h"

/** Applied on top of enemy archetype defaults, before purchased-node levels. */
USTRUCT(BlueprintType)
struct DUNGEONGUIDANCE_API FRunDifficultyBalance
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Population", meta=(ClampMin="1")) int32 MaximumAlive = 20;
    UPROPERTY(EditAnywhere, Category="Population", meta=(ClampMin="0")) int32 MinimumPerRoom = 1;
    UPROPERTY(EditAnywhere, Category="Population", meta=(ClampMin="0")) int32 MaximumPerRoom = 2;
    UPROPERTY(EditAnywhere, Category="Enemy multipliers", meta=(ClampMin="0")) float DamageMultiplier = 1;
    UPROPERTY(EditAnywhere, Category="Enemy multipliers", meta=(ClampMin="0.01")) float HealthMultiplier = 1;
    UPROPERTY(EditAnywhere, Category="Enemy multipliers", meta=(ClampMin="0.01")) float SpeedMultiplier = 1;
    /** Lower values make intelligence reach its maximum at fewer purchased levels. */
    UPROPERTY(EditAnywhere, Category="Enemy multipliers", meta=(ClampMin="0.01")) float IntelligenceThresholdMultiplier = 1;
};

UCLASS()
class DUNGEONGUIDANCE_API URunBalanceLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Balance|Editor") static FString RunBalanceChecks();
};

/** Settings used directly by reward payouts and the run difficulty policy. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Game Balance - Rewards and Difficulty"))
class DUNGEONGUIDANCE_API URunBalanceSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    URunBalanceSettings();
    virtual FName GetCategoryName() const override { return TEXT("Game"); }
    UPROPERTY(Config, EditAnywhere, Category="Ability tree rewards", meta=(ClampMin="0")) int32 PointsPerKill = 2;
    UPROPERTY(Config, EditAnywhere, Category="Ability tree rewards", meta=(ClampMin="0")) int32 PointsForKey = 4;
    UPROPERTY(Config, EditAnywhere, Category="Ability tree rewards", meta=(ClampMin="0")) int32 PointsForRun = 6;
    UPROPERTY(Config, EditAnywhere, Category="Difficulty") FRunDifficultyBalance Easy;
    UPROPERTY(Config, EditAnywhere, Category="Difficulty") FRunDifficultyBalance Normal;
    UPROPERTY(Config, EditAnywhere, Category="Difficulty") FRunDifficultyBalance Hard;
    UPROPERTY(Config, EditAnywhere, Category="Difficulty") FRunDifficultyBalance Adaptive;
    /** Adaptive population gains one enemy per this many unique purchased nodes. */
    UPROPERTY(Config, EditAnywhere, Category="Adaptive population", meta=(ClampMin="1")) int32 NodesPerExtraEnemy = 2;
    UPROPERTY(Config, EditAnywhere, Category="Adaptive population", meta=(ClampMin="1")) int32 AdaptiveMaximumAlive = 24;
    UPROPERTY(Config, EditAnywhere, Category="Adaptive population", meta=(ClampMin="0")) int32 NodesForLargerRooms = 16;
    UPROPERTY(Config, EditAnywhere, Category="Adaptive population", meta=(ClampMin="0")) int32 AdaptiveLargerRoomMaximum = 3;
    FRunDifficultyBalance ForRun(int32 Mode, int32 PurchasedCount) const;
};
