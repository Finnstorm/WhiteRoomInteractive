#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ActorComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_SpawnActorFromClass.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
namespace
{
bool SaveFX(UObject *O)
{
    FSavePackageArgs A;
    A.TopLevelFlags = RF_Public | RF_Standalone;
    A.SaveFlags = SAVE_NoError;
    O->MarkPackageDirty();
    return UPackage::SavePackage(O->GetOutermost(), O,
                                 *FPackageName::LongPackageNameToFilename(O->GetOutermost()->GetName(),
                                                                          FPackageName::GetAssetPackageExtension()),
                                 A);
}
bool CompileFX(UBlueprint *BP, FString &Report)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FCompilerResultsLog L;
    FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::None, &L);
    Report += FString::Printf(TEXT("%s %s errors=%d warnings=%d\n"), L.NumErrors ? TEXT("FAIL") : TEXT("PASS"),
                              *BP->GetName(), L.NumErrors, L.NumWarnings);
    return !L.NumErrors && SaveFX(BP);
}
UK2Node_CallFunction *FXCall(UEdGraph *G, const TCHAR *Function)
{
    auto *C = NewObject<UK2Node_CallFunction>(G);
    G->AddNode(C, false, false);
    C->CreateNewGuid();
    auto *Class = LoadClass<UObject>(nullptr, TEXT("/Script/DungeonGuidance.CombatEffectLibrary"));
    C->SetFromFunction(Class->FindFunctionByName(Function));
    C->AllocateDefaultPins();
    C->NodeComment = TEXT("CombatEffect:") + FString(Function);
    return C;
}
void SelfFX(UEdGraph *G, UK2Node_CallFunction *C)
{
    auto *S = NewObject<UK2Node_Self>(G);
    G->AddNode(S, false, false);
    S->CreateNewGuid();
    S->AllocateDefaultPins();
    GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(S->FindPinChecked(TEXT("self")),
                                                         C->FindPinChecked(TEXT("WorldContextObject")));
}
bool AlreadyFX(UEdGraphPin *Exec, FName Name)
{
    for (auto *Link : Exec->LinkedTo)
        if (auto *C = Cast<UK2Node_CallFunction>(Link->GetOwningNode()))
            if (C->FunctionReference.GetMemberName() == Name)
                return true;
    return false;
}
void SpliceFX(UEdGraphPin *Exec, UK2Node_CallFunction *C)
{
    auto Links = Exec->LinkedTo;
    Exec->BreakAllPinLinks();
    auto *S = GetDefault<UEdGraphSchema_K2>();
    S->TryCreateConnection(Exec, C->GetExecPin());
    for (auto *L : Links)
        S->TryCreateConnection(C->GetThenPin(), L);
}
} // namespace
#endif
FString UProgressEnemyEditorLibrary::InstallPlayerHealthRefresh()
{
#if WITH_EDITOR
    FString Report;int32 Hooks=0;
    auto* Library=LoadClass<UObject>(nullptr,TEXT("/Script/DungeonGuidance.PlayerHealthPresentationLibrary"));
    if(!Library)return TEXT("FAIL health presentation library missing");
    const auto* Schema=GetDefault<UEdGraphSchema_K2>();
    for(const TCHAR* Path:{TEXT("/Game/Blueprints/CombatSystem/Health/AC_PlayerHealth"),TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter")})
    {
        auto* BP=LoadObject<UBlueprint>(nullptr,Path);if(!BP)return TEXT("FAIL missing player health asset");
        TArray<UEdGraph*> Graphs;BP->GetAllGraphs(Graphs);
        const bool Component=BP->GeneratedClass->IsChildOf(UActorComponent::StaticClass());
        for(auto* G:Graphs)
        {
            const auto Nodes=G->Nodes;
            for(auto N:Nodes)
            {
                auto* Set=Cast<UK2Node_VariableSet>(N);
                if(!Set||Set->VariableReference.GetMemberName()!=TEXT("CurrentHealth")||AlreadyFX(Set->GetThenPin(),TEXT("RefreshPlayerHealth")))continue;
                auto* Refresh=NewObject<UK2Node_CallFunction>(G);G->AddNode(Refresh,false,false);Refresh->CreateNewGuid();
                Refresh->SetFromFunction(Library->FindFunctionByName(TEXT("RefreshPlayerHealth")));Refresh->AllocateDefaultPins();
                Refresh->NodeComment=TEXT("Refresh health fill/tint after damage, healing, initialization and max-HP clamping");
                auto* Self=NewObject<UK2Node_Self>(G);G->AddNode(Self,false,false);Self->CreateNewGuid();Self->AllocateDefaultPins();
                UEdGraphPin* Player=Self->FindPinChecked(TEXT("self"));
                if(Component)
                {
                    auto* Owner=NewObject<UK2Node_CallFunction>(G);G->AddNode(Owner,false,false);Owner->CreateNewGuid();
                    Owner->SetFromFunction(UActorComponent::StaticClass()->FindFunctionByName(TEXT("GetOwner")));Owner->AllocateDefaultPins();
                    Schema->TryCreateConnection(Player,Owner->FindPinChecked(TEXT("self")));Player=Owner->GetReturnValuePin();
                }
                if(!Schema->TryCreateConnection(Player,Refresh->FindPinChecked(TEXT("Player"))))return TEXT("FAIL health refresh player connection");
                SpliceFX(Set->GetThenPin(),Refresh);++Hooks;
            }
        }
        if(!CompileFX(BP,Report))return TEXT("FAIL health refresh compile\n")+Report;
    }
    auto* HUD=LoadObject<UBlueprint>(nullptr,TEXT("/Game/MenuUI/IngameHUD"));
    if(!HUD)return TEXT("FAIL HUD missing");
    TArray<UEdGraph*> HUDGraphs;HUD->GetAllGraphs(HUDGraphs);
    for(auto* G:HUDGraphs)for(auto N:G->Nodes)
        if(auto* Get=Cast<UK2Node_VariableGet>(N))
        {
            if(Get->NodeComment.Contains(TEXT("HealthStressBindingV2")))continue;
            const FName Old=Get->VariableReference.GetMemberName();
            if(Old!=TEXT("Image")&&Old!=TEXT("Image_93"))continue;
            auto* Pin=Get->FindPin(Old);if(!Pin)continue;
            const auto Targets=Pin->LinkedTo;Pin->BreakAllPinLinks();
            const FName New=Old==TEXT("Image")?TEXT("Image_93"):TEXT("Image");
            Get->VariableReference.SetSelfMember(New);Pin->PinName=New;Pin->PinFriendlyName=FText::FromName(New);
            for(auto* Target:Targets)if(!Schema->TryCreateConnection(Pin,Target))return TEXT("FAIL HUD bar reconnection");
            Get->NodeComment=TEXT("HealthStressBindingV2: top Health uses HP; bottom Stress uses insanity");
        }
    if(!CompileFX(HUD,Report))return TEXT("FAIL HUD compile\n")+Report;
    auto* Combat=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Blueprints/CombatSystem/Combat/AC_CombatSystem"));
    if(!Combat)return TEXT("FAIL player melee component missing");
    auto* Events=LoadClass<UObject>(nullptr,TEXT("/Script/DungeonGuidance.EntertainerCombatEvents"));
    TArray<UEdGraph*> CombatGraphs;Combat->GetAllGraphs(CombatGraphs);
    for(auto* G:CombatGraphs)
    {
        const auto Nodes=G->Nodes;
        for(auto N:Nodes)if(auto* Damage=Cast<UK2Node_CallFunction>(N))
            if(Damage->FunctionReference.GetMemberName()==TEXT("ApplyPointDamage"))
            {
                bool Already=false;for(auto* L:Damage->GetExecPin()->LinkedTo)if(auto* C=Cast<UK2Node_CallFunction>(L->GetOwningNode()))Already|=C->FunctionReference.GetMemberName()==TEXT("SetDamageSource");
                if(Already)continue;
                auto* Source=NewObject<UK2Node_CallFunction>(G);G->AddNode(Source,false,false);Source->CreateNewGuid();Source->SetFromFunction(Events->FindFunctionByName(TEXT("SetDamageSource")));Source->AllocateDefaultPins();
                Source->NodeComment=TEXT("Attribute actual melee kills to their player for upgrade-gated taser ammo refunds");
                Source->FindPinChecked(TEXT("Category"))->DefaultValue=TEXT("Melee");
                for(const auto& Pair:TArray<TPair<FName,FName>>{{TEXT("DamagedActor"),TEXT("Enemy")},{TEXT("DamageCauser"),TEXT("Source")}})
                    for(auto* Linked:Damage->FindPinChecked(Pair.Key)->LinkedTo)
                        if(!Schema->TryCreateConnection(Linked,Source->FindPinChecked(Pair.Value)))return TEXT("FAIL melee attribution data connection");
                auto* Exec=Damage->GetExecPin();const auto Previous=Exec->LinkedTo;Exec->BreakAllPinLinks();
                for(auto* L:Previous)Schema->TryCreateConnection(L,Source->GetExecPin());Schema->TryCreateConnection(Source->GetThenPin(),Exec);
            }
    }
    if(!CompileFX(Combat,Report))return TEXT("FAIL melee attribution compile\n")+Report;
    return FString::Printf(TEXT("PASS installed %d health presentation refresh hooks, corrected HUD bar targets and melee kill attribution\n"),Hooks)+Report;
#else
    return TEXT("Editor only");
#endif
}
FString UProgressEnemyEditorLibrary::InstallCombatEffects()
{
#if WITH_EDITOR
    FString Report;
    auto *Schema = GetDefault<UEdGraphSchema_K2>();
    auto *Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/ShaderMats/ImpactParticleManager"));
    if (!Manager)
        return TEXT("FAIL missing manager");
    const TCHAR *Paths[] = {TEXT("/Game/ShaderMats/Blood.Blood"),
                            TEXT("/Game/ShaderMats/Spark.Spark"),
                            TEXT("/Game/ShaderMats/Explosion.Explosion"),
                            TEXT("/Game/ShaderMats/DistortionOrb.DistortionOrb"),
                            TEXT("/Game/ShaderMats/M_Shaders/Heeaat.Heeaat"),
                            TEXT("/Game/Blueprints/CombatSystem/HitReact/NS_HitVFX.NS_HitVFX")};
    auto SetEffects = [&](UObject *O) {
        auto *P = FindFProperty<FArrayProperty>(O->GetClass(), TEXT("Effects"));
        if (!P)
            return false;
        FScriptArrayHelper A(P, P->ContainerPtrToValuePtr<void>(O));
        A.Resize(FMath::Max(A.Num(), 6));
        auto *Inner = CastFieldChecked<FObjectPropertyBase>(P->Inner);
        for (int I = 0; I < 6; ++I)
        {
            auto *FX = LoadObject<UObject>(nullptr, Paths[I]);
            if (!FX)
                return false;
            Inner->SetObjectPropertyValue(A.GetRawPtr(I), FX);
        }
        return true;
    };
    if (!SetEffects(Manager->GeneratedClass->GetDefaultObject()))
        return TEXT("FAIL particle palette");
    TArray<UEdGraph *> Graphs;
    Manager->GetAllGraphs(Graphs);
    for (auto *G : Graphs)
    {
        const auto Nodes = G->Nodes;
        for (UEdGraphNode *N : Nodes)
            if (auto *E = Cast<UK2Node_CustomEvent>(N))
                if (E->CustomFunctionName == TEXT("CreateImpactEffect"))
                {
                    auto *Exec = E->FindPinChecked(UEdGraphSchema_K2::PN_Then);
                    if (Exec->LinkedTo.Num() &&
                        Exec->LinkedTo[0]->GetOwningNode()->NodeComment == TEXT("CombatEffect:SpawnManagedEffect"))
                        continue;
                    Exec->BreakAllPinLinks();
                    auto *C = FXCall(G, TEXT("SpawnManagedEffect"));
                    SelfFX(G, C);
                    Schema->TryCreateConnection(Exec, C->GetExecPin());
                    for (const TCHAR *Name : {TEXT("Location"), TEXT("Rotation")})
                        Schema->TryCreateConnection(E->FindPinChecked(Name), C->FindPinChecked(Name));
                    Schema->TryCreateConnection(E->FindPinChecked(TEXT("index")), C->FindPinChecked(TEXT("Index")));
                }
    }
    if (!CompileFX(Manager, Report))
        return Report;
    // Shared legacy point-damage feedback used to spawn before block/damage resolution.
    // Its existing AfterDamage hook now emits only for confirmed health loss.
    auto *Health = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth"));
    Graphs.Reset();
    Health->GetAllGraphs(Graphs);
    for (auto *G : Graphs)
        for (UEdGraphNode *N : G->Nodes)
            if (auto *C = Cast<UK2Node_CallFunction>(N))
                if (C->FunctionReference.GetMemberName() == TEXT("CreateImpactEffect"))
                {
                    auto Incoming = C->GetExecPin()->LinkedTo;
                    auto Outgoing = C->GetThenPin()->LinkedTo;
                    C->GetExecPin()->BreakAllPinLinks();
                    C->GetThenPin()->BreakAllPinLinks();
                    for (auto *A : Incoming)
                        for (auto *B : Outgoing)
                            Schema->TryCreateConnection(A, B);
                }
    if (!CompileFX(Health, Report))
        return Report;
    auto *Enemy =
        LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy"));
    Graphs.Reset();
    Enemy->GetAllGraphs(Graphs);
    for (auto *G : Graphs)
    {
        const auto Nodes = G->Nodes;
        for (UEdGraphNode *N : Nodes)
        {
            if (G->GetName() == TEXT("ResolveAttack"))
                if (auto *V = Cast<UK2Node_VariableSet>(N))
                    if (V->VariableReference.GetMemberName() == TEXT("BeamTime"))
                    {
                        auto *Exec = V->FindPinChecked(UEdGraphSchema_K2::PN_Then);
                        if (!AlreadyFX(Exec, TEXT("TaserFeedback")))
                        {
                            auto *F = FXCall(G, TEXT("TaserFeedback"));
                            SelfFX(G, F);
                            SpliceFX(Exec, F);
                            auto *End = NewObject<UK2Node_VariableGet>(G);
                            G->AddNode(End, false, false);
                            End->CreateNewGuid();
                            End->VariableReference.SetSelfMember(TEXT("BeamEnd"));
                            End->AllocateDefaultPins();
                            Schema->TryCreateConnection(End->FindPinChecked(TEXT("BeamEnd")),
                                                        F->FindPinChecked(TEXT("Location")));
                        }
                    }
            if (auto *C = Cast<UK2Node_CallFunction>(N))
            {
                if (G->GetName() == TEXT("ReceiveCombatDamage") &&
                    C->FunctionReference.GetMemberName() == TEXT("ProcessDamage"))
                {
                    auto *Exec = C->GetThenPin();
                    if (AlreadyFX(Exec, TEXT("DamageFeedback")))
                        continue;
                    auto *F = FXCall(G, TEXT("DamageFeedback"));
                    SelfFX(G, F);
                    SpliceFX(Exec, F);
                    Schema->TrySetDefaultValue(*F->FindPinChecked(TEXT("Amount")), TEXT("1"));
                    auto *V = NewObject<UK2Node_VariableGet>(G);
                    G->AddNode(V, false, false);
                    V->CreateNewGuid();
                    V->VariableReference.SetSelfMember(TEXT("HitWasBlocked"));
                    V->AllocateDefaultPins();
                    Schema->TryCreateConnection(V->FindPinChecked(TEXT("HitWasBlocked")),
                                                F->FindPinChecked(TEXT("Blocked")));
                }
            }
        }
    }
    if (!CompileFX(Enemy, Report))
        return Report;
    return Report + TEXT("PASS existing six-effect palette integrated\n");
#else
    return TEXT("Editor only");
#endif
}
FString UProgressEnemyEditorLibrary::RepairLegacyCompilation()
{
#if WITH_EDITOR
    FString Report;
    auto *Schema = GetDefault<UEdGraphSchema_K2>();
    const FString SwordPath = TEXT("/Game/Weapons/BP_Sword");
    UBlueprint *SwordBP = nullptr;
    if (FPackageName::DoesPackageExist(SwordPath))
        SwordBP = LoadObject<UBlueprint>(nullptr, *SwordPath);
    else
    {
        SwordBP = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(*SwordPath),
                                                          TEXT("BP_Sword"), BPTYPE_Normal, UBlueprint::StaticClass(),
                                                          UBlueprintGeneratedClass::StaticClass());
        auto *Root = SwordBP->SimpleConstructionScript->CreateNode(USceneComponent::StaticClass(), TEXT("SwordRoot"));
        SwordBP->SimpleConstructionScript->AddNode(Root);
        struct FPart
        {
            const TCHAR *Name;
            FVector Location;
            FVector Scale;
        };
        for (const auto &Part : TArray<FPart>{{TEXT("Blade"), FVector(0, 0, 47), FVector(.055, .22, .75)},
                                              {TEXT("Guard"), FVector(0, 0, 8), FVector(.10, .38, .045)},
                                              {TEXT("Grip"), FVector(0, 0, -2), FVector(.075, .075, .18)},
                                              {TEXT("Pommel"), FVector(0, 0, -13), FVector(.11, .11, .055)}})
        {
            auto *N =
                SwordBP->SimpleConstructionScript->CreateNode(UStaticMeshComponent::StaticClass(), FName(Part.Name));
            Root->AddChildNode(N);
            auto *Mesh = CastChecked<UStaticMeshComponent>(N->ComponentTemplate);
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
            Mesh->SetRelativeLocation(Part.Location);
            Mesh->SetRelativeScale3D(Part.Scale);
            Mesh->SetCollisionProfileName(TEXT("NoCollision"));
            Mesh->SetGenerateOverlapEvents(false);
        }
        if (!CompileFX(SwordBP, Report))
            return Report;
    }
    auto *Sword = SwordBP ? SwordBP->GeneratedClass.Get() : nullptr;
    auto *BP =
        LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/BP_Enemy_Base"));
    if (!BP || !Sword)
        return TEXT("FAIL restoring sword or enemy blueprint");
    FEdGraphPinType Type;
    Type.PinCategory = UEdGraphSchema_K2::PC_Object;
    Type.PinSubCategoryObject = Sword;
    FBlueprintEditorUtils::ChangeMemberVariableType(BP, TEXT("SwordActor_0"), Type);
    TArray<UEdGraph *> Graphs;
    BP->GetAllGraphs(Graphs);
    UK2Node_SpawnActorFromClass *Spawn = nullptr;
    UK2Node_VariableSet *Setter = nullptr;
    UK2Node_VariableGet *Getter = nullptr;
    UK2Node_CallFunction *Attach = nullptr;
    UK2Node_CallFunction *Destroy = nullptr;
    for (auto *G : Graphs)
        for (UEdGraphNode *N : G->Nodes)
        {
            if (auto *C = Cast<UK2Node_SpawnActorFromClass>(N))
            {
                Spawn = C;
                Schema->TrySetDefaultObject(*C->GetClassPin(), Sword);
                C->ReconstructNode();
            }
            if (auto *V = Cast<UK2Node_VariableSet>(N))
                if (V->VariableReference.GetMemberName() == TEXT("SwordActor_0"))
                {
                    Setter = V;
                    V->ReconstructNode();
                }
            if (auto *V = Cast<UK2Node_VariableGet>(N))
                if (V->VariableReference.GetMemberName() == TEXT("SwordActor_0"))
                {
                    Getter = V;
                    V->ReconstructNode();
                }
            if (auto *C = Cast<UK2Node_CallFunction>(N))
            {
                if (C->FunctionReference.GetMemberName() == TEXT("K2_AttachToComponent"))
                    Attach = C;
                if (C->FunctionReference.GetMemberName() == TEXT("K2_DestroyActor"))
                    Destroy = C;
            }
        }
    if (!Spawn || !Setter || !Getter)
        return TEXT("FAIL expected sword nodes");
    // Reconnect typed pins before removing orphaned pins left by the missing original class.
    auto LivePin = [](UEdGraphNode *N, FName Name) -> UEdGraphPin * {
        for (auto *P : N->Pins)
            if (P->PinName == Name && !P->bOrphanedPin)
                return P;
        return nullptr;
    };
    Schema->TryCreateConnection(Spawn->GetResultPin(), LivePin(Setter, TEXT("SwordActor_0")));
    if (Destroy)
        Schema->TryCreateConnection(LivePin(Getter, TEXT("SwordActor_0")), Destroy->FindPinChecked(TEXT("self")));
    if (Attach)
        Schema->TryCreateConnection(Spawn->GetResultPin(), Attach->FindPinChecked(TEXT("self")));
    for (auto *G : Graphs)
        for (UEdGraphNode *N : G->Nodes)
        {
            const auto Pins = N->Pins;
            for (auto *P : Pins)
                if (P->bOrphanedPin)
                {
                    P->BreakAllPinLinks();
                    N->RemovePin(P);
                }
        }
    if (!CompileFX(BP, Report))
        return Report;
    auto *Anim = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Agents/Player-Agent/Animations/ABP_test"));
    Graphs.Reset();
    Anim->GetAllGraphs(Graphs);
    for (auto *G : Graphs)
        for (UEdGraphNode *N : G->Nodes)
        {
            const auto Pins = N->Pins;
            for (auto *P : Pins)
                if (P->bOrphanedPin && P->LinkedTo.IsEmpty())
                {
                    N->RemovePin(P);
                }
        }
    if (!CompileFX(Anim, Report))
        return Report;
    for (const TCHAR *Path :
         {TEXT("/Game/Blueprints/ProceduralMap/Rooms/C_Hallway_alt_1"),
          TEXT("/Game/Blueprints/ProceduralMap/Rooms/Rooms_Old/Spawn_Room"),
          TEXT("/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerPunch"),
          TEXT("/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerpatroll"),
          TEXT("/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerBASE"),
          TEXT("/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/AI/Decorators/BTD_IsWeildingSword")})
    {
        auto *Legacy = LoadObject<UBlueprint>(nullptr, Path);
        if (!Legacy)
            return Report + TEXT("FAIL loading legacy asset ") + FString(Path);
        FBlueprintEditorUtils::RefreshAllNodes(Legacy);
        if (!CompileFX(Legacy, Report))
            return Report;
    }
    return Report;
#else
    return TEXT("Editor only");
#endif
}
