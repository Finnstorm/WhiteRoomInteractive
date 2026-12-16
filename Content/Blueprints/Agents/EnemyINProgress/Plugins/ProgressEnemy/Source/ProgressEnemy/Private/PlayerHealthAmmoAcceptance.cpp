#include "ProgressEnemyCombatAcceptance.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyReflection.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HighResScreenshot.h"
using namespace ProgressEnemyReflection;
namespace HealthAmmoAcceptance
{
double Stat(UObject* O,FName Name)
{
    auto* S=FindFProperty<FStructProperty>(O->GetClass(),TEXT("Stats"));
    auto* P=FindFProperty<FNumericProperty>(S->Struct,Name);
    return P?P->GetSignedIntPropertyValue(P->ContainerPtrToValuePtr<void>(S->ContainerPtrToValuePtr<void>(O))):0;
}
void Configure(UObject* Save,UObject* Hunter,bool Refund,bool Equipped)
{
    auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DT_BountyHunterUpgrades"));
    auto* IDs=FindFProperty<FArrayProperty>(Save->GetClass(),TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper A(IDs,IDs->ContainerPtrToValuePtr<void>(Save));A.EmptyValues();
    for(const auto& Row:Table->GetRowMap())
    {
        auto* Unlock=FindFProperty<FBoolProperty>(Table->GetRowStruct(),TEXT("UnlockGun"));
        auto* Refill=FindFProperty<FBoolProperty>(Table->GetRowStruct(),TEXT("UnlockKillRefund"));
        auto* Extra=FindFProperty<FIntProperty>(Table->GetRowStruct(),TEXT("ExtraBullets"));
        if((Unlock&&Unlock->GetPropertyValue_InContainer(Row.Value))||(Refund&&Refill&&Refill->GetPropertyValue_InContainer(Row.Value))||(Extra&&Extra->GetPropertyValue_InContainer(Row.Value)>0))
            CastFieldChecked<FNameProperty>(IDs->Inner)->SetPropertyValue(A.GetRawPtr(A.AddValue()),Row.Key);
    }
    FindFProperty<FNameProperty>(Save->GetClass(),TEXT("EquippedSkillTree"))->SetPropertyValue_InContainer(Save,Equipped?TEXT("BountyHunter"):TEXT("Entertainer"));
    Call(Hunter,TEXT("RefreshUpgrades"));
}
void BeginFinish(ACharacter* E,ACharacter* Hero)
{
    Call(E,TEXT("BeginFinisher"),[&](UFunction* F,uint8* P){auto* O=FindFProperty<FObjectPropertyBase>(F,TEXT("Player"));if(!O)O=FindFProperty<FObjectPropertyBase>(F,TEXT("PlayerActor"));O->SetObjectPropertyValue_InContainer(P,Hero);});
}
}
void AProgressEnemyCombatAcceptance::StartHealthAmmoStage()
{
    using namespace HealthAmmoAcceptance;
    ++Stage;StageTime=0;KillDone=DuplicateDone=false;
    if(Stage>=15){Finish();return;}
    auto* H=Object(Hero,TEXT("AC_PlayerHealth"));
    auto Param=[&](FName Function,FName Parameter,double Value){Call(H,Function,[&](UFunction* F,uint8* P){ParamNumber(F,P,Parameter,Value);});};
    if(Stage==0)
    {
        CSV=TEXT("Family,Stage,Event,PlayerHP,HealthFill,Ammo\n");
        for(auto E:Enemies)if(E)E->Destroy();Enemies.Empty();
        Hunter=Hero->GetComponentByClass(LoadClass<UActorComponent>(nullptr,TEXT("/Script/DungeonGuidance.BountyHunterComponent")));
        Check(Hunter!=nullptr,TEXT("Actual player has Bounty Hunter component"));if(!Hunter){Finish();return;}
        SetNumber(H,TEXT("MaxHealth"),100);SetNumber(H,TEXT("CurrentHealth"),100);
        SetBool(Hero,TEXT("FinisherActive"),false);
        auto* L=LoadClass<UObject>(nullptr,TEXT("/Script/DungeonGuidance.PlayerHealthPresentationLibrary"));
        Call(L->GetDefaultObject(),TEXT("RefreshPlayerHealth"),[&](UFunction* F,uint8* P){FindFProperty<FObjectPropertyBase>(F,TEXT("Player"))->SetObjectPropertyValue_InContainer(P,Hero);});
    }
    if(Stage==1)Param(TEXT("ProcessDamage"),TEXT("DamageAmount"),80);
    if(Stage==2)Param(TEXT("Heal"),TEXT("HealAmount"),20);
    if(Stage==3){SetNumber(Hero,TEXT("MedkitHealFraction"),.3);Call(Hero,TEXT("ApplyMedkitHealing"));}
    if(Stage==4)Param(TEXT("ProcessDamage"),TEXT("DamageAmount"),60);
    if(Stage==5)Param(TEXT("Heal"),TEXT("HealAmount"),10000);
    if(Stage<6)
    {
        auto* HUD=Object(Hero,TEXT("Hud"));auto* Bar=Cast<UImage>(Object(HUD,TEXT("Image")));
        Check(Bar!=nullptr,TEXT("Actual HUD health image exists"));
        const double Expected[]={1,.2,.4,.7,.1,1};
        Check(FMath::IsNearlyEqual(Number(H,TEXT("CurrentHealth")),100*Expected[Stage],.01),FString::Printf(TEXT("Health stage %d reaches expected HP %.0f"),Stage,100*Expected[Stage]));
        Check(Bar&&FMath::IsNearlyEqual(Bar->GetRenderTransform().Scale.X,Expected[Stage],.001),FString::Printf(TEXT("Health stage %d immediately updates HUD fill to %.2f"),Stage,Expected[Stage]));
        if(Bar)
        {
            const auto C=Bar->GetColorAndOpacity();const bool Green=Expected[Stage]>.75,Red=Expected[Stage]<=.25;
            Check(Green?(C.G>.9&&C.R<.1):Red?(C.R>.9&&C.G<.1):(C.R>.9&&C.G>.2),FString::Printf(TEXT("Health stage %d immediately updates HUD tint"),Stage));
        }
        Heading->SetText(FText::FromString(FString::Printf(TEXT("Health / HUD stage %d | HP %.0f"),Stage,Number(H,TEXT("CurrentHealth")))));
        return;
    }
    const int32 Case=Stage-6;
    if(HealthAmmoTarget)HealthAmmoTarget->Destroy();
    auto* Save=Object(GetGameInstance(),TEXT("SaveGameRef"));
    Configure(Save,Hunter,Case!=1,Case!=8);
    SetNumber(Hunter,TEXT("Bullets"),Case==7?Stat(Hunter,TEXT("MaxBullets")):0);
    const FString RoleName=Case==2?TEXT("Brawler"):Case==3?TEXT("Bruiser"):TEXT("Guard");
    const FString BP=(BlueprintFamily?TEXT("BP_Enemy_"):TEXT("BP_ProgressEnemy_"))+RoleName;
    const FString Path=TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/")+BP+TEXT(".")+BP+TEXT("_C");
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    HealthAmmoTarget=GetWorld()->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr,*Path),FVector(0,0,96),FRotator::ZeroRotator,Spawn);
    Check(HealthAmmoTarget!=nullptr,FString::Printf(TEXT("Ammo case %d production %s spawns"),Case,*RoleName));
    if(!HealthAmmoTarget){Finish();return;}
    HealthAmmoTarget->GetCharacterMovement()->DisableMovement();HealthAmmoTarget->GetCharacterMovement()->SetComponentTickEnabled(false);HealthAmmoTarget->SetActorTickEnabled(false);
    Hero->SetActorLocation(FVector(180,0,96));Hero->SetActorRotation(FRotator(0,180,0));Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    ComboBefore=Number(Hunter,TEXT("Bullets"));
    if(Case==6)
    {
        auto* E=HealthAmmoTarget.Get();
        if(auto* N=Cast<AProgressEnemyCharacter>(E)){N->CurrentHealth=N->MaximumHealth*.2f;N->HandleHealthEvent(N->EnemyHealth,TEXT("FinisherVis"),0,0);}
        else{auto* EH=Object(E,TEXT("Health"));SetNumber(EH,TEXT("CurrentHealth"),Number(EH,TEXT("MaximumHealth"))*.2);Call(E,TEXT("UpdatePresentation"));}
        E->SetActorTickEnabled(true);BeginFinish(E,Hero);
    }
    else if(Case==5)
    {
        auto* E=HealthAmmoTarget.Get();
        if(auto* N=Cast<AProgressEnemyCharacter>(E))N->CurrentHealth=1;else SetNumber(Object(E,TEXT("Health")),TEXT("CurrentHealth"),1);
        FHitResult Hit(E,E->GetCapsuleComponent(),E->GetActorLocation(),FVector::ForwardVector);
        Call(Hunter,TEXT("ResolveImpact"),[&](UFunction* F,uint8* P){
            auto* Impact=FindFProperty<FStructProperty>(F,TEXT("Impact"));Impact->CopyCompleteValue(Impact->ContainerPtrToValuePtr<void>(P),&Hit);
            auto* Fired=FindFProperty<FStructProperty>(F,TEXT("FiredStats"));auto* Stats=FindFProperty<FStructProperty>(Hunter->GetClass(),TEXT("Stats"));Fired->CopyCompleteValue(Fired->ContainerPtrToValuePtr<void>(P),Stats->ContainerPtrToValuePtr<void>(Hunter));
        });
    }
    else Punch(HealthAmmoTarget,Case==0?1:10000);
    const bool Earns=Case>=4&&Case<=7;
    const double Expected=Earns?FMath::Min(ComboBefore+1,double(Stat(Hunter,TEXT("MaxBullets")))):ComboBefore;
    PlayerBefore=Expected;
    if(Case!=6)Check(Number(Hunter,TEXT("Bullets"))==Expected,FString::Printf(TEXT("Ammo case %d changes %.0f → %.0f; expected %.0f"),Case,ComboBefore,Number(Hunter,TEXT("Bullets")),Expected));
    Heading->SetText(FText::FromString(FString::Printf(TEXT("Ammo case %d | %s"),Case,*RoleName)));
}
void AProgressEnemyCombatAcceptance::TickHealthAmmoStage()
{
    if(Stage<6)
    {
        if(!KillDone&&StageTime>=.2f)
        {
            KillDone=true;FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Health_%d.png"),Stage),true,false);
            auto* Bar=Cast<UImage>(Object(Object(Hero,TEXT("Hud")),TEXT("Image")));
            CSV+=FString::Printf(TEXT("%s,%d,HEALTH,%.2f,%.3f,%.0f\n"),BlueprintFamily?TEXT("Blueprint"):TEXT("Native"),Stage,Health(Hero),Bar?Bar->GetRenderTransform().Scale.X:-1,Number(Hunter,TEXT("Bullets")));
        }
        if(StageTime>=.65f){StartHealthAmmoStage();return;}
        return;
    }
    const int32 Case=Stage-6;const float Duration=Case==6?4.1f:.6f;
    if(StageTime<Duration)return;
    if(Case==6)Check(Health(HealthAmmoTarget)<=0&&Number(Hunter,TEXT("Bullets"))==PlayerBefore,TEXT("Finisher kill refunds exactly one bullet"));
    if(Case!=0)
    {
        Check(Health(HealthAmmoTarget)<=0,TEXT("Ammo reward follows an actual enemy death"));
        const double Before=Number(Hunter,TEXT("Bullets"));
        auto* L=LoadClass<UObject>(nullptr,TEXT("/Script/DungeonGuidance.EntertainerCombatEvents"));
        Call(L->GetDefaultObject(),TEXT("EnemyKilled"),[&](UFunction* F,uint8* P){FindFProperty<FObjectPropertyBase>(F,TEXT("Enemy"))->SetObjectPropertyValue_InContainer(P,HealthAmmoTarget);});
        Check(Number(Hunter,TEXT("Bullets"))==Before,TEXT("Duplicate death does not refund another bullet"));
    }
    CSV+=FString::Printf(TEXT("%s,%d,AMMO,%.2f,0,%.0f\n"),BlueprintFamily?TEXT("Blueprint"):TEXT("Native"),Stage,Health(Hero),Number(Hunter,TEXT("Bullets")));
    StartHealthAmmoStage();
}
#endif
