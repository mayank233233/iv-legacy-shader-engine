# Among Us Legacy Compatibility Research

This is an isolated feasibility investigation for the current Windows release of Among Us on:

- Windows 8.1 32-bit
- Intel Pentium Dual-Core E5200
- Intel GMA 3100 (PCI VEN_8086&DEV_29C2)
- 3 GB RAM

## Important feasibility gates

This project does **not** claim that a compatibility shim can make the current game run.

The current public compatibility evidence identifies these independent blockers:

1. The current Steam build is reported as 64-bit only; the old 32-bit Steam build was removed in version 19.0.0. A 64-bit executable cannot run on a 32-bit Windows installation. A graphics wrapper cannot change executable architecture.
2. The game's Windows renderer is reported as Direct3D 11. The GMA 3100's known native driver capabilities are Direct3D 9-class. D3D11 feature level 9_1 is a real API feature level, but the adapter/driver must explicitly expose it; the existence of `d3d11.dll` alone proves nothing.
3. Windows 8.1 is below the game's currently published Windows 10 minimum.

Sources:
- Steam store requirements: https://store.steampowered.com/app/945360/Among_Us/
- PCGamingWiki technical notes: https://www.pcgamingwiki.com/wiki/Among_Us
- Microsoft D3D11 feature levels: https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-devices-downlevel-intro

## Phase 0: measure before attempting a shim

`src/AmongUsCompatProbe.cpp` is a native x86 diagnostic. It reports:
- whether Windows itself is 32-bit or 64-bit;
- whether a hardware D3D11 device can be created;
- the highest feature level actually returned by the driver;
- whether WARP (software D3D11) can be created, separately from hardware.

A WARP result is **not** evidence that the GMA 3100 supports D3D11, and is not a promise of playable performance on an E5200.

## Build

Use an x86 Native Tools Command Prompt with a Windows 8.1 SDK / compatible Windows SDK and MSVC:

```bat
build\build_probe.bat
build\bin\AmongUsCompatProbe.exe
```

The build is diagnostic only. It does not modify Among Us, Windows, drivers, or game files.

## Release gates

Do not start a game proxy or API translator unless all of these are true:
- a legally obtained game executable is confirmed to be PE32 (32-bit), or the target OS is changed to a supported 64-bit Windows installation;
- the exact renderer and Unity runtime requirements are established for that game version;
- a viable rendering path exists on the target hardware.

If the current Steam executable is PE32+ (64-bit), stop: no x86 compatibility DLL can make it load in 32-bit Windows. If hardware D3D11 creation fails, investigate software fallback only as a diagnostic; do not label it a hardware compatibility fix.

## Status

- [x] Research branch created
- [x] Feasibility gates documented
- [x] x86 D3D11 hardware/WARP probe source added
- [ ] Build with Windows x86 toolchain
- [ ] Run on the actual GMA 3100 PC
- [ ] Inspect the exact installed game's PE architecture and runtime
- [ ] Decide whether any further compatibility work is technically justified

No game launch, rendering, FPS, or compatibility success is claimed.
