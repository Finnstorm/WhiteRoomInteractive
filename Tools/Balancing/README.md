# Game Balance

In Unreal Editor, choose **Tools > Game Balance** (also available in Window).
Select a page, change the values, and click **Save / Compile this source**. Start a new play session to test the result. The search box filters values on the current page. Unreal's Undo/Redo and reset-to-parent arrows are available.

The window edits the original assets and component templates used by the game. It does not maintain a second set of balancing values. The source path is displayed, and **Open Source** opens its normal asset editor. Data-table pages use that button to open the row editor; save tables in their own editor.

| To balance | Page |
| --- | --- |
| Walking, sprinting, jump, dash strength/cooldown, medkit healing/capacity, guard tiers | Player: Movement, dash, healing and guard |
| Starting maximum health | Player: Health (the component attached to the player, currently 100) |
| Charge duration, charge multiplier, attack-speed multiplier | Player: Melee and block |
| Damage/range/hitbox of each punch | Player hit profiles: PunchL, ElbowR, UppercutL, PunchR |
| Pickup reach, interaction distance, throwing | Player: Interaction and fallback values |
| Movement physics defaults and temporary effect caps | Player: Jump and movement physics / Temporary stat effects |
| Insanity stack cap and decay interval | Player: Insanity |
| Gun damage/ammo/projectiles/stun/explosion | Abilities: Bounty Hunter |
| Combo scoring/decay, snap cost/cooldown/range, fright | Abilities: Entertainer |
| Skill costs/prerequisites and per-node ability bonuses | Tables: Skill costs / Bounty Hunter upgrades / Entertainer upgrades |
| Enemy health, attack damage/ranges, windup/recovery, block, taser, movement and detection | Enemies: Shared defaults, Brawler, Bruiser, Guard |
| Health fraction required for a finisher | Enemies: Finisher threshold |
| Spawn mix, separation and spawn distances | Enemies: Spawner |
| Points per kill/key/run and difficulty multipliers/population | Progression: Rewards and run difficulty |
| Which enemy stat each purchased skill raises | Progression: Skill-to-enemy scaling |

Use the first player page for movement, dash, healing and guard: those ability-tree settings can overwrite the character/component fallback values. For example, the current dash cooldown comes from the override in the ability-tree settings, rather than the character's 15-second fallback. Punch damage is held in each montage's ActiveFrames notify: Attack Profile is the advanced socket trace and SAttack Profile is the simple trace. Use Open Source to adjust the timing window; damage contact depends on animation timing.

Enemy archetypes inherit shared defaults unless overridden. Bruiser starts with 150 health; Brawler/Guard have their own combat capabilities and movement overrides. Editing a shared value does not replace an intentional archetype override. Reset the archetype field to inherit it. Placed actors can also have level-instance overrides.

Run difficulty multipliers apply to the archetype defaults before purchased-node levels. Difficulty presets also control enemy caps and enemies per room in the procedural dungeon, overriding the spawner's fallback population values. Defaults preserve the previous Easy/Normal/Hard/Adaptive balance and rewards of **2 per kill, 4 for the key, 6 for finishing**. Adaptive starts at 12 enemies and adds one per two purchased nodes, capped at 24. At 16 purchases its maximum enemies per room becomes 3.

Rewards and run presets are also under **Project Settings > Game > Game Balance - Rewards and Difficulty**. Their config is saved in `Config/DefaultGame.ini`. Enemy skill contributions retain their existing Project Settings page. Assets and settings should be edited between play sessions; the balance window disables editing during PIE.

Distances/speeds use Unreal centimetres / centimetres per second, times are seconds, and fractions such as 0.3 mean 30%. Enemy Damage Increase Per Level of 0.15 adds 15% base damage per matching level; Health Per Level adds flat health. Keep skill-node IDs intact when editing costs or effects because purchases, refunds and enemy scaling use those IDs.

Validation scripts: `audit.py` inventories all 24 pages and their fields; `verify.py` checks custom settings through production enemy/scaling/spawner/reward code using an isolated save. Reports are written to `Saved/Balancing`. UI save/reload was also verified by temporarily changing the attached player health template from 100 to 111, compiling/saving from the window and loading it in a fresh process; the exact original player asset was then restored.

Final validation: Editor Win64 Development build passed. All 24 source pages resolved, and 813 checks passed (16 custom balance checks, 763 existing combat/progression/animation/reward checks, 34 dual-signature checks). The final window was visually checked for player settings, enemy archetype health/scaling, punch damage profiles and run rewards. The existing headless regression harnesses still emit navigation/teardown warnings; no check failed. `Saved/Balancing/Regression.log` contains the full run. Test progression saves were removed and no balance changes were left in the player asset.
