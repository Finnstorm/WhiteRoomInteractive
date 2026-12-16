# Health UI, Bounty Hunter refunds and finisher validation

## Changes

Every existing player health assignment in AC_PlayerHealth and BP_FirstPersonCharacter now refreshes the HUD from current/max health. This includes damage, partial Heal calls, medkits, initialization and maximum-health clamping. The HUD's top Health and bottom Stress image references were reversed; those targets are corrected. Health fill is clamped to 0–1 and anchored at its left edge. Existing healing feedback and player graphs are retained.

Player melee now records its damage source before applying point damage. Without that attribution, taser-carrier melee deaths had no killer for the existing refund hook, although ability-shot and finisher kills could refund. Refunds require Bounty Hunter to be unlocked/equipped and its existing ammo-refund upgrade purchased, as requested. The hook refreshes upgrade state, rejects living/unarmed targets, adds one bullet, and caps it at current capacity. The existing per-enemy death tracker prevents duplicate awards.

The enemy finisher retains the complete two-segment legacy montage rather than only its first 1.67-second clip. Its playback rate follows the 3.48-second player finisher. A post-animation alignment component keeps the enemy's NeckSocket at the player's FinisherSocket. The prompt's horizontal-box root had zero opacity; the new presentation stops the old popup animation and keeps that root opaque while finishable. The prompt is sized 160×60 and positioned clear of the bottom HUD. It hides when healed above the threshold, when finishing, and after death.

## Rendered game checks

Both native and Blueprint-only enemy implementations were tested in controlled standalone L_EnemyTest games, using the real local player, HUD, combat components, production brawler/bruiser/guard classes and an isolated progression save. These are combat/UI acceptance runs, not full dungeon navigation runs.

Health and ammo: 61 assertions per enemy implementation, zero failures. Finisher: 50 assertions per implementation, zero failures. Screenshots include the real UI and were visually inspected.

| Health operation | Actual HP | HUD health fill |
| --- | --- | --- |
| Full health | 100/100 | 100% |
| Damage | 20/100 | 20% |
| Partial Heal | 40/100 | 40% |
| Medkit | 70/100 | 70% |
| Further damage | 10/100 | 10% |
| Heal above maximum | 100/100 | 100% |

Fill and tint were checked immediately after each mutation, before the next player Tick, as well as in game-rendered frames.

| Ammo case | Result in native and Blueprint-only runs |
| --- | --- |
| Nonlethal guard hit | 0 → 0 |
| Guard kill without refund upgrade | 0 → 0 |
| Brawler or bruiser kill with upgrade | 0 → 0 |
| Guard melee kill with upgrade | 0 → 1 |
| Guard ability projectile-impact kill with upgrade | 0 → 1 |
| Guard finisher kill with upgrade | 0 → 1 |
| Guard kill at full capacity | 4 → 4 |
| Guard kill with another tree equipped | 0 → 0 |
| Duplicate death callback | No second refund |

The ability test invokes the real projectile-impact/damage function against a spawned enemy; projectile travel is outside that test's scope. Melee uses the real AC_CombatSystem.ApplyDamageToActors path. Finisher tests wait through the actual animation and death.

For all six enemy variants, the prompt appeared after real damage and reappeared after healing/re-crossing the threshold. The enemy montage was still active at 2.5 seconds, enemies remained alive at 3.2 seconds, and death/rewards occurred at completion. Measured post-animation neck/grip separation was 0.00 cm to displayed precision. Player movement was restored, each kill added one insanity stack, and Entertainer received the Finisher score.

## Evidence and repeat

Reports, events and health screenshots: Saved/HealthAmmo/{Native,Blueprint}. Original failed melee-refund run and incorrectly wired HUD screenshots: Saved/HealthAmmo/Baseline. Finisher reports/events and prompt/lift/struggle screenshots: Saved/EnemyFinishers/{Native,Blueprint}.

The acceptance actor is opt-in and its test logic is editor-build only. Launch the project with L_EnemyTest, -game -windowed, the isolated GI override and either -HealthAmmoAcceptance or -EnemyFinisherAcceptance. Add -EnemyCombatAcceptanceBlueprint for the alternative implementation and -EnemyCombatAcceptanceAutoExit for automatic shutdown. Prepare and clean up the isolated GI/save using Tools/EnemyAudit/prepare_smoke.py and cleanup_smoke.py. Authoring patches are repair_health_ui.py and repair_finishers.py. Final regression/Blueprint-list preparation is final_health_ammo_checks.py.

## Final build and regression

- 222 rendered-game assertions passed: 122 health/ammo and 100 finisher checks.
- 763 headless regression assertions passed across skill scaling, animation, both enemy implementations, health compatibility, rewards, combat fixes and leg poses. Those preview-world fixtures emit existing missing-navigation/local-player/material warnings; this does not assert clean headless runtime logs.
- Editor Win64 Development C++ build passed.
- All 258 project Blueprints compiled with zero errors, zero warnings and zero failed loads: Saved/HealthAmmo/CompileAllBlueprints.log.
- Regression log: Saved/HealthAmmo/Regression.log. Temporary test GI/save cleanup log: Saved/HealthAmmo/Cleanup.log. Normal progression and project GameInstance settings were not changed.
