# In-game enemy animation validation — 16 December 2026

Tested the actual standalone game in L_EnemyTest with the production Brawler/Nurse, Bruiser/Male and Guard classes, actual animation Blueprints/montages, and separate player-character health targets. Inspected rendered gameplay and saved game-rendered frames. The controlled arena holds characters in lanes so their full legs and punch motion can be compared.

Coverage: combat idle, both role-specific melee clips, hit reaction, walk/run animation loops, guard taser, missed swings and damage-interrupted swings. This was an animation/contact arena test, not a complete dungeon run or navigation test.

## Findings and change

The restored full-body leg performances looked stable in-game. The existing fixed 0.5-second melee windup did not follow the restored clips: the nurse/guard hooks damaged their targets roughly half a second before maximum extension, and the bruiser's two punches needed different times.

Each of the 12 melee montages now has an Enemy Melee Contact notify placed at its leading fist's contact/extension pose. Both native and Blueprint-only enemies use that event for damage, with the original delay retained for unmarked or unplayable montages. This follows the selected clip and its actual playback rate. Pending-impact/state checks and montage identity prevent duplicate or stale events after interruption. Taser timing remains separate.

The full animation authoring function reinstalls these contact events when animations are rebuilt. The focused utility is Tools/EnemyAnimations/install_contacts.py.

## Final measured contact timing

The last run disabled PNG readback so screenshot exports could not stall the game between two closely spaced contact events. All six hits happened on the first rendered frame crossing the contact marker.

| Enemy | Punch slot | Contact-to-damage delay |
| --- | --- | --- |
| Nurse / brawler | LightLeft | 0.05 ms |
| Nurse / brawler | LightRight | 7.55 ms |
| Male / bruiser | HeavyUppercut | 1.99 ms |
| Male / bruiser | HeavyElbow | 4.33 ms |
| Guard | LightLeft | 0.59 ms |
| Guard | LightRight | 5.99 ms |

These are observations from this test machine/run, not a guaranteed latency on every machine. A stalled frame still processes the notify when animation evaluation resumes.

Each punch produced one health loss. All three enemies dealt no damage on a miss or interrupted swing. The guard's taser still produced one hit. Actual component-space foot/pelvis samples stayed finite, with feet below the pelvis during both attacks and hit reactions; rendered frames were also inspected for posture and foot placement.

## Verification

- 34 standalone capture checks passed: Saved/EnemyAnimationPlaytest/TimingVerification.txt.
- Editor Win64 Development build passed.
- Existing combat/progression/animation/health/reward checks, enemy integration checks and 135 leg-pose checks passed: Saved/EnemyAnimationPlaytest/Regression.log.
- All 257 project Blueprints compiled with zero errors, zero warnings and zero failed loads: Saved/EnemyAnimationPlaytest/CompileAllBlueprints.log.
- The in-game runs used a temporary GI child and uniquely named save, both removed afterward.

Telemetry: Samples.csv, Events.csv, ContactTimes.csv and TimingResults.json under Saved/EnemyAnimationPlaytest. Baseline telemetry and frames are retained under Baseline. Game-rendered screenshots are under Frames; these came from the capture runs, while Precision.log and the current Samples/Events files record the final run without screenshot stalls.

Repeat: create the isolated GI using Tools/EnemyAudit/prepare_smoke.py, launch the project and L_EnemyTest with -game -EnemyAnimationPlaytest -EnemyAnimationPlaytestNoScreenshots -EnemyAnimationPlaytestAutoExit and the GameInstanceClass override used in Precision.log. The opt-in actor is editor-build only and never runs in normal gameplay. Run check_gameplay_capture.py afterward, then cleanup_smoke.py. The regular regression suite is final_checks.py.

Subsequent combat changes: [CombatChanges.md](CombatChanges.md) records committed attack protection, harmless shorter taser stun and revised kill rewards. The interruption/taser assertions in this earlier report are historical.
