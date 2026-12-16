#include "RunRewards.h"
#if WITH_EDITOR
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
namespace
{
UObject *Obj(UObject *O, FName N)
{
    auto *P = FindFProperty<FObjectPropertyBase>(O->GetClass(), N);
    return P ? P->GetObjectPropertyValue_InContainer(O) : nullptr;
}
int32 Points(UObject *GI)
{
    auto *Save = Obj(GI, TEXT("SaveGameRef"));
    auto *P = FindFProperty<FMapProperty>(Save->GetClass(), TEXT("SaveData_Persitent"));
    FScriptMapHelper M(P, P->ContainerPtrToValuePtr<void>(Save));
    for (int I = 0; I < M.GetMaxIndex(); ++I)
        if (M.IsValidIndex(I) &&
            CastFieldChecked<FNameProperty>(P->KeyProp)->GetPropertyValue(M.GetKeyPtr(I)) == TEXT("Points"))
            return CastFieldChecked<FIntProperty>(P->ValueProp)->GetPropertyValue(M.GetValuePtr(I));
    return 0;
}
void SetObject(UObject *O, FName N, UObject *V)
{
    FindFProperty<FObjectPropertyBase>(O->GetClass(), N)->SetObjectPropertyValue_InContainer(O, V);
}
void Invoke(UObject *O, FName Name, TFunction<void(UFunction *, void *)> Fill = {})
{
    auto *F = O->FindFunction(Name);
    check(F);
    FStructOnScope Args(F);
    if (Fill)
        Fill(F, Args.GetStructMemory());
    O->ProcessEvent(F, Args.GetStructMemory());
}
} // namespace
#endif
FString URunRewardLibrary::RunRewardChecks()
{
    FString R;
#if WITH_EDITOR
    int Failed = 0;
    auto Check = [&](bool B, const TCHAR *N) {
        R += (B ? TEXT("PASS ") : TEXT("FAIL ")) + FString(N) + TEXT("\n");
        UE_LOG(LogTemp, Display, TEXT("RewardCheck %s %s"), B ? TEXT("PASS") : TEXT("FAIL"), N);
        if (!B)
            ++Failed;
    };
    auto *Class = LoadClass<UGameInstance>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    auto *GI = NewObject<UGameInstance>(GEngine, Class);
    FString Slot = TEXT("Codex_RunRewards_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(Class, TEXT("Slot Name"))->SetPropertyValue_InContainer(GI, Slot);
    GI->InitializeStandalone(TEXT("RunRewardVerification"));
    auto *W = GI->GetWorld();
    W->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    W->SetGameMode(FURL());
    W->InitializeActorsForPlay(FURL());
    W->BeginPlay();
    W->SetBegunPlay(true);
    auto *S = W->GetSubsystem<URunRewardSubsystem>();
    Check(Points(GI) == 0, TEXT("A new save starts with zero points, without a debug grant"));
    Check(!S->KeyCollected() && !S->RunCompleted() && Points(GI) == 0, TEXT("No objective reward without the key"));
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    FDamageEvent Damage;
    for (const TCHAR *Path : {TEXT("/Game/Blueprints/Agents/EnemyINProgress/"
                                   "BP_ProgressEnemy.BP_ProgressEnemy_C"),
                              TEXT("/Game/Blueprints/Agents/EnemyINProgress/"
                                   "BlueprintOnly/BP_Enemy.BP_Enemy_C")})
    {
        auto *EnemyClass = LoadClass<ACharacter>(nullptr, Path);
        auto *E = W->SpawnActor<ACharacter>(EnemyClass, FVector(0, 0, 100), FRotator::ZeroRotator, P);
        int Before = Points(GI);
        Check(!S->EnemyKilled(E), TEXT("Living enemies cannot pay a kill reward"));
        E->TakeDamage(10000, Damage, nullptr, nullptr);
        Check(Points(GI) == Before + 2, TEXT("Real lethal damage grants exactly two points through the enemy "
                                             "death hook"));
        RewardEnemyDeath(E);
        E->TakeDamage(10000, Damage, nullptr, nullptr);
        Check(Points(GI) == Before + 2, TEXT("Repeated death notifications and corpse hits never pay twice"));
        E->Destroy();
        Check(Points(GI) == Before + 2, TEXT("Corpse destruction adds no points"));
    }
    auto *EnemyClass = LoadClass<ACharacter>(nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/"
                                                           "BP_Enemy.BP_Enemy_C"));
    auto *Cleanup = W->SpawnActor<ACharacter>(EnemyClass, FVector(2000, 0, 100), FRotator::ZeroRotator, P);
    int Before = Points(GI);
    Cleanup->Destroy();
    Check(Points(GI) == Before, TEXT("Destroying a living actor for cleanup gives no reward"));
    auto *Local = NewObject<ULocalPlayer>(GEngine);
    GI->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0));
    auto *PC = W->SpawnActor<APlayerController>();
    PC->SetPlayer(Local);
    PC->SetPlayerState(W->SpawnActor<APlayerState>());
    auto *PlayerClass = LoadClass<ACharacter>(nullptr, TEXT("/Game/Blueprints/Agents/Player-Agent/"
                                                            "BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    auto *Player = W->SpawnActor<ACharacter>(PlayerClass, FVector(20000, 0, 100), FRotator::ZeroRotator, P);
    PC->Possess(Player);
    for (const TCHAR *EnemyPath : {TEXT("/Game/Blueprints/Agents/EnemyINProgress/"
                                        "BP_ProgressEnemy.BP_ProgressEnemy_C"),
                                   TEXT("/Game/Blueprints/Agents/EnemyINProgress/"
                                        "BlueprintOnly/BP_Enemy.BP_Enemy_C")})
    {
        auto *EC = LoadClass<ACharacter>(nullptr, EnemyPath);
        auto *E = W->SpawnActor<ACharacter>(EC, FVector(20080, 0, 100), FRotator::ZeroRotator, P);
        int Prior = Points(GI);
        E->TakeDamage(75, Damage, PC, Player);
        Invoke(E, TEXT("BeginFinisher"), [&](UFunction *F, void *A) {
            auto *Input = FindFProperty<FObjectPropertyBase>(F, TEXT("Player"));
            if (!Input)
                Input = FindFProperty<FObjectPropertyBase>(F, TEXT("PlayerActor"));
            Input->SetObjectPropertyValue_InContainer(A, Player);
        });
        if (E->FindFunction(TEXT("AdvanceFinisher")))
            Invoke(E, TEXT("AdvanceFinisher"), [](UFunction *F, void *A) {
                auto *Delta = FindFProperty<FNumericProperty>(F, TEXT("Delta"));
                Delta->SetFloatingPointPropertyValue(Delta->ContainerPtrToValuePtr<void>(A), 10);
            });
        else
            {
            ++GFrameCounter; W->GetTimerManager().Tick(.01f);
            ++GFrameCounter; W->GetTimerManager().Tick(10.f);
        }
        Check(Points(GI) == Prior + 2, TEXT("Completing a real native or Blueprint "
                                            "finisher grants one kill reward"));
        E->Destroy();
    }
    Before = Points(GI);
    auto *KeyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/Objects/InstantUseItem/BP_Key.BP_Key_C"));
    auto *DoorClass = LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/ProceduralMap/Rooms/ExitDoor.ExitDoor_C"));
    auto *Door = W->SpawnActor<AActor>(DoorClass, FVector(24000, 0, 100), FRotator::ZeroRotator, P);
    Invoke(Door, TEXT("ReceiveActorBeginOverlap"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("OtherActor"))->SetObjectPropertyValue_InContainer(A, Player);
    });
    Check(!FindFProperty<FBoolProperty>(DoorClass, TEXT("Open"))->GetPropertyValue_InContainer(Door) &&
              Points(GI) == Before,
          TEXT("Actual exit stays locked and grants nothing before collecting "
               "the key"));
    auto *Key = W->SpawnActor<AActor>(KeyClass, FVector(25000, 0, 100), FRotator::ZeroRotator, P);
    Invoke(Key, TEXT("ReceiveActorBeginOverlap"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("OtherActor"))->SetObjectPropertyValue_InContainer(A, Player);
    });
    Check(Points(GI) == Before + 4, TEXT("Real player key pickup grants four points"));
    Check(!S->KeyCollected() && Points(GI) == Before + 4,
          TEXT("Multiple keys and repeated overlaps share one key reward per run"));
    auto *NonPlayer = W->SpawnActor<AActor>();
    Invoke(Door, TEXT("ReceiveActorBeginOverlap"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("OtherActor"))->SetObjectPropertyValue_InContainer(A, NonPlayer);
    });
    Check(!FindFProperty<FBoolProperty>(DoorClass, TEXT("Open"))->GetPropertyValue_InContainer(Door) &&
              Points(GI) == Before + 4,
          TEXT("Enemies and non-player overlaps cannot open or complete the exit"));
    Player->SetActorLocation(FVector(24000, 0, 100));
    Invoke(Door, TEXT("ReceiveActorBeginOverlap"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("OtherActor"))->SetObjectPropertyValue_InContainer(A, Player);
    });
    Check(Points(GI) == Before + 10, TEXT("Actual keyed exit grants six additional points"));
    auto *Tree = Obj(Player, TEXT("SkillTree"));
    Check(Tree && UGameplayStatics::IsGamePaused(W),
          TEXT("Successful escape opens the ability tree and pauses the finished "
               "run"));
    Check(!S->RunCompleted() && Points(GI) == Before + 10,
          TEXT("Returning to the exit or summary cannot duplicate the completion "
               "reward"));
    int Earned = Points(GI);
    Invoke(GI, TEXT("LoadGame"));
    Check(Points(GI) == Earned, TEXT("Earned points survive a real disk save/load"));
    auto *DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Blueprints/Ability-Tree/DT_SkillTreeNodes"));
    FIntProperty *Cost = nullptr;
    for (TFieldIterator<FIntProperty> I(DT->GetRowStruct()); I; ++I)
        if (I->GetName().StartsWith(TEXT("Cost_")))
            Cost = *I;
    Check(Cost && Cost->GetPropertyValue_InContainer(DT->FindRowUnchecked(TEXT("BaseTree_Main1"))) == 8 &&
              Cost->GetPropertyValue_InContainer(DT->FindRowUnchecked(TEXT("BaseTree_Main2"))) == 10,
          TEXT("Entry upgrades cost four to five kills (8 to 10 points)"));
    for (const TCHAR *TreeName : {TEXT("BaseTree"), TEXT("BountyHunter"), TEXT("Entertainer")})
        for (int B = 1; B <= 4; ++B)
        {
            int Last = 0;
            bool OK = true;
            for (int U = 1; U <= 3; ++U)
            {
                auto *Row = DT->FindRowUnchecked(FName(FString::Printf(TEXT("%s_M%d_U%d"), TreeName, B, U)));
                int V = Row ? Cost->GetPropertyValue_InContainer(Row) : 0;
                OK &= V > Last;
                Last = V;
            }
            Check(OK, TEXT("Upgrade tiers become strictly more expensive in every branch"));
        }
    if (!Tree)
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        return R + TEXT("RESULT failures=1\n");
    }
    SetObject(Tree, TEXT("GICoreRef"), GI);
    SetObject(Tree, TEXT("SaveGameRef"), Obj(GI, TEXT("SaveGameRef")));
    Invoke(Tree, TEXT("LoadSkillTree"), [](UFunction *F, void *A) {
        FindFProperty<FNameProperty>(F, TEXT("TargetTreeID"))->SetPropertyValue_InContainer(A, TEXT("BaseTree"));
    });
    auto *Node = Obj(Tree, TEXT("MainSkill1"));
    auto ChangePoints = [&](int Amount) {
        Invoke(GI, TEXT("ModifyStat"), [&](UFunction *F, void *A) {
            FindFProperty<FNameProperty>(F, TEXT("StatName"))->SetPropertyValue_InContainer(A, TEXT("Points"));
            FindFProperty<FIntProperty>(F, TEXT("Amount"))->SetPropertyValue_InContainer(A, Amount);
        });
    };
    ChangePoints(7 - Earned);
    Invoke(Tree, TEXT("OnSkillNodeClicked"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("ClickedNode"))->SetObjectPropertyValue_InContainer(A, Node);
    });
    Check(Points(GI) == 7, TEXT("Insufficient funds cannot buy an entry upgrade "
                                "or make the balance negative"));
    ChangePoints(Earned - 7);
    Invoke(Tree, TEXT("OnSkillNodeClicked"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("ClickedNode"))->SetObjectPropertyValue_InContainer(A, Node);
    });
    Check(Points(GI) == Earned - 8, TEXT("Clicking the actual tree node spends eight earned points"));
    Invoke(Tree, TEXT("OnSkillNodeClicked"), [&](UFunction *F, void *A) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("ClickedNode"))->SetObjectPropertyValue_InContainer(A, Node);
    });
    Check(Points(GI) == Earned - 8, TEXT("Clicking an already purchased node cannot charge twice"));
    Invoke(GI, TEXT("RefundSkillTree"), [](UFunction *F, void *A) {
        FindFProperty<FNameProperty>(F, TEXT("TreeID"))->SetPropertyValue_InContainer(A, TEXT("BaseTree"));
    });
    Check(Points(GI) == Earned, TEXT("Refund returns the recorded paid price without creating currency"));
    Invoke(Tree, TEXT("ResetTreeOnExit"));
    Check(Points(GI) == Earned, TEXT("Leaving the tree preserves earned balance "
                                     "instead of granting debug points"));
    UGameplayStatics::SetGamePaused(W, false);
    W->EndPlay(EEndPlayReason::Quit);
    GI->Shutdown();
    W->DestroyWorld(false);
    GEngine->DestroyWorldContext(W);
    auto *Next = NewObject<UGameInstance>(GEngine, Class);
    FindFProperty<FStrProperty>(Class, TEXT("Slot Name"))->SetPropertyValue_InContainer(Next, Slot);
    Next->InitializeStandalone(TEXT("NextRunRewardVerification"));
    auto *NextWorld = Next->GetWorld();
    auto *NextRewards = NextWorld->GetSubsystem<URunRewardSubsystem>();
    Check(Points(Next) == Earned && NextRewards->GetRunPoints() == 0,
          TEXT("A new run keeps the saved wallet and starts with fresh payout "
               "guards"));
    FindFProperty<FBoolProperty>(Class, TEXT("HasKey"))->SetPropertyValue_InContainer(Next, true);
    Check(NextRewards->KeyCollected() && NextRewards->RunCompleted() && Points(Next) == Earned + 10,
          TEXT("The next run can earn its own key and completion rewards once"));
    Next->Shutdown();
    NextWorld->DestroyWorld(false);
    GEngine->DestroyWorldContext(NextWorld);
    Check(UGameplayStatics::DeleteGameInSlot(Slot, 0), TEXT("Only the isolated verification save is removed"));
    R += FString::Printf(TEXT("RESULT failures=%d\n"), Failed);
#else
    R = TEXT("Editor only");
#endif
    return R;
}

