# Stun, medkit and key particles

Three new Niagara systems and their procedural additive materials live under `/Game/ShaderMats/Gameplay`:

| Asset | Appearance | Gameplay |
| --- | --- | --- |
| NS_StunArc / M_StunArc | Animated cyan-blue branching arcs | Attached while a player or enemy is actually stunned |
| NS_HealingPulse / M_HealingPulse | Expanding green ring with rising crosses | One pulse after a medkit increases health |
| NS_KeyBurst / M_KeyBurst | Gold ring with outward star sparks | One burst on successful objective-key pickup |

ImpactParticleManager palette indices 0–5 are unchanged. The new systems occupy 6 (stun preview), 7 (healing), and 8 (key). Niagara sprite size and local offset are exposed as User.VisualSize and User.VisualOffset. User.FXMaterial supplies a dynamic material at runtime. StartTime and Duration drive one-shot material playback; the default StartTime=-1 loops the material for preview.

Stun visuals use one component per target with separate source leases. Reapplying a stun extends its existing visual. Releasing one source leaves other active sources visible. Expiry, source destruction, target death/destruction, and world teardown remove the effect. Native Bounty Hunter status, the native player taser bridge, and the independent Blueprint player bridge all synchronize their real remaining stun time. Local-player arcs attach in front of the active camera; enemy arcs attach to the character. The shared effect budget is 48 components.

Medkit feedback snapshots health at the start of ApplyMedkitHealing and compares it after the existing health assignment. This covers both immediate pickups and stored medkits. Full health, empty inventory, a dead player, and unsuccessful heals do not emit a pulse. Inventory collection without healing does not emit a healing pulse. Healing amount and inventory costs were preserved.

Key feedback follows the existing successful per-run key reward/pickup guard. Non-player overlaps and duplicate notifications do not emit another burst. The effect survives destruction of the collected key actor, then cleans up after 1.1 seconds. Healing pulses clean up after 0.9 seconds. Stun arcs last exactly as long as their gameplay sources.

Editor authoring: `build_status.py` invokes `BuildStatusParticles` and backs up the affected Blueprints under `Saved/StatusParticles`. `final_status.py` reloads the assets, saves their compiled Niagara data, and runs verification. Use `-AllowCommandletRendering -RenderOffScreen` for these scripts. Newly authored Niagara systems need a fresh-process compile/reload check; this is included in final verification. The Blueprint generator also includes stun synchronization hooks.

`verify_status.py` exercises real Bounty Hunter status, both player-stun bridges, actual medkit/key overlap events, stored-medkit use, duplicate pickup guards, and cleanup. Graphics-enabled tests create the FX service absent from a normal commandlet world, advance the Niagara simulations, and require live particles. Tests use an isolated temporary save slot; the player's Slot1 save is preserved.

The native editor build, full project Blueprint compile, and existing combat/animation/reward/skill-scaling regressions are checked alongside the new particle tests. Packaging was not tested.
