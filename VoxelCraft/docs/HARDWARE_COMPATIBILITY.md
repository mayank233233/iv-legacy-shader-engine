# Hardware compatibility

## Required target

- Windows 8.1, 32-bit x86.
- Intel Pentium Dual-Core E5200 class CPU.
- Intel GMA 3100 integrated graphics.
- OpenGL 1.1 fixed-function minimum; OpenGL 1.4 is the target GMA 3100 capability.
- 3 GB system RAM.

## Enforced in this build

- CI configures Visual Studio with -A Win32.
- C++17 only; no AVX/AVX2 or explicit SSE4 intrinsics.
- Renderer links system opengl32, gdi32, user32 and psapi.
- OpenGL 1.1 fixed-function client arrays remain the mandatory renderer fallback.
- Optional MultiDrawArrays is used when the driver reports OpenGL 1.4+ (or its extension) and the entry point loads.
- Optional VBOs are used only when OpenGL 1.5 core or GL_ARB_vertex_buffer_object is advertised, required entry points load, and a startup buffer-operation self-test passes.
- VBO support is optional; no OpenGL 1.5 requirement is imposed.
- Chunk residency is bounded by a configured maximum.

## Not yet verified

A modern Windows CI build does not prove that the binary runs on Windows 8.1 or that the installed GMA 3100 driver exposes its reported OpenGL version correctly. The target machine has not been accessed from this environment. Record the driver version, GL vendor/renderer/version and runtime logs during physical testing.


## Recorded Intel driver capability evidence

A prior hardware test on the target Intel Bear Lake B graphics driver recorded:

- OpenGL version: 1.4.0.
- Renderer: Intel Bear Lake B.
- Driver-reported build string: 1.4.0 - Build 8.14.10.2567.
- 49 extensions, including GL_ARB_vertex_buffer_object.
- Installed driver package: 8.15.10.2697; igdumd32.dll / igdkmd32.sys version 8.14.10.2697.

Therefore VBOs are exposed by this driver through the ARB extension, not OpenGL 1.5 core. The earlier test established extension advertisement, not successful VBO operations. The new startup self-test checks basic buffer creation/allocation on the running driver. Actual target-PC execution and performance comparison remain outstanding.

The latest Windows CI GUI smoke test ran on Microsoft GDI Generic OpenGL 1.1. It verified the OpenGL 1.1 fallback and did not exercise Intel OpenGL 1.4, MultiDrawArrays or VBOs.
