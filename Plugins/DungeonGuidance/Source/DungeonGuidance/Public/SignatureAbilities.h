#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SignatureAbilities.generated.h"

UCLASS()
class DUNGEONGUIDANCE_API USignatureAbilityLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure,Category="Skill Tree|Signature Abilities")
    static bool CanUseBothSignatures(const TArray<FName>& UnlockedNodeIDs);
    static bool SaveAllowsBoth(UObject* Save);
    UFUNCTION(BlueprintCallable,Category="Skill Tree|Editor") static FString RunDualSignatureChecks();
};
