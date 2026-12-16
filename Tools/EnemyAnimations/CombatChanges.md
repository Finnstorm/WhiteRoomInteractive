# Enemy combat changes — 16 December 2026

1. Once a new enemy starts attacking, nonlethal incoming hits still reduce health and show impact effects, but do not replace the attack montage, clear its pending contact, or reset it to chase. The shared hit-stop component also skips freezing a committed new-enemy attack. Death and explicitly disabling an attack still cancel it normally.
2. Enemy taser contact now applies a 0.5-second movement stun, down from 1.25 seconds, and never invokes the player damage path. This preserves health and Entertainer combo, even if an old instance has a nonzero TaserDamage override. The saved defaults on the base enemies, rig variants and role children now show zero damage / 0.5 seconds. Blocking still prevents the stun.
3. New-enemy death bookkeeping awards one insanity stack and ensures the existing Sanity actor exists if the level did not place one. Existing stack caps and decay rules remain in that actor. A guarded death event also ensures an unlocked, equipped Entertainer receives the configured kill/finisher combo reward exactly once. Capture kills now earn the normal kill combo reward as well as an insanity stack, without an additional synthetic damage-hit score. The existing ability-tree point payout remains unchanged.

The native and Blueprint-only enemy implementations both receive the changes. Parent/role combat stats and behavior unrelated to these requests were retained.

Validation:

- 74 dedicated checks passed on all six native/Blueprint role variants, using the real player ApplyDamageToActors melee path. They cover six consecutive hits during an active attack, health loss without montage interruption, hit-stop immunity during commitment, successful outgoing contact, insanity and kill combo, duplicate-death prevention, stun application/expiry, no taser damage or combo loss, and capture kill rewards.
- The standalone rendered arena passed 34 capture checks across all three production roles. Taking a nonlethal hit during windup preserved each punch and its one damage contact. Missed swings caused no damage. Taser contact caused no health loss. All six normal punch contacts still aligned with the first rendered contact frame, with less than 7 ms of observed delay in this run.
- Editor Win64 Development build, existing regression checks and all 257 Blueprint compilations passed; Blueprint compile reported zero errors, zero warnings and zero failed loads.
- Tests used unique temporary saves, and the standalone test's temporary GI/save were removed. The fully saved editor was temporarily closed to release the DLL lock, then reopened on ProceduralDungeon after validation.

Reports and asset backups are under Saved/EnemyCombatFixes. Dedicated test report: CombatTests.txt. In-game telemetry and checks: InGame/. Blueprint compile: CompileAllBlueprints.log. Regression: Regression.log.

Authoring utility: Tools/EnemyAnimations/apply_combat_fixes.py. Dedicated verification: Tools/EnemyAnimations/verify_combat_fixes.py. The regular regression suite remains final_checks.py. check_gameplay_capture.py now expects committed attacks to survive nonlethal hits and tasers to cause no health damage; older playtest reports describe the earlier behavior.
