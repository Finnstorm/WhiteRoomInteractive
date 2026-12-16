# Enemy feature audit — 16 December 2026

Historical inspection before the requested fixes. See [EnemyFixes.md](EnemyFixes.md) for the implemented changes and current validation.

This audit checks source code, current saved Blueprint defaults, the placed actors in ProceduralDungeon, and the recent validation reports. It does not change enemy gameplay. “Missing” below means absent from the new enemy implementation, not proof that you previously requested that feature. Archived assets alone are not treated as working gameplay.

## Most important findings

### 1. Two enemy systems currently coexist in the dungeon — high priority

ProceduralDungeon contains three placed legacy spawners: BP_EnemySpawner, BP_EnemySpawnerMale, and BP_EnemySpawnerGuard. Their BeginPlay graphs start repeating spawn timers at **10, 10, and 20 seconds**. They spawn the old BP_Enemy_punch variants and have no corresponding global live-enemy cap in those graphs.

Meanwhile ProgressEnemySettings.bAutoCreateDungeonSpawner is **true**. ProgressEnemyWorldSubsystem automatically adds BP_ProgressEnemySpawner to ProceduralDungeon unless another *native ProgressEnemySpawner* exists. The three legacy Actor spawners do not satisfy that check.

Consequences: the dungeon can contain both families; the new spawner’s 20-enemy maximum does not cap the old spawners; the old spawners continue replenishing enemies; and the “no automatic respawn” description applies only to the new room-quota spawner. The old punch classes have no SetDifficultyLevels function and no Enemy tag in their saved defaults, so the new skill-scaling subsystem does not update them.

Decision needed: retain legacy enemy behavior deliberately, migrate it into the new system, or replace the old spawners. Population and difficulty balancing should follow that decision.

### 2. Enemy stun currently slows movement; it does not stop enemy attacks — high priority

BountyHunterTargetComponent.ApplyStun changes MaxWalkSpeed to a multiplier (default **20%**), tracks StunRemaining, and starts the new arc effect. It does not suspend the enemy brain, cancel a pending attack, or prevent TryAttack / ResolveAttack / TryBlock. The new AI state list has no Stunned state and those attack functions do not consult the status component.

Player taser stun is different: its native/Blueprint input bridges really suppress movement input for the stun duration. Those bridges do not suppress every other input, such as firing or looking.

Also, the new enemy Think function rewrites MaxWalkSpeed from its own base/scaling values. This competes with the status component’s slow updates. A shared movement/status calculation would make the final speed reliable.

Decision needed: should enemy stun completely disable actions, only immobilize, or intentionally act as a slow?

### 3. Run difficulty modes are stored but do not modify enemies — high priority

Easy / Medium / Hard / Smart Difficulty are selectable and retained for replays through RunOptionsSubsystem.SelectedDifficulty. The current enemy and skill-scaling paths do not consume that value. Skill-node scaling works independently of the selected menu mode.

Decision needed: define each mode’s baseline, population, AI, and progression rules, including whether skill-based scaling applies in every mode or only Smart Difficulty.

### 4. Player ability integration differs between enemy families — high priority

- **Blueprint-only damage signature:** AC_EnemyHealth_BP.ProcessDamage takes `Amount`. BountyHunter.DamageEnemy and Entertainer.CompleteCapture populate `DamageAmount` (and optional DeathDelay), which is the shared/legacy component’s signature. On the Blueprint-only component this leaves Amount at zero. This affects ability damage and the normal health/death/reward bookkeeping of flattening. Standard Unreal damage and the Blueprint enemy’s own finishers use separate working paths.
- **Combo tracking:** the shared health graph’s BeforeDamage / AfterDamage and finisher scoring hooks live in its legacy execution path. The native health router returns before that path, and the new native character does not call those Entertainer events itself. The independent Blueprint health path also lacks those calls. New-enemy offensive hit/kill/finisher combo scoring therefore needs explicit integration. The legacy punch graph also calls Entertainer AttackStarted, while the new native enemy only broadcasts its own dispatcher; dodge scoring needs the same review.
- **Armed-enemy refund metadata:** Bounty Hunter’s armed-kill refund checks the StunGunCarrier tag or bCarriesStunGun. The new default enemies have tasers enabled but do not set that tag/property. Enabling taser attacks alone therefore does not identify them as armed for the refund.
- **Blocking ability damage:** Bounty Hunter calls the native health route directly, bypassing TakeDamage’s frontal block calculation. Decide whether gun/ability damage is meant to bypass guards.

### 5. “Fright” is a slow, not a fleeing behavior

Entertainer’s Frighten applies a timed movement multiplier through BountyHunterTargetComponent. It does not choose a route away from the player or switch the new AI into a frightened/fleeing state. The old controller’s investigation/seeking/frozen states are separate behavior-tree features.

### 6. Appearance variants are not new combat roles

The new nurse, male nurse, and guard variants have appropriate meshes and animation assets, but their saved attack toggles and baseline combat values are the same: light, heavy, taser, and block all enabled. The native procedural spawner’s single EnemyClass points to the nurse BP_ProgressEnemy. It has no weighted variant/archetype selection.

The male/guard enemies currently being introduced by the placed legacy spawners are the old punch classes, not the new male/guard children. Names and appearances should not be read as proof of different guard/taser/brawler roles.

## Complete checklist for the new native / Blueprint enemy family

| Area | Present feature / default | Qualification |
| --- | --- | --- |
| Core state machine | Patrol, chase, search, attack, block, finisher, dead | No dedicated stunned, fleeing, staggered, or cover state |
| Patrol | Random reachable points around spawn; 9 m radius; 1.5 s pauses | No authored patrol-route consumption in the new AI |
| Navigation | AIController + navigation path following; retries missing patrol goals | No explicit door-use, jump-link behavior, or stuck-recovery maneuver |
| Sight | 18 m range, ±65° cone, visibility trace | Walls prevent sight |
| Close awareness | Within 2.5 m continuously for 2.5 s, including behind the enemy | Still requires an unobstructed trace; leaving range resets the timer |
| Damage awareness | Player damage immediately establishes a target | Attribution depends on the instigator/causer path |
| Lost target | Last-known position, sight memory, timed search, return to patrol | New AI does not navigate using the hidden player’s live position |
| Search | 5 m around last-known position for 10 s | Random search, not coordinated room clearing |
| Patrol/chase speed | 160 / 360 cm/s before scaling | 750 cm/s configured maximum |
| Light melee | 12 damage; two light montages; 1.35× animation speed | Timer-based contact, range/facing/cover checked at impact |
| Heavy melee | 25 damage; two heavy montages; 0.75× speed | Shares the melee decision/range model |
| Attack interruption | Unblocked incoming damage cancels pending attack impact | Not a general poise/stagger or stun system |
| Taser | 8 damage, 11 m maximum range, 0.45 s windup | Prefers a minimum 2.3 m range when melee is enabled |
| Taser ammunition | Two shots; six-second recharge when depleted | No individual cartridge inventory or dropped ammunition |
| Taser recovery | Fire recoil, reload montage after emptying, brief beam | Reload motion and six-second resource timer are separate |
| Player stun | 1.25 s movement-input lock; repeated stuns extend duration | Player block prevents taser stun; camera/other input is not generally disabled |
| Cover at impact | Newly obstructing geometry can prevent damage after windup | Firing a blocked taser shot still spends the shot |
| Guard | 75% damage reduction; three charges; 1.2 s hold | Directional; default half-angle 100° (200° total guard arc) |
| Guard recharge | Six seconds after the last charge is spent | Partial charge use does not start a replenishment timer |
| Attack controls | Light, heavy, taser, and block can be configured independently | Disabling an active attack cancels its pending damage |
| Situational choices | Heavy attack preference depends on distance/target movement; wounded enemies become more likely to guard | Probabilistic choices, not coordinated tactics |
| Intelligence scaling | Average of the four enemy levels; quicker decisions/path updates and visible-target prediction | Any matching-stat upgrade also contributes indirectly to overall AI intelligence |
| Damage progression | +15% of base damage per damage level | Linear, not repeated multiplication |
| Health progression | Base 100, +20 per health level | Live changes preserve health percentage; dead enemies remain dead |
| Block progression | +1 guard charge per block level | Ongoing recharge is preserved |
| Movement progression | +8% of base speed per movement level | Subject to speed cap and the status-speed conflict above |
| Skill-tree connection | Base, Bounty Hunter, and Entertainer purchases contribute by effect | Unique node IDs; refunds/load/save updates; effectless placeholders ignored |
| Automatic updates | Existing and future compatible enemies/spawners update | Legacy punch family is not compatible with this interface |
| Health display | Health bars and finisher prompt | Native/Blueprint presentation differs from legacy proximity-gated widgets |
| Finisher eligibility | Living enemy at or below 30% health; living player; proximity and line of sight | Native interaction limit 350 cm; threshold is hard-coded in native CanBeFinished |
| Finisher execution | Paired animation, movement restrictions, release on completion/removal | No alternate directional finisher selection in new AI |
| Death | Death montage, then ragdoll after 0.65 s; finished victims ragdoll directly | Default corpse lifetime 8 s |
| Kill reward | 2 persistent ability-tree points per actual enemy death | Duplicate death notifications and actor cleanup do not pay twice |
| Existing systems | Shared health/combat identity, sanity death notification, native hitstop/camera-shake path | Does not establish full Entertainer scoring parity |
| Stun presentation | New blue arcs, source-aware extension/cleanup; local-player camera attachment | Correctly presents the current slow/lock semantics; does not itself enforce enemy stun |
| Impact presentation | Blood/hit effect, sparks, taser contact; ability explosion/distortion effects | Visual presence is separate from ability damage/scoring correctness |
| Animation coverage | Three rig sets; 25 sequences, 12 montages, 3 blendspaces per rig | Some supplied alternatives are not selected dynamically |
| Locomotion blending | Relaxed/combat/taser stances, idle/walk/run blends | No dedicated strafing locomotion logic in the new AI |
| Airborne presentation | Jump, fall, and landing animations | AI does not actively decide to jump obstacles |
| Directional hit reactions | General damage uses the assigned right-hit reaction | Left/body alternatives exist but are not generally selected from hit direction |
| Room spawning | Waits for map generation/navmesh, avoids start room/player, checks clearance, separation, and path connectivity | Applies to new spawner only |
| Spawn quantities | 1–2 per room, 20 live maximum, three attempts/spawns budget per tick | Quota consumed only after success; pending room quotas can spawn after cap space opens |
| Respawn/reset | Kills do not restore consumed room quota; explicit ResetSpawner exists | This is not the behavior of the placed legacy looping spawners |
| Rig selection | New nurse/male/guard child assets available | One configured EnemyClass per new spawner; nurse selected by default |
| Replay/randomness | New spawner has Seed=12345; stable stream for its spawn candidates | No connection to selected run seed; AI uses other random sources too |
| Multiplayer | Authority guards in parts of native code | Replication and multi-player target selection are not implemented/tested; local player index 0 is used |

## Legacy features to decide whether to retain

The placed legacy spawners create BP_Enemy_punch, BP_Enemy_punch_Male, and BP_Enemy_punch_Guard. They use AIC_Enemy_Base, AI Perception, a Behavior Tree/Blackboard, and the shared health/combat components. The controller graph includes sight, hearing, and damage stimulus handling, passive/investigating/seeking/attacking transitions, loss of sight and forgetting. Hearing still requires appropriate AI noise stimuli; ordinary audio playback alone is not proof of working noise detection.

Patrol-route, ideal-range, strafing/cover EQS and frozen-state assets exist in that legacy folder. The controller and patrol/ideal-range task references were inspected. Full Behavior Tree node connectivity for every optional subtree/EQS feature was not verified, so those assets are not counted as fully functioning new-enemy features. The new AI does not automatically inherit them.

The merged legacy health component retains Marcel’s proximity/camera-facing widget behavior and legacy combat scoring hooks. Native compatibility intentionally suppresses that component’s presentation tick; the new enemies use their own presentation. If you wanted the same proximity rule on every enemy, that remains a parity decision.

## Possible desired features with no implementation found in the new AI

Use this as a design checklist, not a list of promises you necessarily made:

- [ ] Distinct brawler, heavy guard, ranged/taser, elite, and boss roles with a weighted spawn mix.
- [ ] Full enemy stun/action suppression, reliable shared slow calculation, and actual fear/flee behavior.
- [ ] Sound investigation from footsteps, gunfire, impacts or thrown distractions in the new AI.
- [ ] Alerting nearby enemies, shared last-known positions, group tactics, attack-slot limits.
- [ ] Deliberate strafing, dodging, flanking, retreat, and cover selection in the new AI.
- [ ] Door interaction, intentional jumps/nav links, and explicit stuck recovery.
- [ ] Directional damage reactions, poise/stagger, knockdowns, weak points or armor rules.
- [ ] Enemy-specific footsteps, alert barks, attack/reload/stun/death audio and contact-synchronized presentation.
- [ ] Physical taser/weapon prop on the new enemy (the current visible taser beam is a cylinder).
- [ ] Health/ammo/medkit/item drops, disarming, and equipment pickup from dead enemies.
- [ ] Detection/awareness UI, consistent health-bar/prompt visibility distance and occlusion rules.
- [ ] Explicit Easy/Medium/Hard/Smart rules, room difficulty curves, spawn pacing and run-seed integration.
- [ ] One population budget and one progression contract across every enemy family.
- [ ] Multiplayer replication and targeting beyond local player 0, if co-op is intended.

## Recommended order for your review

1. Decide which enemy family should be in the actual dungeon and whether enemies should replenish.
2. Define stun, fear, guard-versus-gun, and run-difficulty behavior.
3. Repair ability damage, combo events, and armed-enemy metadata across the chosen family/families.
4. Decide enemy roles and spawn proportions, then balance their stats and point income.
5. Decide which legacy behaviors to carry over, then finish reaction/audio/UI polish.

The most recent full Blueprint compile and scoped regression checks passed, but those checks do not prove all cross-system behavior above. This audit is code/default inspection; no new full-run playtest was performed and no gameplay was changed.

Evidence: Saved/EnemyAudit/CurrentDefaults.json, ProceduralDungeonPlacedActors.json, PlacedSpawnerOverrides.json, and the current Blueprint graph dumps in that directory. The inspection scripts are in Tools/EnemyAudit. Source references include ProgressEnemyCharacter.cpp, ProgressEnemySpawner.cpp, ProgressEnemyWorldSubsystem.cpp, ProgressEnemyCompatibility.cpp, EnemySkillScaling.cpp, BountyHunter.cpp, Entertainer.cpp, RunFlow.cpp, and BlueprintOnly/Authoring/generate_blueprints.py.
