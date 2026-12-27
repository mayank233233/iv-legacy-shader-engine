# Hardware compatibility

## Required target

- Windows 8.1, 32-bit x86.
- Intel Pentium Dual-Core E5200 class CPU.
- Intel GMA 3100 integrated graphics.
- OpenGL 1.4 fixed-function path.
- 3 GB system RAM.

## Enforced in this build

- CI configures Visual Studio with -A Win32.
- C++17 only; no AVX/AVX2 or explicit SSE4 intrinsics.
- Renderer links system opengl32, gdi32, user32 and psapi.
- Renderer uses legacy OpenGL entry points and checks the driver-reported version is at least 1.4.
- No GLSL, VBO, VAO, FBO, compute or Vulkan dependency.
- Chunk residency is bounded by a configured maximum.

## Not yet verified

A modern Windows CI build does not prove that the binary runs on Windows 8.1 or that the installed GMA 3100 driver exposes OpenGL 1.4 correctly. The target machine has not been accessed from this environment. Record the driver version, GL vendor/renderer/version and runtime logs during physical testing.
