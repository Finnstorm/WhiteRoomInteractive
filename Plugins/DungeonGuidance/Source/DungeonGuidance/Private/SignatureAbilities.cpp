#include "SignatureAbilities.h"
#include "UObject/UnrealType.h"

bool USignatureAbilityLibrary::CanUseBothSignatures(const TArray<FName>& IDs)
{
    return IDs.Contains(TEXT("Entertainer_Special")) && IDs.Contains(TEXT("BountyHunter_Special")) &&
           IDs.Contains(TEXT("Entertainer_Unlock")) && IDs.Contains(TEXT("BountyHunter_Unlock"));
}
bool USignatureAbilityLibrary::SaveAllowsBoth(UObject* Save)
{
    auto* P=Save?FindFProperty<FArrayProperty>(Save->GetClass(),TEXT("UnlockedSkillNodeIDs")):nullptr;
    auto* Inner=P?CastField<FNameProperty>(P->Inner):nullptr;
    if(!Inner)return false;
    TArray<FName> IDs;
    FScriptArrayHelper A(P,P->ContainerPtrToValuePtr<void>(Save));
    for(int32 I=0;I<A.Num();++I)IDs.Add(Inner->GetPropertyValue(A.GetRawPtr(I)));
    return CanUseBothSignatures(IDs);
}
