# Enemy health comparison (before merge)

The existing project Blueprint matches Finn's reflected properties and complete graph dump (apart from its package path).

| Area | Finn | Marcel | Merge |
|---|---|---|---|
| Base | ActorComponent; max HP 100; initial HP 0; finisher threshold .30; death delay 1 | Same | Preserve |
| Native enemy compatibility | Routes ReceiveBeginPlay, ProcessDamage, Finisher, FinisherVis, FinisherVisOff, MoveEnemy through ProgressEnemyCompatibility, falling back to original graphs for other owners | Routes absent | Restore all six on Marcel base |
| Combat scoring | No Entertainer hooks | BeforeDamage / AfterDamage and BeginFinisher hooks | Preserve Marcel hooks on the legacy graph |
| Widgets | Screen-space finisher widget; no component tick | World-space camera-facing widgets; proximity box half-extents (600,600,300); living-player overlap gates visibility | Preserve Marcel presentation for legacy enemies; prevent its tick and direct widget refresh overwriting native-owned presentation |
| New state | None | HealthBarComponent, EnemyWidgetBoxExtent, EnemyWidgetProximity, bPlayerInsideWidgetRange | Preserve |
| Tick | Disabled, DuringPhysics | Enabled, PostUpdateWork; RefreshEnemyWidgetPresentation each tick | Preserve for legacy owners |
| Finisher entry | Existing enemy-type animation branches | Checks valid living player, both finisher flags and live health threshold; stops brain/hitstop/current animation | Preserve |
| Finisher safety | Completion cleanup only | Interrupted player finisher montage uses same cleanup; Begin/EndFinisherProtection calls | Preserve |
| Enemy animation mesh | Enemy Blueprint mesh caches | Owning Character mesh for enemy finisher montages | Preserve |

Source inspection files: Saved/HealthMerge/Finn.txt, Marcel.txt, Project.txt. The desktop originals are untouched. Binary backup: Saved/HealthMerge/AC_EnemyHealth.BeforeMerge.uasset.

Pre-existing load errors: BP_Enemy_Base references missing /Game/Weapons/BP_Sword, producing three compiler errors (empty SpawnActor class and obsolete Sword Actor pins). Player ABP_test also has existing orphan-pin warnings. These occur before merging.

