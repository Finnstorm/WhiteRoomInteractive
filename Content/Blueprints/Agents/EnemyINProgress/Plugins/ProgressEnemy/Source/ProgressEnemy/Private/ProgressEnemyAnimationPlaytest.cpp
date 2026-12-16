#include "ProgressEnemyAnimationPlaytest.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemySpawner.h"
#include "ProgressEnemyReflection.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Engine/StaticMesh.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HighResScreenshot.h"
#include "TimerManager.h"
#endif
AProgressEnemyAnimationPlaytest::AProgressEnemyAnimationPlaytest()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
}
void AProgressEnemyAnimationPlaytest::BeginPlay()
{
    Super::BeginPlay();
#if WITH_EDITOR
    FTimerHandle H;GetWorldTimerManager().SetTimer(H,this,&AProgressEnemyAnimationPlaytest::Setup,1.f,false);
#endif
}
void AProgressEnemyAnimationPlaytest::Setup()
{
#if WITH_EDITOR
    using namespace ProgressEnemyReflection;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);if(!PC)return;
    for(TActorIterator<AProgressEnemySpawner> It(GetWorld());It;++It)It->Destroy();
    for(TActorIterator<AProgressEnemyCharacter> It(GetWorld());It;++It)It->Destroy();
    Camera=GetWorld()->SpawnActor<ACameraActor>(FVector(460,-700,280),FRotator::ZeroRotator);
    Camera->SetActorRotation((FVector(45,0,95)-Camera->GetActorLocation()).Rotation());Camera->GetCameraComponent()->FieldOfView=65;
    PC->SetViewTarget(Camera);PC->SetIgnoreLookInput(true);PC->SetIgnoreMoveInput(true);
    FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const TCHAR* Roles[]={TEXT("Brawler"),TEXT("Bruiser"),TEXT("Guard")};
    for(int I=0;I<3;++I)
    {
        const FString Name=FString(TEXT("BP_ProgressEnemy_"))+Roles[I];
        auto* Class=LoadClass<AProgressEnemyCharacter>(nullptr,*(TEXT("/Game/Blueprints/Agents/EnemyINProgress/Archetypes/")+Name+TEXT(".")+Name+TEXT("_C")));
        auto* Enemy=GetWorld()->SpawnActor<AProgressEnemyCharacter>(Class,FVector(0,(I-1)*300,96),FRotator::ZeroRotator,P);
        if(!Enemy)return;
        Enemy->GetCharacterMovement()->DisableMovement();Enemy->GetCharacterMovement()->SetComponentTickEnabled(false);Enemy->DecisionInterval=100;Enemy->ProximityNoticeSeconds=1000;Enemy->SightRadius=0;
        Enemy->SetActorTickEnabled(false);Enemies.Add(Enemy);
        auto* Target=I==0?Cast<ACharacter>(PC->GetPawn()):nullptr;
        if(!Target)
        {
            auto* PlayerClass=LoadClass<ACharacter>(nullptr,TEXT("/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
            Target=GetWorld()->SpawnActor<ACharacter>(PlayerClass,FVector(115,(I-1)*300,96),FRotator(0,180,0),P);
            auto* Controller=GetWorld()->SpawnActor<APlayerController>();Controller->SetPlayerState(GetWorld()->SpawnActor<APlayerState>());Controller->Possess(Target);
        }
        Target->SetActorLocation(FVector(115,(I-1)*300,96));Target->GetCharacterMovement()->DisableMovement();
        TArray<USkeletalMeshComponent*> Meshes;Target->GetComponents(Meshes);for(auto* M:Meshes)M->SetVisibility(false,true);
        for(auto* Component:Target->GetComponents())if(Component!=Target->GetCapsuleComponent())Component->SetComponentTickEnabled(false);
        auto* Health=Object(Target,TEXT("AC_PlayerHealth"));SetNumber(Health,TEXT("MaxHealth"),1000);SetNumber(Health,TEXT("CurrentHealth"),1000);
        Targets.Add(Target);PreviousHP.Add(1000);
        auto* Dummy=GetWorld()->SpawnActor<AStaticMeshActor>(FVector(115,(I-1)*300,95),FRotator::ZeroRotator);
        Dummy->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);Dummy->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder")));Dummy->SetActorScale3D(FVector(.7,.7,1.8));Dummy->SetActorEnableCollision(false);
        auto* Label=NewObject<UTextRenderComponent>(this);AddInstanceComponent(Label);Label->RegisterComponent();Label->SetWorldLocation(FVector(0,(I-1)*300,220));Label->SetWorldRotation((Camera->GetActorLocation()-Label->GetComponentLocation()).Rotation());Label->SetWorldSize(14);Label->SetHorizontalAlignment(EHTA_Center);Label->SetText(FText::FromString(Roles[I]));Labels.Add(Label);
    }
    UWidgetLayoutLibrary::RemoveAllWidgets(this);
    Samples=TEXT("Rig,Phase,Time,MontageTime,HP,LeftHandX,LeftHandY,LeftHandZ,RightHandX,RightHandY,RightHandZ,LeftFootZ,RightFootZ,RootZ\n");
    Events=TEXT("Rig,Phase,Event,Time,MontageTime,HP\n");Ready=true;StartPhase();
#endif
}
void AProgressEnemyAnimationPlaytest::StartPhase()
{
#if WITH_EDITOR
    using namespace ProgressEnemyReflection;
    ++Phase;PhaseAge=0;PhaseEventDone=false;
    if(Phase>=9){Finish();return;}
    for(int I=0;I<Enemies.Num();++I)
    {
        auto* E=Enemies[I].Get();E->SetActorTickEnabled(false);E->StopAnimMontage();E->State=EProgressEnemyState::Chase;E->Target=Targets[I];
        E->Tags.Remove(TEXT("EnemyTaser"));E->Tags.AddUnique(TEXT("EnemyCombat"));
        Targets[I]->SetActorLocation(FVector(115,(I-1)*300,96));
        E->GetCharacterMovement()->Velocity=FVector::ZeroVector;
        E->SetActorLocation(FVector(0,(I-1)*300,96));E->SetActorRotation(FRotator::ZeroRotator);
        if(Phase==1||Phase==2||Phase==7||Phase==8)
        {
            auto& Choices=I==1?E->HeavyMeleeMontages:E->LightMeleeMontages;
            const auto* Defaults=E->GetClass()->GetDefaultObject<AProgressEnemyCharacter>();
            const auto& Original=I==1?Defaults->HeavyMeleeMontages:Defaults->LightMeleeMontages;
            Choices.Empty();Choices.Add(Original[(Phase==2?1:0)%Original.Num()]);
            E->SetActorTickEnabled(true);E->TryAttack(I==1?EProgressEnemyAttack::Heavy:EProgressEnemyAttack::Light);
        }
        else if(Phase==3)
        {
            FDamageEvent Damage;E->TakeDamage(1,Damage,Cast<APlayerController>(Targets[I]->GetController()),Targets[I]);
        }
        else if(Phase==4){E->GetCharacterMovement()->Velocity=FVector(160,0,0);}
        else if(Phase==5){E->GetCharacterMovement()->Velocity=FVector(360,0,0);}
        else if(Phase==6&&I==2)
        {
            Targets[I]->SetActorLocation(FVector(500,(I-1)*300,96));E->SetActorTickEnabled(true);E->TryAttack(EProgressEnemyAttack::Taser);
        }
    }
#endif
}
void AProgressEnemyAnimationPlaytest::Tick(float Delta)
{
    Super::Tick(Delta);
#if WITH_EDITOR
    using namespace ProgressEnemyReflection;
    if(!Ready||Finished)return;
    Age+=Delta;PhaseAge+=Delta;CaptureAge+=Delta;
    if((Phase==7||Phase==8)&&PhaseAge>=.2f&&!PhaseEventDone) {
        PhaseEventDone=true;
        for(int I=0;I<Enemies.Num();++I) {
            if(Phase==7)Targets[I]->SetActorLocation(FVector(1000,(I-1)*300,96));
            else {FDamageEvent Damage;Enemies[I]->TakeDamage(1,Damage,Cast<APlayerController>(Targets[I]->GetController()),Targets[I]);}
        }
    }
    bool DamageThisFrame=false;
    for(int I=0;I<Enemies.Num();++I)
    {
        auto* E=Enemies[I].Get();auto* M=E->GetMesh();auto* Anim=M->GetAnimInstance();auto* Montage=Anim?Anim->GetCurrentActiveMontage():nullptr;
        const float Position=Montage?Anim->Montage_GetPosition(Montage):0;
        const float HP=Number(Object(Targets[I],TEXT("AC_PlayerHealth")),TEXT("CurrentHealth"));
        const FString Rig=I==0?TEXT("Nurse"):I==1?TEXT("Male"):TEXT("Guard");
        auto Bone=[&](const TCHAR* Name){for(FName B:M->GetAllSocketNames())if(B.ToString().Replace(TEXT("mixamorig:"),TEXT("")).Equals(Name,ESearchCase::IgnoreCase))return M->GetBoneLocation(B);return FVector::ZeroVector;};
        const FVector L=Bone(TEXT("LeftHand")),R=Bone(TEXT("RightHand")),LF=Bone(TEXT("LeftFoot")),RF=Bone(TEXT("RightFoot")),H=Bone(TEXT("Hips"));
        Samples+=FString::Printf(TEXT("%s,%d,%.5f,%.5f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n"),*Rig,Phase,PhaseAge,Position,HP,L.X,L.Y,L.Z,R.X,R.Y,R.Z,LF.Z,RF.Z,H.Z);
        const bool Hit=HP<PreviousHP[I];DamageThisFrame|=Hit;
        if(Hit){Events+=FString::Printf(TEXT("%s,%d,DAMAGE,%.5f,%.5f,%.2f\n"),*Rig,Phase,PhaseAge,Position,HP);UE_LOG(LogTemp,Display,TEXT("ANIMATION_PLAYTEST_DAMAGE %s phase=%d t=%.4f montage=%.4f"),*Rig,Phase,PhaseAge,Position);}
        Labels[I]->SetText(FText::FromString(FString::Printf(TEXT("%s | phase %d\nHP %.0f | clip %.2fs"),*Rig,Phase,HP,Position)));Labels[I]->SetTextRenderColor(Hit?FColor::Red:FColor::White);
        PreviousHP[I]=HP;
    }
    if(!FParse::Param(FCommandLine::Get(),TEXT("EnemyAnimationPlaytestNoScreenshots"))&&(DamageThisFrame||((Phase!=1&&Phase!=2&&Phase!=7&&Phase!=8)&&CaptureAge>=.5f)))
    {
        CaptureAge=0;const FString Folder=FPaths::ProjectSavedDir()/TEXT("EnemyAnimationPlaytest/Frames");IFileManager::Get().MakeDirectory(*Folder,true);
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame_%04d.png"),Frame++),false,false);
    }
    if(PhaseAge>=4.f)StartPhase();
#endif
}
void AProgressEnemyAnimationPlaytest::Finish()
{
#if WITH_EDITOR
    Finished=true;for(AProgressEnemyCharacter* E:Enemies){E->SetActorTickEnabled(false);E->StopAnimMontage();E->GetCharacterMovement()->Velocity=FVector::ZeroVector;}
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("EnemyAnimationPlaytest");IFileManager::Get().MakeDirectory(*Folder,true);
    FFileHelper::SaveStringToFile(Samples,*(Folder/TEXT("Samples.csv")));FFileHelper::SaveStringToFile(Events,*(Folder/TEXT("Events.csv")));
    UE_LOG(LogTemp,Display,TEXT("ENEMY_ANIMATION_PLAYTEST_CAPTURED frames=%d"),Frame);
    if(FParse::Param(FCommandLine::Get(),TEXT("EnemyAnimationPlaytestAutoExit")))FPlatformMisc::RequestExit(false);
#endif
}
