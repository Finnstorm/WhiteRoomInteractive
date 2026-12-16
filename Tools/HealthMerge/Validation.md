# Combined enemy health validation

The active asset is `/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth`. Existing references continue to use this path. The desktop originals were not modified.

## Result

- Unreal 5.5 C++ editor target: build succeeded.
- Merged health Blueprint: explicit compilation passed with zero errors.
- Focused merge checks: **33 passed, 0 failed**.
- Existing native enemy integration checks: **49 passed, 0 failed**.
- Fresh editor process: all **33 focused checks passed again** after loading the saved asset.
- Graph preservation: all **611 Marcel nodes** and **51 reflected property defaults** retained. No original data connections were removed. Eight event execution links were replaced by routing branches, adding 24 compatibility nodes.

The six Finn routes remain intact. Two additional guards cover ReceiveTick and RefreshEnemyWidgetPresentation, including direct refresh calls from SpawnHealthBar. These prevent Marcel's legacy visibility rules from hiding native-owned widgets. Other owners follow Marcel's original graph.

Focused runtime checks cover native initialization, damage applied once, Blueprint/native health synchronization, isolated widget ownership, proximity-box creation, nearby/distant/dead-player visibility, world-space widgets, the 30% boundary, above-threshold and dead-player finisher rejection, zero-health eligibility, legacy damage and Entertainer tracker creation. Existing integration checks cover combat, blocking, difficulty, awareness, finishers and interrupted-finisher movement restoration. The tests execute in temporary game worlds; no project map was saved or modified.

## Limits and existing project errors

Validation was headless, without rendering or a full interactive dungeon playthrough. Preservation of montage wiring and protection calls was checked structurally; the legacy cinematic was not visually inspected.

Unreal commandlets still exit with status 1 because loading the project already produces three compiler errors in `BP_Enemy_Base`: a missing `/Game/Weapons/BP_Sword` leaves an empty SpawnActor class and obsolete Sword Actor pins. These errors were recorded before merging and were not changed. The health-specific test reports and completion markers pass despite that project-wide exit status. Existing ABP_test orphan-pin warnings and a test-player local-input-subsystem warning also remain.

## Evidence and rerunning

See `Saved/HealthMerge/FocusedTests.txt`, `NativeIntegration.txt`, `ReopenTests.txt`, `GraphPreservation.txt`, `Merge.log` and `Reopen.log`. Original inspection dumps, detailed `Finn_vs_Marcel.diff` and `NodeChanges.json` are in the same folder.

The original active binary is backed up as `Saved/HealthMerge/AC_EnemyHealth.BeforeMerge.uasset`. The comparison copies were moved out of Content into `Saved/HealthMerge/Sources` after inspection.

Build the project editor target with Unreal 5.5 after transferring the source changes to another machine. The asset needs the updated ProgressEnemy compatibility code as well as the existing DungeonGuidance plugin.

Run `Tools/HealthMerge/merge_and_test.py` through UnrealEditor-Cmd with `-run=pythonscript -script=<absolute script path> -unattended -nullrhi -nosound -nop4`. It installs routes idempotently and validates the current active health asset. It does not import either desktop source file. Run `verify_saved.py` the same way in a second editor process to test the saved asset. `compare_dumps.py` and `check_graph_preservation.py` run with normal Python against the inspection dumps in Saved.
