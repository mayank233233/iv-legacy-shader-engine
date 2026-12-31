---
applyTo: "VoxelCraft/**"
---

# VoxelCraft Development Instructions

## Repository and project boundaries

- Repository: `mayank233233/iv-legacy-shader-engine`.
- VoxelCraft is a project within this repository, under `VoxelCraft/`. Do not create, move, or propose a separate VoxelCraft repository.
- The current renderer branch is `voxelcraft/legacy-renderer-optimization`.
- This repository also contains GTA IV work and multiple independently maintained VoxelCraft branches. Treat those as separate workstreams.

## Branch safety

1. Before editing, verify the repository, current branch, working tree, and latest commit.
2. Work only on the branch explicitly assigned for the task. If no branch is specified, use `voxelcraft/legacy-renderer-optimization` for renderer work only.
3. Never commit VoxelCraft changes to `main`.
4. Never force-push, delete, reset, or rewrite another branch.
5. Never merge another subsystem's branch or overwrite another agent's work without explicit authorization.
6. Keep changes limited to the VoxelCraft files needed for the task. Do not edit GTA IV code, assets, workflows, or configuration as collateral changes.
7. Do not change repository settings, permissions, secrets, billing, or branch protection from an automated task.
8. Before committing, inspect the complete diff and confirm every changed path belongs to the assigned task.

## Development priorities

Prioritize measurable, visible, playable improvements over diagnostic-only milestones:

- A game that starts and remains running.
- A rendered and interactive voxel world.
- Terrain, chunks, blocks, inventory, and useful gameplay.
- Correct input and UI interaction.
- Stable Windows x86 compatibility and the legacy OpenGL fallback.
- Performance improvements backed by repeatable measurements.

Do not present counters, telemetry, benchmark scaffolding, successful compilation, or synthetic tests as proof that gameplay works. Do not delete effects or gameplay features merely to make a test pass.

## Build and validation

Use the existing workflows rather than creating duplicate build or GUI-playtest workflows.

The existing Windows x86 workflow configures and builds with:

```powershell
cmake -S VoxelCraft -B build-voxelcraft -A Win32 -DCMAKE_BUILD_TYPE=Release
cmake --build build-voxelcraft --config Release --parallel 2
ctest --test-dir build-voxelcraft -C Release --output-on-failure
```

The existing Linux headless workflow configures and tests with:

```bash
cmake -S VoxelCraft -B build-voxelcraft -DCMAKE_BUILD_TYPE=Release
cmake --build build-voxelcraft --parallel 2
ctest --test-dir build-voxelcraft --output-on-failure
./build-voxelcraft/voxelcraft_headless
```

For meaningful renderer or gameplay changes:

1. Build the affected target.
2. Run relevant tests.
3. Run the existing Windows GUI playtest when the workflow supports the branch.
4. Inspect the captured game-window image and interactive UI captures.
5. Report the exact commit, workflow run, artifact, failures, and limitations.
6. Distinguish a GitHub-hosted virtual Windows test from testing on physical Intel GMA 3100 hardware.

A passing build alone is not proof of a working game. A hosted runner screenshot is not a physical GMA 3100 performance result.

## Security and dependencies

- Never add passwords, access tokens, API keys, recovery codes, or personal information to source files, commits, logs, or artifacts.
- Do not expose secrets in workflow output.
- Do not run destructive commands, modify repository-wide settings, or change permissions without explicit authorization.
- Avoid unnecessary dependencies and untrusted scripts.
- Use original code and original or properly licensed assets.
- Do not claim an untested feature works.
