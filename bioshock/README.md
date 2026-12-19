# BioShock (2007) — GMA 3100 compatibility investigation

**Status: research/prototype only. Not a playable mod.**

Target: Intel GMA 3100 / G33-G31 (PCI 8086:29C2), Pentium Dual-Core E5200, 3 GB RAM, Windows 8.1 32-bit.

The goal is to determine whether the original 2007 PC release can initialise and render, then measure whether any supported configuration approaches 30 FPS. **30 FPS is an experimental target, not a promised result.**

## Hard compatibility constraint

The retail game's published minimum GPU class is Shader Model 3.0 (GeForce 6600 / Radeon X1300 class). GMA 3100 does not provide the required native SM3 hardware path. DxDiag's DirectX 11 label does not mean the GPU supports DX11 feature sets. Lowering resolution cannot add missing shader instructions.

## Historical community lead

The historical BioShock Shader Model 2.0 / Asankel Fix is a research lead. It is not included here: provenance and exact contents must be checked before use, and no evidence currently establishes compatibility with GMA 3100. Do not treat it as a verified patch or performance mod.

## Contents

- TEST_MATRIX.md: repeatable test protocol.
- ../docs/BIOSHOCK_GMA3100_RESEARCH.md: constraints, hypotheses, evidence gates and plan.
- ../tools/inspect_bioshock_ini.py: read-only INI inventory.
- ../tools/benchmark_log.py: records manually observed FPS to CSV.

## Safe initial workflow

1. Install the original BioShock (2007) release from a legitimate source. This project contains no game files or cracks.
2. Run once, exit normally, and locate the generated BioShock.ini.
3. Back up the INI yourself before experimenting.
4. With Python 3 installed, run: python tools/inspect_bioshock_ini.py "C:\path\to\BioShock.ini"
5. Record baseline results using: python tools/benchmark_log.py
6. Change one setting at a time through the game's own menus or a verified documented INI key. Do not paste guessed keys into the configuration.

## Non-goals

- No driver replacement, BIOS modification, capability spoofing or GPU overclocking.
- No claim that a generic SM3-to-SM2 converter can translate arbitrary BioShock shaders.
- No bundled third-party executable/DLL or redistributed game content.
- No 30 FPS claim until repeated measurements on the actual target PC support it.

A compatibility change is not successful until the game reaches a repeatable scene, renders without fatal corruption, survives a 10-minute run, and has logs identifying game build, driver version, settings and measured frame rate. Hosted CI can test diagnostic scripts, not the physical GMA 3100.
