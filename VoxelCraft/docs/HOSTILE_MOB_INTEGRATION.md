# Gameplay integration contract

Gameplay systems live on `voxelcraft/item-behaviors`. The renderer and Win32 input/update call sites remain owned by `voxelcraft/legacy-renderer-optimization`.

## Public gameplay API

- `EntityManager::updateHostiles(world, dt, player, survival, inventory)` updates hostile AI, projectiles, effects, damage, mob movement and world changes.
- `EntityManager::hostiles()` and `EntityManager::projectiles()` expose renderable snapshots.
- `EntityManager::attackHostileTargetWithItem(..., weapon)` and `attackTargetWithItem(..., weapon)` use the selected item's `ItemCombatProfile`: base damage, attack interval, reach and knockback. The input layer still owns the attack timer and should use `profile.attackInterval` to gate repeated attacks.
- `EntityManager::hasHostileTarget(...)` and `hasTarget(...)` provide ray-target checks.
- `EntityStore` format v6 persists hostile mobs and projectiles; the manager and store accept up to 64 hostile entities.
- `PlayerStore` format v9 persists seven status-effect slots and retains migration support for v1-v8 saves.

## Implemented hostile roster

The gameplay enum includes Zombie, Skeleton, Creeper, Spider, Cave Spider, Witch, Drowned, Husk, Stray, Slime, Enderman, Phantom, Pillager, Vindicator, Evoker, Guardian, Elder Guardian, Ravager, Vex, Blaze, Ghast, Warden, Breeze, Magma Cube, Bogged, Wither Skeleton, Piglin, Piglin Brute, Hoglin, Zoglin, Zombie Villager, Silverfish, Endermite, Shulker and Wither.

Implemented mechanics include:

- Zombie-family sunlight burning; Husk hunger drain; Zombie Villager daylight burning.
- Skeleton and Stray ranged attacks; Bogged poison arrows; Wither Skeleton melee applies Wither.
- Creeper fuse, player blast damage, knockback and resistance-aware block destruction.
- Spider/Cave Spider melee and climbing; Cave Spider poison.
- Witch status potions; Pillager crossbow bolts; Vindicator heavy melee; Evoker magic bolts.
- Drowned tridents; Guardian/Elder Guardian beams and underwater movement.
- Ravager charge and heavy melee; Vex flight through terrain.
- Enderman teleportation after a direct hit or water contact.
- Phantom circling, diving attacks and daylight burning.
- Blaze and Ghast fireballs; Ghast fireball explosions damage blocks and apply Burning.
- Breeze Wind Charges burst on block impact and apply directional knockback without terrain destruction.
- Piglins remain neutral while the player wears golden armor; direct attacks provoke them. Piglin Brutes ignore gold armor.
- Hoglins/Zoglins use heavy melee; Hoglins add upward knockback.
- Silverfish and Endermites use small, fast melee behavior.
- Magma Cubes split into smaller cubes and small cubes can drop Magma Cream.
- Shulkers remain anchored and fire homing Shulker Bullets; hits apply Levitation.
- The Wither is a flying boss with a faster low-health phase, Wither Skull attacks, Wither damage and Nether Star loot.
- Slimes and Magma Cubes use size-based health, targeting and splitting.

Projectile kinds include arrows, potion projectiles, Slowness Arrows, Tridents, Crossbow Bolts, Evoker Bolts, Guardian/Elder Guardian beams, Fireballs, Large Fireballs, Sonic Booms, Wind Charges, Poison Arrows, Shulker Bullets and Wither Skulls.

## Status effects

The player effect system includes Poison, Slowness, Weakness, Regeneration, Burning, Wither and Levitation. `SurvivalSystem::update` advances their timers. `updateHostiles` applies Levitation's upward movement force while the effect is active. The renderer/HUD should display each active effect from `gSurvival.effects`.

## Required renderer/input integration

After player movement/physics has been stepped, the renderer branch should call:

```cpp
gEntities.updateHostiles(gWorld, dt, gPlayer, gSurvival, gInventory);
```

In the player attack path, read the selected item profile:

```cpp
const ItemCombatProfile profile =
    ItemRegistry::defaults().combatProfile(gInventory.selected().item);
```

Use `profile.attackInterval` for the attack cooldown and call `attackHostileTargetWithItem` / `attackTargetWithItem` for hostile/passive targets. Apply `SurvivalSystem::movementMultiplier` for Slowness and `modifyAttackDamage` for Weakness. `SurvivalSystem::damage` handles armor reduction and durability.

Draw entries from `gEntities.hostiles()` and `gEntities.projectiles()` in world space. Creeper, fireball and Wither Skull explosions modify chunks; rebuild dirty chunk meshes after the gameplay update. Keep rendering on the renderer branch's OpenGL 1.1 compatibility path; this contract does not require shaders, VBOs or newer extensions.

## Ownership boundary

This document describes gameplay APIs and implemented simulation. It does **not** claim that the renderer branch has integrated hostile rendering, the Win32 update call or item-specific player attack input. Those call sites remain a renderer-branch handoff.
