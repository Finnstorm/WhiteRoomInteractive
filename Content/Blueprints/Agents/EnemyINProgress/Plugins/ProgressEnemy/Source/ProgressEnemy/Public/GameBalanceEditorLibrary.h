#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameBalanceEditorLibrary.generated.h"

/** Editor tools only; gameplay always reads the original assets and settings. */
UCLASS()
class PROGRESSENEMY_API UGameBalanceEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Balance|Editor") static void OpenGameBalance();
    UFUNCTION(BlueprintCallable, Category="Balance|Editor") static FString AuditBalanceSources();
};
