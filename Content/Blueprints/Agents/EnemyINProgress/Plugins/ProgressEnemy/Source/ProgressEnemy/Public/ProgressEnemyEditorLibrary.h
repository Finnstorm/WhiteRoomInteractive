#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ProgressEnemyEditorLibrary.generated.h"

UCLASS()
class PROGRESSENEMY_API UProgressEnemyEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString InstallSkillScalingHooks();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString InstallRunRewards();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString InstallCombatEffects();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString InstallPlayerHealthRefresh();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString BuildStatusParticles();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString RepairLegacyCompilation();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString BuildEnemyActionAnimations();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString VerifyEnemyActionAnimations();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString RepairEnemyFinishers();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString InstallEnemyAttackProtection();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString InstallEnemyMeleeContactTimes();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString RepairEnemyActionLegs();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor") static FString VerifyEnemyActionLegs();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString InspectBlueprint(const FString& Path);
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static bool InstallHealthCompatibility();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static bool CreateProjectAssets();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString RunIntegrationChecks();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString RunHealthMergeChecks();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static bool CreateTestScene();
    /** Editor authoring only: emits standard Blueprint nodes, never runtime native calls. */
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString BuildBlueprintOnly(const FString& SpecificationFile);
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString VerifyBlueprintOnly();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString MatchPunchAnimationSetup();
    UFUNCTION(BlueprintCallable, Category="Enemy|Editor")
    static FString VerifyPunchAnimationPoses();
};
