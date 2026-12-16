#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyReflection.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#endif

FString UProgressEnemyEditorLibrary::RunHealthMergeChecks()
{
    FString Report;
#if WITH_EDITOR
    using namespace ProgressEnemyReflection;
    int32 Failures = 0;
    auto Check = [&](bool Good, const TCHAR* Label) {
        Report += FString(Good ? TEXT("PASS ") : TEXT("FAIL ")) + Label + TEXT("\n");
        if (!Good) ++Failures;
    };
    auto* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth"));
    if (!BP || !BP->GeneratedClass) return TEXT("FAIL missing merged Blueprint\nRESULT failures=1\n");
    FCompilerResultsLog Compiler;
    FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::None, &Compiler);
    Check(Compiler.NumErrors == 0, TEXT("Merged health Blueprint compiles without errors"));
    const FString Dump = InspectBlueprint(BP->GetPathName());
    for (const TCHAR* Name : {TEXT("ReceiveBeginPlay"), TEXT("ProcessDamage"), TEXT("Finisher"), TEXT("FinisherVis"), TEXT("FinisherVisOff"), TEXT("MoveEnemy"), TEXT("ReceiveTick"), TEXT("RefreshEnemyWidgetPresentation")})
        Check(Dump.Contains(FString(TEXT("PIN EventName = ")) + Name + TEXT(" None")), *FString::Printf(TEXT("Compatibility route retained: %s"), Name));
    for (const TCHAR* Name : {TEXT("Before Damage"), TEXT("After Damage"), TEXT("Begin Finisher Protection"), TEXT("End Finisher Protection"), TEXT("Stop Logic"), TEXT("End Hitstop")})
        Check(Dump.Contains(Name), *FString::Printf(TEXT("Marcel behavior retained: %s"), Name));

    UWorld::InitializationValues Values;
    Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(true).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HealthMergeVerification"), nullptr, true, ERHIFeatureLevel::SM5, &Values);
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    auto* GI = NewObject<UGameInstance>(GEngine);
    World->SetGameInstance(GI); Context.OwningGameInstance = GI;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());
    // Leave BeginPlay pending: exercise component events explicitly without running unrelated player systems.
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Native = World->SpawnActor<AProgressEnemyCharacter>(AProgressEnemyCharacter::StaticClass(), FVector(4000,0,100), FRotator::ZeroRotator, Params);
    auto* NativeHealth = Native->EnemyHealth.Get();
    Check(NativeHealth != nullptr, TEXT("Native enemy owns merged health class"));
    if (NativeHealth)
    {
        Call(NativeHealth, TEXT("ReceiveBeginPlay"));
        Check(FMath::IsNearlyEqual(Number(NativeHealth, TEXT("CurrentHealth")),100.0), TEXT("Native initialization routes once to 100 HP"));
        Call(NativeHealth, TEXT("ProcessDamage"), [&](UFunction* F, uint8* Data) { ParamNumber(F,Data,TEXT("DamageAmount"),75); ParamNumber(F,Data,TEXT("DeathDelay"),1); });
        Check(FMath::IsNearlyEqual(Native->CurrentHealth,25.f) && FMath::IsNearlyEqual(Number(NativeHealth,TEXT("CurrentHealth")),25.0), TEXT("Native ProcessDamage applies 75 damage once and synchronizes Blueprint"));
        SetBool(NativeHealth, TEXT("CanFinish"), false);
        Call(NativeHealth, TEXT("ReceiveTick"), [&](UFunction* F, uint8* Data) { ParamNumber(F,Data,TEXT("DeltaSeconds"),.016); });
        Check(!Bool(NativeHealth,TEXT("CanFinish")), TEXT("Legacy tick cannot overwrite native presentation state"));
        auto* NativePrompt = Cast<UWidgetComponent>(Object(NativeHealth,TEXT("Widget")));
        if (NativePrompt) NativePrompt->SetVisibility(true);
        Call(NativeHealth,TEXT("RefreshEnemyWidgetPresentation"));
        Check(NativePrompt && NativePrompt->IsVisible() && !Bool(NativeHealth,TEXT("CanFinish")), TEXT("Direct legacy refresh after SpawnHealthBar cannot hide native prompt or alter eligibility"));
    }

    auto* PlayerClass = LoadClass<ACharacter>(nullptr,TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    auto* Player = PlayerClass ? World->SpawnActor<ACharacter>(PlayerClass,FVector(0,0,100),FRotator::ZeroRotator,Params) : nullptr;
    auto* PC = World->SpawnActor<APlayerController>();
    PC->SetPlayerState(World->SpawnActor<APlayerState>());
    if (Player) PC->Possess(Player);
    Check(Player && UGameplayStatics::GetPlayerPawn(World,0)==Player,TEXT("Legacy test has the actual possessed player Blueprint"));
    auto* Legacy = World->SpawnActor<ACharacter>(ACharacter::StaticClass(),FVector(100,0,100),FRotator::ZeroRotator,Params);
    Legacy->DispatchBeginPlay();
    auto* Health = NewObject<UActorComponent>(Legacy,BP->GeneratedClass);
    // Drive health events explicitly; the collision owner must have begun play for overlap queries.
    Legacy->AddInstanceComponent(Health);
    SetObject(Health,TEXT("CharacterActor"),Legacy);
    auto* Bar = NewObject<UWidgetComponent>(Legacy); Bar->RegisterComponent();
    auto* Prompt = NewObject<UWidgetComponent>(Legacy); Prompt->RegisterComponent();
    SetObject(Health,TEXT("HealthBarComponent"),Bar); SetObject(Health,TEXT("Widget"),Prompt);
    SetNumber(Health,TEXT("MaxHealth"),100); SetNumber(Health,TEXT("CurrentHealth"),30);
    Call(Health,TEXT("InitializeEnemyWidgetProximity"));
    auto* Box = Cast<UBoxComponent>(Object(Health,TEXT("EnemyWidgetProximity")));
    Check(Box && Box->GetUnscaledBoxExtent().Equals(FVector(600,600,300)),TEXT("Legacy proximity box initializes with Marcel extents"));
    if (Box && Player)
    {
        Box->UpdateOverlaps(); Player->GetCapsuleComponent()->UpdateOverlaps();
        Report += FString::Printf(TEXT("DETAIL proximity box=%s player=%s overlap=%d capsuleEvents=%d boxEvents=%d playerDead=%d\n"), *Box->GetComponentLocation().ToString(), *Player->GetActorLocation().ToString(), Box->IsOverlappingActor(Player), Player->GetCapsuleComponent()->GetGenerateOverlapEvents(), Box->GetGenerateOverlapEvents(), Bool(Player,TEXT("bPlayerDead")));
        Call(Health,TEXT("ReceiveTick"),[&](UFunction* F,uint8* Data){ParamNumber(F,Data,TEXT("DeltaSeconds"),.016);});
        Check(Bool(Health,TEXT("CanFinish")),TEXT("Legacy tick enables finisher at exactly 30 percent HP"));
        Check(Bool(Health,TEXT("bPlayerInsideWidgetRange")) && Bar->IsVisible() && Prompt->IsVisible(),TEXT("Living nearby player sees health and finisher widgets"));
        Check(Bar->GetWidgetSpace()==EWidgetSpace::World && Prompt->GetWidgetSpace()==EWidgetSpace::World,TEXT("Legacy widgets remain in world space"));
        SetNumber(Health,TEXT("CurrentHealth"),31); Call(Health,TEXT("RefreshEnemyWidgetPresentation"));
        Check(!Bool(Health,TEXT("CanFinish")) && !Prompt->IsVisible() && Bar->IsVisible(),TEXT("31 percent HP hides finisher while retaining health bar"));
        Call(Health,TEXT("Finisher"));
        Check(!Bool(Health,TEXT("FinisherActive")) && Legacy->CanBeDamaged(),TEXT("Finisher above threshold leaves actor state untouched"));
        SetNumber(Health,TEXT("CurrentHealth"),30);
        SetBool(Player,TEXT("bPlayerDead"),true); Call(Health,TEXT("RefreshEnemyWidgetPresentation"));
        Check(!Bar->IsVisible() && !Prompt->IsVisible(),TEXT("Dead player cannot see legacy widgets"));
        Call(Health,TEXT("Finisher"));
        Check(!Bool(Health,TEXT("FinisherActive")),TEXT("Dead player cannot begin finisher"));
        SetBool(Player,TEXT("bPlayerDead"),false);
        Player->SetActorLocation(FVector(2000,0,100)); Box->UpdateOverlaps();
        Call(Health,TEXT("RefreshEnemyWidgetPresentation"));
        Check(!Bool(Health,TEXT("bPlayerInsideWidgetRange")) && !Bar->IsVisible() && !Prompt->IsVisible(),TEXT("Leaving proximity hides both legacy widgets"));
        SetNumber(Health,TEXT("CurrentHealth"),0); Call(Health,TEXT("RefreshEnemyWidgetPresentation"));
        Check(!Bool(Health,TEXT("CanFinish")),TEXT("Zero HP cannot enable a finisher"));
    }
    UClass* BarClass = nullptr;
    // Use the Blueprint's actual typed HealthBar property rather than assuming its package location.
    auto* BarProperty = CastField<FObjectPropertyBase>(Property(Health,TEXT("HealthBar")));
    if (BarProperty) BarClass=BarProperty->PropertyClass;
    auto* BarWidget = BarClass ? CreateWidget<UUserWidget>(World,BarClass) : nullptr;
    if (BarWidget) BarWidget->TakeWidget();
    SetObject(Health,TEXT("HealthBar"),BarWidget);
    SetNumber(Health,TEXT("CurrentHealth"),100);
    Call(Health,TEXT("ProcessDamage"),[&](UFunction* F,uint8* Data){ParamNumber(F,Data,TEXT("DamageAmount"),10);ParamNumber(F,Data,TEXT("DeathDelay"),1);});
    Check(BarWidget && FMath::IsNearlyEqual(Number(Health,TEXT("CurrentHealth")),90.0),TEXT("Legacy damage falls through once and updates actual health widget"));
    UClass* TrackerClass=LoadClass<UActorComponent>(nullptr,TEXT("/Script/DungeonGuidance.EntertainerCombatTracker"));
    Check(TrackerClass && Legacy->GetComponentByClass(TrackerClass),TEXT("Legacy damage invokes Entertainer tracking hooks"));
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    Report += FString::Printf(TEXT("RESULT failures=%d\n"),Failures);
#endif
    return Report;
}
