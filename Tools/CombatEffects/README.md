# Existing combat particles

The existing ImpactParticleManager now owns a consistent palette. UCombatEffectsSubsystem finds it, or creates one on demand. The Blueprint event CreateImpactEffect remains the public index-based entry point; its implementation now routes through bounded Niagara spawning. Existing particle assets were reused without changing their emitters or materials.

| Index | Existing system | Gameplay trigger |
| --- | --- | --- |
| 0 | /Game/ShaderMats/Blood | Confirmed flesh damage to enemies and the player |
| 1 | /Game/ShaderMats/Spark | Successful blocks, taser contacts, normal Bounty Hunter projectile contacts |
| 2 | /Game/ShaderMats/Explosion | Bounty Hunter shots with the actual Explosion upgrade enabled |
| 3 | /Game/ShaderMats/DistortionOrb | Successfully committed Entertainer flatten/snap capture |
| 4 | /Game/ShaderMats/M_Shaders/Heeaat | Brief heat shimmer at the muzzle of a successfully fired Bounty Hunter shot |
| 5 | /Game/Blueprints/CombatSystem/HitReact/NS_HitVFX | Confirmed damage feedback alongside blood |

Native enemies call feedback after damage/block resolution. The independent Blueprint enemy does the same and emits taser feedback from its beam event. The shared legacy health component and player health retain their BeforeDamage/AfterDamage combat hooks; AfterDamage now emits only for actual health loss. The old legacy particle call before damage resolution was disconnected to avoid duplicate/false hit effects. The Blueprint authoring generator includes the new calls too.

Taser sparks trace toward the intended contact and stop at blocking geometry. Particle scale/lifetime presets are centralized in CombatEffects.cpp. All six systems auto-destroy, have a hard lifetime cap (0.35–2 seconds), and share a 48-component limit. Dedicated servers skip cosmetics. Manager palette entries remain editable.

The proposed stun arcs, medkit healing pulse, and key burst are now implemented. See [StatusParticles.md](StatusParticles.md) for assets, gameplay hooks, and verification.

## Compilation repairs

Restored /Game/Weapons/BP_Sword as a simple four-part visible sword actor because the original asset/mesh was absent. Restored BP_Enemy_Base's typed sword property and spawn/attach/destroy links; its existing wield/sheath montages and notify flow remain. Also removed the stale unused animation pins in ABP_test.

The full compile exposed two legacy rooms and three old spawners with moved-class references. Package redirects now resolve the old Master_Room and BP_Enemy_Base paths to their existing replacements. Those Blueprints and the sword decorator were refreshed and saved. The scent-route join variable was initialized to remove the native compiler warning.

Before changing assets, install.py backs them up under Saved/CombatEffects/BeforeEffects. Repair and effect installation use the editor authoring functions in CombatEffectAuthoring.cpp.

## Verification

- WhiteRoomInteractiveEditor Win64 Development builds successfully.
- CompileAllBlueprints checks all 251 project Blueprint assets: zero compiler errors, zero compiler warnings, zero assets failing to load.
- verify.py exercises all six systems through the actual manager, native/Blueprint damage, blocks, taser feedback, invalid inputs, and sword spawning.
- With -AllowCommandletRendering -RenderOffScreen, the test also verifies that live Niagara components are created and cleaned up within their lifetime caps. This is a graphics-enabled automated check; no visual art review is implied.
- regression.py repeats skill scaling, animation poses, Blueprint/native combat, shared health, and run reward tests. Reports are under Saved/CombatEffects.

Use forward slashes in Unreal command-line paths. Compile the project Blueprint list with:

    UnrealEditor-Cmd.exe <project.uproject> -run=CompileAllBlueprints -AllowListFile=Saved/CombatEffects/ProjectBlueprints.txt -unattended -nullrhi -nosound -nop4 -nosplash

The allow-list argument is relative to the project directory because the engine commandlet prepends that directory. Packaging/cooking is outside these compile checks. Save tests use isolated temporary slots; Slot1 is preserved.
