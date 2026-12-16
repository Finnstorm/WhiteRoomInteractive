#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/ActorComponent.h"
#include "ProgressEnemyAnimationLibrary.generated.h"
class UAnimMontage;
class ACharacter;
UCLASS()
class PROGRESSENEMY_API UProgressEnemyAnimationLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure,Category="Enemy|Combat") static bool IsEnemyAttackCommitted(AActor* Enemy);
    UFUNCTION(BlueprintPure,Category="Enemy|Animation") static bool HasMeleeContact(UAnimMontage* Montage);
    UFUNCTION(BlueprintPure,Category="Enemy|Animation") static float GetMeleeContactDelay(UAnimMontage* Montage,float PlayRate,float FallbackDelay);
    UFUNCTION(BlueprintCallable,Category="Enemy|Animation") static void StartFinisherAlignment(ACharacter* Enemy,ACharacter* Player);
};
/** Align after both skeletons have evaluated, so the neck cannot lag the grip by a frame. */
UCLASS(Transient)
class PROGRESSENEMY_API UProgressEnemyFinisherAlignment : public UActorComponent
{
    GENERATED_BODY()
public:
    UProgressEnemyFinisherAlignment();
    TWeakObjectPtr<ACharacter> Player;
    virtual void TickComponent(float Delta,ELevelTick TickType,FActorComponentTickFunction* TickFunction) override;
};
UCLASS(meta=(DisplayName="Enemy Melee Contact"))
class PROGRESSENEMY_API UAnimNotify_ProgressEnemyMeleeContact : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual void Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& EventReference) override;
};
