#include "CombatEffects.h"
#if WITH_EDITOR
#include "Engine/Engine.h"
#include "TimerManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#endif
FString UCombatEffectLibrary::RunEffectChecks()
{
    FString R;
#if WITH_EDITOR
    int Fail = 0;
    auto Check = [&](bool B, const TCHAR *N) {
        R += (B ? TEXT("PASS ") : TEXT("FAIL ")) + FString(N) + TEXT("\n");
        if (!B)
            ++Fail;
    };
    auto *GI = NewObject<UGameInstance>(GEngine);
    GI->InitializeStandalone(TEXT("CombatEffectVerification"));
    auto *W = GI->GetWorld();
    W->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    W->SetGameMode(FURL());
    W->InitializeActorsForPlay(FURL());
    W->BeginPlay();
    W->SetBegunPlay(true);
    auto *S = W->GetSubsystem<UCombatEffectsSubsystem>();
    auto *Context = W->SpawnActor<AActor>();
    for (int I = 0; I < 6; ++I)
    {
        PlayImpact(Context, I, FVector(I * 100, 0, 100), FRotator::ZeroRotator);
        Check(S->GetPlayedCount(ECombatParticle(I)) == 1,
              TEXT("An existing Niagara effect routes through the real manager"));
    }
    auto *MC = LoadClass<AActor>(nullptr, TEXT("/Game/ShaderMats/ImpactParticleManager.ImpactParticleManager_C"));
    TArray<AActor *> Managers;
    UGameplayStatics::GetAllActorsOfClass(W, MC, Managers);
    Check(Managers.Num() == 1, TEXT("Missing manager is created once and reused"));
    PlayImpact(Context, -1, FVector::ZeroVector, FRotator::ZeroRotator);
    PlayImpact(Context, 99, FVector::ZeroVector, FRotator::ZeroRotator);
    Check(S->GetPlayedCount(ECombatParticle::Blood) == 1,
          TEXT("Invalid indices cannot spawn or index outside the palette"));
    DamageFeedback(Context, 0, false);
    Check(S->GetPlayedCount(ECombatParticle::Blood) == 1, TEXT("Zero damage emits no flesh impact"));
    DamageFeedback(Context, 10, true);
    Check(S->GetPlayedCount(ECombatParticle::Spark) == 2 && S->GetPlayedCount(ECombatParticle::Blood) == 1,
          TEXT("Blocked hits emit a spark instead of blood"));
    DamageFeedback(Context, 10, false);
    Check(S->GetPlayedCount(ECombatParticle::Blood) == 2 && S->GetPlayedCount(ECombatParticle::Hit) == 2,
          TEXT("Confirmed flesh damage emits blood and the existing hit effect"));
    TaserFeedback(Context, FVector(0, 0, 100));
    Check(S->GetPlayedCount(ECombatParticle::Spark) == 3, TEXT("Taser contacts emit a spark"));
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    FDamageEvent D;
    for (const TCHAR *Path : {TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy.BP_ProgressEnemy_C"),
                              TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.BP_Enemy_C")})
    {
        auto *C = LoadClass<ACharacter>(nullptr, Path);
        auto *Enemy = W->SpawnActor<ACharacter>(C, FVector(5000, 0, 100), FRotator::ZeroRotator, P);
        int Before = S->GetPlayedCount(ECombatParticle::Blood);
        Enemy->TakeDamage(25, D, nullptr, nullptr);
        Check(S->GetPlayedCount(ECombatParticle::Blood) == Before + 1,
              TEXT("Real native or Blueprint enemy damage produces one flesh impact"));
        Enemy->Destroy();
    }
    Check(S->GetActiveCount() <= 48, TEXT("Simultaneous effects stay within the world budget"));
    if (FApp::CanEverRender())
    {
        Check(S->GetActiveCount() > 0, TEXT("Niagara systems create live components with rendering enabled"));
        ++GFrameCounter;
        W->GetTimerManager().Tick(0);
        ++GFrameCounter;
        W->GetTimerManager().Tick(3.f);
        Check(S->GetActiveCount() == 0,
              TEXT("Looping and one-shot particle components are cleaned up within their lifetimes"));
    }
    auto *SwordClass = LoadClass<AActor>(nullptr, TEXT("/Game/Weapons/BP_Sword.BP_Sword_C"));
    auto *Sword = SwordClass ? W->SpawnActor<AActor>(SwordClass) : nullptr;
    TArray<UStaticMeshComponent *> Parts;
    if (Sword)
        Sword->GetComponents(Parts);
    Check(Sword && Parts.Num() == 4, TEXT("Restored sword actor spawns with a blade, guard, grip and pommel"));
    bool Safe = Parts.Num() == 4;
    for (auto *Part : Parts)
        Safe &= Part->GetStaticMesh() != nullptr && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
    Check(Safe, TEXT("Sword visuals are valid and cannot block their owner"));
    W->EndPlay(EEndPlayReason::Quit);
    GI->Shutdown();
    W->DestroyWorld(false);
    GEngine->DestroyWorldContext(W);
    R += FString::Printf(TEXT("RESULT failures=%d\n"), Fail);
#else
    R = TEXT("Editor only");
#endif
    return R;
}
