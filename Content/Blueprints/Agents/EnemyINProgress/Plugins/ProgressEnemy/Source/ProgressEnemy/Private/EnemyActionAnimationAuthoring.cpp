#include "ProgressEnemyEditorLibrary.h"
#if WITH_EDITOR
#include "ProgressEnemyCharacter.h"
#include "ProgressEnemyReflection.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/BlendSpace.h"
#include "Animation/BlendSpace1D.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AnimBlueprintExtension.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_CallFunction.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "PreviewScene.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_IfThenElse.h"
#include "ProgressEnemyAnimationLibrary.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#endif

#if WITH_EDITOR
namespace EnemyActions
{
using namespace ProgressEnemyReflection;
const FString Root=TEXT("/Game/Blueprints/Agents/EnemyINProgress/ActionAnimations/");
const FString Player=TEXT("/Game/Blueprints/Agents/Player-Agent/Animations/");
struct Profile { FString Name,Mesh,Legacy; };
TArray<Profile> Profiles() { return {
 {TEXT("Nurse"),TEXT("/Game/Blueprints/Agents/Enemy-Agent/Models/Model_Nurse/Ch11_nonPBR"),TEXT("BP_Enemy_punch")},
 {TEXT("Male"),TEXT("/Game/Blueprints/Agents/Enemy-Agent/Models/Male_Nurse/MaleNurse"),TEXT("BP_Enemy_punch_Male")},
 {TEXT("Guard"),TEXT("/Game/Blueprints/Agents/Enemy-Agent/Models/Guard/GuardV2"),TEXT("BP_Enemy_punch_Guard")}}; }
bool Save(UObject* O) { O->MarkPackageDirty(); FSavePackageArgs A; A.TopLevelFlags=RF_Public|RF_Standalone; A.SaveFlags=SAVE_NoError; return UPackage::SavePackage(O->GetOutermost(),O,*FPackageName::LongPackageNameToFilename(O->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension()),A); }
FString Canon(FName N) { FString S=N.ToString().ToLower(); S.ReplaceInline(TEXT("mixamorig:"),TEXT("")); S.ReplaceInline(TEXT("mixamorig"),TEXT("")); S.ReplaceInline(TEXT("_"),TEXT("")); return S; }
UAnimSequence* Seq(const FString& P) { return LoadObject<UAnimSequence>(nullptr,*P); }
FTransform Sample(UAnimSequence* S,FName Bone,double Time) { const auto& R=S->GetSkeleton()->GetReferenceSkeleton(); int32 I=R.FindBoneIndex(Bone); if(I==INDEX_NONE) { const FString C=Canon(Bone); for(int32 J=0;J<R.GetNum();++J) if(Canon(R.GetBoneName(J))==C){I=J;break;} } FTransform T=FTransform::Identity; if(I!=INDEX_NONE) S->GetBoneTransform(T,FSkeletonPoseBoneIndex(I),FMath::Clamp(Time,0.,double(S->GetPlayLength())),true); return T; }
FTransform Retarget(UAnimSequence* S,const FReferenceSkeleton& R,int32 Bone,double Time,bool PreservePelvis=false)
{
    const auto& SR=S->GetSkeleton()->GetReferenceSkeleton(); int32 SI=INDEX_NONE;
    for(int32 I=0;I<SR.GetNum();++I) if(Canon(SR.GetBoneName(I))==Canon(R.GetBoneName(Bone))) { SI=I; break; }
    FTransform T=R.GetRefBonePose()[Bone]; if(SI==INDEX_NONE) return T;
    const FTransform Ref=SR.GetRefBonePose()[SI]; FTransform A; S->GetBoneTransform(A,FSkeletonPoseBoneIndex(SI),FMath::Clamp(Time,0.,double(S->GetPlayLength())),true);
    T.SetRotation((T.GetRotation()*Ref.GetRotation().Inverse()*A.GetRotation()).GetNormalized());
    const double Ratio=Ref.GetTranslation().Size()>1 ? T.GetTranslation().Size()/Ref.GetTranslation().Size() : 1;
    T.SetTranslation(T.GetTranslation()+(A.GetTranslation()-Ref.GetTranslation())*Ratio);
    if(!PreservePelvis&&R.GetParentIndex(Bone)==INDEX_NONE) { const auto V=T.GetTranslation(); const auto Base=R.GetRefBonePose()[Bone].GetTranslation(); T.SetTranslation(FVector(Base.X,Base.Y,V.Z)); }
    return T;
}
struct Spec { FString Name,Source,Mode; double Length=0; };
TArray<Spec> Specs() { return {
 {TEXT("Idle"),TEXT("Idle"),TEXT("base"),2}, {TEXT("Walk"),TEXT("Walking"),TEXT("base")}, {TEXT("Run"),TEXT("Running"),TEXT("base")},
 {TEXT("CombatIdle"),TEXT("Idle"),TEXT("combat"),2}, {TEXT("CombatWalk"),TEXT("Walking"),TEXT("combat")}, {TEXT("CombatRun"),TEXT("Running"),TEXT("combat")},
 {TEXT("TaserAim"),TEXT("Idle"),TEXT("aim"),2}, {TEXT("TaserWalk"),TEXT("Walking"),TEXT("aim")}, {TEXT("TaserRun"),TEXT("Running"),TEXT("aim")},
 {TEXT("TaserFire"),TEXT("Idle"),TEXT("fire"),1.45}, {TEXT("TaserReload"),TEXT("Idle"),TEXT("reload"),1.8},
 {TEXT("BlockHold"),TEXT("Idle"),TEXT("block"),1}, {TEXT("BlockHit"),TEXT("Idle"),TEXT("blockhit"),.4},
 {TEXT("LightLeft"),TEXT("Combat/LPunching"),TEXT("base")}, {TEXT("LightRight"),TEXT("Combat/RPunching"),TEXT("base")},
 {TEXT("HeavyUppercut"),TEXT("Combat/LPunching_Uppercut"),TEXT("base")}, {TEXT("HeavyElbow"),TEXT("Combat/RPunching_Elbow"),TEXT("base")},
 {TEXT("HitLeft"),TEXT("Combat/HitReactions/HitReactionSide2"),TEXT("base")}, {TEXT("HitRight"),TEXT("Combat/HitReactions/HitReactionSide"),TEXT("base")}, {TEXT("HitBody"),TEXT("Combat/HitReactions/HitReactionLower"),TEXT("base")},
 {TEXT("Jump"),TEXT("Jumping"),TEXT("base")}, {TEXT("Fall"),TEXT("Falling_Idle"),TEXT("base")}, {TEXT("Land"),TEXT("Falling_To_Landing"),TEXT("base")},
 {TEXT("Death"),TEXT("Idle"),TEXT("death"),.9}}; }
// The previous enemy clips contain a complete, coordinated pelvis/leg performance.
FString LegacyActionSource(const FString& Name)
{
    const FString AI=TEXT("/Game/Blueprints/Agents/Enemies/Animations/AI/Raw/");
    const FString Hits=TEXT("/Game/Blueprints/CombatSystem/Animations/");
    if(Name==TEXT("LightLeft")||Name==TEXT("HeavyElbow"))return AI+TEXT("Hook_Punch");
    if(Name==TEXT("LightRight"))return AI+TEXT("Cross_Punch");
    if(Name==TEXT("HeavyUppercut"))return AI+TEXT("Punching");
    if(Name==TEXT("HitLeft"))return Hits+TEXT("EnemyHitReactionSide2");
    if(Name==TEXT("HitRight"))return Hits+TEXT("EnemyHitReactionSide");
    if(Name==TEXT("HitBody"))return Hits+TEXT("EnemyHitReactionLower");
    return FString();
}
UAnimSequence* Bake(const FString& Path,USkeleton* Skeleton,const Spec& Def,UAnimSequence* Source=nullptr)
{
    const FString LegacySource=LegacyActionSource(Def.Name);
    if(!Source) Source=Seq(LegacySource.IsEmpty()?Player+Def.Source:LegacySource);
    if(!Source) return nullptr;
    auto* S=LoadObject<UAnimSequence>(nullptr,*Path);
    if(!S) S=NewObject<UAnimSequence>(CreatePackage(*Path),FName(*FPackageName::GetShortName(Path)),RF_Public|RF_Standalone);
    S->SetSkeleton(Skeleton); auto& C=S->GetController(); C.InitializeModel(); C.OpenBracket(FText::FromString(TEXT("Enemy full-body action bake")),false); C.ResetModel(false); C.SetFrameRate(FFrameRate(30,1),false);
    const int32 Frames=FMath::Max(2,FMath::RoundToInt((Def.Length>0?Def.Length:Source->GetPlayLength())*30)); C.SetNumberOfFrames(FFrameNumber(Frames),false);
    auto* Guard=Seq(Player+TEXT("Abilities/AS_BlockGuard")); auto* Shot=Seq(Player+TEXT("Abilities/AS_BountyHunterShot"));
    const auto& R=Skeleton->GetReferenceSkeleton();
    TArray<TArray<FTransform>> Poses;Poses.SetNum(Frames+1);for(auto& Pose:Poses)Pose.SetNum(R.GetNum());
    for(int32 B=0;B<R.GetNum();++B)
    {
        TArray<FVector3f> P,Scale; TArray<FQuat4f> Q;
        FString Bone=Canon(R.GetBoneName(B)); const bool Arm=Bone.Contains(TEXT("arm"))||Bone.Contains(TEXT("shoulder"))||Bone.Contains(TEXT("hand")); const bool Spine=Bone.Contains(TEXT("spine"));
        for(int32 F=0;F<=Frames;++F)
        {
            const bool PreservePelvis=!LegacySource.IsEmpty()||Def.Name==TEXT("Finisher");
            double T=F/30., U=double(F)/Frames; FTransform V=Retarget(Source,R,B,FMath::Fmod(T, double(Source->GetPlayLength())),PreservePelvis);
            if(Def.Mode==TEXT("base")) V=Retarget(Source,R,B,FMath::Min(T,double(Source->GetPlayLength())),PreservePelvis);
            const bool Block=Def.Mode==TEXT("block")||Def.Mode==TEXT("blockhit")||Def.Mode==TEXT("combat");
            const bool Aim=Def.Mode==TEXT("aim")||Def.Mode==TEXT("fire")||Def.Mode==TEXT("reload");
            if((Block||Aim)&&(Arm||Spine))
            {
                auto* Pose=Block?Guard:Shot; if(Pose) { auto A=Retarget(Pose,R,B,Block?.5:.23); float W=Arm?1.f:.45f; if(Def.Mode==TEXT("combat")) W*=.7f; V.SetRotation(FQuat::Slerp(V.GetRotation(),A.GetRotation(),W).GetNormalized()); }
            }
            if(Aim&&Bone==TEXT("righthand")) V.SetRotation(R.GetRefBonePose()[B].GetRotation());
            FRotator Offset=FRotator::ZeroRotator;
            if(Def.Mode==TEXT("fire")) { float Recoil=FMath::Max(0.,1-FMath::Abs(T-.48)/.12); if(Bone.Contains(TEXT("rightarm"))) Offset.Pitch=-10*Recoil; if(Spine) Offset.Roll=-3*Recoil; }
            if(Def.Mode==TEXT("reload")) { float Reach=FMath::Sin(PI*U); if(Bone.Contains(TEXT("rightarm"))) Offset.Pitch=35*Reach; if(Bone.Contains(TEXT("leftforearm"))) Offset.Yaw=45*Reach; if(Bone.Contains(TEXT("righthand"))) Offset.Roll=18*FMath::Sin(2*PI*U)*Reach; }
            if(Def.Mode==TEXT("blockhit")) { float Recoil=FMath::Sin(PI*U); if(Spine) Offset.Roll=-8*Recoil; if(Arm) Offset.Pitch=-7*Recoil; }
            if(Def.Mode==TEXT("death")) { float A=FMath::SmoothStep(0.,1.,U); if(Spine) Offset.Roll=30*A; if(Bone.Contains(TEXT("upleg"))) Offset.Pitch=45*A; if(Bone.Contains(TEXT("leg"))&&!Bone.Contains(TEXT("upleg"))) Offset.Pitch=-65*A; if(Bone==TEXT("hips")) V.AddToTranslation(FVector(0,0,-45*A)); }
            V.SetRotation((V.GetRotation()*Offset.Quaternion()).GetNormalized());
            const bool Loop=Def.Name==TEXT("Idle")||Def.Mode==TEXT("aim")||Def.Mode==TEXT("combat")||Def.Mode==TEXT("block");
            if(Loop&&U>.9&&P.Num()) {FTransform First{FQuat(Q[0]),FVector(P[0]),FVector(Scale[0])};FTransform Blended;Blended.Blend(V,First,FMath::SmoothStep(.9,1.,U));V=Blended;}
            Poses[F][B]=V;P.Add(FVector3f(V.GetTranslation()));Q.Add(FQuat4f(V.GetRotation()));Scale.Add(FVector3f(V.GetScale3D()));
        }
        C.AddBoneCurve(R.GetBoneName(B),false); C.SetBoneTrackKeys(R.GetBoneName(B),P,Q,Scale,false);
    }
    // The first-person shot pose keeps the hand close to the camera. Solve a full-body
    // right-arm aiming pose for an enemy seen in world space, preserving limb lengths.
    if(Def.Mode==TEXT("aim")||Def.Mode==TEXT("fire")||Def.Mode==TEXT("reload"))
    {
        int32 Upper=INDEX_NONE,Lower=INDEX_NONE,Hand=INDEX_NONE;
        for(int32 I=0;I<R.GetNum();++I){auto N=Canon(R.GetBoneName(I));if(N==TEXT("rightarm"))Upper=I;if(N==TEXT("rightforearm"))Lower=I;if(N==TEXT("righthand"))Hand=I;}
        if(Upper!=INDEX_NONE&&Lower!=INDEX_NONE&&Hand!=INDEX_NONE)
        {
            for(int32 F=0;F<=Frames;++F)
            {
                auto& Local=Poses[F];TArray<FTransform> Component;Component.SetNum(R.GetNum());
                auto FK=[&](){for(int32 I=0;I<R.GetNum();++I){int32 Parent=R.GetParentIndex(I);Component[I]=Parent==INDEX_NONE?Local[I]:Local[I]*Component[Parent];}};FK();
                FVector Shoulder=Component[Upper].GetLocation();double L1=(Component[Lower].GetLocation()-Shoulder).Size(),L2=(Component[Hand].GetLocation()-Component[Lower].GetLocation()).Size();
                double T=F/30.,U=double(F)/Frames;double Recoil=Def.Mode==TEXT("fire")?FMath::Max(0.,1-FMath::Abs(T-.48)/.12):0;double Reload=Def.Mode==TEXT("reload")?FMath::Sin(PI*U):0;
                FVector Target=Shoulder+FVector(0,(L1+L2)*.86-5*Recoil-22*Reload,3*Recoil-28*Reload);
                FVector Direction=(Target-Shoulder).GetSafeNormal();double Distance=FMath::Min((Target-Shoulder).Size(),L1+L2-.1);Target=Shoulder+Direction*Distance;
                FVector Pole=(FVector(0,0,-1)-Direction*FVector::DotProduct(FVector(0,0,-1),Direction)).GetSafeNormal();double Along=(L1*L1+Distance*Distance-L2*L2)/(2*Distance);double Height=FMath::Sqrt(FMath::Max(0.,L1*L1-Along*Along));FVector Elbow=Shoulder+Direction*Along+Pole*Height;
                FTransform NewUpper=Component[Upper];NewUpper.SetRotation((FQuat::FindBetweenVectors(Component[Lower].GetLocation()-Shoulder,Elbow-Shoulder)*NewUpper.GetRotation()).GetNormalized());Local[Upper]=NewUpper.GetRelativeTransform(Component[R.GetParentIndex(Upper)]);FK();
                FTransform NewLower=Component[Lower];NewLower.SetRotation((FQuat::FindBetweenVectors(Component[Hand].GetLocation()-NewLower.GetLocation(),Target-NewLower.GetLocation())*NewLower.GetRotation()).GetNormalized());Local[Lower]=NewLower.GetRelativeTransform(Component[Upper]);
            }
            for(int32 B:{Upper,Lower}){TArray<FVector3f> P,Scale;TArray<FQuat4f> Q;for(const auto& Local:Poses){P.Add(FVector3f(Local[B].GetTranslation()));Q.Add(FQuat4f(Local[B].GetRotation()));Scale.Add(FVector3f(Local[B].GetScale3D()));}C.SetBoneTrackKeys(R.GetBoneName(B),P,Q,Scale,false);}
        }
    }
    C.NotifyPopulated(); C.CloseBracket(false); S->bEnableRootMotion=false; S->bForceRootLock=false; S->PostEditChange(); return Save(S)?S:nullptr;
}
UAnimMontage* Montage(const FString& Path,UAnimSequence* Seq)
{
    auto* M=LoadObject<UAnimMontage>(nullptr,*Path); if(!M) M=NewObject<UAnimMontage>(CreatePackage(*Path),FName(*FPackageName::GetShortName(Path)),RF_Public|RF_Standalone);
    M->SetSkeleton(Seq->GetSkeleton()); M->SlotAnimTracks.Empty(); FSlotAnimationTrack Slot; Slot.SlotName=TEXT("DefaultSlot"); FAnimSegment Seg; Seg.SetAnimReference(Seq); Seg.AnimStartTime=0; Seg.AnimEndTime=Seq->GetPlayLength(); Seg.AnimPlayRate=1; Seg.LoopingCount=1; Slot.AnimTrack.AnimSegments.Add(Seg); M->SlotAnimTracks.Add(Slot); M->SetCompositeLength(Seq->GetPlayLength()); M->CompositeSections.Empty(); M->AddAnimCompositeSection(TEXT("Default"),0); M->BlendIn.SetBlendTime(.08); M->BlendOut.SetBlendTime(.12); M->PostEditChange(); return Save(M)?M:nullptr;
}
UBlendSpace* Blend(const FString& Path,USkeleton* Skeleton,const TArray<TArray<UAnimSequence*>>& Rows,bool OneD)
{
    UBlendSpace* BS=LoadObject<UBlendSpace>(nullptr,*Path); if(!BS) BS=OneD ? NewObject<UBlendSpace1D>(CreatePackage(*Path),FName(*FPackageName::GetShortName(Path)),RF_Public|RF_Standalone) : NewObject<UBlendSpace>(CreatePackage(*Path),FName(*FPackageName::GetShortName(Path)),RF_Public|RF_Standalone);
    BS->SetSkeleton(Skeleton); while(BS->GetNumberOfBlendSamples()) BS->DeleteSample(0);
    auto& X=const_cast<FBlendParameter&>(BS->GetBlendParameter(0)); X.DisplayName=TEXT("Speed");X.Min=0;X.Max=750;X.GridNum=15;
    auto& Y=const_cast<FBlendParameter&>(BS->GetBlendParameter(1));Y.DisplayName=TEXT("Stance");Y.Min=0;Y.Max=2;Y.GridNum=2;
    for(int32 Row=0;Row<Rows.Num();++Row) for(int32 I=0;I<4;++I) { int32 J=FMath::Min(I,2); int32 Index=BS->AddSample(Rows[Row][J],FVector(I==0?0:I==1?160:I==2?360:750,Row,0)); if(I==3&&Index!=INDEX_NONE) const_cast<FBlendSample&>(BS->GetBlendSamples()[Index]).RateScale=750.f/360.f; }
    BS->TargetWeightInterpolationSpeedPerSec=6; BS->ValidateSampleData(); BS->ResampleData(); BS->PostEditChange(); return Save(BS)?BS:nullptr;
}
template<class T>T* Node(UEdGraph* G){auto* N=NewObject<T>(G); G->AddNode(N,false,false);N->CreateNewGuid();return N;}
UK2Node_CallFunction* CallNode(UEdGraph* G,UClass* C,FName F) { auto* N=Node<UK2Node_CallFunction>(G);N->SetFromFunction(C->FindFunctionByName(F));N->AllocateDefaultPins();return N; }
UK2Node_VariableGet* Get(UEdGraph* G,FName Var) {auto* N=Node<UK2Node_VariableGet>(G);N->VariableReference.SetSelfMember(Var);N->AllocateDefaultPins();return N;}
bool AnimBlueprint(const FString& Path,USkeleton* Skeleton,UBlendSpace* BS,const TMap<FString,UAnimSequence*>& Sequences,UBlueprint* Template)
{
    auto* A=LoadObject<UAnimBlueprint>(nullptr,*Path); if(!A) A=DuplicateObject<UAnimBlueprint>(CastChecked<UAnimBlueprint>(Template),CreatePackage(*Path),FName(*FPackageName::GetShortName(Path)));
    A->SetFlags(RF_Public|RF_Standalone);A->TargetSkeleton=Skeleton;
    for(auto* Extension:UAnimBlueprintExtension::GetExtensions(CastChecked<UAnimBlueprint>(Template))) UAnimBlueprintExtension::RequestExtension(A,Extension->GetClass());
    if(FBlueprintEditorUtils::FindNewVariableIndex(A,TEXT("ActionStance"))==INDEX_NONE) {FEdGraphPinType Type;Type.PinCategory=UEdGraphSchema_K2::PC_Real;Type.PinSubCategory=UEdGraphSchema_K2::PC_Float;FBlueprintEditorUtils::AddMemberVariable(A,TEXT("ActionStance"),Type);}
    if(FBlueprintEditorUtils::FindNewVariableIndex(A,TEXT("bIsRising"))==INDEX_NONE) {FEdGraphPinType Type;Type.PinCategory=UEdGraphSchema_K2::PC_Boolean;FBlueprintEditorUtils::AddMemberVariable(A,TEXT("bIsRising"),Type);}
    FKismetEditorUtilities::CompileBlueprint(A);
    const auto* Schema=GetDefault<UEdGraphSchema_K2>(); TArray<UEdGraph*> Graphs;A->GetAllGraphs(Graphs);
    for(auto* G:Graphs) for(UEdGraphNode* N:G->Nodes)
    {
        if(auto* B=Cast<UAnimGraphNode_BlendSpacePlayer>(N)) { B->Node.SetBlendSpace(BS); if(B->FindPin(TEXT("Y"))->LinkedTo.IsEmpty()) { auto* V=Get(G,TEXT("ActionStance"));Schema->TryCreateConnection(V->FindPinChecked(TEXT("ActionStance")),B->FindPinChecked(TEXT("Y")));break; } }
        if(auto* S=Cast<UAnimGraphNode_SequencePlayer>(N)) if(S->Node.GetSequence()) { FString Name=S->Node.GetSequence()->GetName(); if(Name.Contains(TEXT("Falling_To_Landing"))||Name.Contains(TEXT("Land"))) S->Node.SetSequence(Sequences.FindRef(TEXT("Land"))); else if(Name.Contains(TEXT("Falling"))||Name.Contains(TEXT("Fall"))) S->Node.SetSequence(Sequences.FindRef(TEXT("Fall"))); }
    }
    auto* EG=FBlueprintEditorUtils::FindEventGraph(A); bool Patched=false;for(UEdGraphNode* N:EG->Nodes)if(N->NodeComment==TEXT("EnemyActionStance"))Patched=true;
    if(!Patched)
    {
        UK2Node_VariableSet* Tail=nullptr;UK2Node_CallFunction* Owner=nullptr;
        for(UEdGraphNode* N:EG->Nodes) { if(auto* S=Cast<UK2Node_VariableSet>(N)) if(S->VariableReference.GetMemberName()==TEXT("IsMoving"))Tail=S; if(auto* C=Cast<UK2Node_CallFunction>(N)) if(C->FunctionReference.GetMemberName()==TEXT("TryGetPawnOwner"))Owner=C; }
        if(!Tail||!Owner)return false;
        auto* Combat=CallNode(EG,AActor::StaticClass(),TEXT("ActorHasTag"));Combat->FindPinChecked(TEXT("Tag"))->DefaultValue=TEXT("EnemyCombat");
        auto* Taser=CallNode(EG,AActor::StaticClass(),TEXT("ActorHasTag"));Taser->FindPinChecked(TEXT("Tag"))->DefaultValue=TEXT("EnemyTaser");
        Schema->TryCreateConnection(Owner->GetReturnValuePin(),Combat->FindPinChecked(TEXT("self")));Schema->TryCreateConnection(Owner->GetReturnValuePin(),Taser->FindPinChecked(TEXT("self")));
        auto* Pick=CallNode(EG,UKismetMathLibrary::StaticClass(),TEXT("SelectFloat"));Pick->FindPinChecked(TEXT("A"))->DefaultValue=TEXT("1");Pick->FindPinChecked(TEXT("B"))->DefaultValue=TEXT("0");Schema->TryCreateConnection(Combat->GetReturnValuePin(),Pick->FindPinChecked(TEXT("bPickA")));
        auto* Armed=CallNode(EG,UKismetMathLibrary::StaticClass(),TEXT("SelectFloat"));Armed->FindPinChecked(TEXT("A"))->DefaultValue=TEXT("2");Schema->TryCreateConnection(Pick->GetReturnValuePin(),Armed->FindPinChecked(TEXT("B")));Schema->TryCreateConnection(Taser->GetReturnValuePin(),Armed->FindPinChecked(TEXT("bPickA")));
        auto* Set=Node<UK2Node_VariableSet>(EG);Set->VariableReference.SetSelfMember(TEXT("ActionStance"));Set->AllocateDefaultPins();Schema->TryCreateConnection(Armed->GetReturnValuePin(),Set->FindPinChecked(TEXT("ActionStance")));Schema->TryCreateConnection(Tail->GetThenPin(),Set->GetExecPin());
        int32 I=0;for(auto* N:TArray<UEdGraphNode*>{Combat,Taser,Pick,Armed,Set}){N->NodeComment=TEXT("EnemyActionStance");N->NodePosX=1800+(I%3)*280;N->NodePosY=700+(I/3)*220;++I;}
    }
    bool HasJump=false;for(UEdGraphNode* N:EG->Nodes)if(N->NodeComment==TEXT("EnemyJumpUpdate"))HasJump=true;
    if(!HasJump)
    {
        UK2Node_VariableSet* Tail=nullptr;UK2Node_CallFunction* Owner=nullptr;for(UEdGraphNode* N:EG->Nodes){if(auto* V=Cast<UK2Node_VariableSet>(N))if(V->VariableReference.GetMemberName()==TEXT("ActionStance"))Tail=V;if(auto* C=Cast<UK2Node_CallFunction>(N))if(C->FunctionReference.GetMemberName()==TEXT("TryGetPawnOwner"))Owner=C;}
        auto* Velocity=CallNode(EG,AActor::StaticClass(),TEXT("GetVelocity"));Schema->TryCreateConnection(Owner->GetReturnValuePin(),Velocity->FindPinChecked(TEXT("self")));
        auto* Break=CallNode(EG,UKismetMathLibrary::StaticClass(),TEXT("BreakVector"));Schema->TryCreateConnection(Velocity->GetReturnValuePin(),Break->FindPinChecked(TEXT("InVec")));
        auto* Rising=CallNode(EG,UKismetMathLibrary::StaticClass(),TEXT("Greater_DoubleDouble"));Schema->TryCreateConnection(Break->FindPinChecked(TEXT("Z")),Rising->FindPinChecked(TEXT("A")));
        auto* Set=Node<UK2Node_VariableSet>(EG);Set->VariableReference.SetSelfMember(TEXT("bIsRising"));Set->AllocateDefaultPins();Schema->TryCreateConnection(Rising->GetReturnValuePin(),Set->FindPinChecked(TEXT("bIsRising")));Schema->TryCreateConnection(Tail->GetThenPin(),Set->GetExecPin());
        for(auto* N:TArray<UEdGraphNode*>{Velocity,Break,Rising,Set})N->NodeComment=TEXT("EnemyJumpUpdate");
        for(auto* G:Graphs)
        {
            const auto OldNodes=G->Nodes;
            for(UEdGraphNode* N:OldNodes)if(auto* Fall=Cast<UAnimGraphNode_SequencePlayer>(N))if(Fall->Node.GetSequence()==Sequences.FindRef(TEXT("Fall")))
            {
                auto* Jump=Node<UAnimGraphNode_SequencePlayer>(G);Jump->Node.SetSequence(Sequences.FindRef(TEXT("Jump")));Jump->Node.SetLoopAnimation(false);Jump->AllocateDefaultPins();
                auto* Select=Node<UAnimGraphNode_BlendListByBool>(G);Select->PostPlacedNewNode();Select->AllocateDefaultPins();
                const auto Dest=Fall->FindPinChecked(TEXT("Pose"))->LinkedTo;Fall->FindPinChecked(TEXT("Pose"))->BreakAllPinLinks();
                Schema->TryCreateConnection(Jump->FindPinChecked(TEXT("Pose")),Select->FindPinChecked(TEXT("BlendPose_0")));Schema->TryCreateConnection(Fall->FindPinChecked(TEXT("Pose")),Select->FindPinChecked(TEXT("BlendPose_1")));
                auto* V=Get(G,TEXT("bIsRising"));Schema->TryCreateConnection(V->FindPinChecked(TEXT("bIsRising")),Select->FindPinChecked(TEXT("bActiveValue")));for(auto* D:Dest)Schema->TryCreateConnection(Select->FindPinChecked(TEXT("Pose")),D);
            }
        }
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(A);FCompilerResultsLog L;FKismetEditorUtilities::CompileBlueprint(A,EBlueprintCompileOptions::None,&L);return !L.NumErrors&&Save(A);
}
}
#endif
FString UProgressEnemyEditorLibrary::BuildEnemyActionAnimations()
{
#if WITH_EDITOR
    using namespace EnemyActions;
    FString Report;
    auto* Template=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/ABP_Enemy"));
    if(!Template)return TEXT("FAIL animation template missing");
    for(const auto& P:Profiles())
    {
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*P.Mesh);if(!Mesh)return TEXT("FAIL mesh ")+P.Mesh;
        auto* Skeleton=Mesh->GetSkeleton();FString Folder=Root+P.Name+TEXT("/");TMap<FString,UAnimSequence*> Sequences;TMap<FString,UAnimMontage*> Montages;
        for(const auto& Def:Specs()) {auto* S=Bake(Folder+TEXT("AS_")+Def.Name,Skeleton,Def);if(!S)return TEXT("FAIL bake ")+Def.Name;Sequences.Add(Def.Name,S);}
        auto* OriginalFinish=LoadObject<UAnimMontage>(nullptr,TEXT("/Game/Blueprints/CombatSystem/Animations/EnemyFinisherStruggleSuperrMontageGayMan"));
        auto* FinishSource=OriginalFinish&&OriginalFinish->SlotAnimTracks.Num()&&OriginalFinish->SlotAnimTracks[0].AnimTrack.AnimSegments.Num()?Cast<UAnimSequence>(OriginalFinish->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference()):nullptr;
        if(!FinishSource)return TEXT("FAIL finisher sequence");
        auto* Finish=Bake(Folder+TEXT("AS_Finisher"),Skeleton,{TEXT("Finisher"),TEXT(""),TEXT("base"),0},FinishSource);Sequences.Add(TEXT("Finisher"),Finish);
        for(const TCHAR* Name:{TEXT("LightLeft"),TEXT("LightRight"),TEXT("HeavyUppercut"),TEXT("HeavyElbow"),TEXT("TaserFire"),TEXT("TaserReload"),TEXT("BlockHit"),TEXT("HitLeft"),TEXT("HitRight"),TEXT("HitBody"),TEXT("Finisher"),TEXT("Death")}) { auto* M=Montage(Folder+TEXT("AM_")+Name,Sequences.FindRef(Name));if(!M)return FString(TEXT("FAIL montage "))+Name;Montages.Add(Name,M); }
        TArray<UAnimSequence*> Normal={Sequences[TEXT("Idle")],Sequences[TEXT("Walk")],Sequences[TEXT("Run")]};TArray<UAnimSequence*> Combat={Sequences[TEXT("CombatIdle")],Sequences[TEXT("CombatWalk")],Sequences[TEXT("CombatRun")]};TArray<UAnimSequence*> Armed={Sequences[TEXT("TaserAim")],Sequences[TEXT("TaserWalk")],Sequences[TEXT("TaserRun")]};
        if(!Blend(Folder+TEXT("BS_Locomotion"),Skeleton,{Normal},true)||!Blend(Folder+TEXT("BS_TaserLocomotion"),Skeleton,{Armed},true))return TEXT("FAIL 1D blendspace");
        auto* BS=Blend(Folder+TEXT("BS_ActionLocomotion"),Skeleton,{Normal,Combat,Armed},false);if(!BS||!AnimBlueprint(Folder+TEXT("ABP_EnemyActions"),Skeleton,BS,Sequences,Template))return TEXT("FAIL animation Blueprint ")+P.Name;
        auto* ABP=LoadObject<UAnimBlueprint>(nullptr,*(Folder+TEXT("ABP_EnemyActions")));
        auto Assign=[&](UBlueprint* BP,bool Native)
        {
            auto* CDO=Cast<ACharacter>(BP->GeneratedClass->GetDefaultObject());CDO->GetMesh()->SetSkeletalMeshAsset(Mesh);CDO->GetMesh()->SetAnimInstanceClass(ABP->GeneratedClass);
            SetObject(CDO,TEXT("BlockAnimation"),Sequences[TEXT("BlockHold")]);SetObject(CDO,TEXT("TaserMontage"),Montages[TEXT("TaserFire")]);SetObject(CDO,TEXT("TaserReloadMontage"),Montages[TEXT("TaserReload")]);SetObject(CDO,TEXT("BlockHitMontage"),Montages[TEXT("BlockHit")]);SetObject(CDO,TEXT("DeathMontage"),Montages[TEXT("Death")]);SetObject(CDO,Native?TEXT("HitReactionMontage"):TEXT("HitReaction"),Montages[TEXT("HitRight")]);SetObject(CDO,Native?TEXT("EnemyFinisherMontage"):TEXT("EnemyFinisher"),Montages[TEXT("Finisher")]);
            auto SetArray=[&](const TCHAR* Name,const TArray<FString>& Keys) {auto* Prop=CastField<FArrayProperty>(Property(CDO,Name));if(!Prop)return;FScriptArrayHelper A(Prop,Prop->ContainerPtrToValuePtr<void>(CDO));A.EmptyValues();auto* Inner=CastFieldChecked<FObjectPropertyBase>(Prop->Inner);for(const FString& K:Keys)Inner->SetObjectPropertyValue(A.GetRawPtr(A.AddValue()),Montages[K]);};
            SetArray(TEXT("MeleeMontages"),{TEXT("LightLeft"),TEXT("LightRight"),TEXT("HeavyUppercut"),TEXT("HeavyElbow")});SetArray(Native?TEXT("LightMeleeMontages"):TEXT("LightMontages"),{TEXT("LightLeft"),TEXT("LightRight")});SetArray(Native?TEXT("HeavyMeleeMontages"):TEXT("HeavyMontages"),{TEXT("HeavyUppercut"),TEXT("HeavyElbow")});Save(BP);
        };
        for(bool Native:{false,true})
        {
            FString BasePath=Native?TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy"):TEXT("/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy");
            auto* Base=LoadObject<UBlueprint>(nullptr,*BasePath);if(!Base)return TEXT("FAIL enemy base");
            UBlueprint* Target=Base;
            if(P.Name!=TEXT("Nurse")) {FString Name=(Native?TEXT("BP_ProgressEnemy_"):TEXT("BP_Enemy_"))+P.Name; FString Path=Folder+Name;Target=LoadObject<UBlueprint>(nullptr,*Path);if(!Target)Target=FKismetEditorUtilities::CreateBlueprint(Base->GeneratedClass,CreatePackage(*Path),FName(*Name),BPTYPE_Normal,UBlueprint::StaticClass(),UBlueprintGeneratedClass::StaticClass());}
            Assign(Target,Native);
        }
        // Existing enemy archetypes retain their behavior graphs and receive the corresponding rig's locomotion/punches.
        FString LegacyPath=TEXT("/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/")+P.Legacy;
        auto* Legacy=LoadObject<UBlueprint>(nullptr,*LegacyPath);if(Legacy){auto* C=Cast<ACharacter>(Legacy->GeneratedClass->GetDefaultObject());C->GetMesh()->SetAnimInstanceClass(ABP->GeneratedClass);auto* Prop=CastField<FArrayProperty>(Property(C,TEXT("PunchAnims")));if(Prop){FScriptArrayHelper A(Prop,Prop->ContainerPtrToValuePtr<void>(C));A.EmptyValues();for(const TCHAR* K:{TEXT("LightLeft"),TEXT("LightRight"),TEXT("HeavyUppercut")})CastFieldChecked<FObjectPropertyBase>(Prop->Inner)->SetObjectPropertyValue(A.GetRawPtr(A.AddValue()),Montages[K]);}Save(Legacy);}
        Report+=FString::Printf(TEXT("PASS %s: %d sequences, %d montages, 3 blendspaces, generic animation Blueprint and enemy defaults\n"),*P.Name,Sequences.Num(),Montages.Num());
    }
    const FString Contacts=InstallEnemyMeleeContactTimes();
    if(!Contacts.StartsWith(TEXT("PASS")))return Contacts;
    const FString Finishers=RepairEnemyFinishers();
    if(!Finishers.StartsWith(TEXT("PASS")))return Finishers;
    return TEXT("PASS\n")+Report+Contacts+Finishers;
#else
    return TEXT("Editor only");
#endif
}

FString UProgressEnemyEditorLibrary::VerifyEnemyActionAnimations()
{
    FString Report;
#if WITH_EDITOR
    using namespace EnemyActions;int32 Failures=0;auto Check=[&](bool B,const FString& N){Report+=(B?TEXT("PASS "):TEXT("FAIL "))+N+TEXT("\n");if(!B)++Failures;};
    for(const auto& P:Profiles())
    {
        FString Folder=Root+P.Name+TEXT("/");auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*P.Mesh);auto* Skeleton=Mesh->GetSkeleton();
        for(const auto& D:Specs())
        {
            auto* S=Seq(Folder+TEXT("AS_")+D.Name);Check(S&&S->GetSkeleton()==Skeleton&&S->GetPlayLength()>.1,P.Name+TEXT(" ")+D.Name+TEXT(" has correct skeleton and duration"));
            if(!S)continue;const auto& R=Skeleton->GetReferenceSkeleton();double Motion=0;bool Finite=true;for(int32 B=0;B<R.GetNum();++B){FTransform A,BT;S->GetBoneTransform(A,FSkeletonPoseBoneIndex(B),.1,true);S->GetBoneTransform(BT,FSkeletonPoseBoneIndex(B),FMath::Min(.65,double(S->GetPlayLength())*.8),true);Finite&=!A.ContainsNaN()&&!BT.ContainsNaN();Motion=FMath::Max(Motion,A.GetRotation().AngularDistance(BT.GetRotation()));}Check(Finite,P.Name+TEXT(" ")+D.Name+TEXT(" finite evaluated bone transforms"));
            if(D.Mode==TEXT("base")&&D.Name!=TEXT("Idle"))Check(Motion>.001,P.Name+TEXT(" ")+D.Name+TEXT(" contains temporal bone motion"));
            if(D.Mode==TEXT("aim")||D.Mode==TEXT("block")||D.Mode==TEXT("combat")||D.Name==TEXT("Idle")){bool Seamless=true;for(int32 B=0;B<R.GetNum();++B){FTransform First,Last;S->GetBoneTransform(First,FSkeletonPoseBoneIndex(B),0,true);S->GetBoneTransform(Last,FSkeletonPoseBoneIndex(B),S->GetPlayLength(),true);Seamless&=First.Equals(Last,.001);}Check(Seamless,P.Name+TEXT(" ")+D.Name+TEXT(" closes seamlessly"));}
        }
        auto* BS=LoadObject<UBlendSpace>(nullptr,*(Folder+TEXT("BS_ActionLocomotion")));Check(BS&&BS->GetNumberOfBlendSamples()==12,P.Name+TEXT(" action blendspace has 12 speed/stance samples"));
        if(BS)for(FVector Input:{FVector(80,0,0),FVector(250,1,0),FVector(500,2,0),FVector(200,.5,0)}){TArray<FBlendSampleData> Weights;int32 Cache=0;Check(BS->GetSamplesFromBlendInput(Input,Weights,Cache,true)&&!Weights.IsEmpty(),P.Name+TEXT(" blendspace interpolates ")+Input.ToString());}
        auto* ABP=LoadObject<UAnimBlueprint>(nullptr,*(Folder+TEXT("ABP_EnemyActions")));FCompilerResultsLog L;if(ABP)FKismetEditorUtilities::CompileBlueprint(ABP,EBlueprintCompileOptions::None,&L);Check(ABP&&ABP->ParentClass==UAnimInstance::StaticClass()&&!L.NumErrors,P.Name+TEXT(" generic engine-parent animation Blueprint compiles"));
        if(ABP)
        {
            FPreviewScene Preview(FPreviewScene::ConstructionValues().SetEditor(true).SetTransactional(false));auto* C=Preview.GetWorld()->SpawnActor<ACharacter>();C->GetMesh()->SetSkeletalMeshAsset(Mesh);C->GetMesh()->SetAnimInstanceClass(ABP->GeneratedClass);C->GetMesh()->SetUpdateAnimationInEditor(true);C->GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;C->GetMesh()->InitAnim(true);
            C->Tags.AddUnique(TEXT("EnemyTaser"));C->GetMesh()->TickAnimation(.1,false);C->GetMesh()->RefreshBoneTransforms();Check(FMath::IsNearlyEqual(Number(C->GetMesh()->GetAnimInstance(),TEXT("ActionStance")),2.0),P.Name+TEXT(" taser tag drives armed blendspace row"));
            auto* Fire=LoadObject<UAnimMontage>(nullptr,*(Folder+TEXT("AM_TaserFire")));Check(Fire&&C->PlayAnimMontage(Fire)>0,P.Name+TEXT(" taser montage plays on the target mesh"));C->GetMesh()->TickAnimation(.5,false);C->GetMesh()->RefreshBoneTransforms();Check(C->GetMesh()->GetComponentSpaceTransforms().Num()>20,P.Name+TEXT(" montage evaluates a full skeleton"));C->Destroy();
            auto* Air=Preview.GetWorld()->SpawnActor<ACharacter>();Air->GetMesh()->SetSkeletalMeshAsset(Mesh);Air->GetMesh()->SetAnimInstanceClass(ABP->GeneratedClass);Air->GetMesh()->InitAnim(true);Air->GetCharacterMovement()->Velocity=FVector(0,0,400);Air->GetMesh()->TickAnimation(.05,false);Check(Bool(Air->GetMesh()->GetAnimInstance(),TEXT("bIsRising")),P.Name+TEXT(" upward velocity selects jump pose"));Air->GetCharacterMovement()->Velocity=FVector(0,0,-400);Air->GetMesh()->TickAnimation(.05,false);Check(!Bool(Air->GetMesh()->GetAnimInstance(),TEXT("bIsRising")),P.Name+TEXT(" downward velocity selects falling pose"));
            for(const TCHAR* Name:{TEXT("LightLeft"),TEXT("LightRight"),TEXT("HeavyUppercut"),TEXT("HeavyElbow"),TEXT("TaserReload"),TEXT("BlockHit"),TEXT("HitLeft"),TEXT("HitRight"),TEXT("HitBody"),TEXT("Finisher"),TEXT("Death")}){auto* M=LoadObject<UAnimMontage>(nullptr,*(Folder+TEXT("AM_")+Name));Check(M&&M->GetSkeleton()==Skeleton&&Air->PlayAnimMontage(M)>0,P.Name+TEXT(" ")+Name+TEXT(" montage plays on correct rig"));}Air->Destroy();
        }
    }
    Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failures);
#endif
    return Report;
}


FString UProgressEnemyEditorLibrary::RepairEnemyActionLegs()
{
#if WITH_EDITOR
    using namespace EnemyActions;
    int32 Replaced=0,Unlocked=0;
    for(const auto& P:Profiles())
    {
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*P.Mesh);
        if(!Mesh)return TEXT("FAIL missing mesh ")+P.Name;
        const FString Folder=Root+P.Name+TEXT("/");
        for(const auto& D:Specs())
        {
            UAnimSequence* S=nullptr;
            if(!LegacyActionSource(D.Name).IsEmpty())
            {
                S=Bake(Folder+TEXT("AS_")+D.Name,Mesh->GetSkeleton(),D);
                if(!S||!Montage(Folder+TEXT("AM_")+D.Name,S))return TEXT("FAIL action ")+P.Name+TEXT(" ")+D.Name;
                ++Replaced;
            }
            else S=Seq(Folder+TEXT("AS_")+D.Name);
            if(!S)return TEXT("FAIL sequence ")+D.Name;
            // These Mixamo rigs use Hips as their root. Locking that root removes
            // the weight shift that the animated legs depend on. Actor movement
            // remains controlled by CharacterMovement, with root motion disabled.
            S->bForceRootLock=false;S->bEnableRootMotion=false;
            S->PostEditChange();if(!Save(S))return TEXT("FAIL save ")+D.Name;
            ++Unlocked;
        }
        auto* Finish=Seq(Folder+TEXT("AS_Finisher"));
        if(Finish){Finish->bForceRootLock=false;Finish->bEnableRootMotion=false;Finish->PostEditChange();if(!Save(Finish))return TEXT("FAIL finisher save");++Unlocked;}
    }
    return FString::Printf(TEXT("PASS reused %d previous full-body attack/hit clips; preserved pelvis animation in %d sequences\n"),Replaced,Unlocked);
#else
    return TEXT("Editor only");
#endif
}

FString UProgressEnemyEditorLibrary::RepairEnemyFinishers()
{
#if WITH_EDITOR
    using namespace EnemyActions;
    auto* Original=LoadObject<UAnimMontage>(nullptr,TEXT("/Game/Blueprints/CombatSystem/Animations/EnemyFinisherStruggleSuperrMontageGayMan"));
    if(!Original||Original->SlotAnimTracks.IsEmpty())return TEXT("FAIL original finisher missing");
    FString Report=TEXT("PASS restored complete original finisher montage timing and all segments\n");
    for(const auto& P:Profiles())
    {
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*P.Mesh);
        const FString Folder=Root+P.Name+TEXT("/");
        auto* M=LoadObject<UAnimMontage>(nullptr,*(Folder+TEXT("AM_Finisher")));
        if(!Mesh||!M)return TEXT("FAIL finisher rig asset ")+P.Name;
        M->SlotAnimTracks=Original->SlotAnimTracks;
        TMap<UAnimSequence*,UAnimSequence*> Baked;
        for(auto& Slot:M->SlotAnimTracks)
        {
            // These rigs' animation Blueprints consume DefaultSlot.
            Slot.SlotName=TEXT("DefaultSlot");
            for(auto& Segment:Slot.AnimTrack.AnimSegments)
            {
                auto* Source=Cast<UAnimSequence>(Segment.GetAnimReference());
                if(!Source)return TEXT("FAIL unsupported finisher segment");
                auto* Target=Baked.FindRef(Source);
                if(!Target)
                {
                    const FString Name=Baked.IsEmpty()?TEXT("AS_Finisher"):FString::Printf(TEXT("AS_Finisher_%d"),Baked.Num());
                    Target=Bake(Folder+Name,Mesh->GetSkeleton(),{TEXT("Finisher"),TEXT(""),TEXT("base"),0},Source);
                    if(!Target)return TEXT("FAIL bake finisher");
                    Baked.Add(Source,Target);
                }
                Report+=FString::Printf(TEXT("%s source=%s start=%.3f end=%.3f rate=%.3f loops=%d position=%.3f\n"),*P.Name,*Source->GetPathName(),Segment.AnimStartTime,Segment.AnimEndTime,Segment.AnimPlayRate,Segment.LoopingCount,Segment.StartPos);
                Segment.SetAnimReference(Target);
            }
        }
        M->SetSkeleton(Mesh->GetSkeleton());M->SetCompositeLength(Original->GetPlayLength());
        M->BlendIn=Original->BlendIn;M->BlendOut=Original->BlendOut;
        // Hold the final struggle pose until the paired finisher kills/ragdolls it.
        M->bEnableAutoBlendOut=false;M->CompositeSections=Original->CompositeSections;
        M->PostEditChange();if(!Save(M))return TEXT("FAIL save finisher montage");
        Report+=FString::Printf(TEXT("%s duration=%.3f\n"),*P.Name,M->GetPlayLength());
    }
    return Report;
#else
    return TEXT("Editor only");
#endif
}

FString UProgressEnemyEditorLibrary::VerifyEnemyActionLegs()
{
    FString Report;
#if WITH_EDITOR
    using namespace EnemyActions;
    int32 Failures=0;
    auto Check=[&](bool B,const FString& N){Report+=(B?TEXT("PASS "):TEXT("FAIL "))+N+TEXT("\n");if(!B)++Failures;};
    FString CSV=TEXT("Rig,Action,Frame,Time,Bone,X,Y,Z\n");
    FPreviewScene Preview(FPreviewScene::ConstructionValues().SetEditor(true).SetTransactional(false));
    for(const auto& P:Profiles())
    {
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*P.Mesh);const auto& R=Mesh->GetSkeleton()->GetReferenceSkeleton();
        auto* C=Preview.GetWorld()->SpawnActor<ACharacter>();auto* Component=C->GetMesh();
        Component->SetSkeletalMeshAsset(Mesh);Component->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Component->SetUpdateAnimationInEditor(true);Component->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        for(const auto& D:Specs())
        {
            auto* S=Seq(Root+P.Name+TEXT("/AS_")+D.Name);
            Check(S&&!S->bEnableRootMotion&&!S->bForceRootLock,P.Name+TEXT(" ")+D.Name+TEXT(" preserves the animated pelvis without actor root motion"));
            if(!S||LegacyActionSource(D.Name).IsEmpty())continue;
            Component->InitAnim(true);Component->SetAnimation(S);
            bool RootMatches=true,LegsMatch=true,FeetBelowHips=true,Finite=true;
            for(int32 F=0;F<=8;++F)
            {
                const float Time=FMath::Min(S->GetPlayLength()-.0001f,S->GetPlayLength()*F/8.f);
                Component->SetPosition(Time,false);Component->TickAnimation(0,false);Component->RefreshBoneTransforms();
                const auto& Actual=Component->GetComponentSpaceTransforms();
                TArray<FTransform> Expected;Expected.SetNum(R.GetNum());
                int32 Hips=INDEX_NONE;TArray<int32> Feet;
                for(int32 B=0;B<R.GetNum();++B)
                {
                    FTransform Local;S->GetBoneTransform(Local,FSkeletonPoseBoneIndex(B),Time,true);
                    const int32 Parent=R.GetParentIndex(B);Expected[B]=Parent==INDEX_NONE?Local:Local*Expected[Parent];
                    const FString Bone=Canon(R.GetBoneName(B));
                    if(Parent==INDEX_NONE)RootMatches&=Actual.IsValidIndex(B)&&Actual[B].Equals(Expected[B],.02);
                    if(Bone==TEXT("hips"))Hips=B;
                    if(Bone==TEXT("leftfoot")||Bone==TEXT("rightfoot"))Feet.Add(B);
                    if(Actual.IsValidIndex(B))
                    {
                        Finite&=!Actual[B].ContainsNaN();
                        if(Bone.Contains(TEXT("leg"))||Bone.Contains(TEXT("foot")))LegsMatch&=Actual[B].GetLocation().Equals(Expected[B].GetLocation(),.1);
                        if(Bone==TEXT("hips")||Bone.Contains(TEXT("leg"))||Bone.Contains(TEXT("foot"))||Bone.Contains(TEXT("toe"))||Bone.Contains(TEXT("spine"))||Bone==TEXT("head")||Bone.Contains(TEXT("arm"))||Bone.Contains(TEXT("hand")))
                        {
                            const FVector V=Actual[B].GetLocation();CSV+=FString::Printf(TEXT("%s,%s,%d,%.5f,%s,%.5f,%.5f,%.5f\n"),*P.Name,*D.Name,F,Time,*Bone,V.X,V.Y,V.Z);
                        }
                    }
                }
                for(int32 Foot:Feet)FeetBelowHips&=Hips!=INDEX_NONE&&Actual.IsValidIndex(Foot)&&Actual[Hips].GetLocation().Z-Actual[Foot].GetLocation().Z>25;
            }
            const FString Label=P.Name+TEXT(" ")+D.Name;
            Check(RootMatches,Label+TEXT(" evaluated pelvis follows its clip throughout the action"));
            Check(LegsMatch&&Finite,Label+TEXT(" evaluated knees/feet preserve the full-body performance"));
            Check(FeetBelowHips,Label+TEXT(" feet remain below the pelvis throughout the action"));
        }
        C->Destroy();
    }
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("EnemyLegs");IFileManager::Get().MakeDirectory(*Folder,true);
    FFileHelper::SaveStringToFile(CSV,*(Folder/TEXT("EvaluatedPoses.csv")));
    Report+=FString::Printf(TEXT("RESULT failures=%d\n"),Failures);
#endif
    return Report;
}
FString UProgressEnemyEditorLibrary::InstallEnemyMeleeContactTimes()
{
#if WITH_EDITOR
    using namespace EnemyActions;
    FString Report=TEXT("PASS\n");
    FString CSV=TEXT("Rig,Action,ContactSeconds,ForwardReach\n");
    for(const auto& P:Profiles())
    {
        const FString Folder=Root+P.Name+TEXT("/");
        const FString BPPath=P.Name==TEXT("Nurse")?TEXT("/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy"):Folder+TEXT("BP_ProgressEnemy_")+P.Name;
        auto* BP=LoadObject<UBlueprint>(nullptr,*BPPath);
        const FTransform MeshToActor=CastChecked<ACharacter>(BP->GeneratedClass->GetDefaultObject())->GetMesh()->GetRelativeTransform();
        for(const TCHAR* Action:{TEXT("LightLeft"),TEXT("LightRight"),TEXT("HeavyUppercut"),TEXT("HeavyElbow")})
        {
            auto* S=Seq(Folder+TEXT("AS_")+Action);auto* M=LoadObject<UAnimMontage>(nullptr,*(Folder+TEXT("AM_")+Action));
            if(!S||!M)return TEXT("FAIL missing contact animation");
            const auto& R=S->GetSkeleton()->GetReferenceSkeleton();
            TArray<float> Reach;const int32 Count=FMath::CeilToInt(S->GetPlayLength()*120);
            for(int32 F=0;F<=Count;++F)
            {
                TArray<FTransform> Pose;Pose.SetNum(R.GetNum());float Forward=-10000;
                for(int32 B=0;B<R.GetNum();++B)
                {
                    FTransform Local;S->GetBoneTransform(Local,FSkeletonPoseBoneIndex(B),FMath::Min(F/120.f,S->GetPlayLength()),true);
                    const int32 Parent=R.GetParentIndex(B);Pose[B]=Parent==INDEX_NONE?Local:Local*Pose[Parent];
                    const FString Name=Canon(R.GetBoneName(B));
                    if(Name==TEXT("lefthand")||Name==TEXT("righthand"))Forward=FMath::Max(Forward,float(MeshToActor.TransformPosition(Pose[B].GetLocation()).X));
                }
                Reach.Add(Forward);
            }
            const float Peak=FMath::Max(Reach);
            int32 Contact=0;for(int32 F=1;F<Reach.Num();++F)if(Reach[F]>=Peak-.5f){Contact=F;break;}
            const float Time=Contact/120.f;
            M->Notifies.RemoveAll([](const FAnimNotifyEvent& E){return E.NotifyName==TEXT("EnemyMeleeContact")||Cast<UAnimNotify_ProgressEnemyMeleeContact>(E.Notify)!=nullptr;});
            FAnimNotifyEvent Event;Event.NotifyName=TEXT("EnemyMeleeContact");Event.Notify=NewObject<UAnimNotify_ProgressEnemyMeleeContact>(M);Event.Link(M,Time);Event.TriggerTimeOffset=0;
            M->Notifies.Add(Event);M->SortNotifies();M->PostEditChange();if(!Save(M))return TEXT("FAIL contact save");
            CSV+=FString::Printf(TEXT("%s,%s,%.5f,%.2f\n"),*P.Name,Action,Time,Peak);
            Report+=FString::Printf(TEXT("%s %s contact=%.3fs reach=%.1fcm\n"),*P.Name,Action,Time,Peak);
        }
    }
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("EnemyAnimationPlaytest");IFileManager::Get().MakeDirectory(*Folder,true);FFileHelper::SaveStringToFile(CSV,*(Folder/TEXT("ContactTimes.csv")));
    return Report;
#else
    return TEXT("Editor only");
#endif
}
FString UProgressEnemyEditorLibrary::InstallEnemyAttackProtection()
{
#if WITH_EDITOR
    using namespace EnemyActions;
    auto* BP=LoadObject<UBlueprint>(nullptr,TEXT("/Game/Blueprints/CombatSystem/HitReact/AC_HitStop"));
    if(!BP)return TEXT("FAIL missing hit-stop component");
    TArray<UEdGraph*> Graphs;BP->GetAllGraphs(Graphs);
    for(auto* G:Graphs)for(UEdGraphNode* N:G->Nodes)
        if(N->NodeComment==TEXT("Committed enemy attack hitstop guard"))return TEXT("PASS existing hitstop protection");
    for(auto* G:Graphs)for(UEdGraphNode* N:G->Nodes)
    {
        auto* Event=Cast<UK2Node_CustomEvent>(N);
        const bool Entry=(Event&&Event->CustomFunctionName==TEXT("BeginHitStop"))||(G->GetFName()==TEXT("BeginHitStop")&&N->IsA<UK2Node_FunctionEntry>());
        if(!Entry)continue;
        auto* Out=N->FindPin(UEdGraphSchema_K2::PN_Then);if(!Out)return TEXT("FAIL hitstop entry has no exec");
        const auto Old=Out->LinkedTo;Out->BreakAllPinLinks();
        auto* Owner=CallNode(G,UActorComponent::StaticClass(),TEXT("GetOwner"));
        auto* Committed=CallNode(G,UProgressEnemyAnimationLibrary::StaticClass(),TEXT("IsEnemyAttackCommitted"));
        auto* Branch=Node<UK2Node_IfThenElse>(G);Branch->AllocateDefaultPins();Branch->NodeComment=TEXT("Committed enemy attack hitstop guard");
        const auto* Schema=GetDefault<UEdGraphSchema_K2>();
        Schema->TryCreateConnection(Owner->GetReturnValuePin(),Committed->FindPinChecked(TEXT("Enemy")));
        Schema->TryCreateConnection(Committed->GetReturnValuePin(),Branch->GetConditionPin());Schema->TryCreateConnection(Out,Branch->GetExecPin());
        for(auto* Link:Old)Schema->TryCreateConnection(Branch->GetElsePin(),Link);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FCompilerResultsLog Log;FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&Log);
        return !Log.NumErrors&&Save(BP)?TEXT("PASS hitstop cannot freeze committed enemy attacks"):TEXT("FAIL hitstop protection compile/save");
    }
    return TEXT("FAIL missing BeginHitStop entry");
#else
    return TEXT("Editor only");
#endif
}
