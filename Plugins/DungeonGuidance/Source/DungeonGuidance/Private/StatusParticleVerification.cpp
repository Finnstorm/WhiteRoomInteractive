#include "CombatEffects.h"
#if WITH_EDITOR
#include "BountyHunter.h"
#include "RunRewards.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "FXSystem.h"
#include "TimerManager.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"
#include "NiagaraEmitterInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
namespace StatusTests
{
UObject *Object(UObject *O, FName N)
{
    auto *P = O ? FindFProperty<FObjectPropertyBase>(O->GetClass(), N) : nullptr;
    return P ? P->GetObjectPropertyValue_InContainer(O) : nullptr;
}
double Number(UObject *O, FName N)
{
    auto *P = O ? FindFProperty<FNumericProperty>(O->GetClass(), N) : nullptr;
    if (!P)
        return 0;
    auto *V = P->ContainerPtrToValuePtr<void>(O);
    return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(V) : P->GetSignedIntPropertyValue(V);
}
void SetNumber(UObject *O, FName N, double Value)
{
    auto *P = FindFProperty<FNumericProperty>(O->GetClass(), N);
    auto *V = P->ContainerPtrToValuePtr<void>(O);
    if (P->IsFloatingPoint())
        P->SetFloatingPointPropertyValue(V, Value);
    else
        P->SetIntPropertyValue(V, int64(Value));
}
void Call(UObject *O, FName Name, TFunction<void(UFunction *, void *)> Fill = {})
{
    auto *F = O ? O->FindFunction(Name) : nullptr;
    check(F);
    FStructOnScope P(F);
    if (Fill)
        Fill(F, P.GetStructMemory());
    O->ProcessEvent(F, P.GetStructMemory());
}
void SetIDs(UObject *Save, TArray<FName> Values)
{
    auto *P = FindFProperty<FArrayProperty>(Save->GetClass(), TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper A(P, P->ContainerPtrToValuePtr<void>(Save));
    A.EmptyValues();
    for (FName ID : Values)
        CastFieldChecked<FNameProperty>(P->Inner)->SetPropertyValue(A.GetRawPtr(A.AddValue()), ID);
}
} // namespace StatusTests
#endif
FString UCombatEffectLibrary::RunStatusEffectChecks()
{
    FString R;
#if WITH_EDITOR
    using StatusTests::Object;
    using StatusTests::Number;
    using StatusTests::SetNumber;
    using StatusTests::Call;
    using StatusTests::SetIDs;
    int Failed = 0;
    auto Check = [&](bool B, const TCHAR *N) {
        R += (B ? TEXT("PASS ") : TEXT("FAIL ")) + FString(N) + TEXT("\n");
        UE_LOG(LogTemp, Display, TEXT("StatusParticleCheck %s %s"), B ? TEXT("PASS") : TEXT("FAIL"), N);
        if (!B)
            ++Failed;
    };
    auto *GIClass = LoadClass<UGameInstance>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    auto *GI = NewObject<UGameInstance>(GEngine, GIClass);
    const FString Slot = TEXT("Codex_StatusParticles_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(GIClass, TEXT("Slot Name"))->SetPropertyValue_InContainer(GI, Slot);
    GI->InitializeStandalone(TEXT("StatusParticleVerification"));
    auto *W = GI->GetWorld();
    if (FApp::CanEverRender() && !W->FXSystem)
        W->FXSystem = FFXSystemInterface::Create(W->GetFeatureLevel(), W->Scene);
    W->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    W->SetGameMode(FURL());
    W->InitializeActorsForPlay(FURL());
    W->BeginPlay();
    W->SetBegunPlay(true);
    auto *FX = W->GetSubsystem<UCombatEffectsSubsystem>();
    FActorSpawnParameters P;
    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto *Local = NewObject<ULocalPlayer>(GEngine);
    GI->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0));
    auto *PC = W->SpawnActor<APlayerController>();
    PC->SetPlayer(Local);
    PC->SetPlayerState(W->SpawnActor<APlayerState>());
    auto *PlayerClass = LoadClass<ACharacter>(
        nullptr, TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    auto *Player = W->SpawnActor<ACharacter>(PlayerClass, FVector(20000, 0, 100), FRotator::ZeroRotator, P);
    PC->Possess(Player);
    auto *Health = Object(Player, TEXT("AC_PlayerHealth"));
    auto *Save = Object(GI, TEXT("SaveGameRef"));
    for (const TCHAR *Name : {TEXT("StunArc"), TEXT("HealingPulse"), TEXT("KeyBurst")})
    {
        auto *S = LoadObject<UNiagaraSystem>(nullptr, *(FString(TEXT("/Game/ShaderMats/Gameplay/NS_")) + Name));
        if (S)
        {
            S->RequestCompile(true);
            S->WaitForCompilationComplete(true, false);
        }
        Check(S && S->IsValid() && (!FApp::CanEverRender() || S->IsReadyToRun()),
              TEXT("New Niagara system compiles and reloads successfully"));
        auto *M = LoadObject<UMaterialInterface>(nullptr, *(FString(TEXT("/Game/ShaderMats/Gameplay/M_")) + Name));
        Check(M != nullptr, TEXT("New effect has its own authored material"));
        if (FApp::CanEverRender() && S)
        {
            auto *C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(W, S, FVector(0, 0, 100), FRotator::ZeroRotator,
                                                                     FVector::OneVector, false, false,
                                                                     ENCPoolMethod::None, false);
            if (C)
            {
                C->SetAllowScalability(false);
                C->SetForceSolo(true);
                C->Activate(true);
                C->AdvanceSimulation(10, 1.f / 60);
            }
            int32 Particles = 0;
            if (C && C->GetSystemInstanceController().IsValid())
                if (auto *Instance = C->GetSystemInstanceController()->GetSoloSystemInstance())
                    for (auto &E : Instance->GetEmitters())
                        Particles += E->GetNumParticles();
            Check(C && C->IsActive() && !C->IsComplete() && Particles > 0,
                  TEXT("New system spawns live particles and simulates with graphics enabled"));
            if (C)
                C->DestroyComponent();
        }
    }
    auto *Target =
        W->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(1000, 0, 100), FRotator::ZeroRotator, P);
    auto *Stun = NewObject<UBountyHunterTargetComponent>(Target);
    Target->AddInstanceComponent(Stun);
    Stun->RegisterComponent();
    int Count = FX->GetPlayedCount(ECombatParticle::StunArc);
    Stun->ApplyStun(2, .2);
    Check(FX->HasStunVisual(Target) && FX->GetPlayedCount(ECombatParticle::StunArc) == Count + 1,
          TEXT("Actual Bounty Hunter stun starts one attached arc"));
    Stun->ApplyStun(3, .2);
    Check(FX->GetPlayedCount(ECombatParticle::StunArc) == Count + 1,
          TEXT("Reapplying stun extends the existing arc without stacking copies"));
    Stun->TickComponent(2, LEVELTICK_All, nullptr);
    Check(FX->HasStunVisual(Target), TEXT("Arc remains while the extended stun is active"));
    Stun->TickComponent(1.1, LEVELTICK_All, nullptr);
    Check(!FX->HasStunVisual(Target), TEXT("Arc stops when actual enemy stun expires"));
    auto *OtherSource = W->SpawnActor<AActor>();
    Stun->ApplyStun(1, .2);
    SyncStunVisual(OtherSource, Target, 3);
    Stun->TickComponent(1.1, LEVELTICK_All, nullptr);
    Check(FX->HasStunVisual(Target), TEXT("One stun source ending does not clear another active source"));
    SyncStunVisual(OtherSource, Target, 0);
    Check(!FX->HasStunVisual(Target), TEXT("Last stun source ending removes the visual"));
    Stun->ApplyStun(2, .2);
    Target->Destroy();
    FX->Tick(0);
    Check(!FX->HasStunVisual(Target), TEXT("Destroying a stunned actor removes its effect"));
    auto *NativeBridgeClass =
        LoadClass<UActorComponent>(nullptr, TEXT("/Script/ProgressEnemy.ProgressEnemyPlayerBridge"));
    auto *NativeBridge = NewObject<UActorComponent>(Player, NativeBridgeClass);
    Player->AddInstanceComponent(NativeBridge);
    NativeBridge->RegisterComponent();
    Call(NativeBridge, TEXT("Stun"), [](UFunction *F, void *Data) {
        FindFProperty<FFloatProperty>(F, TEXT("Seconds"))->SetPropertyValue_InContainer(Data, 1);
    });
    Check(FX->HasStunVisual(Player) && PC->IsMoveInputIgnored(),
          TEXT("Native enemy taser player-stun bridge starts arcs and blocks movement"));
    NativeBridge->TickComponent(1.1, LEVELTICK_All, nullptr);
    Check(!FX->HasStunVisual(Player) && !PC->IsMoveInputIgnored(),
          TEXT("Native player arc stops together with movement lock"));
    auto *BridgeClass = LoadClass<AActor>(
        nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_PlayerBridge.BP_PlayerBridge_C"));
    auto *BPBridge = W->SpawnActor<AActor>(BridgeClass, FVector::ZeroVector, FRotator::ZeroRotator, P);
    Call(BPBridge, TEXT("ApplyStun"), [](UFunction *F, void *Data) {
        auto *N = FindFProperty<FNumericProperty>(F, TEXT("Seconds"));
        N->SetFloatingPointPropertyValue(N->ContainerPtrToValuePtr<void>(Data), 1);
    });
    Check(FX->HasStunVisual(Player) && PC->IsMoveInputIgnored(),
          TEXT("Blueprint enemy taser player-stun bridge starts the same arc"));
    Call(BPBridge, TEXT("ReceiveTick"), [](UFunction *F, void *Data) {
        FindFProperty<FFloatProperty>(F, TEXT("DeltaSeconds"))->SetPropertyValue_InContainer(Data, 1.1);
    });
    Check(!FX->HasStunVisual(Player) && !PC->IsMoveInputIgnored(),
          TEXT("Blueprint player arc stops together with movement lock"));
    auto *MedkitClass =
        LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/Objects/InstantUseItem/BP_MedKit.BP_MedKit_C"));
    auto Pickup = [&](AActor *Item, AActor *Who) {
        Call(Item, TEXT("ReceiveActorBeginOverlap"), [&](UFunction *F, void *Data) {
            FindFProperty<FObjectPropertyBase>(F, TEXT("OtherActor"))->SetObjectPropertyValue_InContainer(Data, Who);
        });
    };
    SetIDs(Save, {});
    SetNumber(Health, TEXT("CurrentHealth"), Number(Health, TEXT("MaxHealth")));
    Count = FX->GetPlayedCount(ECombatParticle::HealingPulse);
    auto *FullKit = W->SpawnActor<AActor>(MedkitClass, FVector(30000, 0, 100), FRotator::ZeroRotator, P);
    Pickup(FullKit, Player);
    Check(FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count,
          TEXT("Full-health pickup does not emit a healing pulse"));
    SetNumber(Health, TEXT("CurrentHealth"), 20);
    auto *Kit = W->SpawnActor<AActor>(MedkitClass, FVector(31000, 0, 100), FRotator::ZeroRotator, P);
    Pickup(Kit, Player);
    Check(Number(Health, TEXT("CurrentHealth")) > 20 && FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count + 1,
          TEXT("Actual medkit pickup restores health and emits one pulse"));
    SetNumber(Health, TEXT("CurrentHealth"), 0);
    Count = FX->GetPlayedCount(ECombatParticle::HealingPulse);
    auto *DeadKit = W->SpawnActor<AActor>(MedkitClass, FVector(32000, 0, 100), FRotator::ZeroRotator, P);
    Pickup(DeadKit, Player);
    Check(FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count,
          TEXT("A dead player gets no false healing pulse"));
    SetIDs(Save, {TEXT("BaseTree_Main2")});
    SetNumber(Save, TEXT("StoredMedkits"), 1);
    SetNumber(Health, TEXT("CurrentHealth"), 30);
    Call(Player, TEXT("UseStoredMedkit"));
    Check(Number(Health, TEXT("CurrentHealth")) > 30 &&
              FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count + 1 &&
              Number(Save, TEXT("StoredMedkits")) == 0,
          TEXT("Using a stored medkit heals, consumes one kit, and emits one pulse"));
    Count = FX->GetPlayedCount(ECombatParticle::HealingPulse);
    SetNumber(Health, TEXT("CurrentHealth"), 30);
    Call(Player, TEXT("UseStoredMedkit"));
    Check(FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count, TEXT("Empty medkit inventory emits no pulse"));
    SetNumber(Save, TEXT("StoredMedkits"), 1);
    SetNumber(Health, TEXT("CurrentHealth"), Number(Health, TEXT("MaxHealth")));
    Call(Player, TEXT("UseStoredMedkit"));
    Check(FX->GetPlayedCount(ECombatParticle::HealingPulse) == Count && Number(Save, TEXT("StoredMedkits")) == 1,
          TEXT("Full-health use neither consumes a stored kit nor emits a pulse"));
    auto *KeyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/Objects/InstantUseItem/BP_Key.BP_Key_C"));
    auto *Key = W->SpawnActor<AActor>(KeyClass, FVector(33000, 0, 100), FRotator::ZeroRotator, P);
    Count = FX->GetPlayedCount(ECombatParticle::KeyBurst);
    Pickup(Key, OtherSource);
    Check(FX->GetPlayedCount(ECombatParticle::KeyBurst) == Count,
          TEXT("Non-player overlaps cannot trigger a key burst"));
    Pickup(Key, Player);
    Check(FX->GetPlayedCount(ECombatParticle::KeyBurst) == Count + 1 && Key->IsActorBeingDestroyed(),
          TEXT("Actual player key pickup emits one gold burst before removal"));
    URunRewardLibrary::RewardKeyPickup(Key);
    Check(FX->GetPlayedCount(ECombatParticle::KeyBurst) == Count + 1,
          TEXT("Duplicate pickup notifications cannot duplicate the burst"));
    if (FApp::CanEverRender())
    {
        ++GFrameCounter;
        W->GetTimerManager().Tick(0);
        ++GFrameCounter;
        W->GetTimerManager().Tick(3.f);
        Check(FX->GetActiveCount() == 0, TEXT("Healing and key bursts clean up after their animation lifetimes"));
    }
    Check(FX->GetActiveCount() <= 48, TEXT("New effects share the existing particle budget"));
    W->EndPlay(EEndPlayReason::Quit);
    GI->Shutdown();
    W->DestroyWorld(false);
    GEngine->DestroyWorldContext(W);
    Check(UGameplayStatics::DeleteGameInSlot(Slot, 0), TEXT("Only the isolated status-particle test save is removed"));
    R += FString::Printf(TEXT("RESULT failures=%d\n"), Failed);
#else
    R = TEXT("Editor only");
#endif
    return R;
}
