#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CombatEffects.generated.h"
class UNiagaraComponent;
UENUM(BlueprintType)
enum class ECombatParticle : uint8
{
    Blood,
    Spark,
    Explosion,
    Distortion,
    Heat,
    Hit,
    StunArc,
    HealingPulse,
    KeyBurst
};
/** Event-driven effects use the existing ImpactParticleManager and bounded lifetimes. */
UCLASS()
class DUNGEONGUIDANCE_API UCombatEffectsSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
  public:
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;
    void SyncStun(AActor *Target, UObject *Source, float Remaining);
    bool HasStunVisual(AActor *Target) const;
    void PrepareMedkit(AActor *Target);
    void ConfirmMedkit(AActor *Target);
    void Play(ECombatParticle Effect, FVector Location, FRotator Rotation = FRotator::ZeroRotator);
    void SpawnManaged(AActor *Manager, int32 Index, FVector Location, FRotator Rotation);
    int32 GetPlayedCount(ECombatParticle Effect) const
    {
        return Played.FindRef(Effect);
    }
    int32 GetActiveCount() const
    {
        int32 Count = 0;
        for (const auto &C : Active)
            if (C.IsValid())
                ++Count;
        return Count;
    }

  private:
    struct FStunVisual
    {
        TMap<TWeakObjectPtr<UObject>, double> Sources;
        TWeakObjectPtr<UNiagaraComponent> Component;
        bool Started = false;
    };
    TMap<TWeakObjectPtr<AActor>, FStunVisual> Stuns;
    TMap<TWeakObjectPtr<AActor>, double> HealingBefore;
    UNiagaraComponent *SpawnStatus(int32 Index, FVector Location, AActor *AttachTarget = nullptr);
    TWeakObjectPtr<AActor> Spawner;
    TArray<TWeakObjectPtr<UNiagaraComponent>> Active;
    TMap<ECombatParticle, int32> Played;
};
UCLASS()
class DUNGEONGUIDANCE_API UCombatEffectLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
  public:
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void PlayImpact(UObject *WorldContextObject, int32 Index, FVector Location, FRotator Rotation);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void DamageFeedback(UObject *WorldContextObject, float Amount, bool Blocked);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void TaserFeedback(UObject *WorldContextObject, FVector Location);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void SpawnManagedEffect(UObject *WorldContextObject, int32 Index, FVector Location, FRotator Rotation);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void SyncStunVisual(UObject *WorldContextObject, AActor *Target, float Remaining);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void PrepareMedkitFeedback(UObject *WorldContextObject);
    UFUNCTION(BlueprintCallable, Category = "Combat|Effects", meta = (WorldContext = "WorldContextObject"))
    static void ConfirmMedkitFeedback(UObject *WorldContextObject);
    UFUNCTION(BlueprintCallable, Category = "Combat|Editor") static FString RunEffectChecks();
    UFUNCTION(BlueprintCallable, Category = "Combat|Editor") static FString RunStatusEffectChecks();
};
