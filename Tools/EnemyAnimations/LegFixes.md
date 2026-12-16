# Enemy combat leg repair — 16 December 2026

The generated clips forced root locking on Mixamo rigs whose root bone is Hips. That freezes the animated pelvis while the leg tracks continue moving. The repair preserves the pelvis animation and keeps Unreal root-motion movement disabled, so CharacterMovement still controls the actor.

The attack and hit slots now reuse the previous full-body enemy performances, retargeted to Nurse, Male and Guard. The existing sequence/montage asset paths remain intact, so native enemies, Blueprint-only enemies and role children retain their references. No enemy role defaults or Blueprint gameplay graphs were regenerated.

| Action slot | Previous full-body source |
| --- | --- |
| LightLeft, HeavyElbow | AI/Raw/Hook_Punch |
| LightRight | AI/Raw/Cross_Punch |
| HeavyUppercut | AI/Raw/Punching |
| HitLeft | CombatSystem/Animations/EnemyHitReactionSide2 |
| HitRight | CombatSystem/Animations/EnemyHitReactionSide |
| HitBody | CombatSystem/Animations/EnemyHitReactionLower |

The heavy slots reuse the older punches with the existing heavy animation speed/damage settings; they do not represent newly authored elbow/uppercut performances. Their montage lengths follow the restored clips.

Forced pelvis locking was removed from all 75 generated sequences, including the combat stance, taser and block clips. The authoring function also preserves this fix on future rebuilds. Original source animations remain untouched.

Validation: Editor Win64 Development build passed; 135 leg/pelvis checks passed, evaluating the 21 replaced clips at nine times each on actual skeletal mesh components; existing animation, montage, Blueprint/native combat, finisher and health checks passed. All 257 project Blueprints compiled with zero errors, zero warnings and zero failed loads. These checks do not replace a visual in-game playtest.

A unity-build collision between verification helper names was also corrected with local using declarations in StatusParticleVerification.cpp.

Repair utility: Tools/EnemyAnimations/repair_legs.py. Verification: Tools/EnemyAnimations/verify_legs.py and verify.py. Backups and reports: Saved/EnemyLegs. EvaluatedPoses.csv contains the actual component-space bone positions used by the leg checks.

In-game follow-up: [InGameValidation.md](InGameValidation.md) records rendered checks and the subsequent per-animation melee contact fix.
