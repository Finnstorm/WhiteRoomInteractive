#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableSet.h"
#include "K2Node_Self.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

FString UProgressEnemyEditorLibrary::InstallSkillScalingHooks()
{
#if WITH_EDITOR
    auto* BP=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Blueprints/ProgressionSystem/GI_Core"));
    auto* Library=LoadClass<UObject>(nullptr,TEXT("/Script/DungeonGuidance.EnemySkillScalingLibrary"));
    auto* Function=Library?Library->FindFunctionByName(TEXT("RefreshEnemySkillDifficulty")):nullptr;
    if(!BP||!Function)return TEXT("FAIL skill scaling library or game instance missing");
    int32 Count=0;const auto* Schema=GetDefault<UEdGraphSchema_K2>();
    for(UEdGraph* G:BP->FunctionGraphs)
    {
        if(G->GetName()!=TEXT("SaveGame")&&G->GetName()!=TEXT("LoadGame"))continue;
        const auto Nodes=G->Nodes;
        for(UEdGraphNode* N:Nodes)
        {
            bool Match=false;
            if(G->GetName()==TEXT("SaveGame"))if(auto* C=Cast<UK2Node_CallFunction>(N))Match=C->FunctionReference.GetMemberName()==TEXT("SaveGameToSlot");
            if(G->GetName()==TEXT("LoadGame"))if(auto* V=Cast<UK2Node_VariableSet>(N))Match=V->VariableReference.GetMemberName()==TEXT("SaveGameRef");
            if(!Match)continue;
            auto* Exec=N->FindPin(UEdGraphSchema_K2::PN_Then);if(!Exec)return TEXT("FAIL hook execution pin");
            if(Exec->LinkedTo.Num()&&Exec->LinkedTo[0]->GetOwningNode()->NodeComment==TEXT("EnemySkillScalingSync")){++Count;continue;}
            auto Links=Exec->LinkedTo;Exec->BreakAllPinLinks();
            auto* Call=NewObject<UK2Node_CallFunction>(G);G->AddNode(Call,false,false);Call->CreateNewGuid();Call->SetFromFunction(Function);Call->AllocateDefaultPins();Call->NodeComment=TEXT("EnemySkillScalingSync");Call->bCommentBubbleVisible=true;Call->NodePosX=N->NodePosX+300;Call->NodePosY=N->NodePosY;
            auto* Self=NewObject<UK2Node_Self>(G);G->AddNode(Self,false,false);Self->CreateNewGuid();Self->AllocateDefaultPins();Self->NodePosX=Call->NodePosX;Self->NodePosY=Call->NodePosY+160;
            bool Ok=Schema->TryCreateConnection(Exec,Call->GetExecPin());Ok&=Schema->TryCreateConnection(Self->FindPinChecked(TEXT("self")),Call->FindPinChecked(TEXT("WorldContextObject")));for(auto* L:Links)Ok&=Schema->TryCreateConnection(Call->GetThenPin(),L);
            if(!Ok)return TEXT("FAIL linking skill scaling hook");++Count;
        }
    }
    if(Count!=2)return FString::Printf(TEXT("FAIL expected two hooks, found %d"),Count);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FCompilerResultsLog L;FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&L);if(L.NumErrors)return FString::Printf(TEXT("FAIL GI_Core compilation errors=%d"),L.NumErrors);
    FSavePackageArgs A;A.TopLevelFlags=RF_Public|RF_Standalone;A.SaveFlags=SAVE_NoError;BP->MarkPackageDirty();
    if(!UPackage::SavePackage(BP->GetOutermost(),BP,*FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension()),A))return TEXT("FAIL saving GI_Core");
    return TEXT("PASS SaveGame and LoadGame synchronize skill-derived enemy levels; GI_Core compiles without errors");
#else
    return TEXT("Editor only");
#endif
}
