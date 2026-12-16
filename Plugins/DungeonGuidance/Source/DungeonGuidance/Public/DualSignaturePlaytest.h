#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DualSignaturePlaytest.generated.h"
class ACharacter;
class APlayerController;
class UBountyHunterComponent;
class UEntertainerComponent;
class UTextRenderComponent;
UCLASS(Transient,NotBlueprintable)
class DUNGEONGUIDANCE_API ADualSignaturePlaytest : public AActor
{
    GENERATED_BODY()
public:
    ADualSignaturePlaytest();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<ACharacter> Hero;
    UPROPERTY() TObjectPtr<ACharacter> Target;
    UPROPERTY() TObjectPtr<APlayerController> Controller;
    UPROPERTY() TObjectPtr<UBountyHunterComponent> Gun;
    UPROPERTY() TObjectPtr<UEntertainerComponent> Show;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Heading;
    int32 CaseIndex=-1,Failures=0,ProjectionBefore=0,AmmoBefore=0;
    float Elapsed=0,HPBefore=0,ComboBefore=0;
    bool Ready=false,Done=false,GunTried=false,GunAccepted=false,GunChecked=false,SnapSpawned=false,SnapTried=false,SnapAccepted=false,SnapChecked=false;
    bool ExpectGun=false,ExpectSnap=false;
    FString Folder,Report,CSV,Title;
    FName Selected;
    void Setup();
    void NextCase();
    void SpawnTarget();
    void Configure(int32 Mask,FName Equipped);
    void Check(bool Passed,const FString& Description);
    void Record(const FString& Event);
    void Finish();
    float Health() const;
    int32 Projections() const;
};
