#include "DualSignaturePlaytest.h"
#if WITH_EDITOR
#include "BountyHunter.h"
#include "Entertainer.h"
#include "SignatureAbilities.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HighResScreenshot.h"
#include "TimerManager.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
namespace DualPlaytest
{
FProperty* Field(const UStruct* S,const FString& Name){for(TFieldIterator<FProperty> P(S);P;++P)if(P->GetName()==Name||P->GetName().StartsWith(Name+TEXT("_")))return *P;return nullptr;}
UObject* Object(UObject* O,FName Name){auto* P=O?FindFProperty<FObjectPropertyBase>(O->GetClass(),Name):nullptr;return P?P->GetObjectPropertyValue_InContainer(O):nullptr;}
double Number(UObject* O,FName Name){auto* P=O?FindFProperty<FNumericProperty>(O->GetClass(),Name):nullptr;if(!P)return 0;auto* V=P->ContainerPtrToValuePtr<void>(O);return P->IsFloatingPoint()?P->GetFloatingPointPropertyValue(V):P->GetSignedIntPropertyValue(V);}
void Call(UObject* O,FName Name,TFunction<void(UFunction*,uint8*)> Fill={}){auto* F=O?O->FindFunction(Name):nullptr;if(!F)return;FStructOnScope Args(F);if(Fill)Fill(F,Args.GetStructMemory());O->ProcessEvent(F,Args.GetStructMemory());}
}
#endif
ADualSignaturePlaytest::ADualSignaturePlaytest(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostUpdateWork;}
void ADualSignaturePlaytest::BeginPlay(){Super::BeginPlay();
#if WITH_EDITOR
    FTimerHandle H;GetWorldTimerManager().SetTimer(H,this,&ADualSignaturePlaytest::Setup,1.f,false);
#endif
}
void ADualSignaturePlaytest::Setup()
{
#if WITH_EDITOR
    using namespace DualPlaytest;
    Folder=FPaths::ProjectSavedDir()/TEXT("DualAbilities/InGame");IFileManager::Get().MakeDirectory(*Folder,true);
    Report=TEXT("Rendered standalone dual-signature acceptance\n");
    CSV=TEXT("Case,Event,Time,Selected,GunUnlocked,GunActive,ShowUnlocked,ShowActive,Ammo,Combo,ShowCooldown,TargetHP,Projections\n");
    auto* GI=GetGameInstance();auto* Slot=FindFProperty<FStrProperty>(GI->GetClass(),TEXT("Slot Name"));
    if(!Slot||!Slot->GetPropertyValue_InContainer(GI).StartsWith(TEXT("Codex_EnemyFixSmoke_"))){Check(false,TEXT("Requires isolated test save"));Finish();return;}
    Controller=UGameplayStatics::GetPlayerController(this,0);Hero=Controller?Cast<ACharacter>(Controller->GetPawn()):nullptr;
    Gun=Hero?Hero->FindComponentByClass<UBountyHunterComponent>():nullptr;Show=Hero?Hero->FindComponentByClass<UEntertainerComponent>():nullptr;
    Check(Hero&&Gun&&Show,TEXT("Production player and real signature components available"));if(!Hero||!Gun||!Show){Finish();return;}
    for(TActorIterator<AActor> I(GetWorld());I;++I)if(I->ActorHasTag(TEXT("Enemy"))||I->GetClass()->GetName().Contains(TEXT("EnemySpawner")))I->Destroy();
    Hero->SetActorLocation(FVector(0,0,96));Hero->SetActorRotation(FRotator::ZeroRotator);Controller->SetControlRotation(FRotator::ZeroRotator);
    Hero->GetCharacterMovement()->StopMovementImmediately();Hero->GetCharacterMovement()->SetComponentTickEnabled(false);Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Controller->SetIgnoreLookInput(true);Controller->ResetIgnoreMoveInput();
    auto* Camera=GetWorld()->SpawnActor<ACameraActor>(FVector(0,0,160),FRotator::ZeroRotator);Camera->GetCameraComponent()->FieldOfView=80;Controller->SetViewTarget(Camera);
    auto* Wall=GetWorld()->SpawnActor<AStaticMeshActor>(FVector(490,0,170),FRotator::ZeroRotator);Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));Wall->SetActorScale3D(FVector(.2,8,4));Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);
    for(const TCHAR* Path:{TEXT("/Game/ShaderMats/3Dto2D/BP_ProjectionTargetPool.BP_ProjectionTargetPool_C"),TEXT("/Game/ShaderMats/3Dto2D/BP_FlattenCapturePool.BP_FlattenCapturePool_C")})
    {auto* C=LoadClass<AActor>(nullptr,Path);if(!UGameplayStatics::GetActorOfClass(this,C))GetWorld()->SpawnActor<AActor>(C);}
    int32 Rigs=0;for(TActorIterator<AActor> I(GetWorld());I;++I)if(I->FindComponentByClass<UEntertainerCaptureBridge>())++Rigs;
    Check(Rigs>0,TEXT("Production capture rigs spawned"));
    Heading=NewObject<UTextRenderComponent>(this);AddInstanceComponent(Heading);Heading->RegisterComponent();Heading->SetWorldLocation(FVector(460,0,270));Heading->SetWorldRotation(FRotator(0,180,0));Heading->SetHorizontalAlignment(EHTA_Center);Heading->SetWorldSize(15);
    Ready=true;NextCase();
#endif
}
void ADualSignaturePlaytest::Configure(int32 Mask,FName Equipped)
{
#if WITH_EDITOR
    using namespace DualPlaytest;
    auto* Save=Object(GetGameInstance(),TEXT("SaveGameRef"));auto* P=FindFProperty<FArrayProperty>(Save->GetClass(),TEXT("UnlockedSkillNodeIDs"));FScriptArrayHelper A(P,P->ContainerPtrToValuePtr<void>(Save));A.EmptyValues();
    auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/Blueprints/Ability-Tree/DT_SkillTreeNodes"));auto* Tree=CastField<FNameProperty>(Field(Table->GetRowStruct(),TEXT("TreeID")));auto* Cost=CastField<FIntProperty>(Field(Table->GetRowStruct(),TEXT("Cost")));
    if(!Tree||!Cost){Check(false,TEXT("Skill node row fields available"));Finish();return;}
    for(const auto& Row:Table->GetRowMap())
    {
        const FName ID=Tree->GetPropertyValue_InContainer(Row.Value);if(ID!=TEXT("BountyHunter")&&ID!=TEXT("Entertainer"))continue;
        if(Row.Key==TEXT("BountyHunter_Special")&&!(Mask&1))continue;if(Row.Key==TEXT("Entertainer_Special")&&!(Mask&2))continue;
        CastFieldChecked<FNameProperty>(P->Inner)->SetPropertyValue(A.GetRawPtr(A.AddValue()),Row.Key);
        Call(GetGameInstance(),TEXT("RecordSkillNodePurchase"),[&](UFunction* F,uint8* Data){FindFProperty<FNameProperty>(F,TEXT("NodeKey"))->SetPropertyValue_InContainer(Data,Row.Key);FindFProperty<FIntProperty>(F,TEXT("PaidCost"))->SetPropertyValue_InContainer(Data,Cost->GetPropertyValue_InContainer(Row.Value));});
    }
    FindFProperty<FNameProperty>(Save->GetClass(),TEXT("EquippedSkillTree"))->SetPropertyValue_InContainer(Save,Equipped);
    Selected=Equipped;Gun->RefreshUpgrades();Show->RefreshUpgrades();
#endif
}
void ADualSignaturePlaytest::SpawnTarget()
{
#if WITH_EDITOR
    if(IsValid(Target))Target->Destroy();
    FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Target=GetWorld()->SpawnActor<ACharacter>(LoadClass<ACharacter>(nullptr,TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/BP_ProgressEnemy_Brawler.BP_ProgressEnemy_Brawler_C")),FVector(350,0,96),FRotator(0,180,0),P);
    Target->GetCharacterMovement()->DisableMovement();Target->GetCharacterMovement()->SetComponentTickEnabled(false);Target->SetActorTickEnabled(false);HPBefore=Health();
#endif
}
void ADualSignaturePlaytest::NextCase()
{
#if WITH_EDITOR
    using namespace DualPlaytest;
    ++CaseIndex;Elapsed=0;GunTried=GunAccepted=GunChecked=SnapSpawned=SnapTried=SnapAccepted=SnapChecked=false;
    Show->Cancel();Gun->CancelGunAction();
    if(CaseIndex>=10){Finish();return;}
    // Independent cases restore purchased-node state and resources; nothing is changed mid-cast.
    const int32 Mask=CaseIndex<8?CaseIndex/2:3;const bool SelectGun=CaseIndex<8?(CaseIndex%2==1):(CaseIndex==9);
    Configure(Mask,SelectGun?FName(TEXT("BountyHunter")):FName(TEXT("Entertainer")));
    ExpectGun=SelectGun||Mask==3;ExpectSnap=!SelectGun||Mask==3;
    Title=FString::Printf(TEXT("Masteries %d | %s selected"),Mask,*Selected.ToString());
    if(CaseIndex>=8)
    {
        const FName Refunded=CaseIndex==8?TEXT("BountyHunter"):TEXT("Entertainer");
        Check(Gun->Stats.Equipped&&Show->Stats.Equipped,TEXT("Both abilities active before real refund"));
        Call(GetGameInstance(),TEXT("RefundSkillTree"),[&](UFunction* F,uint8* P){FindFProperty<FNameProperty>(F,TEXT("TreeID"))->SetPropertyValue_InContainer(P,Refunded);});
        Gun->RefreshUpgrades();Show->RefreshUpgrades();ExpectGun=CaseIndex==9;ExpectSnap=CaseIndex==8;
        auto* Save=Object(GetGameInstance(),TEXT("SaveGameRef"));
        Check(!USignatureAbilityLibrary::SaveAllowsBoth(Save),Refunded.ToString()+TEXT(" normal refund removes dual mastery"));
        Title=TEXT("Refunded ")+Refunded.ToString();
    }
    Gun->RefillBullets();Show->ResetRun();Show->CooldownRemaining=0;
    SpawnTarget();Check(Gun->Stats.Equipped==ExpectGun&&Show->Stats.Equipped==ExpectSnap,Title+TEXT(" equips exactly the expected abilities"));
    Heading->SetText(FText::FromString(Title));Record(TEXT("CASE_BEGIN"));
#endif
}
float ADualSignaturePlaytest::Health() const
{
#if WITH_EDITOR
    if(!IsValid(Target)||Target->IsActorBeingDestroyed())return 0;
    return DualPlaytest::Number(DualPlaytest::Object(Target,TEXT("EnemyHealth")),TEXT("CurrentHealth"));
#else
    return 0;
#endif
}
int32 ADualSignaturePlaytest::Projections() const
{
    int32 Count=0;
#if WITH_EDITOR
    for(TActorIterator<AActor> I(GetWorld());I;++I)if(I->GetClass()->GetName()==TEXT("BP_FlattenedProjection_C")&&DualPlaytest::Object(*I,TEXT("CapturedPose")))++Count;
#endif
    return Count;
}
void ADualSignaturePlaytest::Check(bool Passed,const FString& Description)
{
#if WITH_EDITOR
    Report+=(Passed?TEXT("PASS "):TEXT("FAIL "))+Description+TEXT("\n");if(!Passed)++Failures;UE_LOG(LogTemp,Display,TEXT("DUAL_PLAYTEST %s %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Description);
#endif
}
void ADualSignaturePlaytest::Record(const FString& Event)
{
#if WITH_EDITOR
    CSV+=FString::Printf(TEXT("%d,%s,%.3f,%s,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%d\n"),CaseIndex,*Event,Elapsed,*Selected.ToString(),Gun->Stats.Unlocked,Gun->Stats.Equipped,Show->Stats.Unlocked,Show->Stats.Equipped,Gun->Bullets,Show->Combo,Show->CooldownRemaining,Health(),Projections());
#endif
}
void ADualSignaturePlaytest::Tick(float Delta)
{
    Super::Tick(Delta);
#if WITH_EDITOR
    if(!Ready||Done)return;Elapsed+=Delta;
    if(!GunTried&&Elapsed>=.4f){GunTried=true;HPBefore=Health();AmmoBefore=Gun->Bullets;GunAccepted=Gun->TryFire();Check(GunAccepted==ExpectGun,Title+TEXT(" actual gun activation matches gate"));Record(TEXT("GUN_TRY"));}
    if(!GunChecked&&Elapsed>=1.8f)
    {
        GunChecked=true;Check(ExpectGun?(Gun->Bullets==AmmoBefore-1&&Health()<HPBefore):(Gun->Bullets==AmmoBefore&&Health()==HPBefore),Title+TEXT(" real projectile/ammo outcome matches gate"));Record(TEXT("GUN_RESULT"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Case_%02d_Gun.png"),CaseIndex),true,false);
    }
    if(!SnapSpawned&&Elapsed>=2.1f){SnapSpawned=true;SpawnTarget();Show->ResetRun();if(ExpectSnap)Show->Score(TEXT("Test readiness"),TEXT("Melee"),Show->Settings->Capacity);else Show->Combo=Show->Settings->Capacity;ProjectionBefore=Projections();}
    if(!SnapTried&&Elapsed>=2.5f)
    {
        SnapTried=true;ComboBefore=Show->Combo;HPBefore=Health();
        bool Surface=false;for(TActorIterator<AActor> I(GetWorld());I;++I)if(auto* B=I->FindComponentByClass<UEntertainerCaptureBridge>())Surface|=B->ValidateProjection(Target);
        Check(Surface,Title+TEXT(" real snap target has a valid projection surface"));
        SnapAccepted=Show->TryActivate();Check(SnapAccepted==ExpectSnap,Title+TEXT(" actual snap activation matches gate"));
        if(!ExpectSnap)Check(Show->Combo==ComboBefore&&Show->CooldownRemaining==0,Title+TEXT(" rejected snap spends no combo/cooldown"));Record(TEXT("SNAP_TRY"));
    }
    if(!SnapChecked&&Elapsed>=5.6f)
    {
        SnapChecked=true;
        Check(ExpectSnap?(Health()<=0&&Projections()>ProjectionBefore&&Show->CooldownRemaining>0):(Health()==HPBefore&&Projections()==ProjectionBefore),Title+TEXT(" real capture/decal/kill outcome matches gate"));Record(TEXT("SNAP_RESULT"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Case_%02d_Snap.png"),CaseIndex),true,false);
    }
    if(Elapsed>=6.f)NextCase();
#endif
}
void ADualSignaturePlaytest::Finish()
{
#if WITH_EDITOR
    Done=true;Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failures);IFileManager::Get().MakeDirectory(*Folder,true);FFileHelper::SaveStringToFile(Report,*(Folder/TEXT("Report.txt")));FFileHelper::SaveStringToFile(CSV,*(Folder/TEXT("Events.csv")));
    if(Heading)Heading->SetText(FText::FromString(FString::Printf(TEXT("Dual signatures: %s (%d failures)"),Failures?TEXT("FAILED"):TEXT("PASSED"),Failures)));
    UE_LOG(LogTemp,Display,TEXT("DUAL_SIGNATURE_GAME_COMPLETE failures=%d"),Failures);FScreenshotRequest::RequestScreenshot(Folder/TEXT("Result.png"),true,false);
    if(FParse::Param(FCommandLine::Get(),TEXT("DualSignaturePlaytestAutoExit"))){FTimerHandle H;GetWorldTimerManager().SetTimer(H,[]{FPlatformMisc::RequestExit(false);},2.f,false);}
#endif
}
