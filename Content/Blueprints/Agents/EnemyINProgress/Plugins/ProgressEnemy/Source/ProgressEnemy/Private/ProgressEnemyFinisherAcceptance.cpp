#include "ProgressEnemyCombatAcceptance.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyAnimationLibrary.h"
#include "ProgressEnemyReflection.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/UserWidget.h"
#include "Components/WidgetComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/Widget.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HighResScreenshot.h"
using namespace ProgressEnemyReflection;
namespace FinisherAcceptance
{
UWidgetComponent* Prompt(ACharacter* E)
{
    TArray<UWidgetComponent*> Widgets;E->GetComponents(Widgets);
    for(auto* W:Widgets)if(W->GetName()==TEXT("FinisherPrompt")||W->GetName().StartsWith(TEXT("FinishWidget")))return W;
    return nullptr;
}
void Present(ACharacter* E)
{
    if(auto* N=Cast<AProgressEnemyCharacter>(E))N->HandleHealthEvent(N->EnemyHealth,TEXT("FinisherVis"),0,0);
    else Call(E,TEXT("UpdatePresentation"));
}
void SetHealth(ACharacter* E,float Fraction)
{
    if(auto* N=Cast<AProgressEnemyCharacter>(E))N->CurrentHealth=N->MaximumHealth*Fraction;
    else SetNumber(Object(E,TEXT("Health")),TEXT("CurrentHealth"),Number(Object(E,TEXT("Health")),TEXT("MaximumHealth"))*Fraction);
    Present(E);
}
bool Visible(ACharacter* E)
{
    auto* W=Prompt(E);auto* U=W?W->GetUserWidgetObject():nullptr;
    auto* Image=Cast<UWidget>(Object(U,TEXT("Image_96")));
    return W&&W->IsVisible()&&!W->bHiddenInGame&&U&&U->IsVisible()&&U->GetRootWidget()&&U->GetRootWidget()->GetRenderOpacity()>.1&&Image&&Image->IsVisible()&&Image->GetRenderOpacity()>.1&&Image->GetRenderTransform().Scale.Size()>.1;
}
void Begin(ACharacter* E,ACharacter* Player)
{
    Call(E,TEXT("BeginFinisher"),[&](UFunction* F,uint8* P){
        auto* Param=FindFProperty<FObjectPropertyBase>(F,TEXT("Player"));
        if(!Param)Param=FindFProperty<FObjectPropertyBase>(F,TEXT("PlayerActor"));
        if(Param)Param->SetObjectPropertyValue_InContainer(P,Player);
    });
}
bool Active(ACharacter* E)
{
    if(auto* N=Cast<AProgressEnemyCharacter>(E))return N->State==EProgressEnemyState::Finishing;
    return Number(E,TEXT("State"))==5;
}
}
void AProgressEnemyCombatAcceptance::StartFinisherStage()
{
    using namespace FinisherAcceptance;
    ++Stage;StageTime=0;KillDone=false;DuplicateDone=false;TaserStarted=false;StunSeen=false;StunReleased=false;
    if(Stage>=9){Finish();return;}
    const int32 Index=Stage/3,Action=Stage%3;
    auto* E=Enemies[Index].Get();
    if(Action==0)
    {
        PromptHiddenChecked=PromptShownAgain=false;
        Check(!Visible(E),TEXT("Full-health enemy hides finisher prompt"));
        Hero->SetActorLocation(E->GetActorLocation()+FVector(180,0,0));
        Hero->SetActorRotation(FRotator(0,180,0));
        auto* PC=CastChecked<APlayerController>(Hero->GetController());
        PC->SetControlRotation(FRotator(0,180,0));PC->SetViewTarget(Hero);
        Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        if(auto* N=Cast<AProgressEnemyCharacter>(E))N->DecisionInterval=100;
        else SetNumber(E,TEXT("DecisionInterval"),100);
        Punch(E,Health(E)*.75f);
        E->SetActorTickEnabled(true);SetNumber(E,TEXT("DecisionTime"),1000);
    }
    if(Action==1)
    {
        Call(Combo,TEXT("ResetRun"));StacksBefore=Stacks();
        FinisherMaximumGap=0;
        Begin(E,Hero);
        if(auto* Align=E->FindComponentByClass<UProgressEnemyFinisherAlignment>())AddTickPrerequisiteComponent(Align);
        Check(Active(E)&&Bool(Hero,TEXT("FinisherActive")),TEXT("Finisher starts and locks both actors"));
        Check(!Visible(E),TEXT("Prompt hides immediately when finisher starts"));
        AttackMontage=E->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage();
        auto* PlayerM=Hero->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage();
        Check(AttackMontage.IsValid()&&PlayerM&&FMath::Abs(AttackMontage->GetPlayLength()-PlayerM->GetPlayLength())<.06f,TEXT("Enemy montage covers the complete paired player finisher"));
        Check(E->GetMesh()->DoesSocketExist(TEXT("NeckSocket"))&&Hero->GetMesh()->DoesSocketExist(TEXT("FinisherSocket")),TEXT("Both alignment sockets exist on the production rigs"));
    }
    LogEvent(TEXT("FINISHER_STAGE_BEGIN"));
}
void AProgressEnemyCombatAcceptance::TickFinisherStage()
{
    using namespace FinisherAcceptance;
    const int32 Index=Stage/3,Action=Stage%3;auto* E=Enemies[Index].Get();
    const FString Name=Index==0?TEXT("Brawler"):Index==1?TEXT("Bruiser"):TEXT("Guard");
    SetNumber(E,TEXT("DecisionTime"),1000);
    Heading->SetText(FText::FromString(FString::Printf(TEXT("%s %s | %s | %.2fs"),BlueprintFamily?TEXT("Blueprint"):TEXT("Native"),*Name,Action==0?TEXT("Finisher prompt"):Action==1?TEXT("Paired finisher"):TEXT("Rewards / release"),StageTime)));
    if(Action==0)
    {
        if(!KillDone&&StageTime>=.6f)
        {
            KillDone=true;Check(Visible(E),Name+TEXT(" finisher prompt renders after real damage crosses threshold"));
            FScreenshotRequest::RequestScreenshot(Folder/(Name+TEXT("_Prompt.png")),true,false);
            LogEvent(TEXT("PROMPT_VISIBLE"));
        }
        if(!PromptHiddenChecked&&StageTime>=1.1f)
        {
            PromptHiddenChecked=true;SetHealth(E,.7f);Check(!Visible(E),Name+TEXT(" prompt hides above threshold"));
        }
        if(!PromptShownAgain&&StageTime>=1.3f){PromptShownAgain=true;SetHealth(E,.25f);}
        if(StageTime>=1.9f){Check(Visible(E),Name+TEXT(" prompt reappears after becoming finishable again"));StartFinisherStage();return;}
    }
    else if(Action==1)
    {
        if(Active(E))
        {
            const float Gap=FVector::Dist(E->GetMesh()->GetSocketLocation(TEXT("NeckSocket")),Hero->GetMesh()->GetSocketLocation(TEXT("FinisherSocket")));
            if(StageTime>.2f&&StageTime<3.2f)FinisherMaximumGap=FMath::Max(FinisherMaximumGap,Gap);
        }
        if(!KillDone&&StageTime>=.8f)
        {
            KillDone=true;FScreenshotRequest::RequestScreenshot(Folder/(Name+TEXT("_Lift.png")),true,false);LogEvent(TEXT("FINISHER_LIFT"));
        }
        if(!DuplicateDone&&StageTime>=2.5f)
        {
            DuplicateDone=true;Check(Active(E)&&AttackMontage.IsValid()&&E->GetMesh()->GetAnimInstance()->Montage_IsPlaying(AttackMontage.Get()),Name+TEXT(" struggle still plays at 2.5 seconds"));
            FScreenshotRequest::RequestScreenshot(Folder/(Name+TEXT("_Struggle.png")),true,false);LogEvent(TEXT("FINISHER_STRUGGLE"));
        }
        if(!TaserStarted&&StageTime>=3.2f)
        {
            TaserStarted=true;Check(Active(E)&&Health(E)>0,Name+TEXT(" remains alive until the finisher completes"));
            Check(FinisherMaximumGap<3.f,FString::Printf(TEXT("%s neck tracks player grip; max observed gap %.2f cm"),*Name,FinisherMaximumGap));
        }
        if(StageTime>=4.2f){StartFinisherStage();return;}
    }
    else if(StageTime>=.3f)
    {
        Check(Health(E)<=0&&!Active(E),Name+TEXT(" finisher kills enemy at completion"));
        Check(!Bool(Hero,TEXT("FinisherActive"))&&Hero->GetCharacterMovement()->MovementMode==MOVE_Walking,Name+TEXT(" releases player and restores movement"));
        Check(!Visible(E),Name+TEXT(" dead enemy keeps prompt hidden"));
        Check(Stacks()==StacksBefore+1,Name+TEXT(" finisher awards exactly one insanity stack"));
        auto* Last=FindFProperty<FStrProperty>(Combo->GetClass(),TEXT("LastAction"));
        Check(Number(Combo,TEXT("Combo"))>0&&Last&&Last->GetPropertyValue_InContainer(Combo).Contains(TEXT("Finisher")),Name+TEXT(" awards Entertainer finisher combo"));
        LogEvent(TEXT("FINISHER_COMPLETE"));E->SetActorTickEnabled(false);StartFinisherStage();return;
    }
}
#endif
