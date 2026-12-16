# Enemy fixes — 16 December 2026

Implemented the requested fixes to spawning, run difficulty, ability/combo compatibility, and enemy roles. The excluded stun/fear behavior and armed-kill refund metadata remain unchanged.

The original findings are preserved in EnemyFeatureAudit.md as a historical inspection.

## Dungeon population

ProceduralDungeon now contains one configured BP_ProgressEnemySpawner. The three placed looping legacy spawners and their external actor packages were removed. The old enemy assets remain available. Automatic spawner creation recognizes both an existing native spawner and an explicitly placed Blueprint-only spawner.

Both spawner implementations count compatible living enemies across the world, including enemies owned by other spawners. Corpses do not count. Room quotas remain consumed after kills; enemies do not replenish indefinitely. A lower selected cap stops further spawns until population falls below it; it does not remove existing enemies.

The native spawner follows the generated map's seed, including randomly selected run seeds. This seeds spawn choices and locations, not every random AI decision.

## Difficulty

Matching-stat skill purchases apply in every mode. Mode changes preserve current health percentage and derive tuning from cached original instance values, so repeated updates never compound.

| Mode | Damage | Health | Movement | Live cap | Per room |
| --- | --- | --- | --- | --- | --- |
| Easy | 0.80× | 0.85× | 0.90× | 12 | 1 |
| Medium | 1× | 1× | 1× | 20 | 1–2 |
| Hard | 1.25× | 1.25× | 1.05× | 24 | 2–3 |
| Smart | 1× | 1× | 1× | clamp(12 + floor(unique purchases / 2), 12, 24) | 1–2; 1–3 from 16 purchases |

Smart also reaches maximum intelligence at average skill level 6 instead of 10. Intelligence still derives from the existing four matching skill levels.

## Roles

Six child assets live under /Game/Blueprints/Agents/EnemyINProgress/Archetypes: native and Blueprint-only versions of each role. They inherit the appropriate nurse, male, or guard animation set. Production uses the native pool; the Blueprint-only role children are available for authoring.

| Role / rig | Weight | Base HP | Chase speed | Attacks / defense |
| --- | --- | --- | --- | --- |
| Brawler / nurse | 50% | 100 | 390 cm/s | Light melee, 12 base damage |
| Bruiser / male | 30% | 150 | 300 cm/s | Heavy melee, 30 base damage |
| Guard / guard | 20% | 120 | 320 cm/s | Light melee 10, taser 8, blocking with 4 base charges |

The general-purpose parent enemy assets retain their existing defaults. Disable Use Spawn Mix to use the spawner's single Enemy Class override. Weights can be edited in Spawn Mix; invalid or nonpositive entries are ignored.

## Ability and combo paths

Bounty Hunter hits now use Unreal point damage, including source attribution and frontal guard absorption. Enemy health input naming no longer determines whether a gun hit works. Capture damage supports both Amount and DamageAmount, completes the Blueprint-only death path, and suppresses combo recovery from its own kill.

Native and Blueprint-only enemies now issue the Entertainer hit, kill, finisher, attack-start and attack-resolution events. Their existing impact effects remain responsible for visual feedback, avoiding duplicate feedback from the scoring hook. Interrupted native attacks cancel their dodge watch; missed attacks also resolve. A new attack clears the previous contact list so old hits do not suppress a valid dodge.

## Validation

- WhiteRoomInteractiveEditor Win64 Development build passed.
- All 257 project Blueprints compiled: zero errors, zero warnings, zero failed loads.
- Existing gameplay/progression/animation/health/reward regression suite passed.
- Dedicated mode, ability, combo, role mix and shared-population checks passed on native and Blueprint-only enemies.
- Real procedural dungeon smoke test passed: generation complete, one spawner, zero legacy spawners, three roles, 20 alive within cap 20, 20 controllers, 14 moving at the sample, navigation idle.
- Tests use uniquely named temporary saves. The real dungeon test used an isolated GI child and save, both removed afterward. Slot1 was verified unchanged.

These are automated simulation and headless gameplay checks, not a visual full-run playtest or final balance approval.

Reports: Saved/EnemyFixes/IntegrationTests.txt, CompileAllBlueprints.log, Regression.log, DungeonSmoke.log; Content/Blueprints/Agents/EnemyINProgress/DungeonVerification.txt. Backups of changed assets and removed external actor packages are in Saved/EnemyFixes/Backups.
