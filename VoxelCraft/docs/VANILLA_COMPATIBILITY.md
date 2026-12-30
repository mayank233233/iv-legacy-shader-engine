# Vanilla compatibility workbench

## Reference target

The behavioural reference is Minecraft: Java Edition 26.4.1. The engine remains an independently authored native C++ implementation. No Minecraft source, decompiled implementation, bundled proprietary assets, or copied internal code is part of this project.

The compatibility target is observational: for a controlled input, seed, world state and version, VoxelCraft should produce the same player-visible and server-visible result as the reference. Similar-looking mechanics are not considered compatible when timing, collision, drops, state transitions, persistence or packet behaviour differ.

## Evidence levels

Every compatibility claim must be labelled with one of these levels:

1. **Specified** — documented from an authoritative public reference or controlled reference observation.
2. **Implemented** — corresponding VoxelCraft code exists.
3. **Unit-tested** — automated tests cover the relevant VoxelCraft behaviour.
4. **Differentially verified** — the same fixture was run against the exact reference version and outputs were compared.
5. **Hardware verified** — tested on the declared physical target, not merely a hosted runner.

A passing VoxelCraft-only unit test cannot establish vanilla compatibility. A screenshot cannot establish gameplay compatibility. A successful build cannot establish runtime compatibility.

## First comparison harness: world generation

voxelcraft_worldgen_fingerprint emits a stable FNV-1a 64-bit fingerprint for one generated VoxelCraft chunk.

```sh
./build/voxelcraft_worldgen_fingerprint
./build/voxelcraft_worldgen_fingerprint 0x00C0FFEE -1 2
```

Arguments are seed, chunk_x, and chunk_z. Defaults are seed 0x00C0FFEE and chunk (0,0). The current fingerprint format hashes the seed, chunk coordinates and all 16-bit block IDs in Y/Z/X iteration order for the prototype's 16x64x16 chunk.

**This is a reproducibility tool, not a vanilla comparison yet.** The current terrain generator is known to be original prototype noise and is not claimed to match Minecraft 26.4.1. The next step is to define a versioned canonical reference fixture format, capture authorized reference observations for identical seeds and coordinates, and compare mapped block states over the reference world's actual build height. Until that exists, no world-generation parity percentage or claim is valid.

## Compatibility domains

Track each independently; do not infer completion of one domain from another:

- Block and item registries: identifiers, properties, collision/occlusion, hardness, drops, placement and state transitions.
- World generation: seed handling, noise, biome selection, terrain, caves, ores, features, structures and cross-chunk determinism.
- Simulation: tick ordering, movement, collision, fluids, lighting, redstone, random ticks and scheduled updates.
- Entities: attributes, navigation, AI, hitboxes, spawning, persistence and interactions.
- Client presentation: block models, face culling, transparency, texture animation, particles, sound, GUI and input semantics.
- Persistence: world metadata, chunk state, player state and version migration.
- Networking: exact release metadata, protocol state machine, registries, codecs, compression, authentication and server-authoritative behaviour.

## Required fixture metadata

Every future reference fixture must record:

- Exact edition and version (26.4.1).
- World seed and dimension.
- Coordinates and relevant neighbouring chunks.
- Game mode and relevant gamerules.
- Player position, rotation, inventory and input sequence where applicable.
- Tick count or elapsed simulation steps.
- Expected block states, entity states, packets or screenshots.
- Reference acquisition method and asset/license provenance.

Do not publish a fixture as vanilla ground truth unless its provenance and version are known.

## Hardware constraint

The implementation must retain a Windows x86 path suitable for Windows 8.1, Intel GMA 3100 and the Pentium Dual-Core E5200. Rendering changes must not silently raise the minimum to programmable shaders, VBOs, VAOs, FBOs, OpenGL 2.0+, Vulkan, AVX or 64-bit Windows. Hosted CI results are build/test evidence only, not measurements of the target PC.