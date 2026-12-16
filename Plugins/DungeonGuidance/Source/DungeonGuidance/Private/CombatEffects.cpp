#include "CombatEffects.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/ActorComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
namespace
{
const TCHAR *Systems[] = {TEXT("/Game/ShaderMats/Blood.Blood"),
                          TEXT("/Game/ShaderMats/Spark.Spark"),
                          TEXT("/Game/ShaderMats/Explosion.Explosion"),
                          TEXT("/Game/ShaderMats/DistortionOrb.DistortionOrb"),
                          TEXT("/Game/ShaderMats/M_Shaders/Heeaat.Heeaat"),
                          TEXT("/Game/Blueprints/CombatSystem/HitReact/NS_HitVFX.NS_HitVFX"),
                          TEXT("/Game/ShaderMats/Gameplay/NS_StunArc.NS_StunArc"),
                          TEXT("/Game/ShaderMats/Gameplay/NS_HealingPulse.NS_HealingPulse"),
                          TEXT("/Game/ShaderMats/Gameplay/NS_KeyBurst.NS_KeyBurst")};
const TCHAR *StatusMaterials[] = {TEXT("/Game/ShaderMats/Gameplay/M_StunArc.M_StunArc"),
                                  TEXT("/Game/ShaderMats/Gameplay/M_HealingPulse.M_HealingPulse"),
                                  TEXT("/Game/ShaderMats/Gameplay/M_KeyBurst.M_KeyBurst")};
void SetStatusMaterial(UNiagaraComponent *Component, int32 Index, double Now)
{
    if (!Component || Index < 6 || Index > 8)
        return;
    auto *Base = LoadObject<UMaterialInterface>(nullptr, StatusMaterials[Index - 6]);
    if (auto *M = Base ? UMaterialInstanceDynamic::Create(Base, Component) : nullptr)
    {
        M->SetScalarParameterValue(TEXT("StartTime"), Now);
        M->SetScalarParameterValue(TEXT("Duration"), Index == 7 ? .9f : 1.1f);
        Component->SetVariableMaterial(TEXT("User.FXMaterial"), M);
    }
}
AActor *ContextActor(UObject *Context)
{
    auto *C = Cast<UActorComponent>(Context);
    return C ? C->GetOwner() : Cast<AActor>(Context);
}
double HealthValue(AActor *Actor)
{
    if (!Actor)
        return -1;
    for (auto *C : Actor->GetComponents())
        if (C && C->GetClass()->GetName().Contains(TEXT("Health")))
            if (auto *P = FindFProperty<FNumericProperty>(C->GetClass(), TEXT("CurrentHealth")))
                return P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(C));
    return -1;
}
bool Dead(AActor *A)
{
    return !IsValid(A) || A->IsActorBeingDestroyed() || HealthValue(A) == 0;
}
bool SourceGone(UObject *O)
{
    if (!IsValid(O))
        return true;
    if (auto *A = Cast<AActor>(O))
        return A->IsActorBeingDestroyed();
    if (auto *C = Cast<UActorComponent>(O))
        return !IsValid(C->GetOwner()) || C->GetOwner()->IsActorBeingDestroyed();
    return false;
}
UCombatEffectsSubsystem *Effects(UObject *Context)
{
    auto *W = Context ? Context->GetWorld() : nullptr;
    return W ? W->GetSubsystem<UCombatEffectsSubsystem>() : nullptr;
}
} // namespace
void UCombatEffectsSubsystem::Play(ECombatParticle Effect, FVector Location, FRotator Rotation)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(Location.SizeSquared()) ||
        int32(Effect) >= UE_ARRAY_COUNT(Systems))
        return;
    if (!Spawner.IsValid())
    {
        auto *Class =
            LoadClass<AActor>(nullptr, TEXT("/Game/ShaderMats/ImpactParticleManager.ImpactParticleManager_C"));
        if (!Class)
            return;
        for (TActorIterator<AActor> I(GetWorld(), Class); I; ++I)
        {
            Spawner = *I;
            break;
        }
        if (!Spawner.IsValid())
        {
            FActorSpawnParameters P;
            P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Spawner = GetWorld()->SpawnActor<AActor>(Class, FTransform::Identity, P);
        }
    }
    auto *Manager = Spawner.Get();
    auto *F = Manager ? Manager->FindFunction(TEXT("CreateImpactEffect")) : nullptr;
    if (!F)
        return;
    FStructOnScope Args(F);
    FindFProperty<FIntProperty>(F, TEXT("index"))->SetPropertyValue_InContainer(Args.GetStructMemory(), int32(Effect));
    *FindFProperty<FStructProperty>(F, TEXT("Location"))->ContainerPtrToValuePtr<FVector>(Args.GetStructMemory()) =
        Location;
    *FindFProperty<FStructProperty>(F, TEXT("Rotation"))->ContainerPtrToValuePtr<FRotator>(Args.GetStructMemory()) =
        Rotation;
    Manager->ProcessEvent(F, Args.GetStructMemory());
}
void UCombatEffectsSubsystem::SpawnManaged(AActor *Manager, int32 Index, FVector Location, FRotator Rotation)
{
    if (!Manager || Manager->GetWorld() != GetWorld() || Index < 0 || Index >= UE_ARRAY_COUNT(Systems) ||
        GetWorld()->GetNetMode() == NM_DedicatedServer)
        return;
    Active.RemoveAll([](const auto &C) { return !C.IsValid(); });
    if (Active.Num() >= 48)
        return;
    UNiagaraSystem *System = nullptr;
    if (auto *P = FindFProperty<FArrayProperty>(Manager->GetClass(), TEXT("Effects")))
    {
        FScriptArrayHelper A(P, P->ContainerPtrToValuePtr<void>(Manager));
        if (A.IsValidIndex(Index))
            if (auto *O = CastField<FObjectPropertyBase>(P->Inner))
                System = Cast<UNiagaraSystem>(O->GetObjectPropertyValue(A.GetRawPtr(Index)));
    }
    if (!System)
        System = LoadObject<UNiagaraSystem>(nullptr, Systems[Index]);
    if (!System)
        return;
    Played.FindOrAdd(ECombatParticle(Index))++;
    // A headless game still exercises routing without trying to allocate a renderer.
    if (!FApp::CanEverRender())
        return;
    const float Scale[] = {.55f, .5f, .65f, .7f, .22f, .65f, 1.f, 1.f, 1.f};
    const float Lifetime[] = {1.5f, .65f, 2.f, 1.f, .35f, .7f, 1.25f, .9f, 1.1f};
    auto *C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Manager, System, Location, Rotation, FVector(Scale[Index]),
                                                             true, Index < 6, ENCPoolMethod::None, false);
    if (!C)
        return;
    SetStatusMaterial(C, Index, GetWorld()->GetTimeSeconds());
    if (Index >= 6)
        C->Activate();
    Active.Add(C);
    TWeakObjectPtr<UNiagaraComponent> Weak = C;
    FTimerHandle Timer;
    GetWorld()->GetTimerManager().SetTimer(Timer,
                                           FTimerDelegate::CreateWeakLambda(this,
                                                                            [Weak]() {
                                                                                if (Weak.IsValid())
                                                                                    Weak->DestroyComponent();
                                                                            }),
                                           Lifetime[Index], false);
}
void UCombatEffectLibrary::PlayImpact(UObject *Context, int32 Index, FVector Location, FRotator Rotation)
{
    if (Index >= 0 && Index < UE_ARRAY_COUNT(Systems))
        if (auto *S = Effects(Context))
            S->Play(ECombatParticle(Index), Location, Rotation);
}
void UCombatEffectLibrary::DamageFeedback(UObject *Context, float Amount, bool Blocked)
{
    auto *C = Cast<UActorComponent>(Context);
    auto *A = C ? C->GetOwner() : Cast<AActor>(Context);
    if (!A || Amount <= 0)
        return;
    const FVector Point = A->GetActorLocation() + FVector(0, 0, 45);
    PlayImpact(A, Blocked ? 1 : 0, Point, A->GetActorRotation());
    if (!Blocked)
        PlayImpact(A, 5, Point, A->GetActorRotation());
}
void UCombatEffectLibrary::TaserFeedback(UObject *Context, FVector Location)
{
    auto *C = Cast<UActorComponent>(Context);
    auto *A = C ? C->GetOwner() : Cast<AActor>(Context);
    if (A && A->GetWorld())
    {
        FVector Start;
        FRotator View;
        A->GetActorEyesViewPoint(Start, View);
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CombatTaserEffect), false, A);
        if (A->GetWorld()->LineTraceSingleByChannel(Hit, Start, Location, ECC_Visibility, Query))
            Location = Hit.ImpactPoint;
    }
    PlayImpact(Context, 1, Location, FRotator::ZeroRotator);
}
void UCombatEffectLibrary::SpawnManagedEffect(UObject *Context, int32 Index, FVector Location, FRotator Rotation)
{
    if (auto *S = Effects(Context))
        S->SpawnManaged(Cast<AActor>(Context), Index, Location, Rotation);
}

TStatId UCombatEffectsSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatEffectsSubsystem, STATGROUP_Tickables);
}
bool UCombatEffectsSubsystem::HasStunVisual(AActor *Target) const
{
    return Stuns.Contains(Target);
}
UNiagaraComponent *UCombatEffectsSubsystem::SpawnStatus(int32 Index, FVector Location, AActor *AttachTarget)
{
    Active.RemoveAll([](const auto &C) { return !C.IsValid(); });
    if (Active.Num() >= 48 || !FApp::CanEverRender())
        return nullptr;
    auto *System = LoadObject<UNiagaraSystem>(nullptr, Systems[Index]);
    if (!System)
        return nullptr;
    auto *C =
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Location, FRotator::ZeroRotator,
                                                       FVector::OneVector, false, false, ENCPoolMethod::None, false);
    if (C)
    {
        if (AttachTarget && AttachTarget->GetRootComponent())
        {
            USceneComponent *Parent = AttachTarget->GetRootComponent();
            if (auto *Pawn = Cast<APawn>(AttachTarget))
                if (auto *PC = Cast<APlayerController>(Pawn->GetController()))
                    if (PC->IsLocalController())
                    {
                        TArray<UCameraComponent *> Cameras;
                        AttachTarget->GetComponents(Cameras);
                        for (auto *Camera : Cameras)
                            if (Camera->IsActive())
                            {
                                Parent = Camera;
                                C->SetWorldLocation(Camera->GetComponentLocation() + Camera->GetForwardVector() * 100 -
                                                    Camera->GetUpVector() * 12);
                                break;
                            }
                    }
            C->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
        }
        SetStatusMaterial(C, Index, GetWorld()->GetTimeSeconds());
        Active.Add(C);
        C->Activate();
    }
    return C;
}
void UCombatEffectsSubsystem::SyncStun(AActor *Target, UObject *Source, float Remaining)
{
    if (!Target || Target->GetWorld() != GetWorld() || !Source || GetWorld()->GetNetMode() == NM_DedicatedServer)
        return;
    if (Remaining > 0 && FMath::IsFinite(Remaining) && !Dead(Target) && !SourceGone(Source))
    {
        auto &V = Stuns.FindOrAdd(Target);
        V.Sources.Add(Source, GetWorld()->GetTimeSeconds() + Remaining);
        if (!V.Started)
        {
            V.Started = true;
            Played.FindOrAdd(ECombatParticle::StunArc)++;
        }
        if (FApp::CanEverRender() && (!V.Component.IsValid() || V.Component->IsComplete()))
        {
            if (V.Component.IsValid())
                V.Component->DestroyComponent();
            V.Component = SpawnStatus(6, Target->GetActorLocation() + FVector(0, 0, 35), Target);
        }
    }
    else if (auto *V = Stuns.Find(Target))
    {
        V->Sources.Remove(Source);
        if (V->Sources.IsEmpty() || Dead(Target))
        {
            if (V->Component.IsValid())
                V->Component->DestroyComponent();
            Stuns.Remove(Target);
        }
    }
}
void UCombatEffectsSubsystem::Tick(float DeltaTime)
{
    if (!GetWorld())
        return;
    double Now = GetWorld()->GetTimeSeconds();
    for (auto It = Stuns.CreateIterator(); It; ++It)
    {
        auto &V = It.Value();
        for (auto S = V.Sources.CreateIterator(); S; ++S)
            if (SourceGone(S.Key().Get()) || S.Value() <= Now)
                S.RemoveCurrent();
        if (Dead(It.Key().Get()) || V.Sources.IsEmpty())
        {
            if (V.Component.IsValid())
                V.Component->DestroyComponent();
            It.RemoveCurrent();
        }
    }
    for (auto It = HealingBefore.CreateIterator(); It; ++It)
        if (!It.Key().IsValid())
            It.RemoveCurrent();
}
void UCombatEffectsSubsystem::Deinitialize()
{
    for (auto &C : Active)
        if (C.IsValid())
            C->DestroyComponent();
    Stuns.Empty();
    HealingBefore.Empty();
    Active.Empty();
    Super::Deinitialize();
}
void UCombatEffectsSubsystem::PrepareMedkit(AActor *Target)
{
    if (Target)
        HealingBefore.Add(Target, HealthValue(Target));
}
void UCombatEffectsSubsystem::ConfirmMedkit(AActor *Target)
{
    double Before;
    if (!Target || !HealingBefore.RemoveAndCopyValue(Target, Before))
        return;
    double After = HealthValue(Target);
    if (Before <= 0 || After <= Before || !FMath::IsFinite(After))
        return;
    FVector Eye;
    FRotator View;
    Target->GetActorEyesViewPoint(Eye, View);
    Play(ECombatParticle::HealingPulse, Eye + View.Vector() * 100 - FRotationMatrix(View).GetUnitAxis(EAxis::Z) * 32);
}
void UCombatEffectLibrary::SyncStunVisual(UObject *Context, AActor *Target, float Remaining)
{
    if (auto *S = Effects(Context))
        S->SyncStun(Target, Context, Remaining);
}
void UCombatEffectLibrary::PrepareMedkitFeedback(UObject *Context)
{
    if (auto *S = Effects(Context))
        S->PrepareMedkit(ContextActor(Context));
}
void UCombatEffectLibrary::ConfirmMedkitFeedback(UObject *Context)
{
    if (auto *S = Effects(Context))
        S->ConfirmMedkit(ContextActor(Context));
}
