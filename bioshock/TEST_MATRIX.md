# BioShock GMA 3100 test matrix

Establish a baseline first. Do not stack multiple tweaks.

| Run | Compatibility path | Resolution | Change | Observation |
|---|---|---:|---|---|
| B0 | Retail, unmodified | Default | None | Launch result, scene, FPS |
| B1 | Retail, unmodified | 640x480 if available | Resolution only | Render result and FPS |
| B2 | Verified SM2 community workaround | 640x480 | Compatibility only | Shader errors, effects, stability |
| B3+ | Only after rendering works | 640x480 | One verified setting per run | Average/min FPS, artifacts |

## Record each run

- Exact game edition/build and executable version.
- Windows edition/build and 32-bit status.
- Intel driver version (user-reported 8.15.10.2697).
- Adapter identity (GMA 3100 / PCI 8086:29C2).
- Configuration file hash before and after.
- Patch name, version, source URL and SHA-256, if used.
- Exact launch error or scene reached.
- Scene/location and repeatable camera position.
- Average FPS and minimum/1% low only if a reliable tool measures them.
- CPU/memory use, visual defects and stability.

## Pass criteria

**Compatibility pass:** reaches a 3D scene, renders, accepts input, and runs 10 minutes without crash or unrecoverable corruption.

**Performance pass:** at least 30 FPS average and 25 FPS 1% low in the same repeatable scene over three runs. If the capture tool cannot report 1% lows, state that limitation.

**No-go:** shader creation/device initialisation fails, or the SM2 workaround does not support the GMA driver's capabilities. Do not disguise launch failure as low FPS.
