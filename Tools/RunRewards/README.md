# Run rewards and ability-tree prices

Players earn **2 Points per enemy kill**, **4 Points for collecting the objective key**, and **6 Points for reaching the exit with the key**. Finishers use the same kill reward. Each enemy pays once; the key and escape bonuses pay once per run. Actor cleanup, corpse hits, and reopening menus do not pay.

The keyed exit opens the ability tree and pauses the finished run. Only player overlap/interaction can open the exit. The tree's Continue button leads to the existing run summary/replay screen.

Points are credited through GI_Core.ModifyStat, connecting the persistent Points wallet, saving, and purchase UI. Returning to the main menu or quitting now saves progress instead of invoking ResetAbilityTreeForTesting. That explicit developer helper remains available. Existing balances and recorded purchase prices are preserved. Jump tracking remains, but jumping no longer grants currency.

| Purchase | Cost |
| --- | ---: |
| Base block entry | 8 |
| Base medkit / dash entry | 10 |
| Base fourth branch entry | 16 |
| Bounty Hunter / Entertainer tree unlock | 8 |
| Ability branch entries 1 / 2 / 3 / 4 | 10 / 16 / 20 / 28 |
| Branch 1 upgrades, tiers 1 / 2 / 3 | 8 / 12 / 20 |
| Branch 2 upgrades, tiers 1 / 2 / 3 | 10 / 16 / 24 |
| Branch 3 upgrades, tiers 1 / 2 / 3 | 12 / 20 / 30 |
| Branch 4 upgrades, tiers 1 / 2 / 3 | 16 / 26 / 40 |
| Special nodes | 48 |

An entry upgrade takes 4–5 kills without objective bonuses. All 52 table rows were repriced; existing effectless placeholder nodes retain their current behavior. A run with five kills, the key, and a successful exit earns 20 Points.

Runtime implementation: DungeonGuidance's RunRewards.h/.cpp. Amounts are centralized in EnemyKilled, KeyCollected, and RunCompleted. Per-run guards live in a world subsystem and reset with the next gameplay world. Native enemies notify from Die; the Blueprint enemy notifies from Die; legacy health notifies after CurrentHealth changes and qualifies only at zero health. Both health component families qualify. No rewards are attached to generic actor destruction.

Authoring: install.py backs up the affected assets under Saved/RunRewards/BeforeRewards, then installs idempotent graph hooks and updates only the Cost fields in DT_SkillTreeNodes and the Jumps reward interval. The Blueprint generator also includes the enemy death notification. Repeat installation after regenerating project assets.

Validation: build WhiteRoomInteractiveEditor, then run verify.py and regression.py with UnrealEditor-Cmd -run=pythonscript -unattended -nullrhi -nosound. Use forward slashes in script paths. Reports are written under Saved/RunRewards. Tests use unique temporary save slots; Slot1 is not reset or edited. The headless player test initializes a local player and exercises real key/exit events, finishers, and skill-node clicks.

The legacy BP_Sword and stale animation compile issues were subsequently repaired in Tools/CombatEffects. The full 251-Blueprint compile now passes with zero errors and zero warnings. Packaging was not tested.
