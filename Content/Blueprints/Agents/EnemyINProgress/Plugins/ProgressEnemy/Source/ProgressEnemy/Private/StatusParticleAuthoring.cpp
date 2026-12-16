#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "NiagaraSystem.h"
#include "NiagaraScript.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystemFactoryNew.h"

#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableSet.h"
#include "K2Node_VariableGet.h"
#include "K2Node_Self.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
namespace
{
bool SaveStatus(UObject *O)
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
template <class T> T *Expression(UMaterial *M)
{
    auto *E = NewObject<T>(M);
    M->GetExpressionCollection().AddExpression(E);
    return E;
}
UMaterial *StatusMaterial(const FString &Name, int Index)
{
    const FString Path = TEXT("/Game/ShaderMats/Gameplay/M_") + Name;
    if (FPackageName::DoesPackageExist(Path))
        return LoadObject<UMaterial>(nullptr, *Path);
    auto *M = NewObject<UMaterial>(CreatePackage(*Path), FName(TEXT("M_") + Name), RF_Public | RF_Standalone);
    M->BlendMode = BLEND_Additive;
    M->SetShadingModel(MSM_Unlit);
    M->TwoSided = true;
    M->bUsedWithNiagaraSprites = true;
    auto *UV = Expression<UMaterialExpressionTextureCoordinate>(M);
    auto *Time = Expression<UMaterialExpressionTime>(M);
    auto *Start = Expression<UMaterialExpressionScalarParameter>(M);
    Start->ParameterName = TEXT("StartTime");
    Start->DefaultValue = -1;
    auto *Duration = Expression<UMaterialExpressionScalarParameter>(M);
    Duration->ParameterName = TEXT("Duration");
    Duration->DefaultValue = Index == 1 ? .9 : 1.1;
    auto *C = Expression<UMaterialExpressionCustom>(M);
    C->OutputType = CMOT_Float3;
    C->Inputs.Empty();
    for (auto Pair : TArray<TPair<FName, UMaterialExpression *>>{
             {TEXT("UV"), UV}, {TEXT("T"), Time}, {TEXT("Start"), Start}, {TEXT("Duration"), Duration}})
    {
        FCustomInput In;
        In.InputName = Pair.Key;
        In.Input.Expression = Pair.Value;
        C->Inputs.Add(In);
    }
    FString Code = TEXT(
        "float2 p=(UV-.5)*2; float age=Start<0?frac(T/Duration):saturate((T-Start)/Duration); float r=length(p);\n");
    if (Index == 0)
        Code += TEXT("float seed=floor(T*18); float jag=.48*sin(p.y*12+seed*1.7)+.13*sin(p.y*43-seed*2.9); float "
                     "a=exp(-abs(p.x-jag)*85)+exp(-abs(p.x+jag*.8-.25*sin(seed))*100); a*=saturate((.94-abs(p.y))*12); "
                     "float halo=exp(-abs(length(p*float2(1.05,.6))-.62)*65)*(.3+.2*sin(T*21+p.y*7)); return "
                     "float3(.12,.65,1)*(a+halo)*2.3;\n");
    else if (Index == 1)
        Code += TEXT("float ring=exp(-abs(r-(.12+.66*age))*90); float motes=0; for(int i=0;i<5;i++){float "
                     "x=(i-2)*.28;float y=-.65+1.15*age+.15*sin(i*2.4);float2 "
                     "q=abs(p-float2(x,y));motes+=max(step(q.x,.022)*step(q.y,.082),step(q.x,.082)*step(q.y,.022));} "
                     "float fade=saturate(age*12)*pow(1-age,1.3);return float3(.12,1,.34)*(ring*.8+motes)*fade*2.4;\n");
    else
        Code +=
            TEXT("float ring=exp(-abs(r-(.1+.68*age))*95);float stars=0;for(int i=0;i<8;i++){float "
                 "angle=i*.785398;float2 c=float2(cos(angle),sin(angle))*(.12+.68*age);float2 "
                 "q=abs(p-c);stars+=exp(-length(q*float2(1,3))*100)+exp(-length(q*float2(3,1))*100);}float "
                 "rays=pow(saturate(cos(atan2(p.y,p.x)*8)),28)*exp(-abs(r-(.2+.45*age))*13);float "
                 "fade=saturate(age*14)*pow(1-age,1.5);return float3(1,.62,.08)*(ring*.5+stars*2+rays*.6)*fade*2.5;\n");
    C->Code = Code;
    M->GetEditorOnlyData()->EmissiveColor.Expression = C;
    M->PostEditChange();
    return SaveStatus(M) ? M : nullptr;
}
UK2Node_CallFunction *StatusCall(UEdGraph *G, FName Function)
{
    auto *Class = LoadClass<UObject>(nullptr, TEXT("/Script/DungeonGuidance.CombatEffectLibrary"));
    auto *C = NewObject<UK2Node_CallFunction>(G);
    G->AddNode(C, false, false);
    C->CreateNewGuid();
    C->SetFromFunction(Class->FindFunctionByName(Function));
    C->AllocateDefaultPins();
    C->NodeComment = TEXT("StatusParticle:") + Function.ToString();
    auto *S = NewObject<UK2Node_Self>(G);
    G->AddNode(S, false, false);
    S->CreateNewGuid();
    S->AllocateDefaultPins();
    GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(S->FindPinChecked(TEXT("self")),
                                                         C->FindPinChecked(TEXT("WorldContextObject")));
    return C;
}
bool NextCall(UEdGraphPin *Exec, FName Name)
{
    for (auto *L : Exec->LinkedTo)
        if (auto *C = Cast<UK2Node_CallFunction>(L->GetOwningNode()))
            if (C->FunctionReference.GetMemberName() == Name)
                return true;
    return false;
}
void SpliceStatus(UEdGraphPin *Exec, UK2Node_CallFunction *C)
{
    auto Links = Exec->LinkedTo;
    Exec->BreakAllPinLinks();
    auto *S = GetDefault<UEdGraphSchema_K2>();
    S->TryCreateConnection(Exec, C->GetExecPin());
    for (auto *L : Links)
        S->TryCreateConnection(C->GetThenPin(), L);
}
bool SaveStatusBlueprint(UBlueprint *BP, FString &Report)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FCompilerResultsLog Log;
    FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::None, &Log);
    Report += FString::Printf(TEXT("%s %s errors=%d warnings=%d\n"), Log.NumErrors ? TEXT("FAIL") : TEXT("PASS"),
                              *BP->GetName(), Log.NumErrors, Log.NumWarnings);
    return !Log.NumErrors && SaveStatus(BP);
}
} // namespace
#endif
FString UProgressEnemyEditorLibrary::BuildStatusParticles()
{
#if WITH_EDITOR
    FString Report;
    TArray<UNiagaraSystem *> Systems;
    auto *Template = LoadObject<UNiagaraEmitter>(
        nullptr, TEXT("/Niagara/DefaultAssets/Templates/Emitters/SingleLoopingParticle.SingleLoopingParticle"));
    if (!Template)
        return TEXT("FAIL missing engine single-particle emitter template");
    const TCHAR *Names[] = {TEXT("StunArc"), TEXT("HealingPulse"), TEXT("KeyBurst")};
    for (int I = 0; I < 3; ++I)
    {
        auto *M = StatusMaterial(Names[I], I);
        if (!M)
            return TEXT("FAIL status material");
        FString Path = FString(TEXT("/Game/ShaderMats/Gameplay/NS_")) + Names[I];
        UNiagaraSystem *System = nullptr;
        if (FPackageName::DoesPackageExist(Path))
            System = LoadObject<UNiagaraSystem>(nullptr, *Path);
        else
        {
            auto *FactoryClass = LoadClass<UFactory>(nullptr, TEXT("/Script/NiagaraEditor.NiagaraSystemFactoryNew"));
            auto *BaseFactory = NewObject<UFactory>(GetTransientPackage(), FactoryClass);
            auto *Factory = static_cast<UNiagaraSystemFactoryNew *>(BaseFactory);
            Factory->EmittersToAddToNewSystem.Add(
                FVersionedNiagaraEmitter(Template, Template->GetExposedVersion().VersionGuid));
            System = Cast<UNiagaraSystem>(BaseFactory->FactoryCreateNew(
                UNiagaraSystem::StaticClass(), CreatePackage(*Path), FName(TEXT("NS_") + FString(Names[I])),
                RF_Public | RF_Standalone, nullptr, GWarn));
        }
        if (!System || System->GetEmitterHandles().Num() != 1)
            return TEXT("FAIL status emitter layout");
        auto &Handle = System->GetEmitterHandles()[0];
        auto *Data = Handle.GetEmitterData();
        Data->bLocalSpace = true;
        Data->FixedBounds = FBox(FVector(-180), FVector(180));
        FNiagaraVariable MaterialParameter(FNiagaraTypeDefinition(UMaterialInterface::StaticClass()),
                                           TEXT("User.FXMaterial"));
        System->GetExposedParameters().AddParameter(MaterialParameter, false);
        System->GetExposedParameters().SetUObject(M, MaterialParameter);
        bool SpriteFound = false;
        for (auto *R : Data->GetRenderers())
            if (auto *Sprite = Cast<UNiagaraSpriteRendererProperties>(R))
            {
                SpriteFound = true;
                Sprite->Material = M;
                Sprite->MaterialUserParamBinding.Parameter = MaterialParameter;
                FNiagaraVariable Size(FNiagaraTypeDefinition::GetVec2Def(), TEXT("User.VisualSize"));
                Size.SetValue(FVector2f(I == 0 ? 88.f : I == 1 ? 52.f : 80.f, I == 0 ? 150.f : I == 1 ? 52.f : 80.f));
                System->GetExposedParameters().AddParameter(Size, false);
                System->GetExposedParameters().SetParameterValue(Size.GetValue<FVector2f>(), Size, true);
                Sprite->SourceMode = ENiagaraRendererSourceDataMode::Emitter;
                Sprite->SpriteSizeBinding.Setup(FNiagaraVariableBase(Size.GetType(), Size.GetName()), Size,
                                                ENiagaraRendererSourceDataMode::Emitter);
                FNiagaraVariable Origin(FNiagaraTypeDefinition::GetPositionDef(), TEXT("User.VisualOffset"));
                Origin.SetValue(FNiagaraPosition(0, 0, 0));
                System->GetExposedParameters().AddParameter(Origin, false);
                System->GetExposedParameters().SetParameterValue(Origin.GetValue<FNiagaraPosition>(), Origin, true);
                Sprite->PositionBinding.Setup(FNiagaraVariableBase(Origin.GetType(), Origin.GetName()), Origin,
                                              ENiagaraRendererSourceDataMode::Emitter);
                Sprite->PostEditChange();
            }
        if (!SpriteFound)
            return TEXT("FAIL sprite renderer missing");
        System->RequestCompile(true);
        System->WaitForCompilationComplete(true, false);
        if (!SaveStatus(System))
            return TEXT("FAIL saving ") + Path;
        if (!System->IsReadyToRun())
            Report += TEXT("INFO saved Niagara asset for fresh-process compilation verification\n");
        Systems.Add(System);
        Report += TEXT("PASS authored material and Niagara system ") + Path + TEXT("\n");
    }
    auto *Manager = LoadObject<UBlueprint>(nullptr, TEXT("/Game/ShaderMats/ImpactParticleManager"));
    auto *Defaults = Manager->GeneratedClass->GetDefaultObject();
    auto *P = FindFProperty<FArrayProperty>(Defaults->GetClass(), TEXT("Effects"));
    FScriptArrayHelper Array(P, P->ContainerPtrToValuePtr<void>(Defaults));
    Array.Resize(FMath::Max(Array.Num(), 9));
    auto *Inner = CastFieldChecked<FObjectPropertyBase>(P->Inner);
    for (int I = 0; I < 3; ++I)
        Inner->SetObjectPropertyValue(Array.GetRawPtr(I + 6), Systems[I]);
    if (!SaveStatusBlueprint(Manager, Report))
        return Report;
    auto *Schema = GetDefault<UEdGraphSchema_K2>();
    auto *Player =
        LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter"));
    for (UEdGraph *G : Player->FunctionGraphs)
        if (G->GetName() == TEXT("ApplyMedkitHealing"))
        {
            const auto Nodes = G->Nodes;
            for (UEdGraphNode *N : Nodes)
            {
                FName Call;
                if (Cast<UK2Node_FunctionEntry>(N))
                    Call = TEXT("PrepareMedkitFeedback");
                if (auto *V = Cast<UK2Node_VariableSet>(N))
                    if (V->VariableReference.GetMemberName() == TEXT("CurrentHealth"))
                        Call = TEXT("ConfirmMedkitFeedback");
                if (!Call.IsNone())
                {
                    auto *Exec = N->FindPinChecked(UEdGraphSchema_K2::PN_Then);
                    if (!NextCall(Exec, Call))
                        SpliceStatus(Exec, StatusCall(G, Call));
                }
            }
        }
    if (!SaveStatusBlueprint(Player, Report))
        return Report;
    auto *Bridge =
        LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_PlayerBridge"));
    TArray<UEdGraph *> Graphs;
    Bridge->GetAllGraphs(Graphs);
    for (auto *G : Graphs)
    {
        const auto Nodes = G->Nodes;
        for (UEdGraphNode *N : Nodes)
            if (auto *V = Cast<UK2Node_VariableSet>(N))
                if (V->VariableReference.GetMemberName() == TEXT("StunRemaining"))
                {
                    auto *Exec = V->FindPinChecked(UEdGraphSchema_K2::PN_Then);
                    if (NextCall(Exec, TEXT("SyncStunVisual")))
                        continue;
                    auto *C = StatusCall(G, TEXT("SyncStunVisual"));
                    SpliceStatus(Exec, C);
                    Schema->TryCreateConnection(V->FindPinChecked(TEXT("Output_Get")),
                                                C->FindPinChecked(TEXT("Remaining")));
                    auto *Get = NewObject<UK2Node_VariableGet>(G);
                    G->AddNode(Get, false, false);
                    Get->CreateNewGuid();
                    Get->VariableReference.SetSelfMember(TEXT("Player"));
                    Get->AllocateDefaultPins();
                    Schema->TryCreateConnection(Get->FindPinChecked(TEXT("Player")), C->FindPinChecked(TEXT("Target")));
                }
    }
    if (!SaveStatusBlueprint(Bridge, Report))
        return Report;
    return Report;
#else
    return TEXT("Editor only");
#endif
}
