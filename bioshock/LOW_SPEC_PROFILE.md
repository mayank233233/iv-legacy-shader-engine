# Actual low-spec configuration profile

This is the first executable optimisation component, not a replacement renderer.

## Apply

Close BioShock first. On Windows 8.1, open Command Prompt and run:

```bat
py -3 apply_bioshock_profile.py apply --ini "%APPDATA%\Bioshock\Bioshock.ini" --profile extreme --resolution 640x480
```

If the file is in another location, pass its full path. The tool creates a timestamped backup beside the INI before writing.

Use `--profile low` to leave the 8-bit backbuffer disabled. The extreme profile enables it; historical testing reports a performance improvement but obvious colour banding/tints and loss of some effects. Revert if output is corrupted.

## Restore

Use the exact backup path printed by the tool:

```bat
py -3 apply_bioshock_profile.py restore --ini "%APPDATA%\Bioshock\Bioshock.ini" --backup "FULL_BACKUP_PATH"
```

## Settings selected

The profile uses documented original DX9 renderer settings:
- actor detail Low (both detail booleans False);
- precaching kept enabled to reduce hitches;
- trilinear filtering disabled;
- anisotropic filtering disabled (level 1);
- mouse-lag buffering options disabled;
- 640x480 fullscreen viewport by default;
- optional 8-bit backbuffer in the extreme profile.

It does not write guessed shader flags, force unsupported DirectX modes, or pretend GMA 3100 has SM3.

## What remains unsolved

BioShock's retail minimum specifies Pixel Shader 3.0. The historical SM2.0 Project/Asankel workaround is a separate, glitch-prone community compatibility path. This repository does not yet contain a validated SM2 shader replacement or a D3D9 renderer. A genuine shader translation layer requires captures from the exact game build and a supported, tested mapping for each shader family. This profile alone cannot make the game render on an unsupported adapter and cannot promise 30 FPS.
