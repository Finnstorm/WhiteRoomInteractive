#include "RunBalanceSettings.h"

URunBalanceSettings::URunBalanceSettings()
{
    Easy.MaximumAlive=12; Easy.MaximumPerRoom=1;
    Easy.DamageMultiplier=.8f; Easy.HealthMultiplier=.85f; Easy.SpeedMultiplier=.9f;
    Hard.MaximumAlive=24; Hard.MinimumPerRoom=2; Hard.MaximumPerRoom=3;
    Hard.DamageMultiplier=1.25f; Hard.HealthMultiplier=1.25f; Hard.SpeedMultiplier=1.05f;
    Adaptive.MaximumAlive=12; Adaptive.IntelligenceThresholdMultiplier=.6f;
}
FRunDifficultyBalance URunBalanceSettings::ForRun(int32 Mode,int32 PurchasedCount) const
{
    FRunDifficultyBalance Result=Mode==0?Easy:Mode==2?Hard:Mode==3?Adaptive:Normal;
    if(Mode==3)
    {
        Result.MaximumAlive=int32(FMath::Clamp<int64>(int64(Adaptive.MaximumAlive)+FMath::Max(0,PurchasedCount)/FMath::Max(1,NodesPerExtraEnemy),1,FMath::Max(1,AdaptiveMaximumAlive)));
        if(PurchasedCount>=FMath::Max(0,NodesForLargerRooms)) Result.MaximumPerRoom=AdaptiveLargerRoomMaximum;
    }
    Result.MaximumAlive=FMath::Max(1,Result.MaximumAlive);
    Result.MinimumPerRoom=FMath::Max(0,Result.MinimumPerRoom);
    Result.MaximumPerRoom=FMath::Max(Result.MinimumPerRoom,Result.MaximumPerRoom);
    Result.DamageMultiplier=FMath::Max(0.f,Result.DamageMultiplier);
    Result.HealthMultiplier=FMath::Max(.01f,Result.HealthMultiplier);
    Result.SpeedMultiplier=FMath::Max(.01f,Result.SpeedMultiplier);
    Result.IntelligenceThresholdMultiplier=FMath::Max(.01f,Result.IntelligenceThresholdMultiplier);
    return Result;
}
