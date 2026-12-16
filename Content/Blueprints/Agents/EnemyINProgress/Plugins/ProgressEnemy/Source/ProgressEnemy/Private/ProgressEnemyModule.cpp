#include "Modules/ModuleManager.h"
#if WITH_EDITOR
void RegisterGameBalanceEditor();
void UnregisterGameBalanceEditor();
#endif
class FProgressEnemyModule : public FDefaultModuleImpl
{
public:
    virtual void StartupModule() override
    {
#if WITH_EDITOR
        if(!IsRunningCommandlet()) RegisterGameBalanceEditor();
#endif
    }
    virtual void ShutdownModule() override
    {
#if WITH_EDITOR
        if(!IsRunningCommandlet()) UnregisterGameBalanceEditor();
#endif
    }
};
IMPLEMENT_MODULE(FProgressEnemyModule, ProgressEnemy)
