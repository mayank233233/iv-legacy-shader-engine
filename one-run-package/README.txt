GTA IV 1.0.4.0 / Intel GMA 3100 — ONE-RUN ACCEPTANCE PACKAGE

This is a single diagnostic target-PC run, not a guarantee of playable gameplay.
The package contains a build from this branch's Windows x86 CI artifact plus
nine hash-locked PS2 pixel-shader candidates.

INSTALL
1. Close GTA IV.
2. Extract this package folder.
3. Open PowerShell and change directory into the extracted folder.
4. Paste only these lines (do not type the visible "PS C:\..." prompt):
   Set-ExecutionPolicy -Scope Process Bypass -Force
   & '.\Install-GTAIV-OneRun.ps1'
5. Continue only if the installer prints:
   ONE-RUN ACCEPTANCE PACKAGE INSTALLED AND HASH-VERIFIED

The installer validates the retail 1.0.4.0 executable hash, ASI hash, fallback
map, all nine PS2 bytecode headers/END tokens and SHA-256 hashes. It backs up
the old ASI, INI, commandline, log, map, replaced PSOs, shader-bytecode
captures and shader-constant sidecars. It installs an 800x600 windowed
diagnostic profile, hash-matched PS2 fallback files and bounded shader-constant
capture (up to 2,048 setter calls per stage), clears the old log and starts fresh capture
directories. Original game assets and GTAIV.exe are not modified.

ONE LAUNCH
Use the usual GTA IV shortcut once. Do not add -availablevidmem,
-nomemrestrict or -norestrictions. Let the game reach a menu/scene or fail.
Record the exact error text and numeric code. Do not repeat the launch.

COLLECT
After closing GTA IV, return to this extracted package folder and run:
   & '.\Collect-GTAIV-OneRunEvidence.ps1'
The collector creates a ZIP in Downloads with the fresh IVLegacy.log, filtered
HRESULT/reset/shader/render/resource events, current configuration, fresh
shader captures, VS/PS constant sidecars, the fallback map/bytecode, system
details and a crash dump created after the one-run timestamp (up to 500 MiB).

KNOWN LIMITATIONS
The 41E651FF2F5D948A and E5B061EC6BC2B3AC PS2 fallbacks are revised
approximations. The former normalizes the COLOR0 declaration mask; the latter
writes the sampled depth value to color instead of oDepth. They have not been
accepted by the Intel GMA 3100 driver in a target-PC run. Historical captures
also showed three VS3 shader creation failures without approved paired VS2
fallbacks. That remains a known blocker. CI success is not target-PC proof.

No FPS, stable gameplay, or full shader compatibility is claimed.
