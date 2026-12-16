#include "ProgressEnemyCombatAcceptance.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemySpawner.h"
#include "ProgressEnemyReflection.h"
#include "ProgressEnemyAnimationLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "DrawDebugHelpers.h"
#include "HighResScreenshot.h"
using namespace ProgressEnemyReflection;
namespace CombatAcceptance
{
const TCHAR *RoleName(int32 Index)
{
    return Index == 0 ? TEXT("Brawler") : Index == 1 ? TEXT("Bruiser") : TEXT("Guard");
}
UActorComponent *Component(AActor *Actor, const TCHAR *ClassPath)
{
    auto *C = LoadClass<UActorComponent>(nullptr, ClassPath);
    return C ? Actor->GetComponentByClass(C) : nullptr;
}
} // namespace CombatAcceptance
#endif
AProgressEnemyCombatAcceptance::AProgressEnemyCombatAcceptance()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}
void AProgressEnemyCombatAcceptance::BeginPlay()
{
    Super::BeginPlay();
#if WITH_EDITOR
    FTimerHandle H;
    GetWorldTimerManager().SetTimer(H, this, &AProgressEnemyCombatAcceptance::Setup, 1.f, false);
#endif
}
void AProgressEnemyCombatAcceptance::Setup()
{
#if WITH_EDITOR
    using namespace CombatAcceptance;
    auto *PC = UGameplayStatics::GetPlayerController(this, 0);
    Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
    if (!Hero)
    {
        UE_LOG(LogTemp, Error, TEXT("COMBAT_ACCEPTANCE missing real player"));
        return;
    }
    BlueprintFamily = FParse::Param(FCommandLine::Get(), TEXT("EnemyCombatAcceptanceBlueprint"));
    FinisherMode = FParse::Param(FCommandLine::Get(), TEXT("EnemyFinisherAcceptance"));
    HealthAmmoMode = FParse::Param(FCommandLine::Get(), TEXT("HealthAmmoAcceptance"));
    Folder = FPaths::ProjectSavedDir() / (HealthAmmoMode?TEXT("HealthAmmo"):FinisherMode?TEXT("EnemyFinishers"):TEXT("EnemyCombatAcceptance")) /
             (BlueprintFamily ? TEXT("Blueprint") : TEXT("Native"));
    IFileManager::Get().MakeDirectory(*Folder, true);
    Report = FString::Printf(TEXT("Standalone rendered game: %s enemy family\n"),
                             BlueprintFamily ? TEXT("Blueprint-only") : TEXT("Native"));
    CSV = TEXT("Family,Role,Stage,Event,Time,EnemyHP,PlayerHP,Combo,Insanity,AttackCommitted,MontageTime,"
               "CustomDilation,MoveIgnored\n");
    for (TActorIterator<AProgressEnemySpawner> It(GetWorld()); It; ++It)
        It->Destroy();
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
        if (It->ActorHasTag(TEXT("Enemy")))
            It->Destroy();
    auto *SanityClass = LoadClass<AActor>(nullptr, TEXT("/Game/ShaderMats/Sanity.Sanity_C"));
    TArray<AActor *> Managers;
    UGameplayStatics::GetAllActorsOfClass(this, SanityClass, Managers);
    if(!FinisherMode&&!HealthAmmoMode)for (auto *A : Managers)A->Destroy();
    auto *GI = GetGameInstance();
    auto *SlotProperty = FindFProperty<FStrProperty>(GI->GetClass(), TEXT("Slot Name"));
    if (!SlotProperty || !SlotProperty->GetPropertyValue_InContainer(GI).StartsWith(TEXT("Codex_EnemyFixSmoke_")))
    {
        Check(false, TEXT("Acceptance test requires its isolated save; real progress was not modified"));
        Finish();
        return;
    }
    auto *Save = Object(GI, TEXT("SaveGameRef"));
    if (!Save)
    {
        Check(false, TEXT("Real game instance provides the test save"));
        Finish();
        return;
    }
    auto *IDs = FindFProperty<FArrayProperty>(Save->GetClass(), TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper Array(IDs, IDs->ContainerPtrToValuePtr<void>(Save));
    Array.EmptyValues();
    CastFieldChecked<FNameProperty>(IDs->Inner)
        ->SetPropertyValue(Array.GetRawPtr(Array.AddValue()), TEXT("Entertainer_Unlock"));
    FindFProperty<FNameProperty>(Save->GetClass(), TEXT("EquippedSkillTree"))
        ->SetPropertyValue_InContainer(Save, TEXT("Entertainer"));
    Combo = Component(Hero, TEXT("/Script/DungeonGuidance.EntertainerComponent"));
    Melee = Component(Hero, TEXT("/Game/Blueprints/CombatSystem/Combat/AC_CombatSystem.AC_CombatSystem_C"));
    Check(Combo && Melee, TEXT("Production player has real melee and Entertainer components"));
    if (!Combo || !Melee)
    {
        Finish();
        return;
    }
    Call(Combo, TEXT("RefreshUpgrades"));
    auto *Stats = FindFProperty<FStructProperty>(Combo->GetClass(), TEXT("Stats"));
    auto *StatsData = Stats->ContainerPtrToValuePtr<void>(Combo);
    Check(FindFProperty<FBoolProperty>(Stats->Struct, TEXT("Unlocked"))->GetPropertyValue_InContainer(StatsData) &&
              FindFProperty<FBoolProperty>(Stats->Struct, TEXT("Equipped"))->GetPropertyValue_InContainer(StatsData),
          TEXT("Entertainer is genuinely unlocked and equipped in the running game"));
    PC->SetIgnoreLookInput(true);
    PC->ResetIgnoreMoveInput();
    Hero->GetCharacterMovement()->DisableMovement();
    Hero->GetCharacterMovement()->SetComponentTickEnabled(false);
    TArray<USkeletalMeshComponent *> Meshes;
    Hero->GetComponents(Meshes);
    for (auto *M : Meshes)
        M->SetVisibility(FinisherMode, true);
    if(FinisherMode)Hero->GetMesh()->SetOwnerNoSee(false);
    Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(460, -800, 320), FRotator::ZeroRotator);
    Camera->SetActorRotation((FVector(40, 0, 95) - Camera->GetActorLocation()).Rotation());
    Camera->GetCameraComponent()->FieldOfView = 65;
    PC->SetViewTarget(Camera);
    auto Text = [&](FVector Position, float Size) {
        auto *T = NewObject<UTextRenderComponent>(this);
        AddInstanceComponent(T);
        T->RegisterComponent();
        T->SetWorldLocation(Position);
        T->SetWorldRotation((Camera->GetActorLocation() - Position).Rotation());
        T->SetWorldSize(Size);
        T->SetHorizontalAlignment(EHTA_Center);
        return T;
    };
    Heading = Text(FVector(0, 0, 300), 17);
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (int I = 0; I < 3; ++I)
    {
        const FString Name =
            (BlueprintFamily ? FString(TEXT("BP_Enemy_")) : FString(TEXT("BP_ProgressEnemy_"))) + RoleName(I);
        const FString Path =
            TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/") + Name + TEXT(".") + Name + TEXT("_C");
        auto *E = GetWorld()->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr, *Path),
                                                     FVector(0, (I - 1) * 300, 96), FRotator::ZeroRotator, P);
        if (!E)
        {
            Check(false, Path);
            Finish();
            return;
        }
        E->GetCharacterMovement()->DisableMovement();
        E->GetCharacterMovement()->SetComponentTickEnabled(false);
        E->SetActorTickEnabled(false);
        Enemies.Add(E);
        TArray<UWidgetComponent *> Widgets;
        E->GetComponents(Widgets);
        if(!FinisherMode)for (auto *W : Widgets)
            W->SetVisibility(false, true);
        auto *T = Text(FVector(0, (I - 1) * 300, 215), 13);
        T->SetText(FText::FromString(FString(RoleName(I)) + TEXT(" | waiting")));
        Labels.Add(T);
    }
    if(!FinisherMode&&!HealthAmmoMode)UWidgetLayoutLibrary::RemoveAllWidgets(this);
    Ready = true;
    FTimerHandle H;
    GetWorldTimerManager().SetTimer(H, this, &AProgressEnemyCombatAcceptance::StartStage, 1.f, false);
#endif
}
float AProgressEnemyCombatAcceptance::Health(ACharacter *A) const
{
#if WITH_EDITOR
    if (!A)
        return 0;
    if (A == Hero)
        return Number(Object(Hero, TEXT("AC_PlayerHealth")), TEXT("CurrentHealth"));
    if (auto *N = Cast<AProgressEnemyCharacter>(A))
        return N->CurrentHealth;
    return Number(Object(A, TEXT("Health")), TEXT("CurrentHealth"));
#else
    return 0;
#endif
}
float AProgressEnemyCombatAcceptance::Stacks() const
{
#if WITH_EDITOR
    auto *C = LoadClass<AActor>(nullptr, TEXT("/Game/ShaderMats/Sanity.Sanity_C"));
    return Number(UGameplayStatics::GetActorOfClass(this, C), TEXT("CurrentSanity"));
#else
    return 0;
#endif
}
void AProgressEnemyCombatAcceptance::Check(bool B, const FString &Name)
{
#if WITH_EDITOR
    Report += (B ? TEXT("PASS ") : TEXT("FAIL ")) + Name + TEXT("\n");
    if (!B)
        ++Failures;
    UE_LOG(LogTemp, Display, TEXT("COMBAT_ACCEPTANCE %s %s"), B ? TEXT("PASS") : TEXT("FAIL"), *Name);
#endif
}
void AProgressEnemyCombatAcceptance::LogEvent(const FString &Event)
{
#if WITH_EDITOR
    if (Stage < 0 || Stage >= 9)
        return;
    auto *E = Enemies[Stage / 3].Get();
    auto *A = E->GetMesh()->GetAnimInstance();
    auto *M = A ? A->GetCurrentActiveMontage() : nullptr;
    auto *PC = Cast<APlayerController>(Hero->GetController());
    CSV += FString::Printf(TEXT("%s,%s,%d,%s,%.5f,%.2f,%.2f,%.2f,%.0f,%d,%.5f,%.3f,%d\n"),
                           BlueprintFamily ? TEXT("Blueprint") : TEXT("Native"), CombatAcceptance::RoleName(Stage / 3),
                           Stage % 3, *Event, StageTime, Health(E), Health(Hero), Number(Combo, TEXT("Combo")),
                           Stacks(), UProgressEnemyAnimationLibrary::IsEnemyAttackCommitted(E),
                           M ? A->Montage_GetPosition(M) : 0, E->CustomTimeDilation, PC && PC->IsMoveInputIgnored());
#endif
}
void AProgressEnemyCombatAcceptance::Punch(ACharacter *E, float Amount)
{
#if WITH_EDITOR
    if (auto *HitArrayProp = FindFProperty<FArrayProperty>(Melee->GetClass(), TEXT("HitActors")))
        FScriptArrayHelper(HitArrayProp, HitArrayProp->ContainerPtrToValuePtr<void>(Melee)).EmptyValues();
    FHitResult Hit(E, E->GetCapsuleComponent(), E->GetActorLocation(), FVector(-1, 0, 0));
    Call(Melee, TEXT("ApplyDamageToActors"), [&](UFunction *F, uint8 *P) {
        ParamNumber(F, P, TEXT("Amount"), Amount);
        FindFProperty<FBoolProperty>(F, TEXT("Hit"))->SetPropertyValue_InContainer(P, true);
        auto *HitArrayProp = FindFProperty<FArrayProperty>(F, TEXT("Hits"));
        FScriptArrayHelper A(HitArrayProp, HitArrayProp->ContainerPtrToValuePtr<void>(P));
        CastFieldChecked<FStructProperty>(HitArrayProp->Inner)->CopyCompleteValue(A.GetRawPtr(A.AddValue()), &Hit);
    });
#endif
}
bool AProgressEnemyCombatAcceptance::Attack(ACharacter *E, int32 Type)
{
#if WITH_EDITOR
    SetNumber(E, TEXT("DecisionInterval"), 100);
    SetNumber(E, TEXT("DecisionTime"), 1000);
    Call(E, TEXT("NotifyPlayerDamage"), [&](UFunction *F, uint8 *P) {
        FindFProperty<FObjectPropertyBase>(F, TEXT("Source"))->SetObjectPropertyValue_InContainer(P, Hero);
    });
    E->SetActorTickEnabled(true);
    if (auto *N = Cast<AProgressEnemyCharacter>(E))
    {
        N->State = EProgressEnemyState::Chase;
        N->Target = Hero;
        return N->TryAttack(EProgressEnemyAttack(Type));
    }
    Call(E, TEXT("SetState"), [&](UFunction *F, uint8 *P) { ParamNumber(F, P, TEXT("NewState"), 1); });
    SetObject(E, TEXT("Target"), Hero);
    Call(E, TEXT("TryAttack"), [&](UFunction *F, uint8 *P) { ParamNumber(F, P, TEXT("Index"), Type); });
    return Bool(E, TEXT("AttackAccepted"));
#else
    return false;
#endif
}
void AProgressEnemyCombatAcceptance::StartStage()
{
#if WITH_EDITOR
    if(HealthAmmoMode){StartHealthAmmoStage();return;}
    if(FinisherMode){StartFinisherStage();return;}
    if (Done)
        return;
    ++Stage;
    StageTime = 0;
    Hits = 0;
    CounterHits = 0;
    NextHit = .12f;
    Committed = true;
    KillDone = false;
    DuplicateDone = false;
    TaserStarted = false;
    StunSeen = false;
    StunReleased = false;
    StunStart = -1;
    if (Stage >= 9)
    {
        Finish();
        return;
    }
    const int LaneIndex = Stage / 3, Action = Stage % 3;
    auto *E = Enemies[LaneIndex].Get();
    E->SetActorTickEnabled(false);
    Hero->SetActorLocation(FVector(115, (LaneIndex - 1) * 300, 96));
    Hero->CustomTimeDilation = 1;
    auto *PC = Cast<APlayerController>(Hero->GetController());
    PC->ResetIgnoreMoveInput();
    if (Action == 0)
    {
        SetNumber(Object(Hero, TEXT("AC_PlayerHealth")), TEXT("MaxHealth"), 1000);
        SetNumber(Object(Hero, TEXT("AC_PlayerHealth")), TEXT("CurrentHealth"), 1000);
        Call(Combo, TEXT("ResetRun"));
        EnemyBefore = Health(E);
        PlayerBefore = PreviousPlayerHP = Health(Hero);
        Check(Attack(E, LaneIndex == 1 ? 1 : 0),
              FString(CombatAcceptance::RoleName(LaneIndex)) + TEXT(" starts its real attack"));
        AttackMontage = E->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage();
    }
    else if (Action == 1 && LaneIndex == 2)
    {
        Call(Combo, TEXT("ResetRun"));
        Punch(E, 1);
        ComboBefore = Number(Combo, TEXT("Combo"));
        PlayerBefore = Health(Hero);
        Hero->SetActorLocation(FVector(500, (LaneIndex - 1) * 300, 96));
        Check(ComboBefore > 0, TEXT("Guard taser test starts with combo earned by a real player hit"));
    }
    else if (Action == 2)
    {
        Call(Combo, TEXT("ResetRun"));
        ComboBefore = Number(Combo, TEXT("Combo"));
        StacksBefore = Stacks();
    }
    LogEvent(TEXT("STAGE_BEGIN"));
#endif
}
void AProgressEnemyCombatAcceptance::Tick(float Delta)
{
    Super::Tick(Delta);
#if WITH_EDITOR
    if (!Ready || Done || Stage < 0)
        return;
    StageTime += Delta;
    if(HealthAmmoMode){TickHealthAmmoStage();return;}
    if(FinisherMode){TickFinisherStage();return;}
    TickStage(Delta);
#endif
}
void AProgressEnemyCombatAcceptance::TickStage(float Delta)
{
#if WITH_EDITOR
    const int LaneIndex = Stage / 3, Action = Stage % 3;
    auto *E = Enemies[LaneIndex].Get();
    SetNumber(E, TEXT("DecisionTime"), 1000);
    auto *PC = Cast<APlayerController>(Hero->GetController());
    if (Action == 0)
    {
        if (Hits < 6 && StageTime >= NextHit)
        {
            Punch(E, 1);
            ++Hits;
            NextHit += .13f;
            auto *A = E->GetMesh()->GetAnimInstance();
            Committed &= UProgressEnemyAnimationLibrary::IsEnemyAttackCommitted(E) &&
                         FMath::IsNearlyEqual(E->CustomTimeDilation, 1.f) && AttackMontage.IsValid() &&
                         A->Montage_IsPlaying(AttackMontage.Get());
            LogEvent(TEXT("REAL_MELEE_HIT"));
        }
        if (Health(Hero) < PreviousPlayerHP - .01f)
        {
            ++CounterHits;
            LogEvent(TEXT("COUNTER_PUNCH"));
        }
        PreviousPlayerHP = Health(Hero);
        if (StageTime >= 3)
        {
            EndStage();
            return;
        }
    }
    else if (Action == 1)
    {
        if (LaneIndex != 2)
        {
            if (StageTime >= .25f)
            {
                EndStage();
                return;
            }
        }
        else
        {
            if (!TaserStarted && StageTime >= .6f)
            {
                TaserStarted = true;
                Check(Attack(E, 2), TEXT("Guard fires its equipped taser"));
                LogEvent(TEXT("TASER_START"));
            }
            if (TaserStarted && PC->IsMoveInputIgnored() && !StunSeen)
            {
                StunSeen = true;
                StunStart = StageTime;
                LogEvent(TEXT("STUN_BEGIN"));
            }
            if (StunSeen && !StunReleased && !PC->IsMoveInputIgnored())
            {
                StunReleased = true;
                LogEvent(TEXT("STUN_END"));
                Check(StageTime - StunStart >= .4f && StageTime - StunStart <= .6f + Delta,
                      TEXT("Guard movement stun lasts approximately 0.5 game seconds"));
            }
            if (StageTime >= 2.2f)
            {
                EndStage();
                return;
            }
        }
    }
    else
    {
        if (!KillDone && StageTime >= .15f)
        {
            KillDone = true;
            Punch(E, 10000);
            LogEvent(TEXT("REAL_MELEE_KILL"));
            Check(Health(E) <= 0,
                  FString(CombatAcceptance::RoleName(LaneIndex)) + TEXT(" dies from the real player melee path"));
            Check(FMath::IsNearlyEqual(Stacks(), StacksBefore + 1) && Stacks() == LaneIndex + 1,
                  FString(CombatAcceptance::RoleName(LaneIndex)) +
                      TEXT(" kill adds exactly one accumulating insanity stack"));
            auto *ActionProp = FindFProperty<FStrProperty>(Combo->GetClass(), TEXT("LastAction"));
            const FString Last = ActionProp ? ActionProp->GetPropertyValue_InContainer(Combo) : FString();
            Check(Number(Combo, TEXT("Combo")) > ComboBefore && Last.Contains(TEXT("Kill")),
                  FString(CombatAcceptance::RoleName(LaneIndex)) + TEXT(" kill adds Entertainer kill combo"));
            ComboBefore = Number(Combo, TEXT("Combo"));
            StacksBefore = Stacks();
        }
        if (KillDone && !DuplicateDone && StageTime >= .5f)
        {
            DuplicateDone = true;
            auto *Events = LoadClass<UObject>(nullptr, TEXT("/Script/DungeonGuidance.EntertainerCombatEvents"));
            Call(Events->GetDefaultObject(), TEXT("EnemyKilled"), [&](UFunction *F, uint8 *P) {
                FindFProperty<FObjectPropertyBase>(F, TEXT("Enemy"))->SetObjectPropertyValue_InContainer(P, E);
            });
            LogEvent(TEXT("DUPLICATE_DEATH"));
            Check(Number(Combo, TEXT("Combo")) == ComboBefore && Stacks() == StacksBefore,
                  FString(CombatAcceptance::RoleName(LaneIndex)) +
                      TEXT(" duplicate death does not add combo or insanity twice"));
        }
        if (StageTime >= 1.5f)
        {
            EndStage();
            return;
        }
    }
    const FString Step = Action == 0   ? TEXT("6 real hits during attack")
                         : Action == 1 ? (LaneIndex == 2 ? TEXT("Taser vs active combo") : TEXT("No taser equipped"))
                                       : TEXT("Kill rewards");
    Heading->SetText(FText::FromString(FString::Printf(
        TEXT("%s | %s | %s\nPlayer HP %.0f | Combo %.1f | Insanity %.0f"),
        BlueprintFamily ? TEXT("Blueprint-only") : TEXT("Native"), CombatAcceptance::RoleName(LaneIndex), *Step,
        Health(Hero), Number(Combo, TEXT("Combo")), Stacks())));
    DrawDebugCapsule(GetWorld(), Hero->GetActorLocation(), 96, 55, FQuat::Identity, FColor::Cyan, false, 0, 0, 1);
#endif
}
void AProgressEnemyCombatAcceptance::EndStage()
{
#if WITH_EDITOR
    const int LaneIndex = Stage / 3, Action = Stage % 3;
    auto *E = Enemies[LaneIndex].Get();
    if (Action == 0)
    {
        Check(Hits == 6 && FMath::IsNearlyEqual(Health(E), EnemyBefore - 6, .01f),
              FString(CombatAcceptance::RoleName(LaneIndex)) +
                  TEXT(" receives all six player hits without invulnerability"));
        Check(Committed, FString(CombatAcceptance::RoleName(LaneIndex)) +
                             TEXT(" all six hits preserve attack state montage and normal time dilation"));
        Check(CounterHits == 1 && Health(Hero) < PlayerBefore,
              FString(CombatAcceptance::RoleName(LaneIndex)) +
                  TEXT(" still lands exactly one counter-punch despite repeated hits"));
        Labels[LaneIndex]->SetText(FText::FromString(FString(CombatAcceptance::RoleName(LaneIndex)) +
                                                     TEXT("\nAttack under repeated hits: ") +
                                                     (Committed && CounterHits == 1 ? TEXT("PASS") : TEXT("FAIL"))));
    }
    else if (Action == 1)
    {
        if (LaneIndex == 2)
        {
            Check(StunSeen && StunReleased, TEXT("Guard taser stuns then restores movement input"));
            Check(Health(Hero) == PlayerBefore, TEXT("Guard taser causes zero player health loss"));
            Check(FMath::IsNearlyEqual(Number(Combo, TEXT("Combo")), ComboBefore, .001),
                  TEXT("Guard taser leaves the real active Entertainer combo unchanged"));
            Labels[LaneIndex]->SetText(FText::FromString(TEXT("Guard\nAttack + taser checks recorded")));
        }
        else
        {
            const bool HasTaser =
                BlueprintFamily ? Bool(E, TEXT("EnableTaser")) : CastChecked<AProgressEnemyCharacter>(E)->bEnableTaser;
            Check(!HasTaser, FString(CombatAcceptance::RoleName(LaneIndex)) +
                                 TEXT(" has no taser to test (N/A; role not modified)"));
        }
    }
    else
    {
        Labels[LaneIndex]->SetText(FText::FromString(
            FString::Printf(TEXT("%s\nAttack checked | Kill +1 insanity\nKill combo %.0f | Total stacks %.0f"),
                            CombatAcceptance::RoleName(LaneIndex), ComboBefore, StacksBefore)));
        Labels[LaneIndex]->SetTextRenderColor(FColor::Green);
    }
    LogEvent(TEXT("STAGE_END"));
    E->SetActorTickEnabled(false);
    StartStage();
#endif
}
void AProgressEnemyCombatAcceptance::Finish()
{
#if WITH_EDITOR
    Done = true;
    Report += FString::Printf(TEXT("RESULT failures=%d\n"), Failures);
    IFileManager::Get().MakeDirectory(*Folder, true);
    FFileHelper::SaveStringToFile(Report, *(Folder / TEXT("Report.txt")));
    FFileHelper::SaveStringToFile(CSV, *(Folder / TEXT("Events.csv")));
    if (Heading)
        Heading->SetText(FText::FromString(
            FString::Printf(TEXT("%s: %s | failures %d\nReal in-game health / combo / insanity checks recorded"),
                            BlueprintFamily ? TEXT("Blueprint-only") : TEXT("Native"),
                            Failures ? TEXT("FAILED") : TEXT("PASSED"), Failures)));
    UE_LOG(LogTemp, Display, TEXT("ENEMY_COMBAT_ACCEPTANCE_COMPLETE %s failures=%d"),
           BlueprintFamily ? TEXT("Blueprint") : TEXT("Native"), Failures);
    FScreenshotRequest::RequestScreenshot(Folder / TEXT("Result.png"), false, false);
    if (FParse::Param(FCommandLine::Get(), TEXT("EnemyCombatAcceptanceAutoExit")))
    {
        FTimerHandle H;
        GetWorldTimerManager().SetTimer(H, [] { FPlatformMisc::RequestExit(false); }, 2.f, false);
    }
#endif
}
