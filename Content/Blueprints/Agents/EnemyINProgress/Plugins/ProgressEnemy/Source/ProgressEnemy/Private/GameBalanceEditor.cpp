#include "GameBalanceEditorLibrary.h"
#if WITH_EDITOR
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/DataTable.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "PropertyEditorModule.h"
#include "IDetailsView.h"
#include "PropertyEditorDelegates.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "ToolMenus.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

namespace GameBalance
{
const FName TabId(TEXT("WhiteRoomGameBalance"));
FDelegateHandle MenuStartupHandle;
const FString Player(TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter"));
const FString Enemy(TEXT("/Game/Blueprints/Agents/EnemyINProgress/"));
const FString Abilities(TEXT("/Game/Blueprints/Ability-Tree/"));
enum class ESource { Defaults, Component, Asset, Settings, HitProfiles };
struct FPage
{
    FString Title, Path, Help, Component;
    ESource Source;
    TSet<FName> Properties;
};
TArray<FPage> Pages()
{
    TArray<FPage> R;
    auto Add=[&](const TCHAR* Title,const FString& Path,ESource Source,const TCHAR* Help,const TCHAR* Component=TEXT(""),const TCHAR* Names=TEXT(""))
    {
        FPage P{Title,Path,Help,Component,Source,{}};
        TArray<FString> Fields; FString(Names).ParseIntoArray(Fields,TEXT(","),true);
        for(const FString& Field:Fields)P.Properties.Add(FName(*Field));
        R.Add(MoveTemp(P));
    };
    Add(TEXT("Player | Interaction and fallback values"),Player,ESource::Defaults,
        TEXT("Base character tuning. Purchased movement, dash and medkit upgrades are applied by the ability-tree settings below. Edit between play sessions, then Save / Compile. Existing placed actors can override class defaults."),TEXT(""),
        TEXT("Walkspeed,InteractDist,ThrowForce,MedkitHealFraction,DashStrength,DashCooldownSeconds,PickupReach,PickupCapsuleRadius,PickupCapsuleHalfHeight,DropForwardDistance,DropBelowHeldDistance,DropEyeClearance,FinisherGraceSeconds"));
    Add(TEXT("Player | Health"),Player,ESource::Component,TEXT("The health component template actually attached to the player. Max Health is the starting maximum, not the current runtime health."),TEXT("AC_PlayerHealth"),TEXT("MaxHealth,DeathMenuDelay"));
    Add(TEXT("Player | Melee and block"),Player,ESource::Component,
        TEXT("Charge timing and damage multipliers, guard recovery and cooldowns. Block upgrades can replace the base guard values; use Ability-tree effects for those tiers. Individual punch damage and traces are under Player hit profiles."),TEXT("AC_CombatSystem"),
        TEXT("AttackSpeed,DMGMult,BaseBlockCooldown,BlockHitRecoveryDelay,BlockDamageReduction,MaxBlockHits,MaxChargeTime,MaxChargeDamageMultiplier,ChargeReleaseOffsets"));
    Add(TEXT("Player | Jump and movement physics"),Player,ESource::Component,TEXT("Native Character Movement defaults. Walking and sprint speeds are managed by Walkspeed and the ability-tree movement settings, so Max Walk Speed is deliberately omitted here."),TEXT("CharacterMovement"),
        TEXT("JumpZVelocity,GravityScale,AirControl,MaxAcceleration,GroundFriction,BrakingDecelerationWalking,BrakingDecelerationFalling,FallingLateralFriction,BrakingFrictionFactor,MaxStepHeight,CrouchedHalfHeight"));
    Add(TEXT("Player | Temporary stat effects"),Player,ESource::Component,TEXT("Stat-effect caps on the component attached to the player. Current multipliers and runtime timers are hidden."),TEXT("BP_StatComponent"),TEXT("BaseMoveSpeed,MaxMoveSpeedMult,MaxAttackDMGMult,MaxAttackSPDMult"));
    Add(TEXT("Player | Insanity"),TEXT("/Game/ShaderMats/Sanity"),ESource::Defaults,TEXT("Insanity stack capacity and decay timer. A Sanity actor placed in a level can override these defaults."),TEXT(""),TEXT("MaxSanity,MaxTimer"));
    for(const TCHAR* Name:{TEXT("AM_PunchL"),TEXT("AM_ElbowR"),TEXT("AM_UppercutL"),TEXT("AM_PunchR")})
        Add(*(FString(TEXT("Player hit profiles | "))+Name),FString(TEXT("/Game/Blueprints/Agents/Player-Agent/Animations/Combat/"))+Name,ESource::HitProfiles,
            TEXT("Actual active-frame notify settings: per-punch damage and trace dimensions. Attack Profile is the advanced socket trace; SAttack Profile is the simple trace. Use Open Source for the contact timing window."),TEXT(""),TEXT("AttackProfile,SAttackProfile"));
    Add(TEXT("Player | Movement, dash, healing and guard"),Abilities+TEXT("DA_AbilityTreeSettings"),ESource::Asset,TEXT("Authoritative per-tier block, medkit, health, movement, sprint and dash effects. These can override character/component fallback values. Use this page first when balancing those systems."));
    Add(TEXT("Abilities | Bounty Hunter"),Abilities+TEXT("DA_BountyHunterSettings"),ESource::Asset,TEXT("Gun base damage, ammo, cooldown, projectile, stun and explosion tuning. Tree upgrade bonuses are added on top."));
    Add(TEXT("Abilities | Entertainer"),Abilities+TEXT("DA_EntertainerSettings"),ESource::Asset,TEXT("Combo scoring/decay, snap cost/cooldown/range, fright and multi-target defaults. Tree upgrade bonuses are added on top."));
    Add(TEXT("Tables | Skill costs and prerequisites"),Abilities+TEXT("DT_SkillTreeNodes"),ESource::Asset,TEXT("Open Source to edit table rows: Cost, prerequisites, description and layout. Early costs currently match roughly 3-5 kills at the default kill reward."));
    Add(TEXT("Tables | Bounty Hunter upgrades"),Abilities+TEXT("DT_BountyHunterUpgrades"),ESource::Asset,TEXT("Open Source to edit per-node gun upgrade effects. Row names must continue matching the skill-node IDs."));
    Add(TEXT("Tables | Entertainer upgrades"),Abilities+TEXT("DT_EntertainerUpgrades"),ESource::Asset,TEXT("Open Source to edit per-node snap and combo upgrade effects. Row names must continue matching the skill-node IDs."));
    Add(TEXT("Enemies | Shared defaults"),Enemy+TEXT("BP_ProgressEnemy"),ESource::Defaults,TEXT("Shared native enemy base: health, damage, scaling per level, senses, movement, attack timing, block and taser. Archetypes below inherit these unless they have an override. Difficulty presets and skill scaling are applied on top."));
    for(const TCHAR* Name:{TEXT("Brawler"),TEXT("Bruiser"),TEXT("Guard")})
        Add(*(FString(TEXT("Enemies | "))+Name),Enemy+TEXT("Archetypes/BP_ProgressEnemy_")+Name,ESource::Defaults,TEXT("Production enemy archetype defaults. Reset an overridden property to inherit the parent value. Changes affect new spawns; run difficulty and purchased-node levels are applied afterward."));
    Add(TEXT("Enemies | Finisher threshold"),TEXT("/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth"),ESource::Defaults,TEXT("Shared enemy finisher health fraction: 0.3 means available below 30% health. Native enemies obtain this from their health component."),TEXT(""),TEXT("FinisherThreshhold,DeathDelay"));
    Add(TEXT("Enemies | Spawner"),Enemy+TEXT("BP_ProgressEnemySpawner"),ESource::Defaults,TEXT("Spawner defaults and archetype selection. Run presets override Maximum Alive and room counts in the procedural dungeon; edit those on Rewards and run difficulty."),TEXT(""),TEXT("EnemyClass,bUseSpawnMix,SpawnMix,bAutoSpawn,bWaitForProceduralMap,bSpawnAroundSpawner,MinimumPerRoom,MaximumPerRoom,MaximumAlive,MinimumPlayerDistance,MinimumEnemySeparation,RoomSpawnRadius,AttemptsPerEnemy,SpawnBudgetPerTick,Seed,bSkipPlayerSpawnRoom"));
    Add(TEXT("Progression | Rewards and run difficulty"),TEXT("/Script/DungeonGuidance.RunBalanceSettings"),ESource::Settings,TEXT("Points awarded per kill/key/run and Easy/Normal/Hard/Adaptive enemy multipliers and population limits. Save writes Config/DefaultGame.ini. Start a new play session to apply a changed preset."));
    Add(TEXT("Progression | Skill-to-enemy scaling"),TEXT("/Script/DungeonGuidance.EnemySkillScalingSettings"),ESource::Settings,TEXT("Each purchased node contributes to the matching enemy stat only. Edit node contributions and the maximum level. Save writes Config/DefaultGame.ini."));
    // Lead with the authoritative settings rather than the character's fallback values.
    const int32 Core=R.IndexOfByPredicate([](const FPage& Page){return Page.Path==Abilities+TEXT("DA_AbilityTreeSettings");});
    FPage First=R[Core];R.RemoveAt(Core);R.Insert(MoveTemp(First),0);
    return R;
}
struct FResolved
{
    UObject* Asset=nullptr;
    TArray<UObject*> Objects;
    FString Error;
};
FResolved Resolve(const FPage& Page)
{
    FResolved R;
    if(Page.Source==ESource::Settings)
    {
        UClass* Class=LoadObject<UClass>(nullptr,*Page.Path);
        R.Asset=Class?Class->GetDefaultObject():nullptr;
    }
    else R.Asset=LoadObject<UObject>(nullptr,*Page.Path);
    if(!R.Asset){R.Error=TEXT("Missing source: ")+Page.Path;return R;}
    if(Page.Source==ESource::Defaults||Page.Source==ESource::Component)
    {
        auto* BP=Cast<UBlueprint>(R.Asset);
        if(!BP||!BP->GeneratedClass){R.Error=TEXT("Blueprint has no generated class");return R;}
        UObject* Target=BP->GeneratedClass->GetDefaultObject();
        if(Page.Source==ESource::Component)
        {
            if(Page.Component==TEXT("CharacterMovement"))
                Target=CastChecked<ACharacter>(Target)->GetCharacterMovement();
            else
            {
                Target=nullptr;
                if(BP->SimpleConstructionScript)
                    for(auto* Node:BP->SimpleConstructionScript->GetAllNodes())
                        if(Node->GetVariableName()==FName(*Page.Component))Target=Node->ComponentTemplate;
            }
        }
        if(Target)R.Objects.Add(Target);else R.Error=TEXT("Missing component template: ")+Page.Component;
    }
    else if(Page.Source==ESource::HitProfiles)
    {
        if(auto* Montage=Cast<UAnimMontage>(R.Asset))
            for(const auto& Event:Montage->Notifies)
            {
                if(Event.NotifyStateClass&&Event.NotifyStateClass->GetClass()->FindPropertyByName(TEXT("AttackProfile")))R.Objects.AddUnique(Event.NotifyStateClass.Get());
            }
        if(R.Objects.IsEmpty())R.Error=TEXT("No notify profiles found. Open Source to inspect this montage.");
    }
    else if(!Cast<UDataTable>(R.Asset))R.Objects.Add(R.Asset);
    return R;
}
bool Visible(const FPage& Page,const FProperty& Property)
{
    if(!Page.Properties.IsEmpty())return Page.Properties.Contains(Property.GetFName());
    if(Page.Source==ESource::Asset||Page.Source==ESource::Settings||Page.Source==ESource::HitProfiles)return Property.HasAnyPropertyFlags(CPF_Edit)&&!Property.HasAnyPropertyFlags(CPF_EditConst);
    const FString Category=Property.GetMetaData(TEXT("Category"));
    if(Page.Path.Contains(TEXT("BP_ProgressEnemy")))
        return Category.StartsWith(TEXT("Enemy|"))&&!Category.StartsWith(TEXT("Enemy|Runtime"))&&!Category.StartsWith(TEXT("Enemy|Components"))&&!Category.StartsWith(TEXT("Enemy|Presentation"))&&!Category.StartsWith(TEXT("Enemy|Events")) && !Property.HasAnyPropertyFlags(CPF_EditConst);
    // Stat effects: authored defaults only, excluding UObject/ActorComponent plumbing.
    return Property.GetOwnerClass()&&Property.GetOwnerClass()->ClassGeneratedBy && Property.HasAnyPropertyFlags(CPF_Edit) && !Property.HasAnyPropertyFlags(CPF_EditConst|CPF_DisableEditOnTemplate) &&
        (Property.IsA<FNumericProperty>()||Property.IsA<FBoolProperty>()||Property.IsA<FStructProperty>());
}

class SBalanceEditor : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SBalanceEditor){} SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        Catalog=Pages();
        FDetailsViewArgs Args;Args.bAllowSearch=true;Args.bHideSelectionTip=true;Args.bUpdatesFromSelection=false;Args.bLockable=false;Args.NameAreaSettings=FDetailsViewArgs::HideNameArea;Args.bForceHiddenPropertyVisibility=true;Args.bShowPropertyMatrixButton=false;
        Details=FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(Args);
        Details->SetDisableCustomDetailLayouts(true);
        Details->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateSP(this,&SBalanceEditor::IsVisible));
        Details->SetIsPropertyEditingEnabledDelegate(FIsPropertyEditingEnabled::CreateLambda([]{return GEditor&&!GEditor->PlayWorld;}));
        Details->OnFinishedChangingProperties().AddSP(this,&SBalanceEditor::Changed);
        TSharedRef<SVerticalBox> Nav=SNew(SVerticalBox);
        for(int32 I=0;I<Catalog.Num();++I)
            Nav->AddSlot().AutoHeight().Padding(2)[SNew(SButton).Text(FText::FromString(Catalog[I].Title)).OnClicked_Lambda([this,I]{Select(I);return FReply::Handled();})];
        ChildSlot[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(10)[SNew(STextBlock).Text(FText::FromString(TEXT("GAME BALANCE  |  Edit the source defaults, save, then start a new play session. Undo/Redo supported.")))]
            +SVerticalBox::Slot().FillHeight(1)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(320)[SNew(SScrollBox)+SScrollBox::Slot()[Nav]]]
                +SHorizontalBox::Slot().FillWidth(1).Padding(12)[SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(Title,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",18))]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(Help,STextBlock).AutoWrapText(true)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(Path,STextBlock).AutoWrapText(true)]
                    +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,8,8)[SNew(SButton).Text(FText::FromString(TEXT("Save / Compile this source"))).IsEnabled_Lambda([]{return GEditor&&!GEditor->PlayWorld;}).OnClicked(this,&SBalanceEditor::Save)]
                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,8,8)[SNew(SButton).Text(FText::FromString(TEXT("Open Source"))).OnClicked(this,&SBalanceEditor::Open)]
                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,8,8)[SNew(SButton).Text(FText::FromString(TEXT("Refresh"))).OnClicked_Lambda([this]{Select(Index);return FReply::Handled();})]]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(Status,STextBlock).AutoWrapText(true)]
                    +SVerticalBox::Slot().FillHeight(1)[Details.ToSharedRef()]]]];
        Select(0);
    }
private:
    TArray<FPage> Catalog;
    int32 Index=0;
    TStrongObjectPtr<UObject> Source;
    TSharedPtr<IDetailsView> Details;
    TSharedPtr<STextBlock> Title,Help,Path,Status;
    bool IsVisible(const FPropertyAndParent& P) const
    {
        const FProperty* Root=&P.Property;
        if(!P.ParentProperties.IsEmpty())Root=P.ParentProperties.Last();
        return Visible(Catalog[Index],*Root);
    }
    void Select(int32 Next)
    {
        Index=Next;
        const auto& P=Catalog[Index];auto R=Resolve(P);Source.Reset(R.Asset);
        Title->SetText(FText::FromString(P.Title));Help->SetText(FText::FromString(P.Help));Path->SetText(FText::FromString(P.Path));
        Status->SetText(FText::FromString(!R.Error.IsEmpty()?R.Error:Cast<UDataTable>(R.Asset)?TEXT("Use Open Source to edit the data table rows in Unreal's table editor."):TEXT("Editing original defaults. Runtime current-health, timers and references are hidden.")));
        Details->SetObjects(R.Objects,true);
    }
    void Changed(const FPropertyChangedEvent&)
    {
        if(!Source.IsValid())return;
        if(auto* BP=Cast<UBlueprint>(Source.Get()))FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
        else if(!Cast<UDeveloperSettings>(Source.Get()))Source->MarkPackageDirty();
        Status->SetText(FText::FromString(TEXT("Changed. Save / Compile this source to persist it. Start a new play session to test.")));
    }
    FReply Save()
    {
        if(!Source.IsValid()||GEditor->PlayWorld)return FReply::Handled();
        if(auto* Settings=Cast<UDeveloperSettings>(Source.Get()))
        {
            const bool Saved=Settings->TryUpdateDefaultConfigFile();
            Status->SetText(FText::FromString(Saved?TEXT("Saved to Config/DefaultGame.ini."):TEXT("Could not save config. Check file permissions.")));
            return FReply::Handled();
        }
        if(auto* BP=Cast<UBlueprint>(Source.Get()))
        {
            FCompilerResultsLog Results;FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&Results);
            if(Results.NumErrors){Status->SetText(FText::FromString(TEXT("Compile failed. Open Source and check Compiler Results; source was not saved.")));return FReply::Handled();}
        }
        UPackage* Package=Source->GetOutermost();
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        const bool Saved=UPackage::SavePackage(Package,Source.Get(),*FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension()),Args);
        Select(Index);
        Status->SetText(FText::FromString(Saved?TEXT("Compiled and saved. Changes apply to new play sessions / spawns."):TEXT("Could not save source. Check file permissions.")));
        return FReply::Handled();
    }
    FReply Open()
    {
        if(Source.IsValid()&&!Cast<UDeveloperSettings>(Source.Get()))GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Source.Get());
        return FReply::Handled();
    }
};
TSharedRef<SDockTab> Spawn(const FSpawnTabArgs&)
{
    return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SBalanceEditor)];
}
void RegisterMenus()
{
    FToolMenuOwnerScoped Owner(TabId);
    for(const FName MenuName:{FName(TEXT("LevelEditor.MainMenu.Window")),FName(TEXT("LevelEditor.MainMenu.Tools"))})
    {
        auto* Menu=UToolMenus::Get()->ExtendMenu(MenuName);
        Menu->FindOrAddSection(TEXT("GameBalance")).AddMenuEntry(TEXT("OpenGameBalance"),FText::FromString(TEXT("Game Balance")),FText::FromString(TEXT("Player, enemy, ability and progression balancing values")),FSlateIcon(),FUIAction(FExecuteAction::CreateStatic(&UGameBalanceEditorLibrary::OpenGameBalance)));
    }
}
} // namespace GameBalance
void RegisterGameBalanceEditor()
{
    FGlobalTabmanager::Get()->RegisterNomadTabSpawner(GameBalance::TabId,FOnSpawnTab::CreateStatic(&GameBalance::Spawn)).SetDisplayName(FText::FromString(TEXT("Game Balance"))).SetMenuType(ETabSpawnerMenuType::Hidden);
    GameBalance::MenuStartupHandle=UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&GameBalance::RegisterMenus));
}
void UnregisterGameBalanceEditor()
{
    UToolMenus::UnRegisterStartupCallback(GameBalance::MenuStartupHandle);
    UToolMenus::UnregisterOwner(GameBalance::TabId);
    FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(GameBalance::TabId);
}
#endif
void UGameBalanceEditorLibrary::OpenGameBalance()
{
#if WITH_EDITOR
    FGlobalTabmanager::Get()->TryInvokeTab(GameBalance::TabId);
#endif
}
FString UGameBalanceEditorLibrary::AuditBalanceSources()
{
    FString Report;
#if WITH_EDITOR
    int32 Failures=0;
    for(const auto& Page:GameBalance::Pages())
    {
        auto Resolved=GameBalance::Resolve(Page);
        const bool Valid=Resolved.Asset&&Resolved.Error.IsEmpty();
        if(!Valid)++Failures;
        Report+=(Valid?TEXT("PASS "):TEXT("FAIL "))+Page.Title+TEXT(" | ")+Page.Path+TEXT(" | ")+Resolved.Error+TEXT("\n");
        TSet<FName> Found;
        for(auto* Object:Resolved.Objects)
            for(TFieldIterator<FProperty> P(Object->GetClass());P;++P)
                if(GameBalance::Visible(Page,**P))
                {
                    FString Value;P->ExportText_InContainer(0,Value,Object,Object,Object,PPF_None);
                    Report+=TEXT("  ")+Object->GetName()+TEXT(".")+P->GetName()+TEXT(" = ")+Value+TEXT("\n");
                    Found.Add(P->GetFName());
                }
        for(FName Expected:Page.Properties)
            if(!Found.Contains(Expected)){++Failures;Report+=TEXT("FAIL Missing property ")+Expected.ToString()+TEXT("\n");}
        if(Found.IsEmpty()&&!Cast<UDataTable>(Resolved.Asset)){++Failures;Report+=TEXT("FAIL No balancing fields exposed\n");}
    }
    Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failures);
#endif
    return Report;
}
