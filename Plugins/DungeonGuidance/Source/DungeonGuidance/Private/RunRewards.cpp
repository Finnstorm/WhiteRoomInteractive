#include "RunRewards.h"
#include "RunBalanceSettings.h"
#include "CombatEffects.h"
#include "Components/ActorComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "RunFlow.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
namespace
{
UObject *EnemyHealth(AActor *A)
{
    if (!A)
        return nullptr;
    for (auto *C : A->GetComponents())
        if (C && (C->GetClass()->GetName() == TEXT("AC_EnemyHealth_C") ||
                  C->GetClass()->GetName() == TEXT("AC_EnemyHealth_BP_C")))
            return C;
    return nullptr;
}
bool HasKey(UWorld *W)
{
    auto *GI = W ? W->GetGameInstance() : nullptr;
    auto *P = GI ? FindFProperty<FBoolProperty>(GI->GetClass(), TEXT("HasKey")) : nullptr;
    return P && P->GetPropertyValue_InContainer(GI);
}
} // namespace
bool URunRewardSubsystem::Credit(int32 Amount)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_Client)
        return false;
    auto *GI = GetWorld()->GetGameInstance();
    auto *SaveProperty = GI ? FindFProperty<FObjectPropertyBase>(GI->GetClass(), TEXT("SaveGameRef")) : nullptr;
    if (!SaveProperty || !SaveProperty->GetObjectPropertyValue_InContainer(GI))
        return false;
    auto *F = GI->FindFunction(TEXT("ModifyStat"));
    if (!F)
        return false;
    FStructOnScope Args(F);
    auto *Stat = FindFProperty<FNameProperty>(F, TEXT("StatName"));
    auto *Value = FindFProperty<FIntProperty>(F, TEXT("Amount"));
    if (!Stat || !Value)
        return false;
    Stat->SetPropertyValue_InContainer(Args.GetStructMemory(), TEXT("Points"));
    Value->SetPropertyValue_InContainer(Args.GetStructMemory(), Amount);
    GI->ProcessEvent(F, Args.GetStructMemory());
    RunPoints += Amount;
    return true;
}
bool URunRewardSubsystem::EnemyKilled(AActor *Enemy)
{
    if (!IsValid(Enemy) || Enemy->GetWorld() != GetWorld() || bRunPaid || PaidEnemies.Contains(FObjectKey(Enemy)))
        return false;
    UObject *H = EnemyHealth(Enemy);
    auto *HP = H ? FindFProperty<FNumericProperty>(H->GetClass(), TEXT("CurrentHealth")) : nullptr;
    if (!HP || HP->GetFloatingPointPropertyValue(HP->ContainerPtrToValuePtr<void>(H)) > 0)
        return false;
    // Only the enemy health component qualifies, never player health or actor
    // cleanup.
    if (!Credit(FMath::Max(0,GetDefault<URunBalanceSettings>()->PointsPerKill)))
        return false;
    PaidEnemies.Add(FObjectKey(Enemy));
    return true;
}
bool URunRewardSubsystem::KeyCollected()
{
    if (bKeyPaid || bRunPaid || !HasKey(GetWorld()) || !Credit(FMath::Max(0,GetDefault<URunBalanceSettings>()->PointsForKey)))
        return false;
    bKeyPaid = true;
    return true;
}
bool URunRewardSubsystem::RunCompleted()
{
    if (bRunPaid || !HasKey(GetWorld()) || !Credit(FMath::Max(0,GetDefault<URunBalanceSettings>()->PointsForRun)))
        return false;
    bRunPaid = true;
    return true;
}
void URunRewardLibrary::RewardEnemyDeath(UObject *Context)
{
    auto *C = Cast<UActorComponent>(Context);
    auto *A = C ? C->GetOwner() : Cast<AActor>(Context);
    if (A && A->GetWorld())
        if (auto *S = A->GetWorld()->GetSubsystem<URunRewardSubsystem>())
            S->EnemyKilled(A);
}
void URunRewardLibrary::RewardKeyPickup(UObject *Context)
{
    if (auto *W = Context ? Context->GetWorld() : nullptr)
        if (auto *S = W->GetSubsystem<URunRewardSubsystem>())
            if(S->KeyCollected())
                if(auto* Key=Cast<AActor>(Context))UCombatEffectLibrary::PlayImpact(Key,8,Key->GetActorLocation(),FRotator::ZeroRotator);
}
void URunRewardLibrary::FinishRunAtExit(UObject *Context)
{
    auto *Door = Cast<AActor>(Context);
    auto *W = Door ? Door->GetWorld() : nullptr;
    auto *Player = W ? UGameplayStatics::GetPlayerCharacter(W, 0) : nullptr;
    if (!Player || (!Door->IsOverlappingActor(Player) &&
                    FVector::DistSquared(Door->GetActorLocation(), Player->GetActorLocation()) > FMath::Square(400.f)))
        return;
    if (auto *P = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("bDeathMenuActive")))
        if (P->GetPropertyValue_InContainer(Player))
            return;
    auto *S = W->GetSubsystem<URunRewardSubsystem>();
    if (!S || !S->RunCompleted())
        return;
    URunFlowLibrary::HideGameplayHUD(Player);
    if (auto *F = Player->FindFunction(TEXT("LoadSkillTree")))
        Player->ProcessEvent(F, nullptr);
    UGameplayStatics::SetGamePaused(Player, true);
}
