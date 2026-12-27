# VoxelCraft 0.2.1 — native voxel-engine rebuild

VoxelCraft is an independently authored C++17 voxel sandbox engine prototype. It is not a Minecraft mod, launcher, embedded client, or a reimplementation based on copied Minecraft source.

## Current implementation

- Native Windows x86 / Win32 target.
- Win32 window and WGL context with a fixed-function OpenGL 1.4 minimum runtime check; no shaders, VBOs, VAOs, FBOs or Vulkan.
- Compact 16×16 horizontal chunks composed of 16³ sections with 16-bit block IDs.
- Packed 4-bit sky-light and block-light storage foundations.
- Bounded chunk manager, negative-coordinate mapping and neighbor dirty tracking.
- CPU greedy mesher with per-face texture IDs and neighbor-aware transparent-block boundaries.
- Section-aware chunk mesher that samples loaded neighbor chunks and adjacent vertical sections.
- Per-chunk mesh cache; block edits rebuild only dirty chunks, including loaded edge-neighbors.
- Player AABB collision, gravity, jumping and voxel DDA block raycasting.
- Live prototype controls connected to the player core: WASD movement, mouse look, Space jump, left-click break, right-click place.
- Versioned binary world saves with CRC32 validation, size limits and atomic replacement.
- FPS, process working-set, loaded mesh count and total mesh-quad telemetry in the Windows title bar.
- Automated core tests, Windows x86 and Linux headless CI jobs.

This is an early engine prototype, not complete Minecraft gameplay. The visual application currently uses an original generated terrain and placeholder block colors. Chunk-local mesh caching is implemented, but automatic chunk streaming/render-distance controls, texture-atlas loading, full lighting propagation, inventory, entities and multiplayer remain unimplemented. The world-save and physics modules are tested; the current demo does not yet expose save/load menus.

## Build on Windows

Install Visual Studio 2022 with the Desktop development with C++ workload and CMake.

    cmake -S VoxelCraft -B build -A Win32
    cmake --build build --config Release --parallel 2
    ctest --test-dir build -C Release --output-on-failure

The resulting application is build/Release/VoxelCraft.exe.

## Build core tests on Linux

    cmake -S VoxelCraft -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel 2
    ctest --test-dir build --output-on-failure
    ./build/voxelcraft_headless

## Controls

- W / A / S / D: move.
- Mouse: look around.
- Space: jump.
- Left mouse: break the targeted block (6-block reach).
- Right mouse: place a stone block against the targeted face.
- Escape: quit.

## Hardware target

Intended target: Windows 8.1 32-bit, Pentium Dual-Core E5200, 3 GB RAM and Intel GMA 3100. CI confirms an x86 Windows compile; it does not prove runtime compatibility on that physical machine.

No Minecraft source code or proprietary Minecraft assets are included. Current block colors and definitions are original placeholders. User-supplied assets must be appropriately licensed and retain provenance.
