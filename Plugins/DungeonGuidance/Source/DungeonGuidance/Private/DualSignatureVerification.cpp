#include "SignatureAbilities.h"
#if WITH_EDITOR
#include "BountyHunter.h"
#include "Entertainer.h"
#include "AbilityHUD.h"
#include "RunFlow.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SaveGame.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
namespace DualSignatureTests
{
UObject* Object(UObject* O,FName N)
{
    auto* P=O?FindFProperty<FObjectPropertyBase>(O->GetClass(),N):nullptr;
    return P?P->GetObjectPropertyValue_InContainer(O):nullptr;
}
void IDs(UObject* Save,const TArray<FName>& Values)
{
    auto* P=FindFProperty<FArrayProperty>(Save->GetClass(),TEXT("UnlockedSkillNodeIDs"));
    FScriptArrayHelper A(P,P->ContainerPtrToValuePtr<void>(Save));A.EmptyValues();
    for(auto N:Values)CastFieldChecked<FNameProperty>(P->Inner)->SetPropertyValue(A.GetRawPtr(A.AddValue()),N);
}
void Name(UObject* O,FName Property,FName Value)
{
    FindFProperty<FNameProperty>(O->GetClass(),Property)->SetPropertyValue_InContainer(O,Value);
}
}
#endif
FString USignatureAbilityLibrary::RunDualSignatureChecks()
{
    FString Report;
#if WITH_EDITOR
    using namespace DualSignatureTests;
    int32 Failures=0;
    auto Check=[&](bool B,const FString& Label){Report+=(B?TEXT("PASS "):TEXT("FAIL "))+Label+TEXT("\n");if(!B)++Failures;};
    auto* BSettings=LoadObject<UBountyHunterSettings>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DA_BountyHunterSettings"));
    auto* ESettings=LoadObject<UEntertainerSettings>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DA_EntertainerSettings"));
    auto* BTable=LoadObject<UDataTable>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DT_BountyHunterUpgrades"));
    auto* ETable=LoadObject<UDataTable>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DT_EntertainerUpgrades"));
    const TArray<FName> Roots={TEXT("BountyHunter_Unlock"),TEXT("Entertainer_Unlock")};
    TArray<FName> Both=Roots;Both.Add(TEXT("BountyHunter_Special"));Both.Add(TEXT("Entertainer_Special"));
    for(int32 Mask=0;Mask<4;++Mask)
    {
        auto Unlocked=Roots;
        if(Mask&1)Unlocked.Add(TEXT("BountyHunter_Special"));
        if(Mask&2)Unlocked.Add(TEXT("Entertainer_Special"));
        for(FName Equipped:{FName(TEXT("BountyHunter")),FName(TEXT("Entertainer")),FName(),FName(TEXT("BaseTree"))})
        {
            const auto B=UBountyHunterComponent::CalculateStats(BSettings,BTable,Unlocked,Equipped==TEXT("BountyHunter"));
            const auto E=UEntertainerComponent::CalculateStats(ESettings,ETable,Unlocked,Equipped==TEXT("Entertainer"));
            Check(B.Equipped==(Mask==3||Equipped==TEXT("BountyHunter"))&&E.Equipped==(Mask==3||Equipped==TEXT("Entertainer")),FString::Printf(TEXT("Mastery combination %d with selected tree %s enables exactly the intended abilities"),Mask,*Equipped.ToString()));
        }
    }
    Check(!CanUseBothSignatures({TEXT("BountyHunter_Special"),TEXT("Entertainer_Special")}),TEXT("Masteries do not bypass the base signature unlocks"));
    auto* GIClass=LoadClass<UGameInstance>(nullptr,TEXT("/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C"));
    auto* GI=NewObject<UGameInstance>(GEngine,GIClass);
    const FString Slot=TEXT("Codex_DualSignatures_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FindFProperty<FStrProperty>(GIClass,TEXT("Slot Name"))->SetPropertyValue_InContainer(GI,Slot);
    GI->InitializeStandalone(TEXT("DualSignatureVerification"));auto* World=GI->GetWorld();
    World->GetWorldSettings()->DefaultGameMode=AGameModeBase::StaticClass();World->SetGameMode(FURL());World->InitializeActorsForPlay(FURL());World->BeginPlay();World->SetBegunPlay(true);
    auto* Save=Object(GI,TEXT("SaveGameRef"));
    auto* Local=NewObject<ULocalPlayer>(GEngine);GI->AddLocalPlayer(Local,FPlatformUserId::CreateFromInternalId(0));
    auto* PC=World->SpawnActor<APlayerController>();PC->SetPlayer(Local);PC->SetPlayerState(World->SpawnActor<APlayerState>());
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero=World->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr,TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C")),FVector(0,0,96),FRotator::ZeroRotator,Spawn);PC->Possess(Hero);
    auto* Gun=Hero->FindComponentByClass<UBountyHunterComponent>();auto* Show=Hero->FindComponentByClass<UEntertainerComponent>();
    Check(Gun&&Show,TEXT("Real player has both signature components"));
    if(Gun&&Show)
    {
        IDs(Save,Both);Name(Save,TEXT("EquippedSkillTree"),TEXT("Entertainer"));Gun->RefreshUpgrades();Show->RefreshUpgrades();
        Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Check(Gun->Stats.Equipped&&Show->Stats.Equipped,TEXT("Both real components activate while Entertainer is selected"));
        Check(Gun->TryFire(),TEXT("Real Bounty Hunter firing starts without switching away from Entertainer"));Gun->CancelGunAction();
        Name(Save,TEXT("EquippedSkillTree"),TEXT("BountyHunter"));Gun->RefreshUpgrades();Show->RefreshUpgrades();Show->ResetRun();Show->Score(TEXT("Kill"),TEXT("Melee"),20);
        Check(Show->Combo>0&&Show->Stats.Equipped&&Gun->Stats.Equipped,TEXT("Real Entertainer earns usable combo while Bounty Hunter is selected"));
        auto* Bar=CreateWidget<UAbilityHUDWidget>(PC);Show->Combo=Show->Stats.Cost;Bar->RefreshState();
        bool GunReady=false,SnapReady=false;
        for(const auto& Entry:Bar->Entries){if(Entry.Symbol==EAbilityHUDSymbol::Gun)GunReady=Entry.Filled;if(Entry.Symbol==EAbilityHUDSymbol::Snap)SnapReady=Entry.Filled;}
        Check(GunReady&&SnapReady,TEXT("Both signature HUD entries are ready together"));
        auto* Tree=CreateWidget<UUserWidget>(PC,LoadClass<UUserWidget>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/WBP_SkillTree.WBP_SkillTree_C")));
        FindFProperty<FObjectPropertyBase>(Tree->GetClass(),TEXT("SaveGameRef"))->SetObjectPropertyValue_InContainer(Tree,Save);
        for(FName Current:{FName(TEXT("BountyHunter")),FName(TEXT("Entertainer"))})
        {
            Name(Tree,TEXT("CurrentLoadedTree"),Current);URunFlowLibrary::RefreshTreeEquipState(Tree);
            auto* Label=Cast<UTextBlock>(Tree->GetWidgetFromName(TEXT("Txt_TreeActive")));
            Check(Label&&Label->GetText().ToString()==TEXT("Both Active")&&Label->GetVisibility()==ESlateVisibility::HitTestInvisible,Current.ToString()+TEXT(" tree correctly reports Both Active"));
            Check(Tree->GetWidgetFromName(TEXT("Btn_Equipp"))->GetVisibility()==ESlateVisibility::Collapsed,TEXT("Dual mastery hides the redundant Equip button"));
        }
        Check(UGameplayStatics::SaveGameToSlot(CastChecked<USaveGame>(Save),Slot,0),TEXT("Dual mastery saves through the normal SaveGame format"));
        auto* Loaded=UGameplayStatics::LoadGameFromSlot(Slot,0);
        Check(SaveAllowsBoth(Loaded),TEXT("Both mastery purchases survive save/reload"));
        FindFProperty<FObjectPropertyBase>(GIClass,TEXT("SaveGameRef"))->SetObjectPropertyValue_InContainer(GI,Loaded);
        Gun->RefreshUpgrades();Show->RefreshUpgrades();Check(Gun->Stats.Equipped&&Show->Stats.Equipped,TEXT("Both real ability components remain active after reload"));
        for(FName Removed:{FName(TEXT("BountyHunter_Special")),FName(TEXT("Entertainer_Special"))})
        {
            auto Remaining=Both;Remaining.Remove(Removed);IDs(Loaded,Remaining);Name(Loaded,TEXT("EquippedSkillTree"),TEXT("Entertainer"));Gun->RefreshUpgrades();Show->RefreshUpgrades();
            Check(!Gun->Stats.Equipped&&Show->Stats.Equipped,Removed.ToString()+TEXT(" removal restores single-tree gating"));
        }
        IDs(Loaded,Both);Gun->RefreshUpgrades();Gun->RefillBullets();Check(Gun->TryFire(),TEXT("Dual mastery can be regained and start a real gun action"));
        IDs(Loaded,Roots);Gun->RefreshUpgrades();Check(!Gun->bWindingUp&&!Gun->Stats.Equipped,TEXT("Losing dual mastery safely cancels an unequipped pending gun action"));
    }
    Hero->Destroy();PC->Destroy();GI->Shutdown();World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    Check(UGameplayStatics::DeleteGameInSlot(Slot,0),TEXT("Only the isolated dual-mastery test save is removed"));
    Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failures);
#else
    Report=TEXT("Editor only");
#endif
    return Report;
}
