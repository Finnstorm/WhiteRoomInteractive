#include "RunBalanceSettings.h"
#if WITH_EDITOR
#include "RunRewards.h"
#include "RunFlow.h"
#include "EnemySkillScaling.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Components/ActorComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
namespace BalanceChecks
{
UObject* Object(UObject* O,FName Name)
{
    auto* P=O?FindFProperty<FObjectPropertyBase>(O->GetClass(),Name):nullptr;
    return P?P->GetObjectPropertyValue_InContainer(O):nullptr;
}
double Number(UObject* O,FName Name)
{
    auto* P=O?FindFProperty<FNumericProperty>(O->GetClass(),Name):nullptr;
    if(!P)return -1;
    void* V=P->ContainerPtrToValuePtr<void>(O);
    return P->IsInteger()?P->GetSignedIntPropertyValue(V):P->GetFloatingPointPropertyValue(V);
}
int32 Points(UObject* GI)
{
    auto* Save=Object(GI,TEXT("SaveGameRef"));
    auto* P=Save?FindFProperty<FMapProperty>(Save->GetClass(),TEXT("SaveData_Persitent")):nullptr;
    if(!P)return -1;
    FScriptMapHelper M(P,P->ContainerPtrToValuePtr<void>(Save));
    for(int32 I=0;I<M.GetMaxIndex();++I)
        if(M.IsValidIndex(I)&&CastFieldChecked<FNameProperty>(P->KeyProp)->GetPropertyValue(M.GetKeyPtr(I))==TEXT("Points"))return CastFieldChecked<FIntProperty>(P->ValueProp)->GetPropertyValue(M.GetValuePtr(I));
    return 0;
}
}
#endif
FString URunBalanceLibrary::RunBalanceChecks()
{
    FString Report;
#if WITH_EDITOR
    using namespace BalanceChecks;
    int32 Failed=0;
    auto Check=[&](bool B,const TCHAR* Label){Report+=(B?TEXT("PASS "):TEXT("FAIL "))+FString(Label)+TEXT("\n");if(!B)++Failed;};
    auto* Settings=GetMutableDefault<URunBalanceSettings>();
    Check(Settings->PointsPerKill==2&&Settings->PointsForKey==4&&Settings->PointsForRun==6,TEXT("Existing 2 / 4 / 6 rewards preserved"));
    const auto Easy=Settings->ForRun(0,0),Normal=Settings->ForRun(1,0),Hard=Settings->ForRun(2,0),Adaptive=Settings->ForRun(3,0);
    Check(Easy.MaximumAlive==12&&Easy.MinimumPerRoom==1&&Easy.MaximumPerRoom==1&&FMath::IsNearlyEqual(Easy.DamageMultiplier,.8f)&&FMath::IsNearlyEqual(Easy.HealthMultiplier,.85f)&&FMath::IsNearlyEqual(Easy.SpeedMultiplier,.9f),TEXT("Easy preset preserves previous balance"));
    Check(Normal.MaximumAlive==20&&Normal.MaximumPerRoom==2&&Normal.DamageMultiplier==1&&Normal.HealthMultiplier==1&&Normal.SpeedMultiplier==1,TEXT("Normal preset preserves previous balance"));
    Check(Hard.MaximumAlive==24&&Hard.MinimumPerRoom==2&&Hard.MaximumPerRoom==3&&Hard.DamageMultiplier==1.25f&&Hard.HealthMultiplier==1.25f&&FMath::IsNearlyEqual(Hard.SpeedMultiplier,1.05f),TEXT("Hard preset preserves previous balance"));
    Check(Adaptive.MaximumAlive==12&&Adaptive.MaximumPerRoom==2&&FMath::IsNearlyEqual(Adaptive.IntelligenceThresholdMultiplier,.6f)&&Settings->ForRun(3,16).MaximumAlive==20&&Settings->ForRun(3,16).MaximumPerRoom==3&&Settings->ForRun(3,100).MaximumAlive==24,TEXT("Adaptive population and intelligence preserve previous balance"));
    {
        TGuardValue<int32> Kill(Settings->PointsPerKill,17),Key(Settings->PointsForKey,19),Run(Settings->PointsForRun,23);
        FRunDifficultyBalance Edited;Edited.MaximumAlive=7;Edited.MinimumPerRoom=2;Edited.MaximumPerRoom=4;Edited.DamageMultiplier=2;Edited.HealthMultiplier=1.5;Edited.SpeedMultiplier=1.25;Edited.IntelligenceThresholdMultiplier=.5;
        TGuardValue<FRunDifficultyBalance> Preset(Settings->Normal,Edited);
        auto* Class=LoadClass<UGameInstance>(nullptr,TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
        auto* GI=NewObject<UGameInstance>(GEngine,Class);
        const FString Slot=TEXT("Codex_Balance_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        FindFProperty<FStrProperty>(Class,TEXT("Slot Name"))->SetPropertyValue_InContainer(GI,Slot);
        GI->InitializeStandalone(TEXT("BalanceVerification"));
        auto* W=GI->GetWorld();W->GetWorldSettings()->DefaultGameMode=AGameModeBase::StaticClass();W->SetGameMode(FURL());W->InitializeActorsForPlay(FURL());W->BeginPlay();W->SetBegunPlay(true);
        auto* Scaling=W->GetSubsystem<UEnemySkillScalingSubsystem>();
        Check(Scaling->RefreshFromSkillTree(),TEXT("Live skill scaling reads isolated progression"));
        auto* EnemyClass=LoadClass<AActor>(nullptr,TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/BP_ProgressEnemy_Brawler.BP_ProgressEnemy_Brawler_C"));
        auto* Enemy=W->SpawnActor<AActor>(EnemyClass,FVector(0,0,100),FRotator::ZeroRotator);
        Scaling->RefreshFromSkillTree();
        Check(FMath::IsNearlyEqual(Number(Enemy,TEXT("LightDamage")),24.)&&FMath::IsNearlyEqual(Number(Enemy,TEXT("MaximumHealth")),150.)&&FMath::IsNearlyEqual(Number(Enemy,TEXT("ChaseSpeed")),487.5),TEXT("Edited damage, health and speed multipliers reach a production enemy"));
        Scaling->RefreshFromSkillTree();
        Check(FMath::IsNearlyEqual(Number(Enemy,TEXT("LightDamage")),24.)&&FMath::IsNearlyEqual(Number(Enemy,TEXT("MaximumHealth")),150.),TEXT("Repeated scaling refresh does not compound balancing values"));
        auto* SpawnerClass=LoadClass<AActor>(nullptr,TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemySpawner.BP_ProgressEnemySpawner_C"));
        auto* Spawner=W->SpawnActor<AActor>(SpawnerClass);Scaling->RefreshFromSkillTree();
        Check(Number(Spawner,TEXT("MaximumAlive"))==7&&Number(Spawner,TEXT("MinimumPerRoom"))==2&&Number(Spawner,TEXT("MaximumPerRoom"))==4,TEXT("Edited population limits reach the production spawner"));
        // Qualify a dead production enemy through the normal reward path.
        UObject* Health=Object(Enemy,TEXT("EnemyHealth"));
        if(auto* HP=Health?FindFProperty<FNumericProperty>(Health->GetClass(),TEXT("CurrentHealth")):nullptr)HP->SetFloatingPointPropertyValue(HP->ContainerPtrToValuePtr<void>(Health),0);
        auto* Rewards=W->GetSubsystem<URunRewardSubsystem>();const int32 Before=Points(GI);
        Check(Rewards->EnemyKilled(Enemy)&&Points(GI)==Before+17,TEXT("Edited kill payout credits 17 points through the real reward subsystem"));
        Check(!Rewards->EnemyKilled(Enemy)&&Points(GI)==Before+17,TEXT("Custom kill payout remains protected against duplicate credit"));
        FindFProperty<FBoolProperty>(GI->GetClass(),TEXT("HasKey"))->SetPropertyValue_InContainer(GI,true);
        Check(Rewards->KeyCollected()&&Points(GI)==Before+36,TEXT("Edited key payout credits 19 points"));
        Check(Rewards->RunCompleted()&&Points(GI)==Before+59,TEXT("Edited run payout credits 23 points"));
        Check(!Rewards->KeyCollected()&&!Rewards->RunCompleted()&&Points(GI)==Before+59,TEXT("Custom objective payouts retain once-per-run guards"));
        W->EndPlay(EEndPlayReason::Quit);GI->Shutdown();W->DestroyWorld(false);GEngine->DestroyWorldContext(W);
        if(UGameplayStatics::DoesSaveGameExist(Slot,0))UGameplayStatics::DeleteGameInSlot(Slot,0);
        Check(!UGameplayStatics::DoesSaveGameExist(Slot,0),TEXT("Isolated balance test save removed"));
    }
    Check(Settings->PointsPerKill==2&&Settings->PointsForKey==4&&Settings->PointsForRun==6&&Settings->Normal.DamageMultiplier==1,TEXT("Original settings restored after custom-value checks"));
    Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failed);
#endif
    return Report;
}
