# Dual signature mastery

Entertainer_Special (Entertainer Mastery) and BountyHunter_Special (Bounty Hunter Mastery) now jointly activate both signature abilities. Neither node alone changes the existing selected-tree rule. With both nodes and their normal base unlocks purchased, both abilities remain available regardless of which tree is selected. Removing/refunding either mastery restores normal equip rules on refresh.

The rule is shared by both ability stat calculations and the skill-tree active-state display. Both specialty tree screens report **Both Active** and hide the redundant Equip button. Normal ammo, combo costs, cooldowns, targeting and animation restrictions still apply. No new save fields are needed: the rule reads the existing purchased-node IDs, so it persists through save/reload and respects refunds.

Both mastery descriptions read:

> Buying both this node and the end node of the other tree allows you to use the signature abilities of both trees at the same time.

Costs, prerequisites, icons, positions and other node data were preserved. The install script verifies that only those two description fields change in the data table.

Validation: 34 focused checks passed, covering all four mastery combinations with each selected-tree state, base-unlock protection, a real player gun action while Entertainer is selected, real combo scoring while Bounty Hunter is selected, both HUD entries being ready together, both tree status widgets, save/reload, removal of either mastery, and cancellation of an unequipped pending gun action. These use an isolated headless game world; they do not simulate a complete targeted Entertainer capture.

The existing 763 combat/progression/health/reward/animation regression checks also passed. Reports: Saved/DualAbilities/Tests.txt and Regression.log. Editor Win64 Development build passed. Full Blueprint compile log: Saved/DualAbilities/CompileAllBlueprints.log. Focused test saves are uniquely named and removed automatically.

Repeat the focused check with Tools/EnemyAnimations/verify_dual_abilities.py through Unreal's Python commandlet. The description update is install_dual_abilities.py; inspect_dual_abilities.py exports the current node data and tree logic.

Rendered standalone game validation: 70 checks passed across ten configurations in L_EnemyTest. Tested neither mastery, each mastery alone, and both masteries with each tree selected, followed by the normal GI_Core.RefundSkillTree function for each tree. Both masteries allowed a real animation-notify projectile hit (ammo 4 to 3, target health 100 to 29) and a complete Entertainer capture (target killed, captured-pose projection created, cooldown started), without changing the selected tree. Neither or only one mastery kept the other signature blocked without spending its resources. Refunding Bounty Hunter left Entertainer working and blocked the gun; refunding Entertainer left the gun working and blocked the snap.

The opt-in -DualSignaturePlaytest actor invokes the production ability entry points in a rendered game with production enemies, capture pools, wall targeting and UI. It uses controlled positions and test resource setup, rather than keyboard input or a complete dungeon run. A separate uniquely named save protects normal progression; the temporary game-instance asset and save are removed after the run. Evidence: Saved/DualAbilities/InGame/Report.txt, Events.csv, Case_00 through Case_09 screenshots, and Saved/DualAbilities/InGame.log. Editor Win64 Development build passed with the harness included.
