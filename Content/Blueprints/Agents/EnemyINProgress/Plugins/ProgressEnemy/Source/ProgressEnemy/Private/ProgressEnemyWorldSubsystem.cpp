#include "ProgressEnemyWorldSubsystem.h"
#include "ProgressEnemyCombatAcceptance.h"
#include "ProgressEnemyAnimationPlaytest.h"
#include "ProgressEnemySpawner.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyReflection.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
bool UProgressEnemyWorldSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}
void UProgressEnemyWorldSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("DualSignaturePlaytest"))) { World.SpawnActor<AActor>(LoadClass<AActor>(nullptr,TEXT("/Script/DungeonGuidance.DualSignaturePlaytest")));return; }
    if(FParse::Param(FCommandLine::Get(),TEXT("EnemyCombatAcceptance")) || FParse::Param(FCommandLine::Get(),TEXT("EnemyFinisherAcceptance")) || FParse::Param(FCommandLine::Get(),TEXT("HealthAmmoAcceptance"))) { World.SpawnActor<AProgressEnemyCombatAcceptance>();return; }
    if (FParse::Param(FCommandLine::Get(),TEXT("EnemyAnimationPlaytest"))) { World.SpawnActor<AProgressEnemyAnimationPlaytest>(); return; }
#endif
    if (World.GetNetMode() == NM_Client || !GetDefault<UProgressEnemySettings>()->bAutoCreateDungeonSpawner || !World.GetMapName().Contains(TEXT("ProceduralDungeon"))) return;
    bool HasSpawner=false;
    for (TActorIterator<AActor> It(&World); It; ++It)
        if (It->IsA<AProgressEnemySpawner>() || It->GetClass()->GetPathName()==TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_EnemySpawner.BP_EnemySpawner_C")) HasSpawner=true;
    if (!HasSpawner) {
        UClass* Class = LoadClass<AProgressEnemySpawner>(nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemySpawner.BP_ProgressEnemySpawner_C"));
        if (Class) World.SpawnActor<AProgressEnemySpawner>(Class);
    }
#if !UE_BUILD_SHIPPING
    // Explicit opt-in smoke-test mode. Normal gameplay never exits or writes this report.
    if (FParse::Param(FCommandLine::Get(), TEXT("ProgressEnemyVerifyDungeon")))
    {
        FTimerHandle Handle;
        const TWeakObjectPtr<UWorld> WeakWorld(&World);
        World.GetTimerManager().SetTimer(Handle, [WeakWorld]()
        {
            UWorld* W = WeakWorld.Get();
            if (!W) return;
            int32 Enemies = 0, Spawners = 0, Controllers = 0, Moving = 0;
            bool Complete = false;
            for (TActorIterator<AProgressEnemySpawner> It(W); It; ++It)
            {
                ++Spawners;
                Complete |= ProgressEnemyReflection::Bool(It->MapGenerator, TEXT("MapComplete"));
            }
            for (TActorIterator<AProgressEnemyCharacter> It(W); It; ++It)
            {
                ++Enemies;
                if (It->GetController()) ++Controllers;
                if (It->GetVelocity().Size2D() > 5) ++Moving;
            }
            int32 LegacySpawners=0, Alive=0, Cap=0;TSet<UClass*> Roles;
            for(TActorIterator<AActor> It(W);It;++It)
                if(It->GetClass()->GetPathName().StartsWith(TEXT("/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/BP_EnemySpawner")))++LegacySpawners;
            for(TActorIterator<AProgressEnemyCharacter> It(W);It;++It) {
                Roles.Add(It->GetClass());if(It->State!=EProgressEnemyState::Dead)++Alive;
            }
            for(TActorIterator<AProgressEnemySpawner> It(W);It;++It)Cap=It->MaximumAlive;
            auto* SlotProperty=FindFProperty<FStrProperty>(W->GetGameInstance()->GetClass(),TEXT("Slot Name"));
            const FString Slot=SlotProperty?SlotProperty->GetPropertyValue_InContainer(W->GetGameInstance()):TEXT("None");
            const FString Report = FString::Printf(TEXT("MapComplete=%d Spawners=%d LegacySpawners=%d Enemies=%d Alive=%d Cap=%d Roles=%d Controllers=%d Moving=%d NavigationBuilding=%d SaveSlot=%s\nRESULT %s\n"), Complete, Spawners, LegacySpawners, Enemies, Alive, Cap, Roles.Num(), Controllers, Moving, UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(W), *Slot, Complete && Spawners==1 && LegacySpawners==0 && Enemies>0 && Alive<=Cap && Roles.Num()==3 && Controllers==Enemies ? TEXT("PASS") : TEXT("FAIL"));
            UE_LOG(LogTemp, Display, TEXT("PROGRESS_ENEMY_DUNGEON %s"), *Report);
            FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectContentDir()/TEXT("Blueprints/Agents/EnemyINProgress/DungeonVerification.txt")));
            FPlatformMisc::RequestExit(false);
        }, 20.f, false);
    }
#endif
}
