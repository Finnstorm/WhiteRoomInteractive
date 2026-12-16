#include "ProgressEnemyCompatibility.h"
#include "ProgressEnemyCharacter.h"
#include "Components/ActorComponent.h"
bool UProgressEnemyCompatibility::RouteHealthEvent(UActorComponent* Component, FName EventName, double DamageAmount, double DeathDelay)
{
    auto* Enemy = Component ? Cast<AProgressEnemyCharacter>(Component->GetOwner()) : nullptr;
    // Marcel's legacy widget tick must not overwrite the native enemy's own UI state.
    if (EventName == TEXT("ReceiveTick") || EventName == TEXT("RefreshEnemyWidgetPresentation")) return Enemy != nullptr;
    return Enemy && Enemy->HandleHealthEvent(Component, EventName, DamageAmount, DeathDelay);
}
