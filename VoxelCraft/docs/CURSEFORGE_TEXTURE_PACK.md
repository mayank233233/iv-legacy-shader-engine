# Optional CurseForge texture pack — Minecraft Java 26.4.1

VoxelCraft has a small 16×16 block texture atlas and loads PNGs from an extracted resource-pack directory. The following CurseForge file is a version-matched 26.4.1 pack entry:

- Project: Default Template Texture Pack by Gameboy612.
- File: `minecraft-default-resource-pack-template-original-26.4.1.zip`.
- CurseForge file ID: `10393570`.
- Game version: 26.4.1.
- CurseForge file page: https://www.curseforge.com/minecraft/texture-packs/default-template-texture-pack/files/10393570

## Asset permission

The CurseForge listing shows an MIT project license, but its specific release description says the original Minecraft texture assets are published only for projects with permission to redistribute those original assets. VoxelCraft therefore does not include the archive or its image files in Git, the source ZIP or the Windows release. Only use or redistribute those images if you have the required permission. VoxelCraft source code itself does not contain Mojang/Minecraft image files.

## Local import

1. Obtain the archive from the linked CurseForge page, subject to its terms and permissions.
2. Extract it so the pack's `assets` directory is located under:
   `resourcepacks/default-26.4.1/assets/minecraft/textures/block/`
3. Keep the PNG names as supplied by the pack.
4. Start VoxelCraft from the directory containing the `resourcepacks` folder.

The current loader reads these six files:

- `stone.png`
- `dirt.png`
- `grass_block_top.png`
- `grass_block_side.png`
- `glass.png`
- `glowstone.png`

The loader uses Windows Imaging Component (WIC), normalizes images to 16×16 for the low-end target and packs each texture into a 16×16 repeated tile region, so merged faces preserve per-block tile repetition. This lets greedy-merged faces repeat each block texture rather than stretching one image across the full rectangle. The atlas is CPU-built with padded outer borders and uploaded as one fixed-function OpenGL texture.

Missing files use white atlas tiles modulated by VoxelCraft's placeholder block colours. This is a limited base-block import, not full Java resource-pack compatibility: models, CTM, animation metadata, blockstates, fonts, GUI, item models and sounds are not parsed yet.
