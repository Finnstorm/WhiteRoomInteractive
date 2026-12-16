#include "EnemySkillScaling.h"
#include "RunFlow.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "UObject/UnrealType.h"
#include "UObject/StructOnScope.h"

UEnemySkillScalingSettings::UEnemySkillScalingSettings()
{
    auto Add = [&](const TCHAR *Key, int D, int B, int H, int M) {
        FEnemySkillLevels V;
        V.Damage = D;
        V.Block = B;
        V.Health = H;
        V.MovementSpeed = M;
        NodeContributions.Add(FName(Key), V);
    };
    // Base-tree branches: block, medkits/health, and locomotion. Branch 4 is currently an effectless placeholder.
    for (int Branch = 1; Branch <= 3; ++Branch)
    {
        FEnemySkillLevels V;
        V.Block = Branch == 1;
        V.Health = Branch == 2;
        V.MovementSpeed = Branch == 3;
        NodeContributions.Add(FName(*FString::Printf(TEXT("BaseTree_Main%d"), Branch)), V);
        for (int Rank = 1; Rank <= 3; ++Rank)
            NodeContributions.Add(FName(*FString::Printf(TEXT("BaseTree_M%d_U%d"), Branch, Rank)), V);
    }
    // Offensive capacity, damage, firing speed, targeting range and resource efficiency -> damage.
    for (const TCHAR *Key : {TEXT("BountyHunter_Unlock"), TEXT("BountyHunter_Main1"), TEXT("BountyHunter_Main3"),
                             TEXT("BountyHunter_M1_U1"),  TEXT("BountyHunter_M1_U2"), TEXT("BountyHunter_M1_U3"),
                             TEXT("BountyHunter_M2_U3"),  TEXT("BountyHunter_M3_U1"), TEXT("BountyHunter_M3_U2"),
                             TEXT("BountyHunter_M3_U3"),  TEXT("BountyHunter_M4_U2"), TEXT("Entertainer_Unlock"),
                             TEXT("Entertainer_Main1"),   TEXT("Entertainer_Main3"),  TEXT("Entertainer_Main4"),
                             TEXT("Entertainer_M1_U1"),   TEXT("Entertainer_M1_U2"),  TEXT("Entertainer_M1_U3"),
                             TEXT("Entertainer_M3_U1"),   TEXT("Entertainer_M3_U2"),  TEXT("Entertainer_M3_U3"),
                             TEXT("Entertainer_M4_U1"),   TEXT("Entertainer_M4_U2"),  TEXT("Entertainer_M4_U3")})
        Add(Key, 1, 0, 0, 0);
    // Slows, their radius/duration, and knockback -> movement. Hybrid nodes affect both matching axes.
    for (const TCHAR *Key :
         {TEXT("BountyHunter_Main2"), TEXT("BountyHunter_M2_U1"), TEXT("BountyHunter_M4_U1"), TEXT("Entertainer_Main2"),
          TEXT("Entertainer_M2_U1"), TEXT("Entertainer_M2_U2"), TEXT("Entertainer_M2_U3")})
        Add(Key, 0, 0, 0, 1);
    for (const TCHAR *Key : {TEXT("BountyHunter_Main4"), TEXT("BountyHunter_M2_U2"), TEXT("BountyHunter_M4_U3")})
        Add(Key, 1, 0, 0, 1);
}
bool UEnemySkillScalingSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}
void UEnemySkillScalingSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(
        FOnActorSpawned::FDelegate::CreateUObject(this, &UEnemySkillScalingSubsystem::ActorSpawned));
}
void UEnemySkillScalingSubsystem::Deinitialize()
{
    if (GetWorld())
        GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
    OriginalTuning.Empty();
    Targets.Empty();
    Pending.Empty();
    Super::Deinitialize();
}
TStatId UEnemySkillScalingSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UEnemySkillScalingSubsystem, STATGROUP_Tickables);
}
bool UEnemySkillScalingSubsystem::IsSpawner(AActor *A) const
{
    UFunction *F = A ? A->FindFunction(TEXT("SetDifficultyLevels")) : nullptr;
    return F && (F->FindPropertyByName(TEXT("UpdateExisting")) || F->FindPropertyByName(TEXT("bUpdateExisting")));
}
bool UEnemySkillScalingSubsystem::IsTarget(AActor *A) const
{
    if (!IsValid(A) || A->IsActorBeingDestroyed())
        return false;
    if (auto *Pawn = Cast<APawn>(A))
        if (Pawn->IsPlayerControlled())
            return false;
    UFunction *F = A->FindFunction(TEXT("SetDifficultyLevels"));
    return F && (IsSpawner(A) || A->ActorHasTag(TEXT("Enemy"))) && F->FindPropertyByName(TEXT("Damage")) &&
           F->FindPropertyByName(TEXT("Block")) && F->FindPropertyByName(TEXT("MovementSpeed"));
}
void UEnemySkillScalingSubsystem::ActorSpawned(AActor *A)
{
    if (!IsTarget(A))
        return;
    Targets.Add(A);
    Pending.Add(A);
    // Spawners need their levels before spawning children, including deferred native spawns.
    if (bHaveSave && (IsSpawner(A) || A->HasActorBegunPlay()))
        Apply(A);
}
void UEnemySkillScalingSubsystem::OnWorldBeginPlay(UWorld &World)
{
    Super::OnWorldBeginPlay(World);
    for (TActorIterator<AActor> It(&World); It; ++It)
        ActorSpawned(*It);
    RefreshFromSkillTree();
}
FEnemySkillLevels UEnemySkillScalingSubsystem::Calculate(const TArray<FName> &PurchasedNodes)
{
    const auto *Settings = GetDefault<UEnemySkillScalingSettings>();
    FEnemySkillLevels Result;
    TSet<FName> Unique;
    auto Sum = [&](int32 A, int32 B) {
        return int32(
            FMath::Clamp<int64>(int64(A) + FMath::Max(0, B), 0, FMath::Clamp(Settings->MaximumLevel, 0, 10000)));
    };
    for (FName Key : PurchasedNodes)
    {
        if (Unique.Contains(Key))
            continue;
        Unique.Add(Key);
        if (const auto *V = Settings->NodeContributions.Find(Key))
        {
            Result.Damage = Sum(Result.Damage, V->Damage);
            Result.Block = Sum(Result.Block, V->Block);
            Result.Health = Sum(Result.Health, V->Health);
            Result.MovementSpeed = Sum(Result.MovementSpeed, V->MovementSpeed);
        }
    }
    return Result;
}
void UEnemySkillScalingSubsystem::Apply(AActor *A)
{
    if (!bHaveSave || !GetDefault<UEnemySkillScalingSettings>()->bEnabled || !IsTarget(A) ||
        GetWorld()->GetNetMode() == NM_Client)
        return;
    if (!IsSpawner(A) && !A->HasActorBegunPlay())
        return;
    ApplyRunPolicy(A);
    UFunction *F = A->FindFunction(TEXT("SetDifficultyLevels"));
    FStructOnScope Params(F);
    auto Set = [&](const TCHAR *Name, int Value) {
        if (auto *P = FindFProperty<FNumericProperty>(F, Name))
        {
            void *V = P->ContainerPtrToValuePtr<void>(Params.GetStructMemory());
            if (P->IsInteger())
                P->SetIntPropertyValue(V, int64(Value));
            else
                P->SetFloatingPointPropertyValue(V, Value);
        }
    };
    Set(TEXT("Damage"), CurrentLevels.Damage);
    Set(TEXT("Block"), CurrentLevels.Block);
    Set(TEXT("Health"), CurrentLevels.Health);
    Set(TEXT("HealthLevelInput"), CurrentLevels.Health);
    Set(TEXT("MovementSpeed"), CurrentLevels.MovementSpeed);
    for (const TCHAR *Name : {TEXT("bUpdateExisting"), TEXT("UpdateExisting")})
        if (auto *P = FindFProperty<FBoolProperty>(F, Name))
            P->SetPropertyValue_InContainer(Params.GetStructMemory(), true);
    A->ProcessEvent(F, Params.GetStructMemory());
}
bool UEnemySkillScalingSubsystem::RefreshFromSkillTree()
{
    if (!GetDefault<UEnemySkillScalingSettings>()->bEnabled || GetWorld()->GetNetMode() == NM_Client)
        return false;
    auto *GI = GetWorld()->GetGameInstance();
    UObject *Save = nullptr;
    if (GI)
        if (auto *P = FindFProperty<FObjectPropertyBase>(GI->GetClass(), TEXT("SaveGameRef")))
            Save = P->GetObjectPropertyValue_InContainer(GI);
    if (!Save)
    {
        bHaveSave = false;
        return false;
    }
    auto *Prop = FindFProperty<FArrayProperty>(Save->GetClass(), TEXT("UnlockedSkillNodeIDs"));
    auto *Name = Prop ? CastField<FNameProperty>(Prop->Inner) : nullptr;
    if (!Name)
    {
        bHaveSave = false;
        return false;
    }
    FScriptArrayHelper Array(Prop, Prop->ContainerPtrToValuePtr<void>(Save));
    TArray<FName> IDs;
    for (int32 I = 0; I < Array.Num(); ++I)
        IDs.Add(Name->GetPropertyValue(Array.GetRawPtr(I)));
    const auto *Options = GI->GetSubsystem<URunOptionsSubsystem>();
    const int32 NextMode = Options ? int32(Options->SelectedDifficulty) : 1;
    TSet<FName> UniqueIDs(IDs);
    const int32 NextCount = UniqueIDs.Num();
    FEnemySkillLevels Next = Calculate(IDs);
    const bool Changed = !bHaveSave || !(Next == CurrentLevels) || NextMode != RunMode || NextCount != PurchasedCount;
    bHaveSave = true;
    CurrentLevels = Next;
    RunMode = NextMode;
    PurchasedCount = NextCount;
    if (Changed)
    {
        // Take a snapshot: applying a spawner can update or spawn other registered actors.
        const auto Snapshot = Targets.Array();
        for (auto Weak : Snapshot)
            if (auto *A = Weak.Get())
                Apply(A);
    }
    return true;
}
void UEnemySkillScalingSubsystem::Tick(float Delta)
{
    if (GetWorld()->GetNetMode() == NM_Client)
        return;
    if (!GetDefault<UEnemySkillScalingSettings>()->bEnabled)
    {
        bHaveSave = false;
        RefreshRemaining = 0;
        return;
    }
    RefreshRemaining -= Delta;
    if (RefreshRemaining <= 0)
    {
        RefreshRemaining = .25f;
        RefreshFromSkillTree();
    }
    if (!bHaveSave)
        return;
    const auto Queue = Pending.Array();
    for (auto Weak : Queue)
    {
        auto *A = Weak.Get();
        if (!IsValid(A))
        {
            Pending.Remove(Weak);
            Targets.Remove(Weak);
            continue;
        }
        if (IsSpawner(A) || A->HasActorBegunPlay())
        {
            Apply(A);
            Pending.Remove(Weak);
        }
    }
    for (auto It = Targets.CreateIterator(); It; ++It)
        if (!It->IsValid())
            It.RemoveCurrent();
    for (auto It = OriginalTuning.CreateIterator(); It; ++It)
        if (!It.Key().IsValid())
            It.RemoveCurrent();
}
void UEnemySkillScalingLibrary::RefreshEnemySkillDifficulty(UObject *Context)
{
    UWorld *W = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
    if (W)
        if (auto *S = W->GetSubsystem<UEnemySkillScalingSubsystem>())
            S->RefreshFromSkillTree();
}

void UEnemySkillScalingSubsystem::ApplyRunPolicy(AActor *Actor)
{
    auto Set = [&](FName Name, double Value) {
        if (auto *P = FindFProperty<FNumericProperty>(Actor->GetClass(), Name))
        {
            void *V = P->ContainerPtrToValuePtr<void>(Actor);
            if (P->IsInteger())
                P->SetIntPropertyValue(V, int64(Value));
            else
                P->SetFloatingPointPropertyValue(V, Value);
        }
    };
    if (IsSpawner(Actor))
    {
        const int32 Cap = RunMode == 0   ? 12
                          : RunMode == 2 ? 24
                          : RunMode == 3 ? FMath::Clamp(12 + PurchasedCount / 2, 12, 24)
                                         : 20;
        Set(TEXT("MaximumAlive"), Cap);
        Set(TEXT("MinimumPerRoom"), RunMode == 2 ? 2 : 1);
        Set(TEXT("MaximumPerRoom"), RunMode == 0 ? 1 : RunMode == 2 ? 3 : RunMode == 3 && PurchasedCount >= 16 ? 3 : 2);
        if (auto *Options = GetWorld()->GetGameInstance()->GetSubsystem<URunOptionsSubsystem>())
            if (Options->RequestedSeed >= 0)
                Set(TEXT("Seed"), Options->RequestedSeed);
        return;
    }
    auto &Base = OriginalTuning.FindOrAdd(Actor);
    auto Scale = [&](const TCHAR *Name, double Multiplier) {
        const FName Key(Name);
        if (auto *P = FindFProperty<FNumericProperty>(Actor->GetClass(), Key))
        {
            if (!Base.Contains(Key))
            {
                void *V = P->ContainerPtrToValuePtr<void>(Actor);
                Base.Add(Key, P->IsInteger() ? P->GetSignedIntPropertyValue(V) : P->GetFloatingPointPropertyValue(V));
            }
            Set(Key, Base[Key] * Multiplier);
        }
    };
    const double Damage = RunMode == 0 ? .8 : RunMode == 2 ? 1.25 : 1.;
    const double Health = RunMode == 0 ? .85 : RunMode == 2 ? 1.25 : 1.;
    const double Speed = RunMode == 0 ? .9 : RunMode == 2 ? 1.05 : 1.;
    for (const TCHAR *Name : {TEXT("LightDamage"), TEXT("HeavyDamage"), TEXT("TaserDamage")})
        Scale(Name, Damage);
    for (const TCHAR *Name : {TEXT("BaseHealth"), TEXT("HealthPerLevel")})
        Scale(Name, Health);
    for (const TCHAR *Name : {TEXT("PatrolSpeed"), TEXT("ChaseSpeed")})
        Scale(Name, Speed);
    Scale(TEXT("IntelligenceLevelForMaximum"), RunMode == 3 ? .6 : 1.);
}

int32 UEnemySkillScalingLibrary::CountLivingEnemies(UObject *WorldContextObject)
{
    UWorld *W =
        GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    if (!W)
        return 0;
    int32 Count = 0;
    for (TActorIterator<AActor> It(W); It; ++It)
    {
        if (It->IsActorBeingDestroyed() || !It->ActorHasTag(TEXT("Enemy")) ||
            !It->FindFunction(TEXT("SetDifficultyLevels")))
            continue;
        for (auto *Component : TInlineComponentArray<UActorComponent *>(*It))
        {
            if (!Component->GetClass()->GetName().Contains(TEXT("EnemyHealth")))
                continue;
            if (auto *HP = FindFProperty<FNumericProperty>(Component->GetClass(), TEXT("CurrentHealth")))
                if (HP->GetFloatingPointPropertyValue(HP->ContainerPtrToValuePtr<void>(Component)) > 0)
                    ++Count;
            break;
        }
    }
    return Count;
}
