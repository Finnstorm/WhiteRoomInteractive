# Skill-tree enemy difficulty

Enemy difficulty now comes from the unique purchased node IDs in `GI_Core.SaveGameRef.UnlockedSkillNodeIDs`. The existing aggregate `DifficultyPoints` remains a purchase counter; it is not copied into every enemy stat. All purchased trees contribute, including currently unequipped ability trees.

Each mapped effect contributes one level to its matching axis. Existing enemy formulas are unchanged: damage +15% of base per damage level, block capacity +1 per block level, maximum HP +20 per health level, and movement +8% of base per movement level. Existing intelligence scaling still derives from the four resulting levels. Repeated synchronization recalculates from base values, rather than multiplying previous results.

| Purchased effect | Enemy level |
| --- | --- |
| Base-tree guard and guard upgrades | Block |
| Base-tree medkits, carrying capacity and healing upgrades | Health |
| Base-tree dash and locomotion upgrades | Movement |
| Gun/snap unlocks, damage, offensive capacity, resource efficiency, attack timing, targeting range and extra victims | Damage |
| Slow duration/radius/strength and knockback | Movement |
| Combined offensive/control effects, such as Shock Burst | Both Damage and Movement |

The full default mapping is in [NodeMapping.json](NodeMapping.json). It includes Bounty Hunter and Entertainer by their actual effects. The effectless fourth base-tree branch and unimplemented Special placeholders currently contribute nothing. New nodes require an explicit mapping, so unknown IDs cannot silently increase difficulty.

Tune the mapping under Project Settings → Game → Enemy Skill Scaling. `Node Contributions` allows separate contributions per axis; `Maximum Level` caps the sum; `Enabled` controls automatic synchronization. These settings are independent of node purchase cost. Existing player saves need no schema migration.

## Runtime connection

`GI_Core.SaveGame` refreshes enemy scaling after saving, and `LoadGame` refreshes after assigning the loaded save. Thus successful purchases, refunds and the existing reset path update the live world immediately. Currency-only saves leave levels unchanged. A quarter-second fallback refresh covers late/replaced save data and changes made outside the skill widget.

The world subsystem registers enemies/spawners once and tracks spawned actors using weak references. It applies the four levels through their existing SetDifficultyLevels functions. Both native and Blueprint-only enemies, their rig children, placed enemies, spawners and deferred spawns are covered. Spawners receive the levels before creating their population; deferred enemies are synchronized once their components exist. Health percentage and ongoing resource cooldowns retain the behavior of the existing scaling functions. Dead enemies stay dead.

The synchronization logic is outside the generated Blueprint-only enemy: its parent and graphs retain ordinary engine Blueprint nodes. Without a compatible save/game instance, automatic synchronization leaves manually supplied levels alone. Synchronization runs on authority rather than clients.

## Validation

The Unreal 5.5 editor build and GI_Core compilation passed. The dedicated suite passed 31 checks, covering independent stat mapping, mixed effects, duplicates/unknown IDs, existing saves with a stale aggregate counter, immediate spawn setup, live purchases, wounded/dead health handling, both spawners, deferred spawning, real refunds, real save/load, reset, fallback refresh and disabling/re-enabling automatic scaling. Tests use a unique temporary save slot and delete it afterward. The player's Slot1 save is not used by the tests.

The existing 421 animation, Blueprint/native combat, shared-health and asset-wiring checks also pass with synchronization enabled. Evidence is in Saved/EnemyProgression/SkillScalingTests.txt, Verify.log and Regression.log, plus Saved/EnemyAnimations/*Tests.txt and *Gameplay.txt. The project's pre-existing three missing-sword errors in legacy BP_Enemy_Base still cause a nonzero commandlet exit; all scoped test reports show zero failures.

The prior GI_Core binary is backed up as Saved/EnemyProgression/GI_Core.BeforeSkillScaling.uasset. `install.py` installs the two hooks idempotently; `verify.py` runs the isolated integration tests in a fresh editor process. Run each with UnrealEditor-Cmd `-run=pythonscript -script=<absolute script path> -unattended -nullrhi -nosound -nop4` after compiling the project editor target.
