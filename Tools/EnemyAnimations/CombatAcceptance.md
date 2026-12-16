# In-game combat acceptance — 16 December 2026

Both rendered standalone runs passed: 34 assertions per family, 68 total, zero failures. Editor Win64 Development build passed. No gameplay fixes were needed during this verification.

The controlled L_EnemyTest arena uses production role classes, animation Blueprints/montages, the actual local player, its AC_CombatSystem.ApplyDamageToActors melee path, real Entertainer component ticks, and an isolated save with Entertainer unlocked/equipped. Native and Blueprint-only families run separately. This verifies the three combat changes, not a complete dungeon run or navigation.

| Family | Enemy | Hits survived during attack | Counterpunches landed | Insanity per kill | Combo after lethal melee |
| --- | --- | --- | --- | --- | --- |
| Native | Brawler | 6/6 | 1 | +1 | 0 → 20 |
| Native | Bruiser | 6/6 | 1 | +1 | 0 → 20 |
| Native | Guard | 6/6 | 1 | +1 | 0 → 20 |
| Blueprint-only | Brawler | 6/6 | 1 | +1 | 0 → 20 |
| Blueprint-only | Bruiser | 6/6 | 1 | +1 | 0 → 20 |
| Blueprint-only | Guard | 6/6 | 1 | +1 | 0 → 20 |

The combo value includes the lethal melee hit and its Kill action; the test also verifies LastAction contains Kill. Every duplicate death callback left both combo and insanity unchanged. Insanity accumulated 1 → 2 → 3 across each family's three kills. Each incoming punch reduced enemy health by 1 while preserving the committed attack montage and normal actor time dilation.

Only guards carry tasers. Brawler and bruiser taser checks are N/A and their original loadouts remain intact. Guard tests first earn a real active combo through melee, then fire the actual enemy taser and observe input being disabled and restored.

| Guard family | Measured stun | Player HP | Combo |
| --- | --- | --- | --- |
| Native | 0.488 seconds | 988.5 → 988.5 | 8 → 8 |
| Blueprint-only | 0.502 seconds | 988.5 → 988.5 | 8 → 8 |

Reports and event telemetry: Saved/EnemyCombatAcceptance/{Native,Blueprint}/{Report.txt,Events.csv}. Final engine screenshots: Result.png in each folder. Both game windows were inspected. The insanity postprocess also affects debug labels; CSV and report values are authoritative.

The fixture temporarily removes the preplaced Sanity manager to verify that the first kill creates it. During that brief absence the player's existing Tick graph logs missing-actor/divide-by-zero warnings; these cease once the first kill creates Sanity. These are fixture setup warnings; this report does not claim clean runtime logs. Combat assertions all pass.

Repeat: run Tools/EnemyAudit/prepare_smoke.py through Unreal's Python commandlet; launch UnrealEditor.exe with the project, L_EnemyTest, -game -windowed -EnemyCombatAcceptance and the GI_Isolated GameInstanceClass override. Add -EnemyCombatAcceptanceBlueprint for the second family. Optional -EnemyCombatAcceptanceAutoExit exits after writing reports/screenshots. Then close both test processes and run Tools/EnemyAudit/cleanup_smoke.py. The harness is opt-in and its test behavior is editor-build only. The temporary GI asset and uniquely named save were removed after this run; normal progression was not used.
