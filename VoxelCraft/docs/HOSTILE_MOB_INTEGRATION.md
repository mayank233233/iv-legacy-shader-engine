# Hostile mob gameplay integration contract

Gameplay implementation lives in `voxelcraft/item-behaviors`. Rendering and Win32 input/update call sites remain owned by `voxelcraft/legacy-renderer-optimization`.

## Gameplay API

The gameplay core now exposes:

- `EntityManager::updateHostiles(world, dt, player, survival, inventory)` — hostile AI, dark-surface and underwater spawning, local obstacle steering, melee/contact damage, player knockback, creeper fuse/blast with resistance-aware block damage, skeleton/stray arrows, drowned tridents, witch status potions, cave-spider poison, husk hunger drain, sunlight burning, size-based slime splitting, Enderman teleportation Phantom aerial AI, illager combat behaviours, underwater Guardian combat, Ravager charging, Vex flying melee AI, and Blaze/Ghast fireball combat, Breeze Wind Charge attacks, and Magma Cube splitting.
- `EntityManager::hasHostileTarget(...)` / `attackHostileTarget(...)` — player ray targeting, damage, knockback and item drops.
- `EntityManager::hostiles()` — renderable hostile mob snapshots.
- `EntityManager::projectiles()` — renderable projectile snapshots.
- `EntityStore` — persists mobs, projectiles, hostile sunlight-burn timers and slime size in entity format v6; reads v1-v5 saves. `PlayerStore` uses format v6 for status-effect persistence and still reads v1-v5 player saves.

## Required Win32 update integration

After player movement/physics has been stepped, call:

```cpp
gEntities.updateHostiles(gWorld, dt, gPlayer, gSurvival, gInventory);
```

This call updates the supplied `PlayerState` velocity and `SurvivalState` directly. Armor durability and damage reduction are delegated to `SurvivalSystem::damage`. Multiply player movement speed by `SurvivalSystem::movementMultiplier(gSurvival)` for Slowness, and pass held-item base damage through `SurvivalSystem::modifyAttackDamage(gSurvival, profile.damage)` for Weakness. `SurvivalSystem::update` advances Poison and Regeneration timers.

In the existing attack-target path, obtain `const ItemCombatProfile profile = ItemRegistry::defaults().combatProfile(gInventory.selected().item);` and use `profile.damage`, `profile.attackInterval`, `profile.reach`, and `profile.knockback` for the attack cooldown, ray reach, damage and knockback. Check hostile targets and call `attackHostileTarget` using that profile. Keep passive-animal targeting as a separate fallback.

## Required rendering integration

Draw entries from `gEntities.hostiles()` and `gEntities.projectiles()` in world space. Hostile kinds are `Zombie`, `Skeleton`, `Creeper`, `Spider`, `CaveSpider`, `Witch`, `Drowned`, `Husk`, `Stray`, and `Slime`, `Enderman`, `Phantom`, `Pillager`, `Vindicator`, `Evoker`, `Guardian`, `ElderGuardian`, and `Ravager`, `Vex`, `Blaze`, `Ghast`, `Breeze`, and `MagmaCube`, `Bogged`, and `WitherSkeleton`; projectile kinds include `Arrow`, `SlownessArrow`, `Trident`, `PoisonPotion`, `SlownessPotion`, and `WeaknessPotion`, `CrossbowBolt`, `EvokerBolt`, `GuardianBeam`, `ElderGuardianBeam`, `Fireball`, and `LargeFireball`. Cave-spider melee and witch potion impacts apply effects; husk melee drains hunger; stray arrows apply Slowness. The player HUD should display active `Poison`, `Slowness`, `Weakness`, and `Regeneration` effects using `gSurvival.effects`. Zombies and skeletons enter the burning state while exposed to strong sky light; the renderer should show a simple burning visual whenever `burningTimer` is positive. Witch poison potions need a distinct projectile visual. Creeper explosions modify the world through `ChunkManager::setBlock`, so the renderer update loop must consume/rebuild dirty chunk meshes after `updateHostiles` runs. Slime visual scale is `HostileMob::size` (1, 2 or 4); draw split children as independent entities. Endermen have 40 health, teleport after taking a direct hit or entering water, and drop an Ender Pearl when defeated. Phantoms circle above the player, dive to attack, burn in strong daylight and drop Phantom Membranes. Pillagers fire Crossbow Bolts, Vindicators use a faster high-damage melee attack, and Evokers fire magic bolts that apply Weakness. Guardians and Elder Guardians swim underwater and fire beam attacks; Elder Guardian beams deal more damage. Ravagers have a large health pool and perform a high-speed charge before their heavy melee strike. Vexes fly directly through terrain toward the player and make short-range melee attacks; they do not produce ordinary item drops. Blazes and Ghasts fly around the player and launch fireballs; their impacts damage terrain and apply the persisted Burning status effect. Breezes launch Wind Charges that burst on impact and apply strong directional knockback without damaging terrain. Magma Cubes share size-based splitting with Slimes, deal stronger contact damage and drop Magma Cream when defeated at the smallest size. Their `primed` flag marks a pending teleport; represent teleport feedback with a brief visual effect without requiring modern graphics features. Rendering must stay within the renderer owner's OpenGL 1.1 compatibility path and must not assume shaders, VBOs, or newer extensions.

## Ownership

Do not cherry-pick renderer changes into the gameplay branch. The renderer contributor should integrate these public gameplay interfaces in its own branch and return a reviewed handoff. This file records the contract; it does not claim that the Win32 call sites or hostile rendering are already integrated.


Bogged mobs use Poison Arrows. Wither Skeletons apply the persistent Wither status on melee hits. The player HUD should display Wither alongside the other active status effects. `PlayerStore` v8 stores six status-effect slots and reads earlier v1-v7 files.

Piglins are neutral while the player wears any golden armor piece; attacking one marks it as provoked. Piglin Brutes ignore gold armor. Hoglins and Zoglins use heavy melee attacks; Hoglins add a brief upward knockback component. Zombie Villagers burn in daylight. Silverfish and Endermites are small, fast hostile entities.

Shulkers remain anchored and launch homing Shulker Bullets. A hit applies the persisted Levitation effect; `EntityManager::updateHostiles` converts the active effect into upward player velocity. `PlayerStore` v9 persists seven effect slots and migrates v8 saves.