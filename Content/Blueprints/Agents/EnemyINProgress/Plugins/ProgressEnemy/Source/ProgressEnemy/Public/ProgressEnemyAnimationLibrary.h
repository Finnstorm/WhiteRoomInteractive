#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "ProgressEnemyAnimationLibrary.generated.h"
class UAnimMontage;
UCLASS()
class PROGRESSENEMY_API UProgressEnemyAnimationLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure,Category="Enemy|Combat") static bool IsEnemyAttackCommitted(AActor* Enemy);
    UFUNCTION(BlueprintPure,Category="Enemy|Animation") static bool HasMeleeContact(UAnimMontage* Montage);
    UFUNCTION(BlueprintPure,Category="Enemy|Animation") static float GetMeleeContactDelay(UAnimMontage* Montage,float PlayRate,float FallbackDelay);
};
UCLASS(meta=(DisplayName="Enemy Melee Contact"))
class PROGRESSENEMY_API UAnimNotify_ProgressEnemyMeleeContact : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual void Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& EventReference) override;
};
