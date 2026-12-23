from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src" / "IVLegacyASI.cpp"
BUILD = ROOT / "build" / "build_asi.bat"
SMOKE_SOURCE = ROOT / "tests" / "asi_runtime_smoke.cpp"
SMOKE_RESOURCE = ROOT / "tests" / "test_gtaiv_version.rc"

def fail(message: str) -> None:
    print(f"FAIL: {message}")
    raise SystemExit(1)

if not SOURCE.is_file():
    fail("missing game-loaded ASI source")
if not BUILD.is_file():
    fail("missing x86 ASI build script")
if not SMOKE_SOURCE.is_file() or not SMOKE_RESOURCE.is_file():
    fail("missing D3D9 ASI runtime smoke-test source or version resource")

source = SOURCE.read_text(encoding="utf-8")
build = BUILD.read_text(encoding="utf-8")

# Guard the fallback-path null terminators against multi-character wide literals.
malformed_null_literal = "L'" + chr(92) + chr(92) + "0'"
correct_null_literal = "L'" + chr(92) + "0'"
if malformed_null_literal in source:
    fail("fallback path contains a malformed multi-character wide null literal")
if "g_shaderFallbackIniPath[0] == " + correct_null_literal + ")" not in source:
    fail("fallback INI path guard must compare against the wide null character")
if "resolvedPath[0] = " + correct_null_literal + ";" not in source:
    fail("resolved fallback path must be initialized with the wide null character")

# Guard the render-target telemetry null terminator against the same
# multi-character-literal typo in narrow character constants.
malformed_narrow_null_literal = "'" + chr(92) + chr(92) + "0'"
correct_narrow_null_literal = "'" + chr(92) + "0'"
if malformed_narrow_null_literal in source:
    fail("render-target telemetry contains a malformed multi-character null literal")
if "depthTargetBinding[0] == " + correct_narrow_null_literal not in source:
    fail("depth target telemetry must use a single null character escape")

required_source_markers = (
    "GTAIV.exe",
    "InitializePluginOnce",
    "BootstrapWorkerThread",
    "g_bootstrapStarted",
    "g_bootstrapCompleted",
    "TARGET_VERSION_MISMATCH",
    "Direct3DCreate9",
    "D3D9_ADAPTER",
    "D3D9_GET_ADAPTER_DISPLAY_MODE",
    "D3D9_CHECK_DEVICE_TYPE",
    "D3D9_GET_DEVICE_CAPS_NATIVE",
    "DEVICE_GET_DEVICE_CAPS_NATIVE",
    "DEVICE_GET_DEVICE_CAPS_RETURNED",
    "GetMainExecutableRva",
    "_ReturnAddress()",
    "caller_rva=0x%08lX",
    "kD3D9GetAdapterDisplayModeSlot = 8",
    "kD3D9CheckDeviceTypeSlot = 9",
    "HookD3D9GetAdapterDisplayMode",
    "HookD3D9CheckDeviceType",
    "D3D9_CHECK_DEVICE_FORMAT",
    "D3D9_CHECK_DEPTH_MATCH",
    "D3D9_GET_DEVICE_CAPS",
    "D3D9_CREATE_DEVICE_REQUEST",
    "CREATE_VERTEX_SHADER",
    "CREATE_PIXEL_SHADER",
    "CREATE_RENDER_TARGET",
    "CREATE_DEPTH_STENCIL_SURFACE",
    "SET_DEPTH_STENCIL_SURFACE",
    "SET_RENDER_TARGET",
    "SET_VIEWPORT",
    "HookDeviceSetViewport",
    "SurfaceSnapshot",
    "UpdateSurfaceSnapshot",
    "ClearSurfaceSnapshot",
    "FormatSurfaceSnapshot",
    "CaptureCurrentSurfaceState",
    "CaptureCurrentViewport",
    "FormatObservedViewportSnapshot",
    "UpdateObservedViewportSnapshot",
    "ClearObservedViewportSnapshot",
    "ViewportSnapshot",
    "viewport=%s",
    "kDeviceSetViewportSlot = 47",
    "kDeviceGetRenderTargetSlot = 38",
    "kDeviceGetDepthStencilSurfaceSlot = 40",
    "DeviceGetRenderTargetFn",
    "DeviceGetDepthStencilSurfaceFn",
    "char message[3072]",
    "char line[3328]",
    "render_targets=%s",
    "depth_target=%s",
    "DEVICE_RESET_REQUEST",
"DEVICE_RESET_CALL_ENTER",
"DEVICE_RESET_RESULT",
"PreserveWindowedDeviceOnStartupReset",
"TryBypassStartupWindowedReset",
"DEVICE_RESET_STARTUP_BYPASS",
"STARTUP_WINDOWED_DEVICE_CAPTURED",
"DEVICE_PRESENT_CALL_ENTER",
"DEVICE_PRESENT_CALL_RETURN",
"D3D9_RENDER_TRACE_HOOKS",
"kResetApiTraceMaxRecords",
"kPresentApiTraceMaxRecords",
    "CaptureShaderBytecode",
    "CaptureMaxFiles",
    "EnableShaderFallbacks",
    "LoadConfiguredPS2Fallback",
    "ValidateSM20FallbackBytecode",
    "LoadConfiguredSM20Fallback",
    "LoadConfiguredPS2Fallback",
    "LoadConfiguredVS2Fallback",
    "VertexShaderFallbacks",
    "VERTEX_SHADER_FALLBACK_ATTEMPT",
    "VERTEX_SHADER_FALLBACK_APPLIED",
    "VERTEX_SHADER_FALLBACK_OBJECT_MAP",
    "SHADER_FALLBACK_ATTEMPT",
    "SHADER_FALLBACK_APPLIED",
    "SHADER_FALLBACK_OBJECT_MAP",
    "SHADER_FALLBACK_NOT_MAPPED",
    "SHADER_FALLBACK_CREATE_FAILED",
    "SHADER_FALLBACKS_DISABLED reason=strict_version_gate_disabled",
    "CaptureDrawTelemetry",
    "CaptureDrawMaxCalls",
    "EnableFrameProfiler",
    "FrameProfilerWindowFrames",
    "EnableRedundantStateCache",
    "EnableBindingCache",
    "BINDING_CACHE_ENABLED",
    "BINDING_CACHE_DISABLED reason=state_block_api_used",
    "BINDING_CACHE_DISABLED reason=d3dcreate_multithreaded",
    "BINDING_CACHE_DISABLED reason=multiple_device_threads",
    "BINDING_CACHE_DISABLED reason=multiple_device_objects",
    "SHADER_CONSTANT_CACHE_DISABLED reason=multiple_device_objects",
    "SHADER_CONSTANT_CACHE_DISABLED reason=multiple_device_threads",
    "SHADER_CONSTANT_CACHE_DISABLED reason=d3dcreate_multithreaded",
    "SHADER_CONSTANT_CACHE_DISABLED reason=state_block_api_used",
    "SHADER_CONSTANT_CACHE_DISABLED reason=strict_version_gate_disabled",
    "EnableShaderConstantCache",
    "SHADER_CONSTANT_CACHE_ENABLED",
    "D3D9_SHADER_CONSTANT_CACHE_WINDOW",
    "SetShaderFloatConstantsWithCache",
    "SetShaderIntegerConstantsWithCache",
    "SetShaderBooleanConstantsWithCache",
    "InvalidateShaderConstantCache",
    "InvalidateShaderConstantRange",
    "RecordShaderConstantCacheWindow",
    "BINDING_CACHE_DISABLED reason=strict_version_gate_disabled",
    "STATE_CACHE_DISABLED reason=strict_version_gate_disabled",
    "D3DCREATE_MULTITHREADED",
    "RecordBindingCacheWindow",
    "InvalidateBindingCache",
    "BindingCacheThreadAllowed",
    "shaderConstantCache ? !g_shaderConstantCacheEnabled : !g_bindingCacheEnabled",
    "D3D9_BINDING_CACHE_WINDOW",
    "viewportForwarded",
    "viewportSkipped",
    "SetRenderTarget resets the viewport to the full target extent",
    "StateCacheReportFrames",
    "D3D9_STATE_CACHE_WINDOW",
    "STATE_CACHE_DISABLED reason=state_block_api_used",
    "STATE_CACHE_DISABLED reason=multiple_device_threads",
    "SetRenderStateWithCache",
    "SetTextureStageStateWithCache",
    "SetSamplerStateWithCache",
    "InvalidateRedundantStateCache",
    "HookDeviceCreateStateBlock",
    "HookDeviceBeginStateBlock",
    "HookDeviceEndStateBlock",
    "HookDeviceGetRenderState",
    "HookDeviceGetFVF",
    "HookDeviceGetIndices",
    "HookDeviceGetStreamSource",
    "HookDeviceGetStreamSourceFreq",
    "HookDeviceGetVertexDeclaration",
    "HookDeviceGetVertexShader",
    "HookDeviceGetPixelShader",
    "HookDeviceGetVertexShaderConstantF",
    "HookDeviceGetVertexShaderConstantI",
    "HookDeviceGetVertexShaderConstantB",
    "HookDeviceGetPixelShaderConstantF",
    "HookDeviceGetPixelShaderConstantI",
    "HookDeviceGetPixelShaderConstantB",
    "kDeviceGetRenderStateSlot = 58",
    "kDeviceCreateStateBlockSlot = 59",
    "kDeviceBeginStateBlockSlot = 60",
    "kDeviceEndStateBlockSlot = 61",
    "STATE_BLOCK_BEGIN_FORWARD",
    "STATE_BLOCK_BEGIN_RETURN",
    "D3DTEXTURESTAGESTATETYPE state",
    "D3DDEVCAPS_HWTRANSFORMANDLIGHT",
    "HWTransformAndLight=%u",
    "RecordFrameProfile",
    "BeginDrawTiming",
    "EndDrawTiming",
    "FRAME_PROFILE_WINDOW",
    "gpu_time=not_measured",
    "request_software_vp=%u",
    "CaptureShaderConstants",
    "CaptureShaderConstantMaxRecords",
    "CaptureShaderIntegerConstantRange",
    "CaptureShaderBooleanConstantRange",
    "HookDeviceSetVertexShaderConstantI",
    "HookDeviceSetVertexShaderConstantB",
    "HookDeviceSetPixelShaderConstantI",
    "HookDeviceSetPixelShaderConstantB",
    "g_shaderConstantCaptureSession",
    "GetSystemTimeAsFileTime",
    "IVLegacyConstants",
    "SHADER_CONSTANT_CAPTURE_ENABLED",
    "SHADER_CONSTANT_CAPTURED",
    "header.version = 2",
    "header.shaderObject",
    "shader_object=%p",
    "CaptureShaderConstantRange",
    "HookDeviceCreateTexture",
    "HookDeviceCreateVolumeTexture",
    "HookDeviceCreateCubeTexture",
    "HookDeviceSetRenderState",
    "SET_RENDER_STATE_ENTER",
    "SET_RENDER_STATE_RETURN",
    "D3D9_DEVICE_HOOK_SLOT_INSTALLED",
    "HookDeviceSetTextureStageState",
    "HookDeviceCreateVertexDeclaration",
    "HookDeviceSetVertexDeclaration",
    "HookDeviceSetFVF",
    "HookDeviceSetStreamSource",
    "HookDeviceSetStreamSourceFreq",
    "HookDeviceSetIndices",
    "HookDeviceCreateVertexBuffer",
    "HookDeviceCreateIndexBuffer",
    "BUFFER_OBJECT_CREATED",
    "VERTEX_DECL_ELEMENT",
    "renderStateHash",
    "textureStageHash",
    "TEXTURE_OBJECT_CREATED",
    "HookDeviceSetTexture",
    "HookDeviceSetVertexShader",
    "HookDeviceSetPixelShader",
    "HookDeviceSetVertexDeclaration",
    "HookDeviceSetFVF",
    "HookDeviceSetSamplerState",
    "g_textureBindingKnown",
    "g_streamFrequencyKnown",
    "g_viewportBindingKnown",
    "g_cachedViewport",
    "g_indicesBindingKnown",
    "g_vertexShaderBindingKnown",
    "g_pixelShaderBindingKnown",
    "g_vertexFormatBindingKnown",
    "g_bindingCacheForwarded",
    "g_bindingCacheSkipped",
    "g_shaderConstantCacheForwarded",
    "g_shaderConstantCacheSkipped",
    "g_cachedShaderFloatConstants",
    "g_cachedShaderIntegerConstants",
    "g_cachedShaderBooleanConstants",
    "HookDeviceSetVertexShaderConstantF",
    "HookDeviceSetPixelShaderConstantF",
    "HookDeviceSetVertexShaderConstantI",
    "HookDeviceSetPixelShaderConstantI",
    "HookDeviceSetVertexShaderConstantB",
    "HookDeviceSetPixelShaderConstantB",
    "SHADER_OBJECT_CREATED",
    "LogDrawTelemetry",
    "g_presentFrameIndex",
    "frameIndex",
    "HookDeviceDrawPrimitive",
    "HookDeviceDrawIndexedPrimitive",
    "HookDeviceDrawPrimitiveUP",
    "HookDeviceDrawIndexedPrimitiveUP",
    "SHADER_CAPTURE_ENABLED",
    "SHADER_CAPTURED",
    "StrictGTAIV1040",
    "EnableSoftwareVertexProcessingRetry",
    "ForceWindowedCreateDevice",
    "ForceWindowedCreateDeviceWidth",
    "ForceWindowedCreateDeviceHeight",
    "D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE",
    "D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE_SKIPPED",
    "D3D9_CREATE_DEVICE_THREAD",
    "focus_window_thread",
    "window_thread_id",
    "g_resetInProgress",
    "g_resetThreadId",
    "D3D9_GET_DEVICE_CAPS_DURING_RESET_ENTER",
    "D3D9_GET_DEVICE_CAPS_DURING_RESET_RETURN",
    "D3D9_CREATE_DEVICE_SWVP_RETRY",
    "D3D9_CREATE_DEVICE_SWVP_RETRY_RESULT",
    "EnableD3D9Telemetry",
    "HookD3D9Import",




    "D3D9_INTERFACE_HOOK_INSTALLED",
    "D3D9_DEVICE_HOOK_INSTALLED",
    "D3D9_CHECK_DEVICE_FORMAT",
    "D3D9_CHECK_DEPTH_MATCH",
)

for marker in required_source_markers:
    if marker not in source:
        fail(f"required telemetry hook marker missing: {marker}")

render_state_hook_start = source.find("HRESULT WINAPI HookDeviceSetRenderState(")
render_state_hook_end = source.find(
    "HRESULT WINAPI HookDeviceSetTextureStageState(", render_state_hook_start
)
if render_state_hook_start < 0 or render_state_hook_end <= render_state_hook_start:
    fail("could not locate the IDirect3DDevice9 SetRenderState hook")
render_state_hook = source[render_state_hook_start:render_state_hook_end]
render_state_enter = render_state_hook.find("SET_RENDER_STATE_ENTER")
render_state_forward = render_state_hook.find(
    "SetRenderStateWithCache(self, state, value, &skipped)"
)
render_state_return = render_state_hook.find("SET_RENDER_STATE_RETURN")
if min(render_state_enter, render_state_forward, render_state_return) < 0:
    fail("SetRenderState must log entry and return around the original D3D9 call")
if not (render_state_enter < render_state_forward < render_state_return):
    fail("SetRenderState entry/return trace must bracket the original D3D9 call")
if "reinterpret_cast<PVOID>(g_realDeviceSetRenderState)" not in render_state_hook:
    fail("SetRenderState trace must record the original driver function pointer")
if "g_setRenderStateTraceCount" not in source or "kSetRenderStateTraceMaxRecords = 64" not in source:
    fail("SetRenderState diagnostic trace must have an independent 64-call budget")
if "InterlockedIncrement(&g_setRenderStateTraceCount)" not in render_state_hook:
    fail("SetRenderState trace must not consume the shared material telemetry budget")
bypass_marker = render_state_hook.find("SET_RENDER_STATE_BYPASSED")
if bypass_marker < 0 or bypass_marker > render_state_forward:
    fail("specular-enable bypass must be a distinct early return before the original call")
if "D3DRS_SPECULARENABLE" not in render_state_hook or "value == TRUE" not in render_state_hook:
    fail("specular-enable bypass must match only render state 29 with value TRUE")
if "InterlockedCompareExchange(&g_specularEnableBypassUsed, 1, 0)" not in render_state_hook:
    fail("specular-enable bypass must be atomic and one-shot")
if "return D3D_OK;" not in render_state_hook[:render_state_forward]:
    fail("specular-enable bypass must return D3D_OK without forwarding the matching call")
if '"BypassSpecularEnableOnce", 0, g_iniPath' not in source or 'L"BypassSpecularEnableOnce", L"0"' not in source:
    fail("specular-enable bypass must be opt-in and disabled by default")
if "SPECULAR_ENABLE_BYPASS_DISABLED reason=strict_version_gate_disabled" not in source:
    fail("specular-enable bypass must be disabled when the strict version gate is off")

device_hook_start = source.find("bool HookD3D9Device(")
device_hook_end = source.find("HRESULT WINAPI HookD3D9CreateDevice(", device_hook_start)
if device_hook_start < 0 or device_hook_end <= device_hook_start:
    fail("could not locate the D3D9 device-vtable installation routine")
device_hook = source[device_hook_start:device_hook_end]
slot_install = device_hook.find("D3D9_DEVICE_HOOK_SLOT_INSTALLED")
vtable_swap = device_hook.find("*objectVTable = hooked;")
if slot_install < 0 or vtable_swap < 0 or slot_install < vtable_swap:
    fail("SetRenderState slot installation must be verified after the vtable swap")
if "(*objectVTable)[kDeviceSetRenderStateSlot]" not in device_hook:
    fail("SetRenderState hook installation must inspect the live vtable slot")
if "installedSetRenderState == expectedSetRenderState ? 1U : 0U" not in device_hook:
    fail("SetRenderState hook installation must report whether slot 57 matches the wrapper")

caps_hook_start = source.find("HRESULT WINAPI HookD3D9GetDeviceCaps(")
caps_hook_end = source.find("HRESULT WINAPI HookD3D9GetAdapterIdentifier(", caps_hook_start)
if caps_hook_start < 0 or caps_hook_end <= caps_hook_start:
    fail("could not locate the IDirect3D9 native caps hook")
caps_hook = source[caps_hook_start:caps_hook_end]
native_log = caps_hook.find("D3D9_GET_DEVICE_CAPS_NATIVE")
compat_override = caps_hook.find('ApplySM2CompatibilityCaps(caps, "IDirect3D9")')
if native_log < 0 or compat_override < 0 or native_log > compat_override:
    fail("native IDirect3D9 caps must be logged before optional virtual capability changes")

device_caps_start = source.find("HRESULT WINAPI HookDeviceGetDeviceCaps(")
device_caps_end = source.find("HRESULT WINAPI HookDeviceReset(", device_caps_start)
if device_caps_start < 0 or device_caps_end <= device_caps_start:
    fail("could not locate the IDirect3DDevice9 capability hook")
device_caps_hook = source[device_caps_start:device_caps_end]
caller_capture = device_caps_hook.find("_ReturnAddress()")
native_snapshot = device_caps_hook.find("const D3DCAPS9 nativeCaps = *caps;")
compat_override = device_caps_hook.find('ApplySM2CompatibilityCaps(caps, "IDirect3DDevice9")')
native_log = device_caps_hook.find("DEVICE_GET_DEVICE_CAPS_NATIVE")
returned_log = device_caps_hook.find("DEVICE_GET_DEVICE_CAPS_RETURNED")
if min(caller_capture, native_snapshot, compat_override, native_log, returned_log) < 0:
    fail("device GetDeviceCaps must log caller, native caps and returned caps")
if not (caller_capture < native_snapshot < native_log < compat_override < returned_log):
    fail("device GetDeviceCaps must log native caps before virtualization and returned caps after it")

if 'extern "C" __declspec(dllexport) void InitializeASI()' not in source:
    fail("ASI must directly export the C-linkage InitializeASI entry point")
if 'GetProcAddress(asi, "InitializeASI")' not in SMOKE_SOURCE.read_text(encoding="utf-8"):
    fail("synthetic runtime smoke test must resolve InitializeASI by its public export name")

smoke_source = SMOKE_SOURCE.read_text(encoding="utf-8")
if "BuildSyntheticPs3Shader();" not in smoke_source:
    fail("synthetic runtime test must construct a PS3 pixel shader source")
if "mappedShaderVersion != 0xFFFF0200UL" not in smoke_source:
    fail("synthetic runtime test must verify PS2 bytecode was substituted")
if "unmappedShaderVersion != 0xFFFF0300UL" not in smoke_source:
    fail("synthetic runtime test must verify unmapped PS3 bytecode passes through unchanged")
if "EnableShaderFallbacks" not in smoke_source or "ShaderFallbacks" not in smoke_source:
    fail("synthetic runtime test must create an explicit opt-in fallback map")
if "SHADER_FALLBACK_OBJECT_MAP" not in smoke_source or "profile=PS_2_0" not in smoke_source:
    fail("synthetic runtime test must verify shader-object to actual fallback-bytecode correlation")

if "BuildSyntheticVs3Shader();" not in smoke_source or "g_syntheticVs3VertexShader" not in smoke_source:
    fail("synthetic runtime test must create a VS3 vertex shader input")
if "device->GetRenderState(" not in smoke_source or "GetRenderState readback wrapper did not forward and log slot 58" not in smoke_source:
    fail("synthetic runtime test must prove GetRenderState readback forwards through slot 58")
if "device->CreateStateBlock(" not in smoke_source or "device->EndStateBlock(" not in smoke_source:
    fail("synthetic runtime test must exercise CreateStateBlock and EndStateBlock in addition to BeginStateBlock")
if "g_fakeLastVertexShaderVersion" not in smoke_source or "mappedVertexShaderVersion != 0xFFFE0200UL" not in smoke_source:
    fail("synthetic runtime test must verify the VS3-to-VS2 fallback profile")
if 'L"VertexShaderFallbacks"' not in smoke_source or "VERTEX_SHADER_FALLBACK_APPLIED" not in smoke_source:
    fail("synthetic runtime test must exercise the vertex-shader fallback map")

if "wcscpy_s(g_gameDirectory, MAX_PATH, g_gamePath)" not in source:
    fail("path setup must preserve the full executable path for version validation")

required_vtable_bindings = (
    "kDeviceCreateVertexShaderSlot = 91",
    "kDeviceCreatePixelShaderSlot = 106",
    "kDeviceSetVertexShaderSlot = 92",
    "kDeviceSetPixelShaderSlot = 107",
    "kDeviceDrawPrimitiveSlot = 81",
    "kDeviceDrawIndexedPrimitiveSlot = 82",
    "kDeviceDrawPrimitiveUPSlot = 83",
    "kDeviceDrawIndexedPrimitiveUPSlot = 84",
    "kDeviceSetTextureSlot = 65",
    "kDeviceSetSamplerStateSlot = 69",
    "kDeviceSetVertexShaderConstantFSlot = 94",
    "kDeviceSetVertexShaderConstantISlot = 96",
    "kDeviceSetVertexShaderConstantBSlot = 98",
    "kDeviceGetRenderStateSlot = 58",
    "kDeviceGetVertexDeclarationSlot = 88",
    "kDeviceGetFVFSlot = 90",
    "kDeviceGetVertexShaderSlot = 93",
    "kDeviceGetVertexShaderConstantFSlot = 95",
    "kDeviceGetVertexShaderConstantISlot = 97",
    "kDeviceGetVertexShaderConstantBSlot = 99",
    "kDeviceGetStreamSourceSlot = 101",
    "kDeviceGetStreamSourceFreqSlot = 103",
    "kDeviceGetIndicesSlot = 105",
    "kDeviceGetPixelShaderSlot = 108",
    "kDeviceGetPixelShaderConstantFSlot = 110",
    "kDeviceGetPixelShaderConstantISlot = 112",
    "kDeviceGetPixelShaderConstantBSlot = 114",
    "kDeviceGetVertexShaderConstantFSlot = 95",
    "kDeviceGetVertexShaderConstantISlot = 97",
    "kDeviceGetVertexShaderConstantBSlot = 99",
    "kDeviceGetPixelShaderConstantFSlot = 110",
    "kDeviceGetPixelShaderConstantISlot = 112",
    "kDeviceGetPixelShaderConstantBSlot = 114",
    "kDeviceGetStreamSourceSlot = 101",
    "kDeviceGetStreamSourceFreqSlot = 103",
    "kDeviceGetIndicesSlot = 105",
    "kDeviceGetPixelShaderSlot = 108",
    "kDeviceSetPixelShaderConstantFSlot = 109",
    "kDeviceSetPixelShaderConstantISlot = 111",
    "kDeviceSetPixelShaderConstantBSlot = 113",
    "kDeviceCreateTextureSlot = 23",
    "kDeviceCreateVolumeTextureSlot = 24",
    "kDeviceCreateCubeTextureSlot = 25",
    "kDeviceSetRenderStateSlot = 57",
    "kDeviceGetRenderStateSlot = 58",
    "kDeviceGetVertexDeclarationSlot = 88",
    "kDeviceGetFVFSlot = 90",
    "kDeviceGetVertexShaderSlot = 93",
    "kDeviceGetVertexShaderConstantFSlot = 95",
    "kDeviceGetVertexShaderConstantISlot = 97",
    "kDeviceGetVertexShaderConstantBSlot = 99",
    "kDeviceGetStreamSourceSlot = 101",
    "kDeviceGetStreamSourceFreqSlot = 103",
    "kDeviceGetIndicesSlot = 105",
    "kDeviceGetPixelShaderSlot = 108",
    "kDeviceGetPixelShaderConstantFSlot = 110",
    "kDeviceGetPixelShaderConstantISlot = 112",
    "kDeviceGetPixelShaderConstantBSlot = 114",
    "kDeviceCreateStateBlockSlot = 59",
    "kDeviceBeginStateBlockSlot = 60",
    "kDeviceEndStateBlockSlot = 61",
    "kDeviceSetTextureStageStateSlot = 67",
    "kDeviceCreateVertexDeclarationSlot = 86",
    "kDeviceSetVertexDeclarationSlot = 87",
    "kDeviceSetFVFSlot = 89",
    "kDeviceSetStreamSourceSlot = 100",
    "kDeviceSetStreamSourceFreqSlot = 102",
    "kDeviceSetIndicesSlot = 104",
    "kDeviceCreateVertexBufferSlot = 26",
    "kDeviceCreateIndexBufferSlot = 27",
    "kDeviceGetRenderTargetSlot = 38",
    "kDeviceGetDepthStencilSurfaceSlot = 40",
    "DeviceGetRenderTargetFn",
    "DeviceGetDepthStencilSurfaceFn",
    "CaptureCurrentSurfaceState",
    "original[kDeviceCreateVertexBufferSlot]",
    "original[kDeviceCreateIndexBufferSlot]",
    "original[kDeviceCreateVertexDeclarationSlot]",
    "original[kDeviceSetVertexDeclarationSlot]",
    "original[kDeviceSetFVFSlot]",
    "original[kDeviceSetStreamSourceSlot]",
    "original[kDeviceSetStreamSourceFreqSlot]",
    "original[kDeviceSetIndicesSlot]",
    "original[kDeviceCreateTextureSlot]",
    "original[kDeviceGetRenderStateSlot]",
    "original[kDeviceGetFVFSlot]",
    "original[kDeviceGetIndicesSlot]",
    "original[kDeviceGetStreamSourceSlot]",
    "original[kDeviceGetStreamSourceFreqSlot]",
    "original[kDeviceGetVertexDeclarationSlot]",
    "original[kDeviceGetVertexShaderSlot]",
    "original[kDeviceGetPixelShaderSlot]",
    "original[kDeviceGetVertexShaderConstantFSlot]",
    "original[kDeviceGetVertexShaderConstantISlot]",
    "original[kDeviceGetVertexShaderConstantBSlot]",
    "original[kDeviceGetPixelShaderConstantFSlot]",
    "original[kDeviceGetPixelShaderConstantISlot]",
    "original[kDeviceGetPixelShaderConstantBSlot]",
    "original[kDeviceCreateVolumeTextureSlot]",
    "original[kDeviceCreateCubeTextureSlot]",
    "original[kDeviceCreateVertexShaderSlot]",
    "original[kDeviceCreatePixelShaderSlot]",
    "hooked[kDeviceCreateVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceCreateVertexShader)",
    "hooked[kDeviceCreatePixelShaderSlot] = reinterpret_cast<void*>(HookDeviceCreatePixelShader)",
    "hooked[kDeviceSetVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceSetVertexShader)",
    "hooked[kDeviceSetPixelShaderSlot] = reinterpret_cast<void*>(HookDeviceSetPixelShader)",
    "hooked[kDeviceGetRenderStateSlot] =",
    "hooked[kDeviceGetFVFSlot] = reinterpret_cast<void*>(HookDeviceGetFVF)",
    "hooked[kDeviceGetIndicesSlot] = reinterpret_cast<void*>(HookDeviceGetIndices)",
    "hooked[kDeviceGetStreamSourceSlot] =",
    "hooked[kDeviceGetStreamSourceFreqSlot] =",
    "hooked[kDeviceGetVertexDeclarationSlot] =",
    "hooked[kDeviceGetVertexShaderSlot] =",
    "hooked[kDeviceGetPixelShaderSlot] =",
    "hooked[kDeviceGetVertexShaderConstantFSlot] =",
    "hooked[kDeviceGetVertexShaderConstantISlot] =",
    "hooked[kDeviceGetVertexShaderConstantBSlot] =",
    "hooked[kDeviceGetPixelShaderConstantFSlot] =",
    "hooked[kDeviceGetPixelShaderConstantISlot] =",
    "hooked[kDeviceGetPixelShaderConstantBSlot] =",
    "hooked[kDeviceDrawPrimitiveSlot] =",
    "reinterpret_cast<void*>(HookDeviceDrawPrimitive)",
    "hooked[kDeviceDrawIndexedPrimitiveSlot] =",
    "reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitive)",
    "hooked[kDeviceDrawPrimitiveUPSlot] =",
    "reinterpret_cast<void*>(HookDeviceDrawPrimitiveUP)",
    "hooked[kDeviceDrawIndexedPrimitiveUPSlot] =",
    "reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitiveUP)",
    "hooked[kDeviceSetViewportSlot] = reinterpret_cast<void*>(HookDeviceSetViewport)",
    "hooked[kDeviceSetTextureSlot] = reinterpret_cast<void*>(HookDeviceSetTexture)",
    "hooked[kDeviceSetStreamSourceSlot] = reinterpret_cast<void*>(HookDeviceSetStreamSource)",
    "hooked[kDeviceSetStreamSourceFreqSlot] =",
    "hooked[kDeviceSetIndicesSlot] = reinterpret_cast<void*>(HookDeviceSetIndices)",
    "if (g_captureShaderConstants || g_shaderConstantCacheEnabled)",
    "hooked[kDeviceSetVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceSetVertexShader)",
    "hooked[kDeviceSetPixelShaderSlot] = reinterpret_cast<void*>(HookDeviceSetPixelShader)",
    "hooked[kDeviceSetVertexDeclarationSlot] =",
    "hooked[kDeviceSetFVFSlot] = reinterpret_cast<void*>(HookDeviceSetFVF)",
    "hooked[kDeviceSetSamplerStateSlot] = reinterpret_cast<void*>(HookDeviceSetSamplerState)",
    "hooked[kDeviceCreateTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateTexture)",
    "hooked[kDeviceCreateVolumeTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateVolumeTexture)",
    "hooked[kDeviceCreateCubeTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateCubeTexture)",
    "hooked[kDeviceSetRenderStateSlot] = reinterpret_cast<void*>(HookDeviceSetRenderState)",
    "hooked[kDeviceCreateStateBlockSlot] = reinterpret_cast<void*>(HookDeviceCreateStateBlock)",
    "hooked[kDeviceBeginStateBlockSlot] = reinterpret_cast<void*>(HookDeviceBeginStateBlock)",
    "hooked[kDeviceEndStateBlockSlot] = reinterpret_cast<void*>(HookDeviceEndStateBlock)",
    "hooked[kDeviceSetTextureStageStateSlot] = reinterpret_cast<void*>(HookDeviceSetTextureStageState)",
    "hooked[kDeviceCreateVertexDeclarationSlot] =",
    "hooked[kDeviceSetVertexDeclarationSlot] =",
    "hooked[kDeviceSetFVFSlot] =",
    "hooked[kDeviceSetStreamSourceSlot] =",
    "hooked[kDeviceSetStreamSourceFreqSlot] =",
    "hooked[kDeviceSetIndicesSlot] =",
    "hooked[kDeviceCreateVertexBufferSlot] =",
    "hooked[kDeviceCreateIndexBufferSlot] =",
    "hooked[kDeviceSetVertexShaderConstantFSlot] =",
    "hooked[kDeviceSetPixelShaderConstantFSlot] =",
    "hooked[kDeviceSetVertexShaderConstantISlot] =",
    "hooked[kDeviceSetVertexShaderConstantBSlot] =",
    "hooked[kDeviceSetPixelShaderConstantISlot] =",
    "hooked[kDeviceSetPixelShaderConstantBSlot] =",
)
for binding in required_vtable_bindings:
    if binding not in source:
        fail(f"incorrect or missing IDirect3DDevice9 shader vtable binding: {binding}")

smoke_source = SMOKE_SOURCE.read_text(encoding="utf-8")
if "g_fakeDeviceVTable[91] = reinterpret_cast<void*>(FakeDeviceCreateVertexShader)" not in smoke_source:
    fail("synthetic IDirect3DDevice9 CreateVertexShader slot is incorrect")
if "g_fakeDeviceVTable[106] = reinterpret_cast<void*>(FakeDeviceCreatePixelShader)" not in smoke_source:
    fail("synthetic IDirect3DDevice9 CreatePixelShader slot is incorrect")
expected_draw_test_markers = (
    "g_fakeDeviceVTable[65] = reinterpret_cast<void*>(FakeDeviceSetTexture)",
    "g_fakeDeviceVTable[69] = reinterpret_cast<void*>(FakeDeviceSetSamplerState)",
    "g_fakeDeviceVTable[94] = reinterpret_cast<void*>(FakeDeviceSetVertexShaderConstantF)",
    "g_fakeDeviceVTable[109] = reinterpret_cast<void*>(FakeDeviceSetPixelShaderConstantF)",
    "g_fakeDeviceVTable[23] = reinterpret_cast<void*>(FakeDeviceCreateTexture)",
    "g_fakeDeviceVTable[57] = reinterpret_cast<void*>(FakeDeviceSetRenderState)",
    "g_fakeDeviceVTable[58] = reinterpret_cast<void*>(FakeDeviceGetRenderState)",
    "g_fakeDeviceVTable[88] = reinterpret_cast<void*>(FakeDeviceGetVertexDeclaration)",
    "g_fakeDeviceVTable[90] = reinterpret_cast<void*>(FakeDeviceGetFVF)",
    "g_fakeDeviceVTable[93] = reinterpret_cast<void*>(FakeDeviceGetVertexShader)",
    "g_fakeDeviceVTable[95] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantF)",
    "g_fakeDeviceVTable[97] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantI)",
    "g_fakeDeviceVTable[99] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantB)",
    "g_fakeDeviceVTable[101] = reinterpret_cast<void*>(FakeDeviceGetStreamSource)",
    "g_fakeDeviceVTable[103] = reinterpret_cast<void*>(FakeDeviceGetStreamSourceFreq)",
    "g_fakeDeviceVTable[105] = reinterpret_cast<void*>(FakeDeviceGetIndices)",
    "g_fakeDeviceVTable[108] = reinterpret_cast<void*>(FakeDeviceGetPixelShader)",
    "g_fakeDeviceVTable[110] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantF)",
    "g_fakeDeviceVTable[112] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantI)",
    "g_fakeDeviceVTable[114] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantB)",
    "g_fakeDeviceVTable[59] = reinterpret_cast<void*>(FakeDeviceCreateStateBlock)",
    "g_fakeDeviceVTable[60] = reinterpret_cast<void*>(FakeDeviceBeginStateBlock)",
    "g_fakeDeviceVTable[61] = reinterpret_cast<void*>(FakeDeviceEndStateBlock)",
    "g_fakeDeviceVTable[67] = reinterpret_cast<void*>(FakeDeviceSetTextureStageState)",
    "g_fakeDeviceVTable[86] = reinterpret_cast<void*>(FakeDeviceCreateVertexDeclaration)",
    "g_fakeDeviceVTable[87] = reinterpret_cast<void*>(FakeDeviceSetVertexDeclaration)",
    "g_fakeDeviceVTable[89] = reinterpret_cast<void*>(FakeDeviceSetFVF)",
    "g_fakeDeviceVTable[100] = reinterpret_cast<void*>(FakeDeviceSetStreamSource)",
    "g_fakeDeviceVTable[102] = reinterpret_cast<void*>(FakeDeviceSetStreamSourceFreq)",
    "g_fakeDeviceVTable[104] = reinterpret_cast<void*>(FakeDeviceSetIndices)",
    "g_fakeDeviceVTable[26] = reinterpret_cast<void*>(FakeDeviceCreateVertexBuffer)",
    "g_fakeDeviceVTable[27] = reinterpret_cast<void*>(FakeDeviceCreateIndexBuffer)",
    "g_fakeDeviceVTable[38] = reinterpret_cast<void*>(FakeDeviceGetRenderTarget)",
    "g_fakeDeviceVTable[40] = reinterpret_cast<void*>(FakeDeviceGetDepthStencilSurface)",
    "g_fakeDeviceVTable[48] = reinterpret_cast<void*>(FakeDeviceGetViewport)",
    "InterlockedIncrement(&g_fakeGetRenderTargetCount)",
    "InterlockedIncrement(&g_fakeGetDepthStencilSurfaceCount)",
    'return Fail("initial surface inventory did not call the typed D3D9 getter slots")',
    'return Fail("surface inventory was not refreshed after successful Reset")',
    "device->CreateVertexBuffer(",
    "device->CreateIndexBuffer(",
    'HasText("BUFFER_OBJECT_CREATED type=VB")',
    'HasText("BUFFER_OBJECT_CREATED type=IB")',
    "device->CreateVertexDeclaration(",
    "device->SetVertexDeclaration(",
    "device->SetFVF(",
    "device->SetStreamSource(",
    "device->SetStreamSourceFreq(",
    "device->SetIndices(",
    "D3DVERTEXELEMENT9 declarationElements[3]",
    'HasText("VERTEX_DECL_ELEMENT")',
    "device->CreateTexture(",
    "device->SetRenderState(",
    "device->SetTextureStageState(",
    'HasText("TEXTURE_OBJECT_CREATED type=2D")',
    "device->SetTexture(",
    "device->SetSamplerState(",
    "device->GetRenderState(",
    "device->GetFVF(",
    "device->GetIndices(",
    "device->GetStreamSource(",
    "device->GetStreamSourceFreq(",
    "device->GetVertexDeclaration(",
    "device->GetVertexShader(",
    "device->GetPixelShader(",
    "device->GetVertexShaderConstantF(",
    "device->GetVertexShaderConstantI(",
    "device->GetVertexShaderConstantB(",
    "device->GetPixelShaderConstantF(",
    "device->GetPixelShaderConstantI(",
    "device->GetPixelShaderConstantB(",
    "ASSERT_READBACK_FAILURE(",
    "state/shader readback wrappers changed successful outputs",
    "state/shader readback failure was not logged by the wrapper",
    "D3D9_STATE_READBACK",
    "device->SetVertexShaderConstantF(",
    "device->SetPixelShaderConstantF(",
    "device->SetVertexShaderConstantI(",
    "device->SetPixelShaderConstantI(",
    "device->SetVertexShaderConstantB(",
    "device->SetPixelShaderConstantB(",
    'L"General", L"EnableRedundantStateCache", L"1"',
    'L"General", L"EnableBindingCache", L"1"',
    'L"General", L"EnableShaderConstantCache", L"1"',
    'L"General", L"StateCacheReportFrames", L"1"',
    "vertex float-constant cache did not skip exact ranges",
    "pixel float-constant cache did not skip exact ranges",
    "vertex integer-constant cache did not skip exact ranges",
    "pixel integer-constant cache did not skip exact ranges",
    "vertex boolean-constant cache did not skip exact ranges",
    "pixel boolean-constant cache did not skip exact ranges",
    "Reset did not invalidate shader-constant range cache state",
    "state-block API use did not disable shader-constant suppression",
    "unreadable shader-constant input did not invalidate the cached range",
    "g_fakeSetTextureCalls",
    "g_fakeSetStreamSourceCalls",
    "g_fakeSetStreamSourceFreqCalls",
    "stream-frequency cache did not suppress identical divider state",
    "Reset did not invalidate stream-frequency cache state",
    "state-block API use did not disable stream-frequency suppression",
    "stream_freq_forwarded=3 stream_freq_skipped=3",
    "viewport cache did not suppress exact duplicates or forward changed dimensions",
    "state-block API use did not disable viewport suppression",
    "Reset did not invalidate viewport cache state",
    "viewport_forwarded=1 viewport_skipped=0",
    "g_fakeSetIndicesCalls",
    "g_fakeSetVertexShaderCalls",
    "g_fakeSetPixelShaderCalls",
    "g_fakeSetVertexDeclarationCalls",
    "g_fakeSetFVFCalls",
    "texture binding cache did not suppress duplicate bindings",
    "vertex-stream cache did not compare buffer, offset and stride",
    "index-buffer cache did not suppress duplicate and preserve changed bindings",
    "vertex-shader binding cache did not suppress duplicates",
    "pixel-shader binding cache did not suppress duplicates",
    "vertex-declaration cache did not suppress identical layout bindings",
    "FVF cache did not suppress identical FVF bindings",
    "Reset did not invalidate vertex-shader binding cache state",
    "state-block API use did not disable shader-binding suppression",
    "Reset did not invalidate texture-binding cache state",
    "state-block API use did not disable texture-binding suppression",
    "device->BeginStateBlock(",
    "g_fakeSetRenderStateCalls",
    'L"General", L"BypassSpecularEnableOnce", L"1"',
    "SET_RENDER_STATE_BYPASSED",
    "specular state bypass did not suppress exactly the first matching original call",
    "one-shot specular bypass incorrectly suppressed the second matching call",
    "g_fakeSetTextureStageStateCalls",
    "g_fakeSetSamplerStateCalls",
    "STATE_CACHE_DISABLED reason=state_block_api_used",
    'L"General", L"CaptureShaderConstants", L"1"',
    "IVLegacyConstants",
    "g_fakeDeviceVTable[81] = reinterpret_cast<void*>(FakeDeviceDrawPrimitive)",
    "g_fakeDeviceVTable[82] = reinterpret_cast<void*>(FakeDeviceDrawIndexedPrimitive)",
    "g_fakeDeviceVTable[83] = reinterpret_cast<void*>(FakeDeviceDrawPrimitiveUP)",
    "g_fakeDeviceVTable[84] = reinterpret_cast<void*>(FakeDeviceDrawIndexedPrimitiveUP)",
    "device->DrawPrimitive(",
    "device->DrawIndexedPrimitive(",
    "device->DrawPrimitiveUP(",
    "device->DrawIndexedPrimitiveUP(",
    'L"General", L"CaptureDrawTelemetry", L"1"',
    'L"General", L"EnableFrameProfiler", L"1"',
    'L"General", L"FrameProfilerWindowFrames", L"1"',
    'L"General", L"CaptureShaderConstants", L"1"',
    "g_fakeDeviceVTable[65] = reinterpret_cast<void*>(FakeDeviceSetTexture)",
    "g_fakeDeviceVTable[69] = reinterpret_cast<void*>(FakeDeviceSetSamplerState)",
    "g_fakeDeviceVTable[94] = reinterpret_cast<void*>(FakeDeviceSetVertexShaderConstantF)",
    "g_fakeDeviceVTable[109] = reinterpret_cast<void*>(FakeDeviceSetPixelShaderConstantF)",
    "device->SetTexture(",
    "device->SetSamplerState(",
    "device->SetVertexShaderConstantF(",
    "device->SetPixelShaderConstantF(",
    'HasText("frame=1")',
    'HasText("FRAME_PROFILE_WINDOW samples=1")',
    'HasText("avg_draw_calls=4.00")',
    'HasText("gpu_time=not_measured")',
    'HasText("viewport=0:0:64:64:00000000:3F800000")',
    "g_fakeDeviceVTable[41] = reinterpret_cast<void*>(FakeDeviceBeginScene)",
    "g_fakeDeviceVTable[42] = reinterpret_cast<void*>(FakeDeviceEndScene)",
    "g_fakeDeviceVTable[43] = reinterpret_cast<void*>(FakeDeviceClear)",
    "device->BeginScene()",
    "device->Clear(",
    "device->EndScene()",
    "g_fakeFailClear",
    "D3D9_API_FAILURE failure_index=1 api=IDirect3DDevice9::Clear",
    "D3D9_API_FIRST_FAILURE api=IDirect3DDevice9::Clear",
    "BeginScene/Clear/EndScene hooks did not forward exactly once and preserve HRESULTs",
    "g_fakeDeviceVTable[30] = reinterpret_cast<void*>(FakeDeviceUpdateSurface)",
    "g_fakeDeviceVTable[31] = reinterpret_cast<void*>(FakeDeviceUpdateTexture)",
    "g_fakeDeviceVTable[32] = reinterpret_cast<void*>(FakeDeviceGetRenderTargetData)",
    "g_fakeDeviceVTable[33] = reinterpret_cast<void*>(FakeDeviceGetFrontBufferData)",
    "g_fakeDeviceVTable[34] = reinterpret_cast<void*>(FakeDeviceStretchRect)",
    "g_fakeDeviceVTable[35] = reinterpret_cast<void*>(FakeDeviceColorFill)",
    "g_fakeDeviceVTable[36] = reinterpret_cast<void*>(FakeDeviceCreateOffscreenPlainSurface)",
    "g_fakeDeviceVTable[118] = reinterpret_cast<void*>(FakeDeviceCreateQuery)",
    "device->UpdateSurface(",
    "device->UpdateTexture(",
    "device->GetRenderTargetData(",
    "device->GetFrontBufferData(",
    "device->StretchRect(",
    "device->ColorFill(",
    "device->CreateOffscreenPlainSurface(",
    "D3D9_API_FAILURE failure_index=2 api=IDirect3DDevice9::GetRenderTargetData",
    "surface transfer/readback hooks did not forward exactly once and preserve HRESULTs",
    "surface-transfer trace omitted a method or its failed HRESULT",
    "g_fakeDeviceVTable[3] = reinterpret_cast<void*>(FakeDeviceTestCooperativeLevel)",
    "g_fakeDeviceVTable[8] = reinterpret_cast<void*>(FakeDeviceGetDisplayMode)",
    "g_fakeDeviceVTable[18] = reinterpret_cast<void*>(FakeDeviceGetBackBuffer)",
    "device->TestCooperativeLevel()",
    "device->GetDisplayMode(0, &deviceDisplayMode)",
    "device->GetBackBuffer(",
    "D3D9_API_FAILURE failure_index=3 api=IDirect3DDevice9::TestCooperativeLevel",
    "device status/display/back-buffer queries were not forwarded exactly once",
    "device query trace missed the injected device-lost HRESULT",
    "g_fakeDeviceVTable[38] = reinterpret_cast<void*>(FakeDeviceGetRenderTarget)",
    "g_fakeDeviceVTable[40] = reinterpret_cast<void*>(FakeDeviceGetDepthStencilSurface)",
    "g_fakeDeviceVTable[48] = reinterpret_cast<void*>(FakeDeviceGetViewport)",
    "device->GetRenderTarget(0, &queriedRenderTarget)",
    "device->GetDepthStencilSurface(&queriedDepthSurface)",
    "device->GetViewport(&queriedViewport)",
    "render-target/depth/viewport getters did not preserve fake results",
    "device->EvictManagedResources()",
    "device->GetDirect3D(&owningD3D)",
    "device->GetCreationParameters(&creationParameters)",
    "device->CreateAdditionalSwapChain(&additionalParameters, &additionalSwapChain)",
    "device->GetSwapChain(0, &swapChain)",
    "device->GetRasterStatus(0, &rasterStatus)",
    "device->SetDialogBoxMode(FALSE)",
    "device->ValidateDevice(&validationPasses)",
    "device->ProcessVertices(",
    "device->CreateQuery(D3DQUERYTYPE_EVENT, &queryObject)",
    "D3D9_API_FAILURE failure_index=6 api=IDirect3DDevice9::CreateAdditionalSwapChain",
    "D3D9_API_FAILURE failure_index=7 api=IDirect3DDevice9::CreateQuery",
    "device lifecycle/validation methods did not forward and preserve their results",
    "device lifecycle/validation failure trace is incomplete",
    "D3D9_API_FAILURE failure_index=4 api=IDirect3DDevice9::GetRenderTarget",
    "D3D9_API_FAILURE failure_index=5 api=IDirect3DDevice9::GetDepthStencilSurface",
    "render-target/depth/viewport query failure trace is incomplete",
)
for marker in expected_draw_test_markers:
    if marker not in smoke_source:
        fail(f"synthetic D3D9 draw telemetry coverage is missing: {marker}")


if "caps->PixelShaderVersion = D3DPS_VERSION(3, 0)" not in source:
    fail("SM2 mode must set only the explicit virtual pixel-shader-version field")
if "caps->VertexShaderVersion = D3DVS_VERSION(3, 0)" not in source:
    fail("SM2 mode must set only the explicit virtual vertex-shader-version field")
if "if (!caps)" not in source or "if (!g_sm2CompatibilityModeEnabled)" not in source:
    fail("virtual capability reporting must remain behind its explicit opt-in compatibility-mode gate")
if '"EnableSM2CompatibilityMode", 0, g_iniPath' not in source:
    fail("SM2 compatibility mode must remain disabled by default")
if "g_captureShaderBytecode = TRUE;" not in source:
    fail("SM2 compatibility mode must automatically capture the source shader bytecode")
if "build != 4 || revision != 0" not in source or "TARGET_VERSION_GATE passed=1.0.4.0" not in source:
    fail("runtime target gate must require GTA IV 1.0.4.0 exactly")
if "hr == D3DERR_NOTAVAILABLE" not in source or "D3DDEVCAPS_HWTRANSFORMANDLIGHT" not in source:
    fail("SWVP retry must be limited to unavailable HW-VP on adapters without HW T&L")
if "D3DCREATE_PUREDEVICE" not in source:
    fail("SWVP retry must not strip or override a pure-device request")


# The PS3.0 diagnostic run must report the first observed failed HRESULT from
# the hooked D3D9 calls, with the actual game callsite and no HRESULT rewriting.
trace_start = source.find("void TraceD3D9ApiFailure(")
trace_end = source.find("void OpenLogAndPaths(", trace_start)
if trace_start < 0 or trace_end <= trace_start:
    fail("could not locate the D3D9 HRESULT failure tracer")
failure_trace = source[trace_start:trace_end]
for marker in (
    "if (!g_telemetryEnabled || SUCCEEDED(hr))",
    "D3D9_API_FAILURE",
    "D3D9_API_FIRST_FAILURE",
    "caller_rva=0x%08lX",
    "QueryPerformanceCounter(&failureQpc)",
    "qpc_ticks=%I64d",
    "failureIndex == 1",
):
    if marker not in failure_trace:
        fail(f"D3D9 HRESULT failure tracer is missing {marker}")

# Every existing IDirect3DDevice9 result hook and CreateDevice must capture
# its caller before forwarding and report FAILED(hr) before returning hr.
api_result_hooks = (
    "HookDeviceCreateStateBlock", "HookDeviceBeginStateBlock",
    "HookDeviceEndStateBlock", "HookDeviceGetDeviceCaps", "HookDeviceReset",
    "HookDevicePresent", "HookDeviceCreateRenderTarget",
    "HookDeviceCreateDepthStencilSurface", "HookDeviceSetDepthStencilSurface",
    "HookDeviceSetViewport", "HookDeviceSetRenderTarget",
    "HookDeviceCreateVertexShader", "HookDeviceCreatePixelShader",
    "HookDeviceSetVertexShader", "HookDeviceSetPixelShader",
    "HookDeviceCreateVertexBuffer", "HookDeviceCreateIndexBuffer",
    "HookDeviceCreateVertexDeclaration", "HookDeviceSetVertexDeclaration",
    "HookDeviceSetFVF", "HookDeviceSetStreamSource",
    "HookDeviceSetStreamSourceFreq", "HookDeviceSetIndices",
    "HookDeviceSetRenderState", "HookDeviceSetTextureStageState",
    "HookDeviceCreateTexture", "HookDeviceCreateVolumeTexture",
    "HookDeviceCreateCubeTexture", "HookDeviceSetTexture",
    "HookDeviceSetSamplerState", "HookDeviceSetVertexShaderConstantF",
    "HookDeviceSetVertexShaderConstantI", "HookDeviceSetPixelShaderConstantI",
    "HookDeviceSetVertexShaderConstantB", "HookDeviceSetPixelShaderConstantB",
    "HookDeviceSetPixelShaderConstantF", "HookDeviceDrawPrimitive",
    "HookDeviceDrawIndexedPrimitive", "HookDeviceDrawPrimitiveUP",
    "HookDeviceDrawIndexedPrimitiveUP", "HookD3D9GetDeviceCaps",
    "HookD3D9GetAdapterIdentifier", "HookD3D9GetAdapterDisplayMode",
    "HookD3D9CreateDevice",
    "HookDeviceBeginScene", "HookDeviceEndScene", "HookDeviceClear",
    "HookDeviceUpdateSurface", "HookDeviceUpdateTexture",
    "HookDeviceGetRenderTargetData", "HookDeviceGetFrontBufferData",
    "HookDeviceStretchRect", "HookDeviceColorFill",
    "HookDeviceCreateOffscreenPlainSurface",
    "HookDeviceTestCooperativeLevel", "HookDeviceGetDisplayMode",
    "HookDeviceGetBackBuffer", "HookDeviceGetRenderTarget",
    "HookDeviceGetDepthStencilSurface", "HookDeviceGetViewport",
    "HookDeviceGetRenderState", "HookDeviceGetFVF", "HookDeviceGetIndices",
    "HookDeviceGetStreamSource", "HookDeviceGetStreamSourceFreq",
    "HookDeviceGetVertexDeclaration", "HookDeviceGetVertexShader",
    "HookDeviceGetPixelShader", "HookDeviceGetVertexShaderConstantF",
    "HookDeviceGetVertexShaderConstantI", "HookDeviceGetVertexShaderConstantB",
    "HookDeviceGetPixelShaderConstantF", "HookDeviceGetPixelShaderConstantI",
    "HookDeviceGetPixelShaderConstantB",
    "HookDeviceEvictManagedResources", "HookDeviceGetDirect3D",
    "HookDeviceGetCreationParameters", "HookDeviceCreateAdditionalSwapChain",
    "HookDeviceGetSwapChain", "HookDeviceGetRasterStatus",
    "HookDeviceSetDialogBoxMode", "HookDeviceValidateDevice",
    "HookDeviceProcessVertices", "HookDeviceCreateQuery",
)
for hook_name in api_result_hooks:
    hook_start = source.find(f"HRESULT WINAPI {hook_name}(")
    hook_body_open = source.find("\n    {", hook_start)
    hook_body_close = source.find("\n    }\n", hook_body_open)
    if min(hook_start, hook_body_open, hook_body_close) < 0:
        fail(f"could not locate HRESULT hook {hook_name}")
    hook_body = source[hook_body_open:hook_body_close]
    caller_capture = hook_body.find("_ReturnAddress()")
    failure_record = hook_body.find("TraceD3D9ApiFailure(")
    final_return = hook_body.rfind("return hr;")
    if min(caller_capture, failure_record, final_return) < 0:
        fail(f"{hook_name} must capture its callsite and trace its returned HRESULT")
    if not caller_capture < failure_record < final_return:
        fail(f"{hook_name} must trace the result before returning it")

# Successful state/shader getters need their own caller identity, not only
# the failure-only caller metadata emitted by TraceD3D9ApiFailure.
state_readback_hooks = (
    "HookDeviceGetRenderState", "HookDeviceGetFVF", "HookDeviceGetIndices",
    "HookDeviceGetStreamSource", "HookDeviceGetStreamSourceFreq",
    "HookDeviceGetVertexDeclaration", "HookDeviceGetVertexShader",
    "HookDeviceGetPixelShader", "HookDeviceGetVertexShaderConstantF",
    "HookDeviceGetVertexShaderConstantI", "HookDeviceGetVertexShaderConstantB",
    "HookDeviceGetPixelShaderConstantF", "HookDeviceGetPixelShaderConstantI",
    "HookDeviceGetPixelShaderConstantB",
)
if "void LogStateReadbackEvent(const void* callerAddress" not in source:
    fail("state readback logger must receive the original callsite")
for marker in (
    "GetMainExecutableRva(callerAddress)",
    "caller=0x%08lX caller_rva=0x%08lX thread=%lu",
):
    if marker not in source:
        fail(f"state readback logger is missing {marker}")
for hook_name in state_readback_hooks:
    start = source.find(f"HRESULT WINAPI {hook_name}(")
    end = source.find("\n    }\n", start)
    if start < 0 or end < 0 or "LogStateReadbackEvent(callerAddress," not in source[start:end]:
        fail(f"{hook_name} must record caller VA/RVA on successful and failed reads")

# BeginScene, EndScene and Clear are separate from the existing draw wrappers.
# Confirm the SDK slot numbers, original methods, and opt-in vtable installation.
# Internal telemetry snapshots must bypass the live hooked vtable; otherwise
# the ASI's own GetRenderTarget/GetDepthStencilSurface/GetViewport calls can be
# misreported as GTA IV failures and steal the first-failure marker.
surface_capture_start = source.find("void CaptureCurrentSurfaceState(")
surface_capture_end = source.find("void AcquireViewportSnapshotLock(", surface_capture_start)
if surface_capture_start < 0 or surface_capture_end <= surface_capture_start:
    fail("could not locate internal surface-state snapshot helper")
surface_capture = source[surface_capture_start:surface_capture_end]
for marker in ("g_realDeviceGetRenderTarget", "g_realDeviceGetDepthStencilSurface"):
    if marker not in surface_capture:
        fail(f"surface snapshot must use saved original {marker}")
if "vtable[kDeviceGetRenderTargetSlot]" in surface_capture or "vtable[kDeviceGetDepthStencilSurfaceSlot]" in surface_capture:
    fail("surface snapshot must not call through the live hooked vtable")

viewport_capture_start = source.find("BOOL CaptureCurrentViewport(")
viewport_capture_end = source.find("BOOL FormatObservedViewportSnapshot(", viewport_capture_start)
if viewport_capture_start < 0 or viewport_capture_end <= viewport_capture_start:
    fail("could not locate internal viewport snapshot helper")
viewport_capture = source[viewport_capture_start:viewport_capture_end]
if "g_realDeviceGetViewport" not in viewport_capture or "device->GetViewport(" in viewport_capture:
    fail("viewport snapshot must use the saved original method, not the hooked vtable")

for marker in (
    "kDeviceBeginSceneSlot = 41",
    "kDeviceEndSceneSlot = 42",
    "kDeviceClearSlot = 43",
    "g_realDeviceBeginScene =",
    "g_realDeviceEndScene =",
    "g_realDeviceClear =",
    "hooked[kDeviceBeginSceneSlot] = reinterpret_cast<void*>(HookDeviceBeginScene)",
    "hooked[kDeviceEndSceneSlot] = reinterpret_cast<void*>(HookDeviceEndScene)",
    "hooked[kDeviceClearSlot] = reinterpret_cast<void*>(HookDeviceClear)",
    "D3D9_SCENE_CALL_ENTER",
    "D3D9_SCENE_CALL_RETURN",
    "kDeviceUpdateSurfaceSlot = 30",
    "kDeviceUpdateTextureSlot = 31",
    "kDeviceGetRenderTargetDataSlot = 32",
    "kDeviceGetFrontBufferDataSlot = 33",
    "kDeviceStretchRectSlot = 34",
    "kDeviceColorFillSlot = 35",
    "kDeviceCreateOffscreenPlainSurfaceSlot = 36",
    "hooked[kDeviceUpdateSurfaceSlot] = reinterpret_cast<void*>(HookDeviceUpdateSurface)",
    "hooked[kDeviceUpdateTextureSlot] = reinterpret_cast<void*>(HookDeviceUpdateTexture)",
    "hooked[kDeviceGetRenderTargetDataSlot] = reinterpret_cast<void*>(HookDeviceGetRenderTargetData)",
    "hooked[kDeviceGetFrontBufferDataSlot] = reinterpret_cast<void*>(HookDeviceGetFrontBufferData)",
    "hooked[kDeviceStretchRectSlot] = reinterpret_cast<void*>(HookDeviceStretchRect)",
    "hooked[kDeviceColorFillSlot] = reinterpret_cast<void*>(HookDeviceColorFill)",
    "hooked[kDeviceCreateOffscreenPlainSurfaceSlot] =",
    "D3D9_RESOURCE_TRANSFER",
    "kDeviceTestCooperativeLevelSlot = 3",
    "kDeviceGetDisplayModeSlot = 8",
    "kDeviceGetBackBufferSlot = 18",
    "hooked[kDeviceTestCooperativeLevelSlot] =",
    "hooked[kDeviceGetDisplayModeSlot] =",
    "hooked[kDeviceGetBackBufferSlot] =",
    "kDeviceGetRenderTargetSlot = 38",
    "kDeviceGetDepthStencilSurfaceSlot = 40",
    "kDeviceGetViewportSlot = 48",
    "kDeviceEvictManagedResourcesSlot = 5",
    "kDeviceGetDirect3DSlot = 6",
    "kDeviceGetCreationParametersSlot = 9",
    "kDeviceCreateAdditionalSwapChainSlot = 13",
    "kDeviceGetSwapChainSlot = 14",
    "kDeviceGetRasterStatusSlot = 19",
    "kDeviceSetDialogBoxModeSlot = 20",
    "kDeviceValidateDeviceSlot = 70",
    "kDeviceProcessVerticesSlot = 85",
    "kDeviceDrawRectPatchSlot = 115",
    "kDeviceDrawTriPatchSlot = 116",
    "kDeviceDeletePatchSlot = 117",
    "kDeviceCreateQuerySlot = 118",
    "hooked[kDeviceEvictManagedResourcesSlot] =",
    "hooked[kDeviceGetDirect3DSlot] =",
    "hooked[kDeviceGetCreationParametersSlot] =",
    "hooked[kDeviceCreateAdditionalSwapChainSlot] =",
    "hooked[kDeviceGetSwapChainSlot] =",
    "hooked[kDeviceGetRasterStatusSlot] =",
    "hooked[kDeviceSetDialogBoxModeSlot] =",
    "hooked[kDeviceValidateDeviceSlot] =",
    "hooked[kDeviceProcessVerticesSlot] =",
    "hooked[kDeviceCreateQuerySlot] =",
    "hooked[kDeviceGetRenderTargetSlot] =",
    "hooked[kDeviceGetDepthStencilSurfaceSlot] =",
    "hooked[kDeviceGetViewportSlot] =",
    "D3D9_DEVICE_QUERY",
):
    if marker not in source:
        fail(f"scene-call D3D9 instrumentation is missing {marker}")

if "/LD" not in build or "IVLegacyASI.asi" not in build or "version.lib" not in build:
    fail("ASI build script must produce a version-resource-enabled x86 DLL")

print("PASS: ASI source, post-gate HRESULT/callsite tracing, scene-call hooks, target gate and shader capture")
