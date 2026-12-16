# Enemy action animations

The active Blueprint-only and native nurse enemies now use the animation sets in `/Game/Blueprints/Agents/EnemyINProgress/ActionAnimations`. Male nurse and guard variants are provided in their matching subfolders. The existing legacy punch enemies also use the corresponding rig's animation Blueprint and new melee montages.

Each rig has 25 sequences, 12 montages and three blendspaces. Player locomotion, punches, heavy uppercut/elbow, guard and hit-reaction motion were adapted to the target reference skeleton while retaining target bone lengths. Taser aiming, recoil and reload are authored full-body adaptations; the right arm uses an editor-baked two-bone aiming solve. No procedural IK code runs during gameplay. Player assets are unchanged.

| Action | Asset and runtime use |
| --- | --- |
| Patrol / idle / search movement | AS_Idle, AS_Walk, AS_Run |
| Alert movement | AS_CombatIdle / Walk / Run |
| Taser stance / movement | AS_TaserAim / Walk / Run |
| Light attack | AM_LightLeft / LightRight, selected independently from heavy attacks |
| Heavy attack | AM_HeavyUppercut / HeavyElbow; full montage duration respected |
| Block / blocked hit | AS_BlockHold looping guard; AM_BlockHit recoil |
| Taser fire | AM_TaserFire; recoil at the existing 0.45 second damage windup |
| Empty taser | AM_TaserReload after second-shot recovery; remains stationary while reloading visually; six-second resource recharge remains |
| Incoming hit | AM_HitRight connected to the general damage reaction; left/body alternatives also supplied |
| Jump / fall / landing | AS_Jump for upward motion, AS_Fall for descent, AS_Land on landing |
| Finisher victim | Retargeted AS_Finisher / AM_Finisher; player finisher remains unchanged |
| Death | AM_Death animated collapse, then ragdoll at 0.65 seconds; finished victims ragdoll directly |

## Blendspaces

`BS_Locomotion` and `BS_TaserLocomotion` are reusable 1D spaces. The connected `BS_ActionLocomotion` is a 2D space: Speed 0–750 cm/s and Stance 0 = relaxed, 1 = combat, 2 = taser. It has twelve samples, including a run sample with scaled playback at maximum speed. Blend weights interpolate smoothly.

`EnemyCombat` and `EnemyTaser` actor tags drive stance using ordinary Blueprint nodes. Character movement velocity and movement mode drive locomotion and airborne transitions. The generated animation Blueprints inherit engine AnimInstance and contain no ProgressEnemy runtime calls.

## Review

Open `L_AnimationReview` for six example poses on all three rigs. Choose Simulate to evaluate the saved single-node poses; Unreal's Update Animation in Editor checkbox is transient. To see the complete motion, open the relevant AS_ or AM_ asset in the Animation Editor. The existing `BlueprintOnly/L_EnemyTest_BP` arena exercises the Blueprint enemy in play.

`Nurse` supplies the active defaults. `Male/BP_Enemy_Male` and `Guard/BP_Enemy_Guard` are Blueprint-only children; corresponding `BP_ProgressEnemy_Male` and `BP_ProgressEnemy_Guard` children use the native implementation. Assign an appropriate child as a spawner's enemy class to use that appearance.

## Rebuilding and tests

Compile the project editor target with Unreal 5.5, close interactive editors, then run `Tools/EnemyAnimations/build.py` with UnrealEditor-Cmd `-run=pythonscript -script=<absolute path> -unattended -nullrhi -nosound -nop4`. It patches only the named animation/action functions and new variables, then bakes assets and assigns defaults. Rebuilding generated animation assets replaces manual edits within ActionAnimations. Back up manual work first.

Run `Tools/EnemyAnimations/verify.py` in a fresh editor process. Reports are saved in `Saved/EnemyAnimations`. Checks cover rig compatibility, finite poses, temporal motion, loop closure, blendspace interpolation, jump/fall selection, montage playback, both gameplay implementations and the merged shared health component. `create_gallery.py` rebuilds the review map. Before changing existing binary assets, the build script saved initial copies under `Saved/EnemyAnimations/Backups`.

The original missing-sword errors in legacy BP_Enemy_Base and the old player ABP_test orphan-pin warnings remain separate. Unreal commandlets loading those assets report a nonzero process exit even when the animation-specific reports pass.
