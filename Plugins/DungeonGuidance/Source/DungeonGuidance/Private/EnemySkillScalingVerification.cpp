#include "EnemySkillScaling.h"
#if WITH_EDITOR
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "BountyHunter.h"
#include "Entertainer.h"
#include "RunFlow.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
#include "UObject/StructOnScope.h"
namespace EnemySkillTests
{
double Number(UObject *O, FName Name)
{
    auto *P = O ? FindFProperty<FNumericProperty>(O->GetClass(), Name) : nullptr;
    if (!P)
    {
        if (auto *E = O ? FindFProperty<FEnumProperty>(O->GetClass(), Name) : nullptr)
            return E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(O));
        return 0;
    }
    auto *V = P->ContainerPtrToValuePtr<void>(O);
    return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(V) : P->GetSignedIntPropertyValue(V);
}
UObject *Object(UObject *O, FName Name)
{
    auto *P = O ? FindFProperty<FObjectPropertyBase>(O->GetClass(), Name) : nullptr;
    return P ? P->GetObjectPropertyValue_InContainer(O) : nullptr;
}
void SetNumber(UObject *O, FName Name, double Value)
{
    if (auto *P = FindFProperty<FNumericProperty>(O->GetClass(), Name))
    {
        void *V = P->ContainerPtrToValuePtr<void>(O);
        if (P->IsFloatingPoint())
            P->SetFloatingPointPropertyValue(V, Value);
        else
            P->SetIntPropertyValue(V, int64(Value));
    }
}
void SetIDs(UObject *Save, const TArray<FName> &IDs)
{
    auto *P = FindFProperty<FArrayProperty>(Save->GetClass(), TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper A(P, P->ContainerPtrToValuePtr<void>(Save));
    A.EmptyValues();
    auto *N = CastFieldChecked<FNameProperty>(P->Inner);
    for (FName ID : IDs)
        N->SetPropertyValue(A.GetRawPtr(A.AddValue()), ID);
}
void Call(UObject *O, FName Name, TFunction<void(UFunction *, void *)> Fill = {})
{
    if (auto *F = O->FindFunction(Name))
    {
        FStructOnScope P(F);
        if (Fill)
            Fill(F, P.GetStructMemory());
        O->ProcessEvent(F, P.GetStructMemory());
    }
}
void Purchase(UGameInstance *GI, FName Key)
{
    auto *Save = Object(GI, TEXT("SaveGameRef"));
    auto *P = FindFProperty<FArrayProperty>(Save->GetClass(), TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper A(P, P->ContainerPtrToValuePtr<void>(Save));
    CastFieldChecked<FNameProperty>(P->Inner)->SetPropertyValue(A.GetRawPtr(A.AddValue()), Key);
    Call(GI, TEXT("RecordSkillNodePurchase"), [&](UFunction *F, void *Data) {
        FindFProperty<FNameProperty>(F, TEXT("NodeKey"))->SetPropertyValue_InContainer(Data, Key);
        FindFProperty<FIntProperty>(F, TEXT("PaidCost"))->SetPropertyValue_InContainer(Data, 1);
    });
}
double Level(AActor *A, const TCHAR *Axis, const TCHAR *BlueprintName)
{
    if (auto *S = FindFProperty<FStructProperty>(A->GetClass(), TEXT("Difficulty")))
    {
        auto *P = FindFProperty<FIntProperty>(S->Struct, Axis);
        return P ? P->GetPropertyValue_InContainer(S->ContainerPtrToValuePtr<void>(A)) : 0;
    }
    return Number(A, BlueprintName);
}
double HP(AActor *A, bool Max = false)
{
    if (auto *H = Object(A, TEXT("Health")))
        return Number(H, Max ? TEXT("MaximumHealth") : TEXT("CurrentHealth"));
    return Number(A, Max ? TEXT("MaximumHealth") : TEXT("CurrentHealth"));
}
} // namespace EnemySkillTests
#endif

FString UEnemySkillScalingLibrary::RunSkillScalingChecks()
{
    FString Report;
#if WITH_EDITOR
    using namespace EnemySkillTests;
    int32 Failed = 0;
    auto Check = [&](bool B, const FString &N) {
        Report += (B ? TEXT("PASS ") : TEXT("FAIL ")) + N + TEXT("\n");
        if (!B)
            ++Failed;
    };
    auto Levels = [&](const TArray<FName> &IDs, int D, int B, int H, int M, const TCHAR *Label) {
        auto V = UEnemySkillScalingSubsystem::Calculate(IDs);
        Check(V.Damage == D && V.Block == B && V.Health == H && V.MovementSpeed == M, Label);
    };
    Levels({}, 0, 0, 0, 0, TEXT("No purchased nodes gives base enemy difficulty"));
    Levels({TEXT("BaseTree_Main1"), TEXT("BaseTree_M1_U1")}, 0, 2, 0, 0, TEXT("Block purchases increase only block"));
    Levels({TEXT("BaseTree_Main2"), TEXT("BaseTree_M2_U1")}, 0, 0, 2, 0, TEXT("Medkit purchases increase only health"));
    Levels({TEXT("BaseTree_Main3"), TEXT("BaseTree_M3_U1")}, 0, 0, 0, 2,
           TEXT("Locomotion purchases increase only movement"));
    Levels({TEXT("BountyHunter_M1_U3")}, 1, 0, 0, 0, TEXT("Bullet damage upgrade increases only damage"));
    Levels({TEXT("Entertainer_M2_U3")}, 0, 0, 0, 1, TEXT("Entertainer slow upgrade increases only movement"));
    Levels({TEXT("BountyHunter_Main4")}, 1, 0, 0, 1,
           TEXT("Damage plus knockback upgrade affects its two matching axes"));
    Levels({TEXT("BaseTree_Main1"), TEXT("BaseTree_Main1"), TEXT("UnknownNode"), TEXT("Entertainer_Special"),
            TEXT("BaseTree_Main4")},
           0, 1, 0, 0, TEXT("Duplicate, unknown and effectless placeholder nodes cannot inflate levels"));

    UClass *GIClass = LoadClass<UGameInstance>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    UClass *BPClass = LoadClass<ACharacter>(
        nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.BP_Enemy_C"));
    UClass *NativeClass = LoadClass<ACharacter>(
        nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy.BP_ProgressEnemy_C"));
    if (!GIClass || !BPClass || !NativeClass)
        return Report + TEXT("FAIL missing progression/character class\nRESULT failures=1\n");
    auto *GI = NewObject<UGameInstance>(GEngine, GIClass);
    const FString Slot = TEXT("Codex_EnemySkillScaling_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(GIClass, TEXT("Slot Name"))->SetPropertyValue_InContainer(GI, Slot);
    GI->InitializeStandalone(TEXT("EnemySkillScalingVerification"));
    UWorld *World = GI->GetWorld();
    auto *Save = Object(GI, TEXT("SaveGameRef"));
    if (!Save)
        return Report + TEXT("FAIL standalone game instance failed to initialize test save\nRESULT failures=1\n");
    SetIDs(Save, {TEXT("BaseTree_Main1"), TEXT("BaseTree_Main2")});
    SetNumber(Save, TEXT("DifficultyPoints"), 999);
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    World->SetBegunPlay(true);
    auto *Sync = World->GetSubsystem<UEnemySkillScalingSubsystem>();
    Sync->RefreshFromSkillTree();
    Check(Sync->GetCurrentLevels().Block == 1 && Sync->GetCurrentLevels().Health == 1 &&
              Sync->GetCurrentLevels().Damage == 0,
          TEXT("Saved node IDs determine levels; legacy aggregate DifficultyPoints is not broadcast to every stat"));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto *Player =
        World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(20000, 0, 100), FRotator::ZeroRotator, Params);
    Player->SetCanBeDamaged(true);
    auto *PC = World->SpawnActor<APlayerController>();
    PC->SetPlayerState(World->SpawnActor<APlayerState>());
    PC->Possess(Player);
    auto *BP = World->SpawnActor<ACharacter>(BPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
    auto *Native = World->SpawnActor<ACharacter>(NativeClass, FVector(4000, 0, 100), FRotator::ZeroRotator, Params);
    for (auto *A : {BP, Native})
        Check(Level(A, TEXT("Block"), TEXT("BlockLevel")) == 1 && HP(A, true) == 120,
              TEXT("Fresh enemy immediately receives saved matching levels"));
    Purchase(GI, TEXT("BaseTree_M1_U1"));
    for (auto *A : {BP, Native})
        Check(Level(A, TEXT("Block"), TEXT("BlockLevel")) == 2 && Level(A, TEXT("Damage"), TEXT("DamageLevel")) == 0 &&
                  HP(A, true) == 120,
              TEXT("Real purchase/save hook updates live block without increasing unrelated stats"));
    FDamageEvent Damage;
    BP->TakeDamage(30, Damage, PC, Player);
    Native->TakeDamage(30, Damage, PC, Player);
    Purchase(GI, TEXT("BaseTree_M2_U1"));
    for (auto *A : {BP, Native})
        Check(FMath::IsNearlyEqual(HP(A, true), 140.) && FMath::IsNearlyEqual(HP(A), 105., .05),
              TEXT("Live health scaling preserves wounded health percentage"));
    auto *Dead = World->SpawnActor<ACharacter>(BPClass, FVector(8000, 0, 100), FRotator::ZeroRotator, Params);
    Dead->TakeDamage(10000, Damage, PC, Player);
    Purchase(GI, TEXT("BaseTree_M2_U2"));
    Check(HP(Dead) == 0 && Number(Dead, TEXT("State")) == 6, TEXT("Skill updates never resurrect dead enemies"));
    Purchase(GI, TEXT("BountyHunter_M1_U3"));
    Purchase(GI, TEXT("Entertainer_M2_U3"));
    for (auto *A : {BP, Native})
        Check(Level(A, TEXT("Damage"), TEXT("DamageLevel")) == 1 &&
                  Level(A, TEXT("MovementSpeed"), TEXT("MovementLevel")) == 1,
              TEXT("Ability upgrades reach only matching damage and movement levels"));
    for (const TCHAR *Path :
         {TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemySpawner.BP_ProgressEnemySpawner_C"),
          TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_EnemySpawner.BP_EnemySpawner_C")})
    {
        auto *Class = LoadClass<AActor>(nullptr, Path);
        auto *Spawner =
            Class ? World->SpawnActor<AActor>(Class, FVector(15000, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
        Check(Spawner && Level(Spawner, TEXT("Block"), TEXT("BlockLevel")) == 2 &&
                  Level(Spawner, TEXT("Damage"), TEXT("DamageLevel")) == 1,
              TEXT("New spawner inherits skill-derived difficulty before creating enemies"));
        if (Spawner)
            Spawner->Destroy();
    }
    auto *Deferred = World->SpawnActorDeferred<ACharacter>(NativeClass, FTransform(FVector(12000, 0, 100)), nullptr,
                                                           nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    UGameplayStatics::FinishSpawningActor(Deferred, FTransform(FVector(12000, 0, 100)));
    Sync->Tick(.01);
    Check(Level(Deferred, TEXT("Health"), TEXT("HealthLevel")) == 3,
          TEXT("Deferred-spawn initialization is synchronized after components exist"));
    Call(GI, TEXT("RefundSkillTree"), [&](UFunction *F, void *Data) {
        FindFProperty<FNameProperty>(F, TEXT("TreeID"))->SetPropertyValue_InContainer(Data, TEXT("BaseTree"));
    });
    for (auto *A : {BP, Native})
        Check(Level(A, TEXT("Block"), TEXT("BlockLevel")) == 0 && Level(A, TEXT("Health"), TEXT("HealthLevel")) == 0 &&
                  Level(A, TEXT("Damage"), TEXT("DamageLevel")) == 1,
              TEXT("Real refund removes only refunded tree contributions from live enemies"));
    SetIDs(Object(GI, TEXT("SaveGameRef")), {});
    Sync->RefreshFromSkillTree();
    Check(Sync->GetCurrentLevels().Damage == 0, TEXT("In-memory reset returns levels to baseline"));
    Call(GI, TEXT("LoadGame"));
    Check(Sync->GetCurrentLevels().Damage == 1 && Sync->GetCurrentLevels().MovementSpeed == 1,
          TEXT("Real LoadGame hook restores saved contributions immediately"));
    auto *Later = World->SpawnActor<ACharacter>(BPClass, FVector(16000, 0, 100), FRotator::ZeroRotator, Params);
    Check(Level(Later, TEXT("Damage"), TEXT("DamageLevel")) == 1 &&
              Level(Later, TEXT("Block"), TEXT("BlockLevel")) == 0,
          TEXT("Later enemies inherit loaded skill progress"));
    Call(GI, TEXT("ResetAbilityTreeForTesting"));
    Check(Sync->GetCurrentLevels() == FEnemySkillLevels(),
          TEXT("Existing tree reset clears all automatic enemy levels"));
    // Change the saved object without invoking a hook: polling covers replacement/late-load paths.
    SetIDs(Object(GI, TEXT("SaveGameRef")), {TEXT("BaseTree_Main3")});
    Sync->Tick(.3);
    Check(Sync->GetCurrentLevels().MovementSpeed == 1,
          TEXT("Fallback refresh observes late changes without requiring the skill UI"));
    auto *Settings = GetMutableDefault<UEnemySkillScalingSettings>();
    const bool PreviousEnabled = Settings->bEnabled;
    Settings->bEnabled = false;
    Sync->Tick(.01);
    auto *Manual = World->SpawnActor<ACharacter>(NativeClass, FVector(24000, 0, 100), FRotator::ZeroRotator, Params);
    Check(Level(Manual, TEXT("MovementSpeed"), TEXT("MovementLevel")) == 0,
          TEXT("Disabling automatic scaling leaves new enemies at their manual defaults"));
    Settings->bEnabled = PreviousEnabled;
    Sync->Tick(.3);
    Check(Level(Manual, TEXT("MovementSpeed"), TEXT("MovementLevel")) == 1,
          TEXT("Re-enabling scaling synchronizes pending and existing enemies"));
    World->EndPlay(EEndPlayReason::Quit);
    GI->Shutdown();
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    Check(UGameplayStatics::DeleteGameInSlot(Slot, 0), TEXT("Only the isolated temporary test save is removed"));
    Report += FString::Printf(TEXT("RESULT failures=%d\n"), Failed);
#else
    Report = TEXT("Editor only");
#endif
    return Report;
}

FString UEnemySkillScalingLibrary::RunEnemyFixChecks()
{
    FString R;
#if WITH_EDITOR
    using namespace EnemySkillTests;
    int Failed = 0;
    auto Check = [&](bool B, const TCHAR *N) {
        R += (B ? TEXT("PASS ") : TEXT("FAIL ")) + FString(N) + TEXT("\n");
        if (!B)
            ++Failed;
    };
    auto *GIClass = LoadClass<UGameInstance>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    auto *GI = NewObject<UGameInstance>(GEngine, GIClass);
    const FString Slot = TEXT("Codex_EnemyFixes_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(GIClass, TEXT("Slot Name"))->SetPropertyValue_InContainer(GI, Slot);
    GI->InitializeStandalone(TEXT("EnemyFixVerification"));
    auto *W = GI->GetWorld();
    W->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    W->SetGameMode(FURL());
    W->InitializeActorsForPlay(FURL());
    W->BeginPlay();
    W->SetBegunPlay(true);
    auto *Save = Object(GI, TEXT("SaveGameRef"));
    SetIDs(Save, {});
    auto *Options = GI->GetSubsystem<URunOptionsSubsystem>();
    auto *Sync = W->GetSubsystem<UEnemySkillScalingSubsystem>();
    Sync->RefreshFromSkillTree();
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const TCHAR *NativePath = TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy.BP_ProgressEnemy_C");
    const TCHAR *PurePath = TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.BP_Enemy_C");
    auto Spawn = [&](const TCHAR *Path, FVector Loc = FVector(1000, 0, 100)) {
        return W->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr, Path), Loc, FRotator::ZeroRotator, P);
    };
    auto *Spawner = W->SpawnActor<AActor>(
        LoadClass<AActor>(
            nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemySpawner.BP_ProgressEnemySpawner_C")),
        FVector::ZeroVector, FRotator::ZeroRotator, P);
    auto *PureSpawner = W->SpawnActor<AActor>(
        LoadClass<AActor>(
            nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_EnemySpawner.BP_EnemySpawner_C")),
        FVector::ZeroVector, FRotator::ZeroRotator, P);
    auto *Native = Spawn(NativePath);
    auto *Pure = Spawn(PurePath, FVector(3000, 0, 100));
    FDamageEvent Damage;
    for (auto *A : {Native, Pure})
        A->TakeDamage(25, Damage, nullptr, nullptr);
    for (auto Mode : {ERunDifficulty::Easy, ERunDifficulty::Hard, ERunDifficulty::Medium})
    {
        Options->SelectedDifficulty = Mode;
        Sync->RefreshFromSkillTree();
        Sync->RefreshFromSkillTree();
        const float Max = Mode == ERunDifficulty::Easy ? 85 : Mode == ERunDifficulty::Hard ? 125 : 100;
        const float Speed = Mode == ERunDifficulty::Easy ? 324 : Mode == ERunDifficulty::Hard ? 378 : 360;
        for (auto *A : {Native, Pure})
        {
            Check(FMath::IsNearlyEqual(HP(A, true), double(Max), .02) &&
                      FMath::IsNearlyEqual(HP(A), double(Max * .75), .02),
                  TEXT("Mode changes preserve health fraction and never compound on refresh"));
            Check(FMath::IsNearlyEqual(Number(A, TEXT("ChaseSpeed")), double(Speed), .02),
                  TEXT("Mode changes apply and restore movement baseline"));
            Check(FMath::IsNearlyEqual(Number(A, TEXT("LightDamage")),
                                       Mode == ERunDifficulty::Easy   ? 9.6
                                       : Mode == ERunDifficulty::Hard ? 15.
                                                                      : 12.,
                                       .02),
                  TEXT("Mode applies expected combat damage baseline"));
        }
        for (auto *S : {Spawner, PureSpawner})
            Check(Number(S, TEXT("MaximumAlive")) == (Mode == ERunDifficulty::Easy   ? 12
                                                      : Mode == ERunDifficulty::Hard ? 24
                                                                                     : 20),
                  TEXT("Native and Blueprint spawners consume selected mode population cap"));
    }
    Options->SelectedDifficulty = ERunDifficulty::SmartDifficulty;
    Sync->RefreshFromSkillTree();
    Check(Number(Spawner, TEXT("MaximumAlive")) == 12 && Number(Native, TEXT("IntelligenceLevelForMaximum")) == 6,
          TEXT("Smart starts at 12 and reaches faster decisions at fewer skill levels"));
    TArray<FName> Nodes;
    GetDefault<UEnemySkillScalingSettings>()->NodeContributions.GetKeys(Nodes);
    Nodes.SetNum(16);
    SetIDs(Save, Nodes);
    Sync->RefreshFromSkillTree();
    Check(Number(Spawner, TEXT("MaximumAlive")) == 20 && Number(Spawner, TEXT("MaximumPerRoom")) == 3,
          TEXT("Smart population grows with unique purchased nodes"));
    auto Expected = UEnemySkillScalingSubsystem::Calculate(Nodes);
    for (auto Mode :
         {ERunDifficulty::Easy, ERunDifficulty::Medium, ERunDifficulty::Hard, ERunDifficulty::SmartDifficulty})
    {
        Options->SelectedDifficulty = Mode;
        Sync->RefreshFromSkillTree();
        Check(Sync->GetCurrentLevels() == Expected,
              TEXT("Every mode retains only matching-stat purchase contributions"));
    }
    Options->SelectedDifficulty = ERunDifficulty::Medium;
    SetIDs(Save, {});
    Sync->RefreshFromSkillTree();
    Native->Destroy();
    Pure->Destroy();
    PureSpawner->Destroy();
    // Use a real local player and actual ability components; no user's save is loaded.
    auto *Local = NewObject<ULocalPlayer>(GEngine);
    GI->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0));
    auto *PC = W->SpawnActor<APlayerController>();
    PC->SetPlayer(Local);
    PC->SetPlayerState(W->SpawnActor<APlayerState>());
    auto *Player = Spawn(TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"),
                         FVector(20000, 0, 100));
    PC->Possess(Player);
    auto *Gun = Player->FindComponentByClass<UBountyHunterComponent>();
    auto *Combo = Player->FindComponentByClass<UEntertainerComponent>();
    Check(Gun && Combo, TEXT("Production player contains both actual ability components"));
    if (Gun && Combo)
    {
        SetIDs(Save, {TEXT("Entertainer_Unlock")});
        FindFProperty<FNameProperty>(Save->GetClass(), TEXT("EquippedSkillTree"))
            ->SetPropertyValue_InContainer(Save, TEXT("Entertainer"));
        Sync->RefreshFromSkillTree();
        Combo->RefreshUpgrades();
        for (const TCHAR *Path : {NativePath, PurePath})
        {
            Player->SetActorLocation(FVector(20000, 0, 100));
            SetNumber(Object(Player, TEXT("AC_PlayerHealth")), TEXT("CurrentHealth"), 100);
            auto *Enemy = Spawn(Path, FVector(21000, 0, 100));
            Combo->ResetRun();
            FHitResult Hit(Enemy, Cast<UPrimitiveComponent>(Enemy->GetRootComponent()), Enemy->GetActorLocation(),
                           FVector(-1, 0, 0));
            FBountyHunterStats Shot;
            Shot.Damage = 20;
            Shot.Explosion = false;
            Shot.Stun = false;
            const double Before = HP(Enemy);
            Gun->ResolveImpact(Hit, Shot);
            Check(FMath::IsNearlyEqual(HP(Enemy), Before - 20, .02),
                  TEXT("Actual gun impact damages both native and Blueprint-only enemy health"));
            Check(Combo->Combo > 0 && Combo->LastAction.Contains(TEXT("Hit")),
                  TEXT("Actual new-enemy damage awards Entertainer hit combo"));
            const float HitCombo = Combo->Combo;
            Shot.Damage = 10000;
            Gun->ResolveImpact(Hit, Shot);
            Check(HP(Enemy) == 0 && Combo->Combo > HitCombo && Combo->LastAction.Contains(TEXT("Kill")),
                  TEXT("Lethal actual gun damage awards kill combo and kills enemy"));
            const float Once = Combo->Combo;
            Gun->ResolveImpact(Hit, Shot);
            Check(Combo->Combo == Once, TEXT("Repeated death cannot duplicate combo"));
            Enemy->Destroy();
            Enemy = Spawn(Path, FVector(21000, 0, 100));
            Combo->ResetRun();
            Check(UEntertainerCombatEvents::ApplyCaptureDamage(Enemy, Player) && HP(Enemy) == 0 &&
                      Number(Enemy, TEXT("State")) == 6,
                  TEXT("Capture damage accepts both health signatures and completes death bookkeeping"));
            Check(Combo->Combo > 0 && Combo->LastAction.Contains(TEXT("Kill")), TEXT("Capture awards one normal kill combo reward"));
            Enemy->Destroy();
            // Start the real finisher and drive its normal completion path.
            Enemy = Spawn(Path, FVector(20200, 0, 100));
            Enemy->TakeDamage(80, Damage, PC, Player);
            Combo->ResetRun();
            Call(Enemy, TEXT("BeginFinisher"), [&](UFunction *F, void *Data) {
                for (const TCHAR *Name : {TEXT("Player"), TEXT("PlayerActor")})
                    if (auto *V = FindFProperty<FObjectPropertyBase>(F, Name))
                        V->SetObjectPropertyValue_InContainer(Data, Player);
            });
            Check(Number(Enemy, TEXT("State")) == 5, TEXT("Production finisher begins on a wounded enemy"));
            Call(Enemy, TEXT("AdvanceFinisher"), [](UFunction *F, void *Data) {
                if (auto *V = FindFProperty<FNumericProperty>(F, TEXT("Delta")))
                    V->SetFloatingPointPropertyValue(V->ContainerPtrToValuePtr<void>(Data), 10);
            });
            ++GFrameCounter;
            W->GetTimerManager().Tick(0);
            ++GFrameCounter;
            W->GetTimerManager().Tick(10);
            Check(HP(Enemy) == 0 && Combo->Combo > 0 && Combo->LastAction.Contains(TEXT("Finisher")),
                  TEXT("Real finisher completion awards finisher combo exactly once"));
            Enemy->Destroy();
            SetNumber(Object(Player, TEXT("AC_PlayerHealth")), TEXT("CurrentHealth"), 100);
            if (auto *B = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("FinisherActive")))
                B->SetPropertyValue_InContainer(Player, false);
            // A gun uses normal frontal guard absorption instead of bypassing combat.
            Enemy = Spawn(Path, FVector(20200, 0, 100));
            Enemy->SetActorRotation(FRotator(0, 180, 0));
            Call(Enemy, TEXT("NotifyPlayerDamage"), [&](UFunction *F, void *Data) {
                FindFProperty<FObjectPropertyBase>(F, TEXT("Source"))->SetObjectPropertyValue_InContainer(Data, Player);
            });
            Call(Enemy, TEXT("TryBlock"));
            const double GuardBefore = HP(Enemy);
            Shot.Damage = 20;
            FHitResult GuardHit(Enemy, Cast<UPrimitiveComponent>(Enemy->GetRootComponent()), Enemy->GetActorLocation(),
                                FVector(-1, 0, 0));
            Gun->ResolveImpact(GuardHit, Shot);
            Check(FMath::IsNearlyEqual(HP(Enemy), GuardBefore - 5, .02),
                  TEXT("Actual gun impact respects frontal enemy block"));
            Enemy->Destroy();
            // Dodge an actual started melee attack; misses must resolve the watch too.
            Enemy = Spawn(Path, FVector(20120, 0, 100));
            Enemy->SetActorRotation(FRotator(0, 180, 0));
            Call(Enemy, TEXT("NotifyPlayerDamage"), [&](UFunction *F, void *Data) {
                FindFProperty<FObjectPropertyBase>(F, TEXT("Source"))->SetObjectPropertyValue_InContainer(Data, Player);
            });
            Combo->ResetRun();
            Call(Enemy, TEXT("TryAttack"), [](UFunction *F, void *Data) {
                if (auto *V = FindFProperty<FIntProperty>(F, TEXT("Index")))
                    V->SetPropertyValue_InContainer(Data, 0);
            });
            Check(Number(Enemy, TEXT("State")) == 3, TEXT("Actual melee windup starts before dodge check"));
            if (auto *B = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("DashBoostActive")))
                B->SetPropertyValue_InContainer(Player, true);
            Combo->TickComponent(.01, LEVELTICK_All, nullptr);
            Player->SetActorLocation(FVector(19500, 0, 100));
            Call(Enemy, TEXT("ResolveAttack"));
            // Native impact is driven by Tick; Blueprint has a callable ResolveAttack.
            Enemy->Tick(1.f);Enemy->GetMesh()->TickAnimation(1.f,false);Enemy->GetMesh()->RefreshBoneTransforms();
            ++GFrameCounter;
            W->GetTimerManager().Tick(0);
            ++GFrameCounter;
            W->GetTimerManager().Tick(.01);
            Check(Combo->Combo > 0 && Combo->LastAction.Contains(TEXT("Dodge")),
                  TEXT("Dodging a real new-enemy melee attack awards dodge combo"));
            Enemy->Destroy();
            if (auto *B = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("DashBoostActive")))
                B->SetPropertyValue_InContainer(Player, false);
        }
    }
    // Weighted pool uses actual saved archetypes and preserves a single-class override.
    TMap<FString, int32> Counts;
    for (int I = 0; I < 2000; ++I)
    {
        auto *F = Spawner->FindFunction(TEXT("SelectEnemyClass"));
        FStructOnScope Data(F);
        Spawner->ProcessEvent(F, Data.GetStructMemory());
        auto *C = Cast<UClass>(FindFProperty<FObjectPropertyBase>(F, TEXT("ReturnValue"))
                                   ->GetObjectPropertyValue_InContainer(Data.GetStructMemory()));
        if (C)
            ++Counts.FindOrAdd(C->GetName());
    }
    Check(Counts.Num() == 3, TEXT("Production spawn pool selects all three distinct roles"));
    Check(FMath::Abs(Counts.FindRef(TEXT("BP_ProgressEnemy_Brawler_C")) - 1000) < 120 &&
              FMath::Abs(Counts.FindRef(TEXT("BP_ProgressEnemy_Bruiser_C")) - 600) < 100 &&
              FMath::Abs(Counts.FindRef(TEXT("BP_ProgressEnemy_Guard_C")) - 400) < 90,
          TEXT("Weighted population follows 50/30/20 role mix over 2000 selections"));
    for (const TCHAR *Family : {TEXT("BP_ProgressEnemy"), TEXT("BP_Enemy")})
        for (const TCHAR *Role : {TEXT("Brawler"), TEXT("Bruiser"), TEXT("Guard")})
        {
            const FString Name = FString(Family) + TEXT("_") + Role;
            const FString Path =
                TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/") + Name + TEXT(".") + Name + TEXT("_C");
            auto *C = LoadClass<ACharacter>(nullptr, *Path);
            auto *A = C ? C->GetDefaultObject() : nullptr;
            Check(A && Number(A, TEXT("BaseHealth")) == (FString(Role) == TEXT("Bruiser") ? 150
                                                         : FString(Role) == TEXT("Guard") ? 120
                                                                                          : 100),
                  TEXT("Native and Blueprint-only role health defaults survive reload"));
        }
    auto CountLiving = [&]() {
        auto *F = Spawner->FindFunction(TEXT("CountLivingEnemies"));
        FStructOnScope Data(F);
        Spawner->ProcessEvent(F, Data.GetStructMemory());
        return FindFProperty<FIntProperty>(F, TEXT("ReturnValue"))
            ->GetPropertyValue_InContainer(Data.GetStructMemory());
    };
    const int32 Before = CountLiving();
    auto *One = Spawn(NativePath);
    auto *Two = Spawn(PurePath, FVector(3000, 0, 100));
    Check(CountLiving() == Before + 2, TEXT("Shared cap counts living native and Blueprint-only enemies"));
    Check(UEnemySkillScalingLibrary::CountLivingEnemies(W) == Before + 2,
          TEXT("Blueprint and native population counters agree across both enemy families"));
    auto *CounterSpawner = W->SpawnActor<AActor>(
        LoadClass<AActor>(
            nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_EnemySpawner.BP_EnemySpawner_C")),
        FVector::ZeroVector, FRotator::ZeroRotator, P);
    FindFProperty<FBoolProperty>(CounterSpawner->GetClass(), TEXT("SpawnAroundSpawner"))
        ->SetPropertyValue_InContainer(CounterSpawner, true);
    Call(CounterSpawner, TEXT("SpawnPending"));
    Check(Number(CounterSpawner, TEXT("AliveCount")) == Before + 2,
          TEXT("Actual Blueprint spawn tick includes enemies owned by other spawners"));
    CounterSpawner->Destroy();
    One->TakeDamage(10000, Damage, PC, Player);
    Two->TakeDamage(10000, Damage, PC, Player);
    Check(CountLiving() == Before, TEXT("Corpses do not consume live population budget"));
    W->EndPlay(EEndPlayReason::Quit);
    GI->Shutdown();
    W->DestroyWorld(false);
    GEngine->DestroyWorldContext(W);
    Check(UGameplayStatics::DeleteGameInSlot(Slot, 0), TEXT("Only this verification's isolated save is removed"));
    R += FString::Printf(TEXT("RESULT failures=%d\n"), Failed);
#endif
    return R;
}
FString UEntertainerCombatEvents::RunEnemyCombatChecks()
{
    FString R;
#if WITH_EDITOR
    using EnemySkillTests::Number;using EnemySkillTests::Object;using EnemySkillTests::SetNumber;using EnemySkillTests::SetIDs;using EnemySkillTests::Call;using EnemySkillTests::HP;
    int Failed=0;auto Check=[&](bool B,const FString& N){R+=(B?TEXT("PASS "):TEXT("FAIL "))+N+TEXT("\n");if(!B)++Failed;};
    auto* GIClass=LoadClass<UGameInstance>(nullptr,TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    auto* GI=NewObject<UGameInstance>(GEngine,GIClass);const FString Slot=TEXT("Codex_EnemyCombat_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(GIClass,TEXT("Slot Name"))->SetPropertyValue_InContainer(GI,Slot);GI->InitializeStandalone(TEXT("EnemyCombatVerification"));auto* W=GI->GetWorld();
    W->GetWorldSettings()->DefaultGameMode=AGameModeBase::StaticClass();W->SetGameMode(FURL());W->InitializeActorsForPlay(FURL());W->BeginPlay();W->SetBegunPlay(true);
    auto* Local=NewObject<ULocalPlayer>(GEngine);GI->AddLocalPlayer(Local,FPlatformUserId::CreateFromInternalId(0));auto* PC=W->SpawnActor<APlayerController>();PC->SetPlayer(Local);PC->SetPlayerState(W->SpawnActor<APlayerState>());
    FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* PlayerClass=LoadClass<ACharacter>(nullptr,TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    auto* Player=W->SpawnActor<ACharacter>(PlayerClass,FVector(115,0,96),FRotator(0,180,0),P);PC->Possess(Player);Player->GetCharacterMovement()->DisableMovement();
    auto* PlayerHealth=Object(Player,TEXT("AC_PlayerHealth"));SetNumber(PlayerHealth,TEXT("MaxHealth"),2000);SetNumber(PlayerHealth,TEXT("CurrentHealth"),2000);
    auto* Save=Object(GI,TEXT("SaveGameRef"));SetIDs(Save,{TEXT("Entertainer_Unlock")});FindFProperty<FNameProperty>(Save->GetClass(),TEXT("EquippedSkillTree"))->SetPropertyValue_InContainer(Save,TEXT("Entertainer"));W->GetSubsystem<UEnemySkillScalingSubsystem>()->RefreshFromSkillTree();
    auto* Combo=Player->FindComponentByClass<UEntertainerComponent>();Combo->RefreshUpgrades();Check(Combo->Stats.Unlocked&&Combo->Stats.Equipped,TEXT("Real Entertainer tree is unlocked and equipped"));
    auto* Combat=Object(Player,TEXT("AC_CombatSystem"));
    if(!Combat){for(auto* C:Player->GetComponents())if(C->GetClass()->GetName()==TEXT("AC_CombatSystem_C"))Combat=C;}
    Check(Combat!=nullptr,TEXT("Real player melee component exists"));
    auto* SanityClass=LoadClass<AActor>(nullptr,TEXT("/Game/ShaderMats/Sanity.Sanity_C"));
    Check(!UGameplayStatics::GetActorOfClass(W,SanityClass),TEXT("World starts without a pre-placed insanity manager"));
    auto* StopClass=LoadClass<UActorComponent>(nullptr,TEXT("/Game/Blueprints/CombatSystem/HitReact/AC_HitStop.AC_HitStop_C"));
    auto Punch=[&](ACharacter* Enemy,double Amount){
        if(auto* Hits=FindFProperty<FArrayProperty>(Combat->GetClass(),TEXT("HitActors")))FScriptArrayHelper(Hits,Hits->ContainerPtrToValuePtr<void>(Combat)).EmptyValues();
        FHitResult Hit(Enemy,Enemy->GetCapsuleComponent(),Enemy->GetActorLocation(),FVector(-1,0,0));
        Call(Combat,TEXT("ApplyDamageToActors"),[&](UFunction* F,void* Data){
            auto* AmountProp=FindFProperty<FNumericProperty>(F,TEXT("Amount"));AmountProp->SetFloatingPointPropertyValue(AmountProp->ContainerPtrToValuePtr<void>(Data),Amount);
            FindFProperty<FBoolProperty>(F,TEXT("Hit"))->SetPropertyValue_InContainer(Data,true);
            auto* Hits=FindFProperty<FArrayProperty>(F,TEXT("Hits"));FScriptArrayHelper A(Hits,Hits->ContainerPtrToValuePtr<void>(Data));auto* Inner=CastFieldChecked<FStructProperty>(Hits->Inner);Inner->CopyCompleteValue(A.GetRawPtr(A.AddValue()),&Hit);
        });
    };
    auto Advance=[&](ACharacter* Enemy,float Duration){
        for(float T=0;T<Duration;T+=1.f/120){const float Dt=FMath::Min(1.f/120,Duration-T);
            if(Enemy->ActorHasTag(TEXT("ProgressEnemy")))Enemy->Tick(Dt);
            else for(FName Name:{FName(TEXT("UpdateResources")),FName(TEXT("UpdateBrain"))})Call(Enemy,Name,[&](UFunction* F,void* Data){FindFProperty<FNumericProperty>(F,TEXT("Delta"))->SetFloatingPointPropertyValue(FindFProperty<FNumericProperty>(F,TEXT("Delta"))->ContainerPtrToValuePtr<void>(Data),Dt);});
            Enemy->GetMesh()->TickAnimation(Dt,false);Enemy->GetMesh()->RefreshBoneTransforms();
            for(auto* C:Player->GetComponents())if(C->GetClass()->GetName()==TEXT("ProgressEnemyPlayerBridge"))C->TickComponent(Dt,LEVELTICK_All,nullptr);
            if(auto* Bridge=Cast<AActor>(Object(Enemy,TEXT("InputBridge"))))Bridge->Tick(Dt);
            ++GFrameCounter;W->GetTimerManager().Tick(Dt);
        }
    };
    int Kills=0;
    for(bool Native:{true,false})for(const TCHAR* Role:{TEXT("Brawler"),TEXT("Bruiser"),TEXT("Guard")})
    {
        const FString Name=(Native?FString(TEXT("BP_ProgressEnemy_")):FString(TEXT("BP_Enemy_")))+Role;
        const FString Path=TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/")+Name+TEXT(".")+Name+TEXT("_C");
        auto* Class=LoadClass<ACharacter>(nullptr,*Path);auto* E=W->SpawnActor<ACharacter>(Class,FVector(0,0,96),FRotator::ZeroRotator,P);E->SetActorTickEnabled(false);E->GetCharacterMovement()->DisableMovement();
        Check(Number(E,TEXT("TaserDamage"))==0&&Number(E,TEXT("TaserStunSeconds"))==.5,Name+TEXT(" has harmless half-second taser defaults"));
        auto* Stop=NewObject<UActorComponent>(E,StopClass);E->AddInstanceComponent(Stop);Stop->RegisterComponent();
        // Verify the guard does not accidentally suppress normal hit-stop behavior.
        Call(Stop,TEXT("BeginHitStop"),[](UFunction* F,void* Data){for(const TCHAR* N:{TEXT("Duration"),TEXT("TimeDilation"),TEXT("ShakeSpeed"),TEXT("ShakeAmplitude")})if(auto* V=FindFProperty<FNumericProperty>(F,N))V->SetFloatingPointPropertyValue(V->ContainerPtrToValuePtr<void>(Data),FString(N)==TEXT("Duration")?.05:0);});
        Check(E->CustomTimeDilation==0,Name+TEXT(" still allows ordinary hit-stop before an attack"));
        ++GFrameCounter;W->GetTimerManager().Tick(0);++GFrameCounter;W->GetTimerManager().Tick(.2f);E->CustomTimeDilation=1;
        Call(E,TEXT("NotifyPlayerDamage"),[&](UFunction* F,void* Data){FindFProperty<FObjectPropertyBase>(F,TEXT("Source"))->SetObjectPropertyValue_InContainer(Data,Player);});
        const bool Heavy=FString(Role)==TEXT("Bruiser");
        Call(E,TEXT("TryAttack"),[&](UFunction* F,void* Data){if(auto* V=FindFProperty<FIntProperty>(F,TEXT("Index")))V->SetPropertyValue_InContainer(Data,Heavy?1:0);if(auto* V=FindFProperty<FEnumProperty>(F,TEXT("Attack")))V->GetUnderlyingProperty()->SetIntPropertyValue(V->ContainerPtrToValuePtr<void>(Data),int64(Heavy?1:0));if(auto* V=FindFProperty<FByteProperty>(F,TEXT("Attack")))V->SetPropertyValue_InContainer(Data,Heavy?1:0);});
        Check(Number(E,TEXT("State"))==3,Name+TEXT(" starts its role-specific committed attack"));
        auto* Montage=E->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage();const double BeforeHP=HP(E);
        for(int I=0;I<6;++I)Punch(E,2);
        Check(FMath::IsNearlyEqual(HP(E),BeforeHP-12,.02),Name+TEXT(" still takes damage during the committed attack"));
        Check(Number(E,TEXT("State"))==3&&Montage&&E->GetMesh()->GetAnimInstance()->Montage_IsPlaying(Montage),Name+TEXT(" repeated real player punches do not replace its attack with hit reactions"));
        Check(FMath::IsNearlyEqual(E->CustomTimeDilation,1.f),Name+TEXT(" real melee hit-stop cannot freeze the committed attack"));
        const double TargetBefore=Number(PlayerHealth,TEXT("CurrentHealth"));Advance(E,1.8f);
        Check(Number(PlayerHealth,TEXT("CurrentHealth"))<TargetBefore,Name+TEXT(" committed punch still reaches contact and damages the player"));
        Combo->ResetRun();Punch(E,10000);++Kills;
        auto* Sanity=UGameplayStatics::GetActorOfClass(W,SanityClass);
        Check(HP(E)==0&&Sanity&&Number(Sanity,TEXT("CurrentSanity"))==FMath::Min(Kills,6),Name+TEXT(" actual melee kill awards exactly one insanity stack"));
        Check(Combo->Combo>0&&Combo->LastAction.Contains(TEXT("Kill")),Name+TEXT(" actual melee kill awards Entertainer kill combo"));
        const float ComboOnce=Combo->Combo;const double StackOnce=Number(Sanity,TEXT("CurrentSanity"));UEntertainerCombatEvents::EnemyKilled(E,false);Punch(E,10000);
        Check(Combo->Combo==ComboOnce&&Number(Sanity,TEXT("CurrentSanity"))==StackOnce,Name+TEXT(" duplicate death notifications cannot duplicate stacks or combo"));
        E->Destroy();Player->CustomTimeDilation=1;PC->ResetIgnoreMoveInput();
    }
    for(bool Native:{true,false})
    {
        const FString Name=Native?TEXT("BP_ProgressEnemy_Guard"):TEXT("BP_Enemy_Guard");const FString Path=TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/")+Name+TEXT(".")+Name+TEXT("_C");
        auto* E=W->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr,*Path),FVector(-385,0,96),FRotator::ZeroRotator,P);E->SetActorTickEnabled(false);E->GetCharacterMovement()->DisableMovement();SetNumber(E,TEXT("TaserDamage"),999);
        Call(E,TEXT("NotifyPlayerDamage"),[&](UFunction* F,void* Data){FindFProperty<FObjectPropertyBase>(F,TEXT("Source"))->SetObjectPropertyValue_InContainer(Data,Player);});
        Combo->ResetRun();Combo->Combo=50;const double Before=Number(PlayerHealth,TEXT("CurrentHealth"));
        Call(E,TEXT("TryAttack"),[](UFunction* F,void* Data){if(auto* V=FindFProperty<FIntProperty>(F,TEXT("Index")))V->SetPropertyValue_InContainer(Data,2);if(auto* V=FindFProperty<FEnumProperty>(F,TEXT("Attack")))V->GetUnderlyingProperty()->SetIntPropertyValue(V->ContainerPtrToValuePtr<void>(Data),int64(2));if(auto* V=FindFProperty<FByteProperty>(F,TEXT("Attack")))V->SetPropertyValue_InContainer(Data,2);});
        Advance(E,.48f);
        Check(Number(PlayerHealth,TEXT("CurrentHealth"))==Before&&Combo->Combo==50,Name+TEXT(" taser changes neither health nor combo even with stale damage override"));
        Check(PC->IsMoveInputIgnored(),Name+TEXT(" taser still applies a short movement stun"));Advance(E,.52f);
        Check(!PC->IsMoveInputIgnored(),Name+TEXT(" movement stun expires within half a second of contact"));E->Destroy();
    }
    // Capture receives the ordinary one-time kill reward, without a synthetic hit score.
    for(const TCHAR* Path:{TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy.BP_ProgressEnemy_C"),TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.BP_Enemy_C")})
    {
        auto* Sanity=UGameplayStatics::GetActorOfClass(W,SanityClass);SetNumber(Sanity,TEXT("CurrentSanity"),0);
        auto* E=W->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr,Path),FVector(0,0,96),FRotator::ZeroRotator,P);Combo->ResetRun();
        Check(UEntertainerCombatEvents::ApplyCaptureDamage(E,Player)&&Number(Sanity,TEXT("CurrentSanity"))==1,TEXT("Real capture kill grants one insanity stack"));
        Check(FMath::IsNearlyEqual(Combo->Combo,Combo->Settings->KillScore),TEXT("Capture awards exactly one kill combo reward without an extra damage hit score"));E->Destroy();
    }
    W->EndPlay(EEndPlayReason::Quit);GI->Shutdown();W->DestroyWorld(false);GEngine->DestroyWorldContext(W);Check(UGameplayStatics::DeleteGameInSlot(Slot,0),TEXT("Only this verification's unique test save is removed"));
    R+=FString::Printf(TEXT("RESULT failures=%d\n"),Failed);
#endif
    return R;
}
