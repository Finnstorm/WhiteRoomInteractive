#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "K2Node_CallFunction.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_Self.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
namespace
{
bool SaveRewardAsset(UObject *O)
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
bool InsertReward(UEdGraph *G, UEdGraphNode *N, UFunction *F)
{
    auto *Exec = N->FindPin(UEdGraphSchema_K2::PN_Then);
    if (!Exec)
        return false;
    const FString Marker = TEXT("RunReward:") + F->GetName();
    for (auto *L : Exec->LinkedTo)
        if (L->GetOwningNode()->NodeComment == Marker)
            return true;
    auto Links = Exec->LinkedTo;
    Exec->BreakAllPinLinks();
    auto *C = NewObject<UK2Node_CallFunction>(G);
    G->AddNode(C, false, false);
    C->CreateNewGuid();
    C->SetFromFunction(F);
    C->AllocateDefaultPins();
    C->NodeComment = Marker;
    C->bCommentBubbleVisible = true;
    C->NodePosX = N->NodePosX + 300;
    C->NodePosY = N->NodePosY;
    auto *Self = NewObject<UK2Node_Self>(G);
    G->AddNode(Self, false, false);
    Self->CreateNewGuid();
    Self->AllocateDefaultPins();
    Self->NodePosX = C->NodePosX;
    Self->NodePosY = C->NodePosY + 160;
    auto *S = GetDefault<UEdGraphSchema_K2>();
    bool OK = S->TryCreateConnection(Exec, C->GetExecPin());
    OK &= S->TryCreateConnection(Self->FindPinChecked(TEXT("self")), C->FindPinChecked(TEXT("WorldContextObject")));
    for (auto *L : Links)
        OK &= S->TryCreateConnection(C->GetThenPin(), L);
    return OK;
}
} // namespace
#endif
FString UProgressEnemyEditorLibrary::InstallRunRewards()
{
#if WITH_EDITOR
    auto *Lib = LoadClass<UObject>(nullptr, TEXT("/Script/DungeonGuidance.RunRewardLibrary"));
    if (!Lib)
        return TEXT("FAIL reward library missing");
    FString Report;
    int Hooks = 0;
    for (const TCHAR *Path :
         {TEXT("/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth"),
          TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy"),
          TEXT("/Game/Blueprints/Objects/InstantUseItem/BP_Key"), TEXT("/Game/Blueprints/ProceduralMap/Rooms/ExitDoor"),
          TEXT("/Game/Blueprints/Ability-Tree/WBP_SkillTree")})
    {
        auto *BP = LoadObject<UBlueprint>(nullptr, Path);
        if (!BP)
            return TEXT("FAIL blueprint missing ") + FString(Path);
        TArray<UEdGraph *> Graphs;
        BP->GetAllGraphs(Graphs);
        for (auto *G : Graphs)
        {
            const auto Nodes = G->Nodes;
            for (UEdGraphNode *N : Nodes)
            {
                if (BP->GetName() == TEXT("ExitDoor") && Cast<UK2Node_Event>(N))
                {
                    auto *Who = N->FindPin(TEXT("OtherActor"));
                    if (!Who)
                        Who = N->FindPin(TEXT("PlayerCharacter"));
                    auto *Exec = N->FindPin(UEdGraphSchema_K2::PN_Then);
                    if (Who && Exec && Exec->LinkedTo.Num() &&
                        Exec->LinkedTo[0]->GetOwningNode()->NodeComment != TEXT("ExitPlayerOnly"))
                    {
                        auto Links = Exec->LinkedTo;
                        Exec->BreakAllPinLinks();
                        auto *Gate = NewObject<UK2Node_DynamicCast>(G);
                        G->AddNode(Gate, false, false);
                        Gate->CreateNewGuid();
                        Gate->TargetType =
                            LoadClass<UObject>(nullptr, TEXT("/Game/Blueprints/Agents/Player-Agent/"
                                                             "BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
                        Gate->SetPurity(false);
                        Gate->AllocateDefaultPins();
                        Gate->NodeComment = TEXT("ExitPlayerOnly");
                        Gate->NodePosX = N->NodePosX + 250;
                        Gate->NodePosY = N->NodePosY;
                        auto *Schema = GetDefault<UEdGraphSchema_K2>();
                        bool OK = Schema->TryCreateConnection(Exec, Gate->GetExecPin());
                        OK &= Schema->TryCreateConnection(Who, Gate->GetCastSourcePin());
                        for (auto *L : Links)
                            OK &= Schema->TryCreateConnection(Gate->GetValidCastPin(), L);
                        if (!OK)
                            return TEXT("FAIL exit player gate");
                    }
                }
                FName Reward;
                if (auto *V = Cast<UK2Node_VariableSet>(N))
                {
                    FName Name = V->VariableReference.GetMemberName();
                    if (BP->GetName() == TEXT("AC_EnemyHealth") && Name == TEXT("CurrentHealth"))
                        Reward = TEXT("RewardEnemyDeath");
                    if (BP->GetName() == TEXT("BP_Enemy") && G->GetName() == TEXT("Die") && Name == TEXT("State"))
                        Reward = TEXT("RewardEnemyDeath");
                    if (BP->GetName() == TEXT("BP_Key") && Name == TEXT("HasKey"))
                        Reward = TEXT("RewardKeyPickup");
                    if (BP->GetName() == TEXT("ExitDoor") && Name == TEXT("Open"))
                        Reward = TEXT("FinishRunAtExit");
                }
                if (BP->GetName() == TEXT("BP_Enemy") && G->GetName() == TEXT("Die"))
                    if (auto *C = Cast<UK2Node_CallFunction>(N))
                        if (C->FunctionReference.GetMemberName() == TEXT("SetState"))
                            Reward = TEXT("RewardEnemyDeath");
                if (!Reward.IsNone())
                {
                    if (!InsertReward(G, N, Lib->FindFunctionByName(Reward)))
                        return TEXT("FAIL hook links");
                    ++Hooks;
                }
                if (auto *C = Cast<UK2Node_CallFunction>(N))
                    if (C->FunctionReference.GetMemberName() == TEXT("ResetAbilityTreeForTesting"))
                    {
                        auto *GI =
                            LoadClass<UObject>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
                        C->SetFromFunction(GI->FindFunctionByName(TEXT("SaveGame")));
                        C->ReconstructNode();
                    }
            }
        }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FCompilerResultsLog Log;
        FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::None, &Log);
        if (Log.NumErrors || !SaveRewardAsset(BP))
            return TEXT("FAIL compile/save ") + BP->GetName();
        Report += TEXT("PASS compiled and saved ") + BP->GetName() + TEXT("\n");
    }
    auto *DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Blueprints/Ability-Tree/DT_SkillTreeNodes"));
    if (!DT)
        return TEXT("FAIL costs table missing");
    FIntProperty *Cost = nullptr;
    for (TFieldIterator<FIntProperty> It(DT->GetRowStruct()); It; ++It)
        if (It->GetName().StartsWith(TEXT("Cost_")))
            Cost = *It;
    if (!Cost)
        return TEXT("FAIL cost field missing");
    int Rows = 0;
    for (auto &R : DT->GetRowMap())
    {
        FString Name = R.Key.ToString();
        int32 Price = 0;
        if (Name.EndsWith(TEXT("_Unlock")))
            Price = 8;
        else if (Name.EndsWith(TEXT("_Special")))
            Price = 48;
        else
            for (int32 B = 1; B <= 4; ++B)
            {
                if (Name.EndsWith(FString::Printf(TEXT("_Main%d"), B)))
                {
                    const int Base[] = {8, 10, 10, 16}, Ability[] = {10, 16, 20, 28};
                    Price = Name.StartsWith(TEXT("BaseTree_")) ? Base[B - 1] : Ability[B - 1];
                }
                const int Upgrade[4][3] = {{8, 12, 20}, {10, 16, 24}, {12, 20, 30}, {16, 26, 40}};
                for (int32 U = 1; U <= 3; ++U)
                    if (Name.EndsWith(FString::Printf(TEXT("_M%d_U%d"), B, U)))
                        Price = Upgrade[B - 1][U - 1];
            }
        if (Price <= 0)
            return TEXT("FAIL unpriced row ") + Name;
        Cost->SetPropertyValue_InContainer(R.Value, Price);
        ++Rows;
    }
    if (!SaveRewardAsset(DT))
        return TEXT("FAIL saving costs");
    auto *Stats = LoadObject<UDataTable>(nullptr, TEXT("/Game/Blueprints/ProgressionSystem/DT_StatOverview"));
    if (!Stats)
        return TEXT("FAIL stat table missing");
    if (auto *Row = Stats->FindRowUnchecked(TEXT("Jumps")))
        for (TFieldIterator<FIntProperty> It(Stats->GetRowStruct()); It; ++It)
            if (It->GetName().StartsWith(TEXT("Rewardnterval_")))
                It->SetPropertyValue_InContainer(Row, 0);
    if (!SaveRewardAsset(Stats))
        return TEXT("FAIL saving jump reward removal");
    return Report + FString::Printf(TEXT("PASS hooks=%d costs=%d; jump currency disabled\n"), Hooks, Rows);
#else
    return TEXT("Editor only");
#endif
}
