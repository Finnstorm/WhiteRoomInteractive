#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/DeveloperSettings.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EnemySkillScaling.generated.h"

USTRUCT(BlueprintType)
struct DUNGEONGUIDANCE_API FEnemySkillLevels
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Damage = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Block = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Health = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MovementSpeed = 0;
    bool operator==(const FEnemySkillLevels &O) const
    {
        return Damage == O.Damage && Block == O.Block && Health == O.Health && MovementSpeed == O.MovementSpeed;
    }
};

/** Each purchased node contributes only to the enemy attributes matching its effects. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Enemy Skill Scaling"))
class DUNGEONGUIDANCE_API UEnemySkillScalingSettings : public UDeveloperSettings
{
    GENERATED_BODY()
  public:
    UEnemySkillScalingSettings();
    UPROPERTY(Config, EditAnywhere, Category = "Skill scaling") bool bEnabled = true;
    UPROPERTY(Config, EditAnywhere, Category = "Skill scaling", meta = (ClampMin = "0", ClampMax = "10000"))
    int32 MaximumLevel = 10000;
    UPROPERTY(Config, EditAnywhere, Category = "Skill scaling") TMap<FName, FEnemySkillLevels> NodeContributions;
};

UCLASS()
class DUNGEONGUIDANCE_API UEnemySkillScalingSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
  public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld &World) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickableWhenPaused() const override
    {
        return true;
    }
    UFUNCTION(BlueprintCallable, Category = "Enemy|Progression") bool RefreshFromSkillTree();
    UFUNCTION(BlueprintPure, Category = "Enemy|Progression") FEnemySkillLevels GetCurrentLevels() const
    {
        return CurrentLevels;
    }
    static FEnemySkillLevels Calculate(const TArray<FName> &PurchasedNodes);

  protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;

  private:
    void ActorSpawned(AActor *Actor);
    bool IsTarget(AActor *Actor) const;
    bool IsSpawner(AActor *Actor) const;
    void Apply(AActor *Actor);
    TSet<TWeakObjectPtr<AActor>> Targets;
    TSet<TWeakObjectPtr<AActor>> Pending;
    FDelegateHandle SpawnHandle;
    // Capture instance tuning once so refreshes never compound multipliers.
    TMap<TWeakObjectPtr<AActor>, TMap<FName, double>> OriginalTuning;
    int32 RunMode = 1;
    int32 PurchasedCount = 0;
    void ApplyRunPolicy(AActor *Actor);

    FEnemySkillLevels CurrentLevels;
    bool bHaveSave = false;
    float RefreshRemaining = 0;
};

UCLASS()
class DUNGEONGUIDANCE_API UEnemySkillScalingLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
  public:
    UFUNCTION(BlueprintCallable, Category = "Enemy|Editor")
    static FString RunSkillScalingChecks();
    UFUNCTION(BlueprintCallable, Category = "Enemy|Editor") static FString RunEnemyFixChecks();
    UFUNCTION(BlueprintCallable, Category = "Enemy|Progression", meta = (WorldContext = "WorldContextObject"))
    static void RefreshEnemySkillDifficulty(UObject *WorldContextObject);
    UFUNCTION(BlueprintPure, Category = "Enemy|Spawner", meta = (WorldContext = "WorldContextObject"))
    static int32 CountLivingEnemies(UObject *WorldContextObject);
};
