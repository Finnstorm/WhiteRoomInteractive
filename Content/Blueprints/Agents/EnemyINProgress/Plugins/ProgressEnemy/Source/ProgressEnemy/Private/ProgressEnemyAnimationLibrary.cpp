#include "ProgressEnemyAnimationLibrary.h"
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyReflection.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
bool UProgressEnemyAnimationLibrary::HasMeleeContact(UAnimMontage* Montage)
{
    if(Montage)for(const auto& Event:Montage->Notifies)if(Cast<UAnimNotify_ProgressEnemyMeleeContact>(Event.Notify))return true;
    return false;
}
float UProgressEnemyAnimationLibrary::GetMeleeContactDelay(UAnimMontage* Montage,float PlayRate,float FallbackDelay)
{
    if(Montage)for(const auto& Event:Montage->Notifies)if(Cast<UAnimNotify_ProgressEnemyMeleeContact>(Event.Notify))return Event.GetTime()/FMath::Max(.01f,PlayRate);
    return FallbackDelay;
}
void UAnimNotify_ProgressEnemyMeleeContact::Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference&)
{
    if(!Mesh)return;auto* Owner=Mesh->GetOwner();
    if(auto* Montage=Cast<UAnimMontage>(Animation))if(!Mesh->GetAnimInstance()||Mesh->GetAnimInstance()->GetCurrentActiveMontage()!=Montage)return;
    if(auto* Enemy=Cast<AProgressEnemyCharacter>(Owner))Enemy->ResolveMeleeContact();
    else if(ProgressEnemyReflection::Number(Owner,TEXT("State"))==3&&ProgressEnemyReflection::Number(Owner,TEXT("AttackIndex"))<2&&ProgressEnemyReflection::Bool(Owner,TEXT("PendingImpact")))
        ProgressEnemyReflection::Call(Owner,TEXT("ResolveAttack"));
}

bool UProgressEnemyAnimationLibrary::IsEnemyAttackCommitted(AActor* Enemy)
{
    if(!IsValid(Enemy)||Enemy->IsActorBeingDestroyed())return false;
    if(auto* Native=Cast<AProgressEnemyCharacter>(Enemy))return Native->State==EProgressEnemyState::Attacking;
    return Enemy->ActorHasTag(TEXT("Enemy"))&&Enemy->FindFunction(TEXT("SetDifficultyLevels"))&&ProgressEnemyReflection::Number(Enemy,TEXT("State"))==3;
}
