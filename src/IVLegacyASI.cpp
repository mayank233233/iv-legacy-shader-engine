#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winver.h>
#include <d3d9.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <intrin.h>

#pragma intrinsic(_ReturnAddress)

#pragma comment(lib, "version.lib")
#pragma comment(lib, "user32.lib")

namespace
{
    const UINT kD3D9InterfaceSlots = 17;
    const UINT kD3D9DeviceInterfaceSlots = 119;

    // IDirect3D9 slots, counting IUnknown methods at indexes 0 through 2.
    enum D3D9VTableSlot
    {
        kD3D9GetAdapterIdentifierSlot = 5,
        kD3D9GetAdapterDisplayModeSlot = 8,
        kD3D9CheckDeviceTypeSlot = 9,
        kD3D9CheckDeviceFormatSlot = 10,
        kD3D9CheckDepthStencilMatchSlot = 12,
        kD3D9GetDeviceCapsSlot = 14,
        kD3D9CreateDeviceSlot = 16
    };

    // IDirect3DDevice9 slots from the D3D9 SDK interface order.
    // CreateVertexShader = 91; CreatePixelShader = 106.
    enum D3D9DeviceVTableSlot
    {
        kDeviceTestCooperativeLevelSlot = 3,
        kDeviceGetAvailableTextureMemSlot = 4,
        kDeviceEvictManagedResourcesSlot = 5,
        kDeviceGetDirect3DSlot = 6,
        kDeviceGetDeviceCapsSlot = 7,
        kDeviceGetDisplayModeSlot = 8,
        kDeviceGetCreationParametersSlot = 9,
        kDeviceCreateAdditionalSwapChainSlot = 13,
        kDeviceGetSwapChainSlot = 14,
        kDeviceResetSlot = 16,
        kDevicePresentSlot = 17,
        kDeviceGetBackBufferSlot = 18,
        kDeviceGetRasterStatusSlot = 19,
        kDeviceSetDialogBoxModeSlot = 20,
        kDeviceCreateRenderTargetSlot = 28,
        kDeviceCreateDepthStencilSurfaceSlot = 29,
        kDeviceUpdateSurfaceSlot = 30,
        kDeviceUpdateTextureSlot = 31,
        kDeviceGetRenderTargetDataSlot = 32,
        kDeviceGetFrontBufferDataSlot = 33,
        kDeviceStretchRectSlot = 34,
        kDeviceColorFillSlot = 35,
        kDeviceCreateOffscreenPlainSurfaceSlot = 36,
        kDeviceSetViewportSlot = 47,
        kDeviceGetViewportSlot = 48,
        kDeviceSetRenderTargetSlot = 37,
        kDeviceGetRenderTargetSlot = 38,
        kDeviceSetDepthStencilSurfaceSlot = 39,
        kDeviceGetDepthStencilSurfaceSlot = 40,
        kDeviceBeginSceneSlot = 41,
        kDeviceEndSceneSlot = 42,
        kDeviceClearSlot = 43,
        kDeviceSetTransformSlot = 44,
        kDeviceGetTransformSlot = 45,
        kDeviceMultiplyTransformSlot = 46,
        kDeviceGetTextureSlot = 64,
        kDeviceGetTextureStageStateSlot = 66,
        kDeviceGetSamplerStateSlot = 68,
        kDeviceGetVertexDeclarationSlot = 88,
        kDeviceGetFVFSlot = 90,
        kDeviceGetVertexShaderSlot = 93,
        kDeviceGetVertexShaderConstantFSlot = 95,
        kDeviceGetVertexShaderConstantISlot = 97,
        kDeviceGetVertexShaderConstantBSlot = 99,
        kDeviceGetStreamSourceSlot = 101,
        kDeviceGetStreamSourceFreqSlot = 103,
        kDeviceGetIndicesSlot = 105,
        kDeviceGetPixelShaderSlot = 108,
        kDeviceGetPixelShaderConstantFSlot = 110,
        kDeviceGetPixelShaderConstantISlot = 112,
        kDeviceGetPixelShaderConstantBSlot = 114,
        kDeviceSetScissorRectSlot = 75,
        kDeviceGetScissorRectSlot = 76,
        kDeviceSetSoftwareVertexProcessingSlot = 77,
        kDeviceGetSoftwareVertexProcessingSlot = 78,
        kDeviceCreateVertexShaderSlot = 91,
        kDeviceSetVertexShaderSlot = 92,
        kDeviceCreatePixelShaderSlot = 106,
        kDeviceSetPixelShaderSlot = 107,
        kDeviceDrawPrimitiveSlot = 81,
        kDeviceDrawIndexedPrimitiveSlot = 82,
        kDeviceDrawPrimitiveUPSlot = 83,
        kDeviceDrawIndexedPrimitiveUPSlot = 84,
        kDeviceProcessVerticesSlot = 85,
        kDeviceSetTextureSlot = 65,
        kDeviceSetSamplerStateSlot = 69,
        kDeviceSetVertexShaderConstantFSlot = 94,
        kDeviceSetVertexShaderConstantISlot = 96,
        kDeviceSetVertexShaderConstantBSlot = 98,
        kDeviceSetPixelShaderConstantFSlot = 109,
        kDeviceSetPixelShaderConstantISlot = 111,
        kDeviceSetPixelShaderConstantBSlot = 113,
        kDeviceCreateTextureSlot = 23,
        kDeviceCreateVolumeTextureSlot = 24,
        kDeviceCreateCubeTextureSlot = 25,
        kDeviceSetRenderStateSlot = 57,
        kDeviceGetRenderStateSlot = 58,
        kDeviceValidateDeviceSlot = 70,
        kDeviceCreateStateBlockSlot = 59,
        kDeviceBeginStateBlockSlot = 60,
        kDeviceEndStateBlockSlot = 61,
        kDeviceSetTextureStageStateSlot = 67,
        kDeviceCreateVertexDeclarationSlot = 86,
        kDeviceSetVertexDeclarationSlot = 87,
        kDeviceSetFVFSlot = 89,
        kDeviceSetStreamSourceSlot = 100,
        kDeviceSetStreamSourceFreqSlot = 102,
        kDeviceSetIndicesSlot = 104,
        kDeviceCreateVertexBufferSlot = 26,
        kDeviceCreateIndexBufferSlot = 27,
        kDeviceDrawRectPatchSlot = 115,
        kDeviceDrawTriPatchSlot = 116,
        kDeviceDeletePatchSlot = 117,
        kDeviceCreateQuerySlot = 118
    };

    HANDLE g_logFile = INVALID_HANDLE_VALUE;
    wchar_t g_gamePath[MAX_PATH] = {};
    wchar_t g_gameDirectory[MAX_PATH] = {};
    wchar_t g_logPath[MAX_PATH] = {};
    wchar_t g_iniPath[MAX_PATH] = {};
    wchar_t g_captureDirectory[MAX_PATH] = {};
    volatile LONG g_logLock = 0;
    volatile LONG g_bootstrapStarted = 0;
    volatile LONG g_bootstrapCompleted = 0;
    volatile LONG g_captureUniqueCount = 0;
    volatile LONG g_capsLogCount = 0;
    volatile LONG g_deviceCapsLogCount = 0;
    volatile LONG g_adapterLogCount = 0;
    volatile LONG g_adapterDisplayModeLogCount = 0;
    volatile LONG g_deviceTypeCheckLogCount = 0;
    volatile LONG g_formatCheckLogCount = 0;
    volatile LONG g_depthMatchLogCount = 0;
    volatile LONG g_vertexShaderLogCount = 0;
    volatile LONG g_pixelShaderLogCount = 0;
    volatile LONG g_setVertexShaderLogCount = 0;
    volatile LONG g_setPixelShaderLogCount = 0;
    volatile LONG g_drawCallCount = 0;
    volatile LONG g_presentFrameIndex = 0;
    volatile LONG g_materialStateLogCount = 0;
    volatile LONG g_setRenderStateTraceCount = 0;
    volatile LONG g_d3d9ApiFailureCount = 0;
    volatile LONG g_sceneApiLogCount = 0;
    volatile LONG g_resetApiLogCount = 0;
    volatile LONG g_availableTextureMemoryLogCount = 0;
    volatile LONG g_resetInProgress = 0;
    volatile LONG g_resetThreadId = 0;
    volatile LONG g_presentApiLogCount = 0;
    volatile LONG g_resourceTransferLogCount = 0;
    volatile LONG g_stateReadbackLogCount = 0;
    static const LONG kSetRenderStateTraceMaxRecords = 64;
    static const LONG kSceneApiTraceMaxRecords = 256;
    static const LONG kResetApiTraceMaxRecords = 16;
    static const LONG kPresentApiTraceMaxRecords = 64;
    static const LONG kResourceTransferTraceMaxRecords = 256;
    static const LONG kStateReadbackTraceMaxRecords = 256;
    volatile LONG g_specularEnableBypassUsed = 0;
    BOOL g_specularEnableBypassOnceEnabled = FALSE;
    DWORD g_materialStateLogMaxRecords = 4096;
    volatile LONG g_textureCreateLogCount = 0;
    volatile LONG g_bufferCreateLogCount = 0;
    volatile LONG g_redundantStateCacheEnabled = FALSE;
    volatile LONG g_bindingCacheEnabled = FALSE;
    volatile LONG g_shaderConstantCacheEnabled = FALSE;
    volatile LONG g_shaderConstantCacheWindowFrameCount = 0;
    volatile LONG g_shaderConstantCacheForwarded[6] = {};
    volatile LONG g_shaderConstantCacheSkipped[6] = {};
    volatile LONG g_bindingCacheThreadId = 0;
    PVOID volatile g_bindingCacheDevice = NULL;
    volatile LONG g_bindingCacheWindowFrameCount = 0;
    volatile LONG g_bindingCacheForwarded[8] = {};
    volatile LONG g_bindingCacheSkipped[8] = {};
    D3DVIEWPORT9 g_cachedViewport = {};
    volatile LONG g_viewportBindingKnown = 0;
    float g_cachedShaderFloatConstants[2][256][4] = {};
    volatile LONG g_shaderFloatConstantKnown[2][256] = {};
    int g_cachedShaderIntegerConstants[2][16][4] = {};
    volatile LONG g_shaderIntegerConstantKnown[2][16] = {};
    BOOL g_cachedShaderBooleanConstants[2][16] = {};
    volatile LONG g_shaderBooleanConstantKnown[2][16] = {};
    DWORD g_stateCacheReportFrames = 120;
    volatile LONG g_stateCacheWindowFrameCount = 0;
    volatile LONG g_stateCacheLock = 0;
    PVOID volatile g_stateCacheDevice = NULL;
    DWORD g_stateCacheThreadId = 0;
    volatile LONG g_stateCacheForwarded[3] = {};
    volatile LONG g_stateCacheSkipped[3] = {};
    BOOL g_frameProfilerEnabled = FALSE;
    DWORD g_frameProfilerWindowFrames = 120;
    LONGLONG g_qpcFrequency = 0;
    volatile LONG64 g_frameDrawQpcTicks = 0;
    volatile LONG g_frameDrawCalls = 0;
    volatile LONG g_frameDrawFailures = 0;
    volatile LONG64 g_previousPresentEndQpc = 0;
    static const LONG kMaxFrameProfilerWindow = 600;
    LONGLONG g_profileFrameTicks[kMaxFrameProfilerWindow] = {};
    LONGLONG g_profilePresentTicks[kMaxFrameProfilerWindow] = {};
    LONGLONG g_profileDrawTicks[kMaxFrameProfilerWindow] = {};
    LONGLONG g_profileOtherTicks[kMaxFrameProfilerWindow] = {};
    LONG g_profileDrawCalls[kMaxFrameProfilerWindow] = {};
    LONG g_profileDrawFailures[kMaxFrameProfilerWindow] = {};
    LONG g_profileSampleCount = 0;
    struct SurfaceSnapshot
    {
        PVOID volatile object;
        volatile LONG width;
        volatile LONG height;
        volatile LONG format;
        volatile LONG type;
        volatile LONG usage;
        volatile LONG pool;
        volatile LONG multisampleType;
        volatile LONG multisampleQuality;
        volatile LONG known;
    };

    SurfaceSnapshot g_renderTargetSnapshots[4] = {};
    SurfaceSnapshot g_depthStencilSnapshot = {};

    struct ViewportSnapshot
    {
        D3DVIEWPORT9 value;
        volatile LONG lock;
        volatile LONG known;
    };
    ViewportSnapshot g_observedViewport = {};

    PVOID volatile g_currentVertexShader = NULL;
    PVOID volatile g_currentPixelShader = NULL;
    volatile LONG g_vertexShaderBindingKnown = 0;
    volatile LONG g_pixelShaderBindingKnown = 0;
    PVOID volatile g_currentTextures[16] = {};
    volatile LONG g_textureBindingKnown[16] = {};
    volatile LONG g_samplerStates[16][14] = {};
    volatile LONG g_samplerStateKnown[16][14] = {};
    volatile LONG g_renderStates[256] = {};
    volatile LONG g_renderStateKnown[256] = {};
    volatile LONG g_textureStageStates[16][64] = {};
    volatile LONG g_textureStageStateKnown[16][64] = {};
    PVOID volatile g_currentVertexDeclaration = NULL;
    volatile LONG g_vertexFormatBindingKnown = 0;
    PVOID volatile g_currentIndexBuffer = NULL;
    volatile LONG g_indicesBindingKnown = 0;
    volatile LONG g_currentFVF = 0;
    PVOID volatile g_streamBuffers[16] = {};
    volatile LONG g_streamOffsets[16] = {};
    volatile LONG g_streamStrides[16] = {};
    volatile LONG g_streamFrequencies[16] = {};
    volatile LONG g_streamKnown[16] = {};
    volatile LONG g_streamFrequencyKnown[16] = {};
    BOOL g_drawTelemetryEnabled = FALSE;
    DWORD g_drawTelemetryMaxCalls = 4096;
    BOOL g_captureShaderConstants = FALSE;
    DWORD g_captureShaderConstantMaxRecords = 2048;
    // The limit is per shader stage so pixel constant traffic cannot consume
    // the entire evidence budget before high-register vertex constants arrive.
    volatile LONG g_shaderConstantCaptureCount = 0; // unique sidecar sequence
    volatile LONG g_shaderConstantCaptureStageCounts[2] = {0, 0};
    volatile LONG g_shaderConstantCaptureLimitLogged[2] = {0, 0};
    unsigned __int64 g_shaderConstantCaptureSession = 0;
    wchar_t g_shaderConstantCaptureDirectory[MAX_PATH] = {};
    volatile LONG g_renderTargetLogCount = 0;
    volatile LONG g_depthTargetCreateLogCount = 0;
    volatile LONG g_viewportLogCount = 0;
    volatile LONG g_viewportCaptureFailureCount = 0;
    volatile LONG g_setRenderTargetLogCount = 0;
    volatile LONG g_setDepthTargetLogCount = 0;
    BOOL g_telemetryEnabled = TRUE;
    BOOL g_captureShaderBytecode = FALSE;
    DWORD g_captureMaxFiles = 1024;
    BOOL g_shaderFallbacksEnabled = FALSE;
    BOOL g_sm2CompatibilityModeEnabled = FALSE;
    BOOL g_pixelShader30CapabilityProbeEnabled = FALSE;
    BOOL g_softwareVertexProcessingRetryEnabled = FALSE;
    BOOL g_forceWindowedCreateDeviceEnabled = FALSE;
    BOOL g_bypassInitialWindowedResetsEnabled = FALSE;
    DWORD g_forcedWindowedBackBufferWidth = 800;
    DWORD g_forcedWindowedBackBufferHeight = 600;
    D3DPRESENT_PARAMETERS g_startupWindowedPresentParameters = {};
    PVOID volatile g_startupWindowedDevice = NULL;
    volatile LONG g_startupWindowedCreateThreadId = 0;
    volatile LONG g_startupWindowedCreateTick = 0;
    volatile LONG g_startupWindowedResetBypassCount = 0;
    wchar_t g_shaderFallbackIniPath[MAX_PATH] = {};
    volatile LONG g_shaderFallbackAppliedCount = 0;
    volatile LONG g_shaderFallbackMissCount = 0;
    volatile LONG g_shaderCreateTelemetrySequence = 0;

    typedef IDirect3D9* (WINAPI* Direct3DCreate9Fn)(UINT);
    typedef HRESULT (WINAPI* D3D9GetAdapterIdentifierFn)(
        IDirect3D9*, UINT, DWORD, D3DADAPTER_IDENTIFIER9*);
    typedef HRESULT (WINAPI* D3D9GetAdapterDisplayModeFn)(
        IDirect3D9*, UINT, D3DDISPLAYMODE*);
    typedef HRESULT (WINAPI* D3D9CheckDeviceTypeFn)(
        IDirect3D9*, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL);
    typedef HRESULT (WINAPI* D3D9CheckDeviceFormatFn)(
        IDirect3D9*, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT);
    typedef HRESULT (WINAPI* D3D9CheckDepthStencilMatchFn)(
        IDirect3D9*, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT);
    typedef HRESULT (WINAPI* D3D9GetDeviceCapsFn)(
        IDirect3D9*, UINT, D3DDEVTYPE, D3DCAPS9*);
    typedef HRESULT (WINAPI* D3D9CreateDeviceFn)(
        IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
        D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);

    typedef HRESULT (WINAPI* DeviceTestCooperativeLevelFn)(IDirect3DDevice9*);
    typedef UINT (WINAPI* DeviceGetAvailableTextureMemFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceEvictManagedResourcesFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceGetDirect3DFn)(IDirect3DDevice9*, IDirect3D9**);
    typedef HRESULT (WINAPI* DeviceGetCreationParametersFn)(
        IDirect3DDevice9*, D3DDEVICE_CREATION_PARAMETERS*);
    typedef HRESULT (WINAPI* DeviceCreateAdditionalSwapChainFn)(
        IDirect3DDevice9*, D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9**);
    typedef HRESULT (WINAPI* DeviceGetSwapChainFn)(
        IDirect3DDevice9*, UINT, IDirect3DSwapChain9**);
    typedef HRESULT (WINAPI* DeviceGetRasterStatusFn)(
        IDirect3DDevice9*, UINT, D3DRASTER_STATUS*);
    typedef HRESULT (WINAPI* DeviceSetDialogBoxModeFn)(IDirect3DDevice9*, BOOL);
    typedef HRESULT (WINAPI* DeviceValidateDeviceFn)(IDirect3DDevice9*, DWORD*);
    typedef HRESULT (WINAPI* DeviceProcessVerticesFn)(
        IDirect3DDevice9*, UINT, UINT, UINT, IDirect3DVertexBuffer9*,
        IDirect3DVertexDeclaration9*, DWORD);
    typedef HRESULT (WINAPI* DeviceCreateQueryFn)(
        IDirect3DDevice9*, D3DQUERYTYPE, IDirect3DQuery9**);
    typedef HRESULT (WINAPI* DeviceGetDeviceCapsFn)(
        IDirect3DDevice9*, D3DCAPS9*);
    typedef HRESULT (WINAPI* DeviceGetDisplayModeFn)(
        IDirect3DDevice9*, UINT, D3DDISPLAYMODE*);
    typedef HRESULT (WINAPI* DeviceGetBackBufferFn)(
        IDirect3DDevice9*, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9**);
    typedef HRESULT (WINAPI* DeviceResetFn)(
        IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
    typedef HRESULT (WINAPI* DevicePresentFn)(
        IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
    typedef HRESULT (WINAPI* DeviceBeginSceneFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceEndSceneFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceClearFn)(
        IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
    typedef HRESULT (WINAPI* DeviceSetTransformFn)(
        IDirect3DDevice9*, D3DTRANSFORMSTATETYPE, const D3DMATRIX*);
    typedef HRESULT (WINAPI* DeviceGetTransformFn)(
        IDirect3DDevice9*, D3DTRANSFORMSTATETYPE, D3DMATRIX*);
    typedef HRESULT (WINAPI* DeviceMultiplyTransformFn)(
        IDirect3DDevice9*, D3DTRANSFORMSTATETYPE, const D3DMATRIX*);
    typedef HRESULT (WINAPI* DeviceGetTextureFn)(
        IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9**);
    typedef HRESULT (WINAPI* DeviceGetTextureStageStateFn)(
        IDirect3DDevice9*, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD*);
    typedef HRESULT (WINAPI* DeviceGetSamplerStateFn)(
        IDirect3DDevice9*, DWORD, D3DSAMPLERSTATETYPE, DWORD*);
    typedef HRESULT (WINAPI* DeviceGetRenderStateFn)(
        IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD*);
    typedef HRESULT (WINAPI* DeviceGetFVFFn)(IDirect3DDevice9*, DWORD*);
    typedef HRESULT (WINAPI* DeviceGetIndicesFn)(IDirect3DDevice9*, IDirect3DIndexBuffer9**);
    typedef HRESULT (WINAPI* DeviceGetStreamSourceFn)(
        IDirect3DDevice9*, UINT, IDirect3DVertexBuffer9**, UINT*, UINT*);
    typedef HRESULT (WINAPI* DeviceGetStreamSourceFreqFn)(IDirect3DDevice9*, UINT, UINT*);
    typedef HRESULT (WINAPI* DeviceGetVertexDeclarationFn)(
        IDirect3DDevice9*, IDirect3DVertexDeclaration9**);
    typedef HRESULT (WINAPI* DeviceGetVertexShaderFn)(
        IDirect3DDevice9*, IDirect3DVertexShader9**);
    typedef HRESULT (WINAPI* DeviceGetPixelShaderFn)(
        IDirect3DDevice9*, IDirect3DPixelShader9**);
    typedef HRESULT (WINAPI* DeviceGetShaderConstantFFn)(
        IDirect3DDevice9*, UINT, float*, UINT);
    typedef HRESULT (WINAPI* DeviceGetShaderConstantIFn)(
        IDirect3DDevice9*, UINT, int*, UINT);
    typedef HRESULT (WINAPI* DeviceGetShaderConstantBFn)(
        IDirect3DDevice9*, UINT, BOOL*, UINT);
    typedef HRESULT (WINAPI* DeviceSetScissorRectFn)(IDirect3DDevice9*, const RECT*);
    typedef HRESULT (WINAPI* DeviceGetScissorRectFn)(IDirect3DDevice9*, RECT*);
    typedef HRESULT (WINAPI* DeviceSetSoftwareVertexProcessingFn)(IDirect3DDevice9*, BOOL);
    typedef BOOL (WINAPI* DeviceGetSoftwareVertexProcessingFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceUpdateSurfaceFn)(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const POINT*);
    typedef HRESULT (WINAPI* DeviceUpdateTextureFn)(
        IDirect3DDevice9*, IDirect3DBaseTexture9*, IDirect3DBaseTexture9*);
    typedef HRESULT (WINAPI* DeviceGetRenderTargetDataFn)(
        IDirect3DDevice9*, IDirect3DSurface9*, IDirect3DSurface9*);
    typedef HRESULT (WINAPI* DeviceGetFrontBufferDataFn)(
        IDirect3DDevice9*, UINT, IDirect3DSurface9*);
    typedef HRESULT (WINAPI* DeviceStretchRectFn)(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*,
        IDirect3DSurface9*, const RECT*, D3DTEXTUREFILTERTYPE);
    typedef HRESULT (WINAPI* DeviceColorFillFn)(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, D3DCOLOR);
    typedef HRESULT (WINAPI* DeviceCreateOffscreenPlainSurfaceFn)(
        IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DPOOL,
        IDirect3DSurface9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceSetViewportFn)(
        IDirect3DDevice9*, const D3DVIEWPORT9*);
    typedef HRESULT (WINAPI* DeviceGetViewportFn)(
        IDirect3DDevice9*, D3DVIEWPORT9*);
    typedef HRESULT (WINAPI* DeviceCreateRenderTargetFn)(
        IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE,
        DWORD, BOOL, IDirect3DSurface9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceCreateDepthStencilSurfaceFn)(
        IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE,
        DWORD, BOOL, IDirect3DSurface9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceSetDepthStencilSurfaceFn)(
        IDirect3DDevice9*, IDirect3DSurface9*);
    typedef HRESULT (WINAPI* DeviceSetRenderTargetFn)(
        IDirect3DDevice9*, DWORD, IDirect3DSurface9*);
    typedef HRESULT (WINAPI* DeviceGetDepthStencilSurfaceFn)(
        IDirect3DDevice9*, IDirect3DSurface9**);
    typedef HRESULT (WINAPI* DeviceGetRenderTargetFn)(
        IDirect3DDevice9*, DWORD, IDirect3DSurface9**);
    typedef HRESULT (WINAPI* DeviceCreateVertexShaderFn)(
        IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**);
    typedef HRESULT (WINAPI* DeviceCreatePixelShaderFn)(
        IDirect3DDevice9*, const DWORD*, IDirect3DPixelShader9**);
    typedef HRESULT (WINAPI* DeviceSetVertexShaderFn)(
        IDirect3DDevice9*, IDirect3DVertexShader9*);
    typedef HRESULT (WINAPI* DeviceSetPixelShaderFn)(
        IDirect3DDevice9*, IDirect3DPixelShader9*);
    typedef HRESULT (WINAPI* DeviceDrawPrimitiveFn)(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
    typedef HRESULT (WINAPI* DeviceDrawIndexedPrimitiveFn)(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
    typedef HRESULT (WINAPI* DeviceDrawPrimitiveUPFn)(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
    typedef HRESULT (WINAPI* DeviceDrawIndexedPrimitiveUPFn)(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT,
        const void*, D3DFORMAT, const void*, UINT);
    typedef HRESULT (WINAPI* DeviceSetTextureFn)(
        IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);
    typedef HRESULT (WINAPI* DeviceSetSamplerStateFn)(
        IDirect3DDevice9*, DWORD, D3DSAMPLERSTATETYPE, DWORD);
    typedef HRESULT (WINAPI* DeviceSetShaderConstantFFn)(
        IDirect3DDevice9*, UINT, const float*, UINT);
    typedef HRESULT (WINAPI* DeviceSetShaderConstantIFn)(
        IDirect3DDevice9*, UINT, const int*, UINT);
    typedef HRESULT (WINAPI* DeviceSetShaderConstantBFn)(
        IDirect3DDevice9*, UINT, const BOOL*, UINT);
    typedef HRESULT (WINAPI* DeviceCreateTextureFn)(
        IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
        IDirect3DTexture9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceCreateVolumeTextureFn)(
        IDirect3DDevice9*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
        IDirect3DVolumeTexture9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceCreateCubeTextureFn)(
        IDirect3DDevice9*, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
        IDirect3DCubeTexture9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceSetRenderStateFn)(
        IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
    typedef HRESULT (WINAPI* DeviceCreateStateBlockFn)(
        IDirect3DDevice9*, D3DSTATEBLOCKTYPE, IDirect3DStateBlock9**);
    typedef HRESULT (WINAPI* DeviceBeginStateBlockFn)(IDirect3DDevice9*);
    typedef HRESULT (WINAPI* DeviceEndStateBlockFn)(
        IDirect3DDevice9*, IDirect3DStateBlock9**);
    typedef HRESULT (WINAPI* DeviceSetTextureStageStateFn)(
        IDirect3DDevice9*, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD);
    typedef HRESULT (WINAPI* DeviceCreateVertexDeclarationFn)(
        IDirect3DDevice9*, const D3DVERTEXELEMENT9*, IDirect3DVertexDeclaration9**);
    typedef HRESULT (WINAPI* DeviceSetVertexDeclarationFn)(
        IDirect3DDevice9*, IDirect3DVertexDeclaration9*);
    typedef HRESULT (WINAPI* DeviceSetFVFFn)(IDirect3DDevice9*, DWORD);
    typedef HRESULT (WINAPI* DeviceSetStreamSourceFn)(
        IDirect3DDevice9*, UINT, IDirect3DVertexBuffer9*, UINT, UINT);
    typedef HRESULT (WINAPI* DeviceSetStreamSourceFreqFn)(
        IDirect3DDevice9*, UINT, UINT);
    typedef HRESULT (WINAPI* DeviceSetIndicesFn)(
        IDirect3DDevice9*, IDirect3DIndexBuffer9*);
    typedef HRESULT (WINAPI* DeviceCreateVertexBufferFn)(
        IDirect3DDevice9*, UINT, DWORD, DWORD, D3DPOOL,
        IDirect3DVertexBuffer9**, HANDLE*);
    typedef HRESULT (WINAPI* DeviceCreateIndexBufferFn)(
        IDirect3DDevice9*, UINT, DWORD, D3DFORMAT, D3DPOOL,
        IDirect3DIndexBuffer9**, HANDLE*);

    Direct3DCreate9Fn g_realDirect3DCreate9 = NULL;
    D3D9GetAdapterIdentifierFn g_realD3D9GetAdapterIdentifier = NULL;
    D3D9GetAdapterDisplayModeFn g_realD3D9GetAdapterDisplayMode = NULL;
    D3D9CheckDeviceTypeFn g_realD3D9CheckDeviceType = NULL;
    D3D9CheckDeviceFormatFn g_realD3D9CheckDeviceFormat = NULL;
    D3D9CheckDepthStencilMatchFn g_realD3D9CheckDepthStencilMatch = NULL;
    D3D9GetDeviceCapsFn g_realD3D9GetDeviceCaps = NULL;
    D3D9CreateDeviceFn g_realD3D9CreateDevice = NULL;

    DeviceTestCooperativeLevelFn g_realDeviceTestCooperativeLevel = NULL;
    DeviceGetAvailableTextureMemFn g_realDeviceGetAvailableTextureMem = NULL;
    DeviceEvictManagedResourcesFn g_realDeviceEvictManagedResources = NULL;
    DeviceGetDirect3DFn g_realDeviceGetDirect3D = NULL;
    DeviceGetCreationParametersFn g_realDeviceGetCreationParameters = NULL;
    DeviceCreateAdditionalSwapChainFn g_realDeviceCreateAdditionalSwapChain = NULL;
    DeviceGetSwapChainFn g_realDeviceGetSwapChain = NULL;
    DeviceGetRasterStatusFn g_realDeviceGetRasterStatus = NULL;
    DeviceSetDialogBoxModeFn g_realDeviceSetDialogBoxMode = NULL;
    DeviceValidateDeviceFn g_realDeviceValidateDevice = NULL;
    DeviceProcessVerticesFn g_realDeviceProcessVertices = NULL;
    DeviceCreateQueryFn g_realDeviceCreateQuery = NULL;
    DeviceGetDeviceCapsFn g_realDeviceGetDeviceCaps = NULL;
    DeviceGetDisplayModeFn g_realDeviceGetDisplayMode = NULL;
    DeviceGetBackBufferFn g_realDeviceGetBackBuffer = NULL;
    DeviceResetFn g_realDeviceReset = NULL;
    DevicePresentFn g_realDevicePresent = NULL;
    DeviceBeginSceneFn g_realDeviceBeginScene = NULL;
    DeviceEndSceneFn g_realDeviceEndScene = NULL;
    DeviceClearFn g_realDeviceClear = NULL;
    DeviceSetTransformFn g_realDeviceSetTransform = NULL;
    DeviceGetTransformFn g_realDeviceGetTransform = NULL;
    DeviceMultiplyTransformFn g_realDeviceMultiplyTransform = NULL;
    DeviceGetTextureFn g_realDeviceGetTexture = NULL;
    DeviceGetTextureStageStateFn g_realDeviceGetTextureStageState = NULL;
    DeviceGetSamplerStateFn g_realDeviceGetSamplerState = NULL;
    DeviceGetRenderStateFn g_realDeviceGetRenderState = NULL;
    DeviceGetFVFFn g_realDeviceGetFVF = NULL;
    DeviceGetIndicesFn g_realDeviceGetIndices = NULL;
    DeviceGetStreamSourceFn g_realDeviceGetStreamSource = NULL;
    DeviceGetStreamSourceFreqFn g_realDeviceGetStreamSourceFreq = NULL;
    DeviceGetVertexDeclarationFn g_realDeviceGetVertexDeclaration = NULL;
    DeviceGetVertexShaderFn g_realDeviceGetVertexShader = NULL;
    DeviceGetPixelShaderFn g_realDeviceGetPixelShader = NULL;
    DeviceGetShaderConstantFFn g_realDeviceGetVertexShaderConstantF = NULL;
    DeviceGetShaderConstantIFn g_realDeviceGetVertexShaderConstantI = NULL;
    DeviceGetShaderConstantBFn g_realDeviceGetVertexShaderConstantB = NULL;
    DeviceGetShaderConstantFFn g_realDeviceGetPixelShaderConstantF = NULL;
    DeviceGetShaderConstantIFn g_realDeviceGetPixelShaderConstantI = NULL;
    DeviceGetShaderConstantBFn g_realDeviceGetPixelShaderConstantB = NULL;
    DeviceSetScissorRectFn g_realDeviceSetScissorRect = NULL;
    DeviceGetScissorRectFn g_realDeviceGetScissorRect = NULL;
    DeviceSetSoftwareVertexProcessingFn g_realDeviceSetSoftwareVertexProcessing = NULL;
    DeviceGetSoftwareVertexProcessingFn g_realDeviceGetSoftwareVertexProcessing = NULL;
    DeviceUpdateSurfaceFn g_realDeviceUpdateSurface = NULL;
    DeviceUpdateTextureFn g_realDeviceUpdateTexture = NULL;
    DeviceGetRenderTargetDataFn g_realDeviceGetRenderTargetData = NULL;
    DeviceGetFrontBufferDataFn g_realDeviceGetFrontBufferData = NULL;
    DeviceStretchRectFn g_realDeviceStretchRect = NULL;
    DeviceColorFillFn g_realDeviceColorFill = NULL;
    DeviceCreateOffscreenPlainSurfaceFn g_realDeviceCreateOffscreenPlainSurface = NULL;
    DeviceSetViewportFn g_realDeviceSetViewport = NULL;
    DeviceGetViewportFn g_realDeviceGetViewport = NULL;
    DeviceGetRenderTargetFn g_realDeviceGetRenderTarget = NULL;
    DeviceGetDepthStencilSurfaceFn g_realDeviceGetDepthStencilSurface = NULL;
    DeviceCreateRenderTargetFn g_realDeviceCreateRenderTarget = NULL;
    DeviceCreateDepthStencilSurfaceFn g_realDeviceCreateDepthStencilSurface = NULL;
    DeviceSetRenderTargetFn g_realDeviceSetRenderTarget = NULL;
    DeviceSetDepthStencilSurfaceFn g_realDeviceSetDepthStencilSurface = NULL;
    DeviceCreateVertexShaderFn g_realDeviceCreateVertexShader = NULL;
    DeviceSetVertexShaderFn g_realDeviceSetVertexShader = NULL;
    DeviceCreatePixelShaderFn g_realDeviceCreatePixelShader = NULL;
    DeviceSetPixelShaderFn g_realDeviceSetPixelShader = NULL;
    DeviceDrawPrimitiveFn g_realDeviceDrawPrimitive = NULL;
    DeviceDrawIndexedPrimitiveFn g_realDeviceDrawIndexedPrimitive = NULL;
    DeviceDrawPrimitiveUPFn g_realDeviceDrawPrimitiveUP = NULL;
    DeviceDrawIndexedPrimitiveUPFn g_realDeviceDrawIndexedPrimitiveUP = NULL;
    DeviceSetTextureFn g_realDeviceSetTexture = NULL;
    DeviceSetSamplerStateFn g_realDeviceSetSamplerState = NULL;
    DeviceSetShaderConstantFFn g_realDeviceSetVertexShaderConstantF = NULL;
    DeviceSetShaderConstantIFn g_realDeviceSetVertexShaderConstantI = NULL;
    DeviceSetShaderConstantBFn g_realDeviceSetVertexShaderConstantB = NULL;
    DeviceSetShaderConstantFFn g_realDeviceSetPixelShaderConstantF = NULL;
    DeviceSetShaderConstantIFn g_realDeviceSetPixelShaderConstantI = NULL;
    DeviceSetShaderConstantBFn g_realDeviceSetPixelShaderConstantB = NULL;
    DeviceCreateTextureFn g_realDeviceCreateTexture = NULL;
    DeviceCreateVolumeTextureFn g_realDeviceCreateVolumeTexture = NULL;
    DeviceCreateCubeTextureFn g_realDeviceCreateCubeTexture = NULL;
    DeviceSetRenderStateFn g_realDeviceSetRenderState = NULL;
    DeviceCreateStateBlockFn g_realDeviceCreateStateBlock = NULL;
    DeviceBeginStateBlockFn g_realDeviceBeginStateBlock = NULL;
    DeviceEndStateBlockFn g_realDeviceEndStateBlock = NULL;
    DeviceSetTextureStageStateFn g_realDeviceSetTextureStageState = NULL;
    DeviceCreateVertexDeclarationFn g_realDeviceCreateVertexDeclaration = NULL;
    DeviceSetVertexDeclarationFn g_realDeviceSetVertexDeclaration = NULL;
    DeviceSetFVFFn g_realDeviceSetFVF = NULL;
    DeviceSetStreamSourceFn g_realDeviceSetStreamSource = NULL;
    DeviceSetStreamSourceFreqFn g_realDeviceSetStreamSourceFreq = NULL;
    DeviceSetIndicesFn g_realDeviceSetIndices = NULL;
    DeviceCreateVertexBufferFn g_realDeviceCreateVertexBuffer = NULL;
    DeviceCreateIndexBufferFn g_realDeviceCreateIndexBuffer = NULL;

    void Log(const char* format, ...)
    {
        // DRAW_CALL can contain 16 texture stages, 16 streams and four
        // render-target descriptors. Keep enough headroom so trailing shader,
        // state and HRESULT fields are not silently truncated.
        char message[3072] = {};
        char line[3328] = {};
        SYSTEMTIME now = {};
        DWORD written = 0;

        va_list args;
        va_start(args, format);
        _vsnprintf_s(message, sizeof(message), _TRUNCATE, format, args);
        va_end(args);

        GetLocalTime(&now);
        _snprintf_s(
            line,
            sizeof(line),
            _TRUNCATE,
            "[%02u:%02u:%02u.%03u] %s\r\n",
            static_cast<unsigned>(now.wHour),
            static_cast<unsigned>(now.wMinute),
            static_cast<unsigned>(now.wSecond),
            static_cast<unsigned>(now.wMilliseconds),
            message);

        while (InterlockedCompareExchange(&g_logLock, 1, 0) != 0)
            Sleep(0);

        if (g_logFile != INVALID_HANDLE_VALUE)
            WriteFile(g_logFile, line, static_cast<DWORD>(strlen(line)), &written, NULL);

        InterlockedExchange(&g_logLock, 0);
        OutputDebugStringA(line);
    }

    // The PS3.0 probe bypasses only GTA IV's reported pixel-shader gate so
    // the runtime can reveal the first submitted shader and its real HRESULT.
    // It never changes the physical device and never enables shader substitution.
    // The broader SM2 compatibility mode remains a separate legacy experiment.
    void ApplySM2CompatibilityCaps(D3DCAPS9* caps, const char* source)
    {
        if (!caps)
            return;

        const DWORD nativeVertexVersion = caps->VertexShaderVersion;
        const DWORD nativePixelVersion = caps->PixelShaderVersion;

        if (g_pixelShader30CapabilityProbeEnabled)
        {
            if (nativePixelVersion < D3DPS_VERSION(3, 0))
            {
                caps->PixelShaderVersion = D3DPS_VERSION(3, 0);
                Log(
                    "PS30_CAPABILITY_PROBE_REPORTED source=%s native_vs=0x%08lX "
                    "native_ps=0x%08lX reported_vs=0x%08lX reported_ps=0x%08lX "
                    "shader_fallbacks=0 bytecode_capture=%u "
                    "warning=virtual_pixel_caps_only_not_hardware_support",
                    source ? source : "unknown",
                    static_cast<unsigned long>(nativeVertexVersion),
                    static_cast<unsigned long>(nativePixelVersion),
                    static_cast<unsigned long>(caps->VertexShaderVersion),
                    static_cast<unsigned long>(caps->PixelShaderVersion),
                    g_captureShaderBytecode ? 1U : 0U);
            }
            else
            {
                Log(
                    "PS30_CAPABILITY_PROBE_NO_CHANGE source=%s native_ps=0x%08lX",
                    source ? source : "unknown",
                    static_cast<unsigned long>(nativePixelVersion));
            }
            return;
        }

        if (!g_sm2CompatibilityModeEnabled)
            return;

        if (nativeVertexVersion >= D3DVS_VERSION(3, 0) &&
            nativePixelVersion >= D3DPS_VERSION(3, 0))
            return;

        caps->VertexShaderVersion = D3DVS_VERSION(3, 0);
        caps->PixelShaderVersion = D3DPS_VERSION(3, 0);
        Log(
            "SM2_COMPAT_CAPS_REPORTED source=%s native_vs=0x%08lX native_ps=0x%08lX "
            "reported_vs=0x%08lX reported_ps=0x%08lX fallback_maps=%u bytecode_capture=%u "
            "warning=virtual_only_not_hardware_support",
            source ? source : "unknown",
            static_cast<unsigned long>(nativeVertexVersion),
            static_cast<unsigned long>(nativePixelVersion),
            static_cast<unsigned long>(caps->VertexShaderVersion),
            static_cast<unsigned long>(caps->PixelShaderVersion),
            g_shaderFallbacksEnabled ? 1U : 0U,
            g_captureShaderBytecode ? 1U : 0U);
    }

    enum
    {
        kStateCacheRenderState = 0,
        kStateCacheTextureStageState = 1,
        kStateCacheSamplerState = 2
    };

    void AcquireStateCacheLock()
    {
        while (InterlockedCompareExchange(&g_stateCacheLock, 1, 0) != 0)
            Sleep(0);
    }

    void ReleaseStateCacheLock()
    {
        InterlockedExchange(&g_stateCacheLock, 0);
    }

    // Caller must own g_stateCacheLock. The cache only shadows scalar D3D9
    // state setters; Reset/device changes invalidate all known values.
    void InvalidateStateCacheLocked(PVOID device)
    {
        for (DWORD state = 0; state < 256; ++state)
            InterlockedExchange(&g_renderStateKnown[state], 0);
        for (DWORD stage = 0; stage < 16; ++stage)
        {
            for (DWORD state = 0; state < 64; ++state)
                InterlockedExchange(&g_textureStageStateKnown[stage][state], 0);
            for (DWORD state = 0; state < 14; ++state)
                InterlockedExchange(&g_samplerStateKnown[stage][state], 0);
        }
        InterlockedExchangePointer(&g_stateCacheDevice, device);
        g_stateCacheThreadId = 0;
        InterlockedExchange(&g_stateCacheWindowFrameCount, 0);
        for (LONG index = 0; index < 3; ++index)
        {
            InterlockedExchange(&g_stateCacheForwarded[index], 0);
            InterlockedExchange(&g_stateCacheSkipped[index], 0);
        }
    }

    void InvalidateRedundantStateCache(PVOID device)
    {
        AcquireStateCacheLock();
        InvalidateStateCacheLocked(device);
        ReleaseStateCacheLock();
    }

    void InvalidateShaderConstantCache()
    {
        for (DWORD stage = 0; stage < 2; ++stage)
        {
            for (DWORD reg = 0; reg < 256; ++reg)
                InterlockedExchange(&g_shaderFloatConstantKnown[stage][reg], 0);
            for (DWORD reg = 0; reg < 16; ++reg)
            {
                InterlockedExchange(&g_shaderIntegerConstantKnown[stage][reg], 0);
                InterlockedExchange(&g_shaderBooleanConstantKnown[stage][reg], 0);
            }
        }
        InterlockedExchange(&g_shaderConstantCacheWindowFrameCount, 0);
        for (LONG index = 0; index < 6; ++index)
        {
            InterlockedExchange(&g_shaderConstantCacheForwarded[index], 0);
            InterlockedExchange(&g_shaderConstantCacheSkipped[index], 0);
        }
    }

    void InvalidateBindingCache(PVOID device, BOOL resetThreadOwner = TRUE)
    {
        for (DWORD stage = 0; stage < 16; ++stage)
            InterlockedExchange(&g_textureBindingKnown[stage], 0);
        for (DWORD stream = 0; stream < 16; ++stream)
        {
            InterlockedExchange(&g_streamKnown[stream], 0);
            InterlockedExchange(&g_streamFrequencyKnown[stream], 0);
        }
        InterlockedExchange(&g_indicesBindingKnown, 0);
        InterlockedExchange(&g_viewportBindingKnown, 0);
        InterlockedExchange(&g_vertexShaderBindingKnown, 0);
        InterlockedExchange(&g_pixelShaderBindingKnown, 0);
        InterlockedExchange(&g_vertexFormatBindingKnown, 0);
        InterlockedExchangePointer(&g_bindingCacheDevice, device);
        if (resetThreadOwner)
            InterlockedExchange(&g_bindingCacheThreadId, 0);
        InterlockedExchange(&g_bindingCacheWindowFrameCount, 0);
        for (LONG index = 0; index < 8; ++index)
        {
            InterlockedExchange(&g_bindingCacheForwarded[index], 0);
            InterlockedExchange(&g_bindingCacheSkipped[index], 0);
        }
    }

    BOOL BindingCacheThreadAllowed(
        IDirect3DDevice9* self,
        BOOL shaderConstantCache = FALSE)
    {
        if (shaderConstantCache ? !g_shaderConstantCacheEnabled : !g_bindingCacheEnabled)
            return FALSE;
        if (g_bindingCacheDevice != self)
        {
            if (InterlockedExchange(&g_bindingCacheEnabled, FALSE))
                Log("BINDING_CACHE_DISABLED reason=multiple_device_objects");
            if (InterlockedExchange(&g_shaderConstantCacheEnabled, FALSE))
                Log("SHADER_CONSTANT_CACHE_DISABLED reason=multiple_device_objects");
            return FALSE;
        }

        const LONG threadId = static_cast<LONG>(GetCurrentThreadId());
        const LONG owner = InterlockedCompareExchange(
            &g_bindingCacheThreadId, threadId, 0);
        if (owner != 0 && owner != threadId)
        {
            if (InterlockedExchange(&g_bindingCacheEnabled, FALSE))
                Log("BINDING_CACHE_DISABLED reason=multiple_device_threads");
            if (InterlockedExchange(&g_shaderConstantCacheEnabled, FALSE))
                Log("SHADER_CONSTANT_CACHE_DISABLED reason=multiple_device_threads");
            return FALSE;
        }
        return shaderConstantCache
            ? g_shaderConstantCacheEnabled != FALSE
            : g_bindingCacheEnabled != FALSE;
    }

    void DisableBindingCacheForStateBlock()
    {
        const BOOL bindingDisabled =
            InterlockedExchange(&g_bindingCacheEnabled, FALSE) != FALSE;
        const BOOL constantsDisabled =
            InterlockedExchange(&g_shaderConstantCacheEnabled, FALSE) != FALSE;
        if (bindingDisabled || constantsDisabled)
        {
            InvalidateBindingCache(NULL);
            InvalidateShaderConstantCache();
            if (bindingDisabled)
                Log("BINDING_CACHE_DISABLED reason=state_block_api_used");
            if (constantsDisabled)
                Log("SHADER_CONSTANT_CACHE_DISABLED reason=state_block_api_used");
        }
    }

    enum ShaderConstantCacheKind
    {
        kShaderConstantFloat = 0,
        kShaderConstantInteger = 1,
        kShaderConstantBoolean = 2
    };

    void InvalidateShaderConstantRange(
        DWORD stage,
        ShaderConstantCacheKind kind,
        UINT startRegister,
        UINT registerCount,
        UINT capacity)
    {
        if (stage >= 2 || startRegister >= capacity || registerCount == 0)
            return;

        const UINT boundedCount =
            registerCount > capacity - startRegister
                ? capacity - startRegister
                : registerCount;
        volatile LONG* known = NULL;
        switch (kind)
        {
        case kShaderConstantFloat:
            known = g_shaderFloatConstantKnown[stage];
            break;
        case kShaderConstantInteger:
            known = g_shaderIntegerConstantKnown[stage];
            break;
        case kShaderConstantBoolean:
            known = g_shaderBooleanConstantKnown[stage];
            break;
        default:
            return;
        }

        for (UINT index = 0; index < boundedCount; ++index)
            InterlockedExchange(&known[startRegister + index], 0);
    }

    HRESULT SetShaderFloatConstantsWithCache(
        IDirect3DDevice9* self,
        BOOL pixelStage,
        UINT startRegister,
        const float* data,
        UINT vectorCount)
    {
        const DeviceSetShaderConstantFFn original = pixelStage
            ? g_realDeviceSetPixelShaderConstantF
            : g_realDeviceSetVertexShaderConstantF;
        if (!original)
            return D3DERR_INVALIDCALL;
        if (!g_shaderConstantCacheEnabled || vectorCount == 0 ||
            !BindingCacheThreadAllowed(self, TRUE))
            return original(self, startRegister, data, vectorCount);

        const DWORD stage = pixelStage ? 1 : 0;
        if (!data || startRegister >= 256 || vectorCount > 256 - startRegister)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantFloat, startRegister, vectorCount, 256);
            return original(self, startRegister, data, vectorCount);
        }
        BOOL identical = TRUE;
        BOOL readable = TRUE;
        __try
        {
            for (UINT index = 0; index < vectorCount; ++index)
            {
                const UINT reg = startRegister + index;
                if (InterlockedCompareExchange(
                        &g_shaderFloatConstantKnown[stage][reg], 0, 0) == 0 ||
                    memcmp(g_cachedShaderFloatConstants[stage][reg],
                        data + index * 4, 4 * sizeof(float)) != 0)
                {
                    identical = FALSE;
                    break;
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            readable = FALSE;
        }

        if (!readable)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantFloat, startRegister, vectorCount, 256);
            return original(self, startRegister, data, vectorCount);
        }

        const LONG counter = pixelStage ? 1 : 0;
        if (identical)
        {
            InterlockedIncrement(&g_shaderConstantCacheSkipped[counter]);
            return D3D_OK;
        }

        const HRESULT hr = original(self, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
        {
            BOOL copied = TRUE;
            __try
            {
                for (UINT index = 0; index < vectorCount; ++index)
                {
                    const UINT reg = startRegister + index;
                    memcpy(g_cachedShaderFloatConstants[stage][reg],
                        data + index * 4, 4 * sizeof(float));
                    InterlockedExchange(&g_shaderFloatConstantKnown[stage][reg], 1);
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                copied = FALSE;
            }
            if (!copied)
            {
                InvalidateShaderConstantRange(
                    stage, kShaderConstantFloat, startRegister, vectorCount, 256);
            }
            InterlockedIncrement(&g_shaderConstantCacheForwarded[counter]);
        }
        else
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantFloat, startRegister, vectorCount, 256);
        }
        return hr;
    }

    HRESULT SetShaderIntegerConstantsWithCache(
        IDirect3DDevice9* self,
        BOOL pixelStage,
        UINT startRegister,
        const int* data,
        UINT vectorCount)
    {
        const DeviceSetShaderConstantIFn original = pixelStage
            ? g_realDeviceSetPixelShaderConstantI
            : g_realDeviceSetVertexShaderConstantI;
        if (!original)
            return D3DERR_INVALIDCALL;
        if (!g_shaderConstantCacheEnabled || vectorCount == 0 ||
            !BindingCacheThreadAllowed(self, TRUE))
            return original(self, startRegister, data, vectorCount);

        const DWORD stage = pixelStage ? 1 : 0;
        if (!data || startRegister >= 16 || vectorCount > 16 - startRegister)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantInteger, startRegister, vectorCount, 16);
            return original(self, startRegister, data, vectorCount);
        }
        BOOL identical = TRUE;
        BOOL readable = TRUE;
        __try
        {
            for (UINT index = 0; index < vectorCount; ++index)
            {
                const UINT reg = startRegister + index;
                if (InterlockedCompareExchange(
                        &g_shaderIntegerConstantKnown[stage][reg], 0, 0) == 0 ||
                    memcmp(g_cachedShaderIntegerConstants[stage][reg],
                        data + index * 4, 4 * sizeof(int)) != 0)
                {
                    identical = FALSE;
                    break;
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            readable = FALSE;
        }

        if (!readable)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantInteger, startRegister, vectorCount, 16);
            return original(self, startRegister, data, vectorCount);
        }

        const LONG counter = pixelStage ? 3 : 2;
        if (identical)
        {
            InterlockedIncrement(&g_shaderConstantCacheSkipped[counter]);
            return D3D_OK;
        }

        const HRESULT hr = original(self, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
        {
            BOOL copied = TRUE;
            __try
            {
                for (UINT index = 0; index < vectorCount; ++index)
                {
                    const UINT reg = startRegister + index;
                    memcpy(g_cachedShaderIntegerConstants[stage][reg],
                        data + index * 4, 4 * sizeof(int));
                    InterlockedExchange(&g_shaderIntegerConstantKnown[stage][reg], 1);
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                copied = FALSE;
            }
            if (!copied)
            {
                InvalidateShaderConstantRange(
                    stage, kShaderConstantInteger, startRegister, vectorCount, 16);
            }
            InterlockedIncrement(&g_shaderConstantCacheForwarded[counter]);
        }
        else
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantInteger, startRegister, vectorCount, 16);
        }
        return hr;
    }

    HRESULT SetShaderBooleanConstantsWithCache(
        IDirect3DDevice9* self,
        BOOL pixelStage,
        UINT startRegister,
        const BOOL* data,
        UINT boolCount)
    {
        const DeviceSetShaderConstantBFn original = pixelStage
            ? g_realDeviceSetPixelShaderConstantB
            : g_realDeviceSetVertexShaderConstantB;
        if (!original)
            return D3DERR_INVALIDCALL;
        if (!g_shaderConstantCacheEnabled || boolCount == 0 ||
            !BindingCacheThreadAllowed(self, TRUE))
            return original(self, startRegister, data, boolCount);

        const DWORD stage = pixelStage ? 1 : 0;
        if (!data || startRegister >= 16 || boolCount > 16 - startRegister)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantBoolean, startRegister, boolCount, 16);
            return original(self, startRegister, data, boolCount);
        }
        BOOL identical = TRUE;
        BOOL readable = TRUE;
        __try
        {
            for (UINT index = 0; index < boolCount; ++index)
            {
                const UINT reg = startRegister + index;
                if (InterlockedCompareExchange(
                        &g_shaderBooleanConstantKnown[stage][reg], 0, 0) == 0 ||
                    memcmp(&g_cachedShaderBooleanConstants[stage][reg],
                        &data[index], sizeof(BOOL)) != 0)
                {
                    identical = FALSE;
                    break;
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            readable = FALSE;
        }

        if (!readable)
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantBoolean, startRegister, boolCount, 16);
            return original(self, startRegister, data, boolCount);
        }

        const LONG counter = pixelStage ? 5 : 4;
        if (identical)
        {
            InterlockedIncrement(&g_shaderConstantCacheSkipped[counter]);
            return D3D_OK;
        }

        const HRESULT hr = original(self, startRegister, data, boolCount);
        if (SUCCEEDED(hr))
        {
            BOOL copied = TRUE;
            __try
            {
                for (UINT index = 0; index < boolCount; ++index)
                {
                    const UINT reg = startRegister + index;
                    memcpy(&g_cachedShaderBooleanConstants[stage][reg],
                        &data[index], sizeof(BOOL));
                    InterlockedExchange(&g_shaderBooleanConstantKnown[stage][reg], 1);
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                copied = FALSE;
            }
            if (!copied)
            {
                InvalidateShaderConstantRange(
                    stage, kShaderConstantBoolean, startRegister, boolCount, 16);
            }
            InterlockedIncrement(&g_shaderConstantCacheForwarded[counter]);
        }
        else
        {
            InvalidateShaderConstantRange(
                stage, kShaderConstantBoolean, startRegister, boolCount, 16);
        }
        return hr;
    }

    void RecordShaderConstantCacheWindow(IDirect3DDevice9* self)
    {
        if (!g_shaderConstantCacheEnabled || g_bindingCacheDevice != self)
            return;

        const LONG frames = InterlockedIncrement(&g_shaderConstantCacheWindowFrameCount);
        if (frames < static_cast<LONG>(g_stateCacheReportFrames))
            return;

        InterlockedExchange(&g_shaderConstantCacheWindowFrameCount, 0);
        Log(
            "D3D9_SHADER_CONSTANT_CACHE_WINDOW frames=%ld "
            "vs_float_forwarded=%ld vs_float_skipped=%ld "
            "ps_float_forwarded=%ld ps_float_skipped=%ld "
            "vs_int_forwarded=%ld vs_int_skipped=%ld "
            "ps_int_forwarded=%ld ps_int_skipped=%ld "
            "vs_bool_forwarded=%ld vs_bool_skipped=%ld "
            "ps_bool_forwarded=%ld ps_bool_skipped=%ld",
            frames,
            InterlockedExchange(&g_shaderConstantCacheForwarded[0], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[0], 0),
            InterlockedExchange(&g_shaderConstantCacheForwarded[1], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[1], 0),
            InterlockedExchange(&g_shaderConstantCacheForwarded[2], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[2], 0),
            InterlockedExchange(&g_shaderConstantCacheForwarded[3], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[3], 0),
            InterlockedExchange(&g_shaderConstantCacheForwarded[4], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[4], 0),
            InterlockedExchange(&g_shaderConstantCacheForwarded[5], 0),
            InterlockedExchange(&g_shaderConstantCacheSkipped[5], 0));
    }

    BOOL VerifyStateCacheThreadLocked(BOOL* disabled)
    {
        if (disabled)
            *disabled = FALSE;
        const DWORD threadId = GetCurrentThreadId();
        if (g_stateCacheThreadId == 0)
        {
            g_stateCacheThreadId = threadId;
            return TRUE;
        }
        if (g_stateCacheThreadId == threadId)
            return TRUE;

        g_redundantStateCacheEnabled = FALSE;
        InvalidateStateCacheLocked(NULL);
        if (disabled)
            *disabled = TRUE;
        return FALSE;
    }

    void DisableRedundantStateCacheForStateBlock()
    {
        BOOL logDisabled = FALSE;
        AcquireStateCacheLock();
        if (g_redundantStateCacheEnabled)
        {
            g_redundantStateCacheEnabled = FALSE;
            InvalidateStateCacheLocked(NULL);
            logDisabled = TRUE;
        }
        ReleaseStateCacheLock();

        if (logDisabled)
            Log("STATE_CACHE_DISABLED reason=state_block_api_used");
    }

    void RecordRedundantStateCacheWindow(PVOID device)
    {
        if (!g_redundantStateCacheEnabled)
            return;

        AcquireStateCacheLock();
        if (!g_redundantStateCacheEnabled || g_stateCacheDevice != device)
        {
            ReleaseStateCacheLock();
            return;
        }
        BOOL disabledForThreadChange = FALSE;
        if (!VerifyStateCacheThreadLocked(&disabledForThreadChange))
        {
            ReleaseStateCacheLock();
            if (disabledForThreadChange)
                Log("STATE_CACHE_DISABLED reason=multiple_device_threads");
            return;
        }

        const LONG frames = InterlockedIncrement(&g_stateCacheWindowFrameCount);
        if (frames < static_cast<LONG>(g_stateCacheReportFrames))
        {
            ReleaseStateCacheLock();
            return;
        }

        InterlockedExchange(&g_stateCacheWindowFrameCount, 0);
        const LONG renderForwarded =
            InterlockedExchange(&g_stateCacheForwarded[kStateCacheRenderState], 0);
        const LONG renderSkipped =
            InterlockedExchange(&g_stateCacheSkipped[kStateCacheRenderState], 0);
        const LONG stageForwarded =
            InterlockedExchange(&g_stateCacheForwarded[kStateCacheTextureStageState], 0);
        const LONG stageSkipped =
            InterlockedExchange(&g_stateCacheSkipped[kStateCacheTextureStageState], 0);
        const LONG samplerForwarded =
            InterlockedExchange(&g_stateCacheForwarded[kStateCacheSamplerState], 0);
        const LONG samplerSkipped =
            InterlockedExchange(&g_stateCacheSkipped[kStateCacheSamplerState], 0);
        ReleaseStateCacheLock();

        Log(
            "D3D9_STATE_CACHE_WINDOW frames=%ld "
            "render_forwarded=%lld render_skipped=%lld "
            "texture_stage_forwarded=%lld texture_stage_skipped=%lld "
            "sampler_forwarded=%lld sampler_skipped=%lld",
            frames,
            static_cast<long long>(renderForwarded),
            static_cast<long long>(renderSkipped),
            static_cast<long long>(stageForwarded),
            static_cast<long long>(stageSkipped),
            static_cast<long long>(samplerForwarded),
            static_cast<long long>(samplerSkipped));
    }

    HRESULT SetRenderStateWithCache(
        IDirect3DDevice9* self,
        D3DRENDERSTATETYPE state,
        DWORD value,
        BOOL* skipped)
    {
        if (skipped)
            *skipped = FALSE;
        const DWORD index = static_cast<DWORD>(state);
        if (!g_redundantStateCacheEnabled || index >= 256)
        {
            const HRESULT hr = g_realDeviceSetRenderState
                ? g_realDeviceSetRenderState(self, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && index < 256)
            {
                InterlockedExchange(&g_renderStates[index], static_cast<LONG>(value));
                InterlockedExchange(&g_renderStateKnown[index], 1);
            }
            return hr;
        }

        AcquireStateCacheLock();
        if (!g_redundantStateCacheEnabled)
        {
            ReleaseStateCacheLock();
            const HRESULT hr = g_realDeviceSetRenderState
                ? g_realDeviceSetRenderState(self, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_renderStates[index], static_cast<LONG>(value));
                InterlockedExchange(&g_renderStateKnown[index], 1);
            }
            return hr;
        }

        if (g_stateCacheDevice != self)
            InvalidateStateCacheLocked(self);
        BOOL disabledForThreadChange = FALSE;
        if (!VerifyStateCacheThreadLocked(&disabledForThreadChange))
        {
            ReleaseStateCacheLock();
            if (disabledForThreadChange)
                Log("STATE_CACHE_DISABLED reason=multiple_device_threads");
            const HRESULT hr = g_realDeviceSetRenderState
                ? g_realDeviceSetRenderState(self, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_renderStates[index], static_cast<LONG>(value));
                InterlockedExchange(&g_renderStateKnown[index], 1);
            }
            return hr;
        }
        const BOOL known = InterlockedCompareExchange(
            &g_renderStateKnown[index], 0, 0) != 0;
        const DWORD current = static_cast<DWORD>(InterlockedCompareExchange(
            &g_renderStates[index], 0, 0));
        if (known && current == value)
        {
            InterlockedIncrement(&g_stateCacheSkipped[kStateCacheRenderState]);
            if (skipped)
                *skipped = TRUE;
            ReleaseStateCacheLock();
            return D3D_OK;
        }

        const HRESULT hr = g_realDeviceSetRenderState
            ? g_realDeviceSetRenderState(self, state, value)
            : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr))
        {
            InterlockedExchange(&g_renderStates[index], static_cast<LONG>(value));
            InterlockedExchange(&g_renderStateKnown[index], 1);
        }
        else
        {
            InterlockedExchange(&g_renderStateKnown[index], 0);
        }
        InterlockedIncrement(&g_stateCacheForwarded[kStateCacheRenderState]);
        ReleaseStateCacheLock();
        return hr;
    }

    HRESULT SetTextureStageStateWithCache(
        IDirect3DDevice9* self,
        DWORD stage,
        D3DTEXTURESTAGESTATETYPE state,
        DWORD value,
        BOOL* skipped)
    {
        if (skipped)
            *skipped = FALSE;
        const DWORD index = static_cast<DWORD>(state);
        if (!g_redundantStateCacheEnabled || stage >= 16 || index >= 64)
        {
            const HRESULT hr = g_realDeviceSetTextureStageState
                ? g_realDeviceSetTextureStageState(self, stage, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && stage < 16 && index < 64)
            {
                InterlockedExchange(&g_textureStageStates[stage][index], static_cast<LONG>(value));
                InterlockedExchange(&g_textureStageStateKnown[stage][index], 1);
            }
            return hr;
        }

        AcquireStateCacheLock();
        if (!g_redundantStateCacheEnabled)
        {
            ReleaseStateCacheLock();
            const HRESULT hr = g_realDeviceSetTextureStageState
                ? g_realDeviceSetTextureStageState(self, stage, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_textureStageStates[stage][index], static_cast<LONG>(value));
                InterlockedExchange(&g_textureStageStateKnown[stage][index], 1);
            }
            return hr;
        }

        if (g_stateCacheDevice != self)
            InvalidateStateCacheLocked(self);
        BOOL disabledForThreadChange = FALSE;
        if (!VerifyStateCacheThreadLocked(&disabledForThreadChange))
        {
            ReleaseStateCacheLock();
            if (disabledForThreadChange)
                Log("STATE_CACHE_DISABLED reason=multiple_device_threads");
            const HRESULT hr = g_realDeviceSetTextureStageState
                ? g_realDeviceSetTextureStageState(self, stage, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_textureStageStates[stage][index], static_cast<LONG>(value));
                InterlockedExchange(&g_textureStageStateKnown[stage][index], 1);
            }
            return hr;
        }
        const BOOL known = InterlockedCompareExchange(
            &g_textureStageStateKnown[stage][index], 0, 0) != 0;
        const DWORD current = static_cast<DWORD>(InterlockedCompareExchange(
            &g_textureStageStates[stage][index], 0, 0));
        if (known && current == value)
        {
            InterlockedIncrement(&g_stateCacheSkipped[kStateCacheTextureStageState]);
            if (skipped)
                *skipped = TRUE;
            ReleaseStateCacheLock();
            return D3D_OK;
        }

        const HRESULT hr = g_realDeviceSetTextureStageState
            ? g_realDeviceSetTextureStageState(self, stage, state, value)
            : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr))
        {
            InterlockedExchange(&g_textureStageStates[stage][index], static_cast<LONG>(value));
            InterlockedExchange(&g_textureStageStateKnown[stage][index], 1);
        }
        else
        {
            InterlockedExchange(&g_textureStageStateKnown[stage][index], 0);
        }
        InterlockedIncrement(&g_stateCacheForwarded[kStateCacheTextureStageState]);
        ReleaseStateCacheLock();
        return hr;
    }

    HRESULT SetSamplerStateWithCache(
        IDirect3DDevice9* self,
        DWORD sampler,
        D3DSAMPLERSTATETYPE state,
        DWORD value,
        BOOL* skipped)
    {
        if (skipped)
            *skipped = FALSE;
        const DWORD index = static_cast<DWORD>(state);
        if (!g_redundantStateCacheEnabled || sampler >= 16 || index >= 14)
        {
            const HRESULT hr = g_realDeviceSetSamplerState
                ? g_realDeviceSetSamplerState(self, sampler, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && sampler < 16 && index < 14)
            {
                InterlockedExchange(&g_samplerStates[sampler][index], static_cast<LONG>(value));
                InterlockedExchange(&g_samplerStateKnown[sampler][index], 1);
            }
            return hr;
        }

        AcquireStateCacheLock();
        if (!g_redundantStateCacheEnabled)
        {
            ReleaseStateCacheLock();
            const HRESULT hr = g_realDeviceSetSamplerState
                ? g_realDeviceSetSamplerState(self, sampler, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_samplerStates[sampler][index], static_cast<LONG>(value));
                InterlockedExchange(&g_samplerStateKnown[sampler][index], 1);
            }
            return hr;
        }

        if (g_stateCacheDevice != self)
            InvalidateStateCacheLocked(self);
        BOOL disabledForThreadChange = FALSE;
        if (!VerifyStateCacheThreadLocked(&disabledForThreadChange))
        {
            ReleaseStateCacheLock();
            if (disabledForThreadChange)
                Log("STATE_CACHE_DISABLED reason=multiple_device_threads");
            const HRESULT hr = g_realDeviceSetSamplerState
                ? g_realDeviceSetSamplerState(self, sampler, state, value)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchange(&g_samplerStates[sampler][index], static_cast<LONG>(value));
                InterlockedExchange(&g_samplerStateKnown[sampler][index], 1);
            }
            return hr;
        }
        const BOOL known = InterlockedCompareExchange(
            &g_samplerStateKnown[sampler][index], 0, 0) != 0;
        const DWORD current = static_cast<DWORD>(InterlockedCompareExchange(
            &g_samplerStates[sampler][index], 0, 0));
        if (known && current == value)
        {
            InterlockedIncrement(&g_stateCacheSkipped[kStateCacheSamplerState]);
            if (skipped)
                *skipped = TRUE;
            ReleaseStateCacheLock();
            return D3D_OK;
        }

        const HRESULT hr = g_realDeviceSetSamplerState
            ? g_realDeviceSetSamplerState(self, sampler, state, value)
            : D3DERR_INVALIDCALL;
        if (SUCCEEDED(hr))
        {
            InterlockedExchange(&g_samplerStates[sampler][index], static_cast<LONG>(value));
            InterlockedExchange(&g_samplerStateKnown[sampler][index], 1);
        }
        else
        {
            InterlockedExchange(&g_samplerStateKnown[sampler][index], 0);
        }
        InterlockedIncrement(&g_stateCacheForwarded[kStateCacheSamplerState]);
        ReleaseStateCacheLock();
        return hr;
    }

    void TraceD3D9ApiFailure(const char* api, const void* callerAddress, HRESULT hr);

    HRESULT WINAPI HookDeviceCreateStateBlock(
        IDirect3DDevice9* self,
        D3DSTATEBLOCKTYPE type,
        IDirect3DStateBlock9** stateBlock)
    {
        const void* callerAddress = _ReturnAddress();
        Log("STATE_BLOCK_CREATE_ENTER device=%p original=%p type=%u",
            self, reinterpret_cast<PVOID>(g_realDeviceCreateStateBlock),
            static_cast<unsigned long>(type));
        DisableRedundantStateCacheForStateBlock();
        DisableBindingCacheForStateBlock();
        const HRESULT hr = g_realDeviceCreateStateBlock
            ? g_realDeviceCreateStateBlock(self, type, stateBlock)
            : D3DERR_INVALIDCALL;
        Log("STATE_BLOCK_CREATE_RETURN device=%p hr=0x%08lX",
            self, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("HookDeviceCreateStateBlock", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceBeginStateBlock(IDirect3DDevice9* self)
    {
        const void* callerAddress = _ReturnAddress();
        Log("STATE_BLOCK_BEGIN_ENTER device=%p original=%p",
            self, reinterpret_cast<PVOID>(g_realDeviceBeginStateBlock));
        DisableRedundantStateCacheForStateBlock();
        DisableBindingCacheForStateBlock();
        Log("STATE_BLOCK_BEGIN_FORWARD device=%p original=%p",
            self, reinterpret_cast<PVOID>(g_realDeviceBeginStateBlock));
        const HRESULT hr = g_realDeviceBeginStateBlock
            ? g_realDeviceBeginStateBlock(self)
            : D3DERR_INVALIDCALL;
        Log("STATE_BLOCK_BEGIN_RETURN device=%p hr=0x%08lX",
            self, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("HookDeviceBeginStateBlock", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceEndStateBlock(
        IDirect3DDevice9* self,
        IDirect3DStateBlock9** stateBlock)
    {
        const void* callerAddress = _ReturnAddress();
        Log("STATE_BLOCK_END_ENTER device=%p original=%p",
            self, reinterpret_cast<PVOID>(g_realDeviceEndStateBlock));
        DisableRedundantStateCacheForStateBlock();
        DisableBindingCacheForStateBlock();
        const HRESULT hr = g_realDeviceEndStateBlock
            ? g_realDeviceEndStateBlock(self, stateBlock)
            : D3DERR_INVALIDCALL;
        Log("STATE_BLOCK_END_RETURN device=%p hr=0x%08lX",
            self, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("HookDeviceEndStateBlock", callerAddress, hr);
        return hr;
    }

    void UpdateSurfaceSnapshot(
        SurfaceSnapshot* snapshot,
        IDirect3DSurface9* surface,
        const D3DSURFACE_DESC* description)
    {
        if (!snapshot)
            return;

        InterlockedExchange(&snapshot->known, 0);
        InterlockedExchangePointer(&snapshot->object, surface);
        InterlockedExchange(
            &snapshot->width,
            description ? static_cast<LONG>(description->Width) : 0);
        InterlockedExchange(
            &snapshot->height,
            description ? static_cast<LONG>(description->Height) : 0);
        InterlockedExchange(
            &snapshot->format,
            description ? static_cast<LONG>(description->Format) : 0);
        InterlockedExchange(
            &snapshot->type,
            description ? static_cast<LONG>(description->Type) : 0);
        InterlockedExchange(
            &snapshot->usage,
            description ? static_cast<LONG>(description->Usage) : 0);
        InterlockedExchange(
            &snapshot->pool,
            description ? static_cast<LONG>(description->Pool) : 0);
        InterlockedExchange(
            &snapshot->multisampleType,
            description ? static_cast<LONG>(description->MultiSampleType) : 0);
        InterlockedExchange(
            &snapshot->multisampleQuality,
            description ? static_cast<LONG>(description->MultiSampleQuality) : 0);
        InterlockedExchange(&snapshot->known, 1);
    }

    void ClearSurfaceSnapshot(SurfaceSnapshot* snapshot)
    {
        if (snapshot)
            InterlockedExchange(&snapshot->known, 0);
    }

    void CaptureCurrentSurfaceState(IDirect3DDevice9* device)
    {
        if (!g_drawTelemetryEnabled || !device)
            return;

        // Use the saved original COM entry points, not the live hooked vtable.
        // This function is ASI-owned telemetry; routing its own snapshot reads
        // through the public wrappers would misclassify diagnostic queries as
        // game-originated D3D9 calls and could pollute the first-failure trace.
        DeviceGetRenderTargetFn getRenderTarget = g_realDeviceGetRenderTarget;
        DeviceGetDepthStencilSurfaceFn getDepthStencilSurface =
            g_realDeviceGetDepthStencilSurface;

        // Synthetic D3D9 test devices and unusual proxy devices may not
        // implement these slots. Do not call null original methods.
        if (getRenderTarget)
        {
            for (DWORD index = 0; index < _countof(g_renderTargetSnapshots); ++index)
            {
                IDirect3DSurface9* surface = NULL;
                const HRESULT hr = getRenderTarget(device, index, &surface);
                if (FAILED(hr) || !surface)
                {
                    ClearSurfaceSnapshot(&g_renderTargetSnapshots[index]);
                    continue;
                }

                D3DSURFACE_DESC description = {};
                const HRESULT descHr = surface->GetDesc(&description);
                if (SUCCEEDED(descHr))
                {
                    UpdateSurfaceSnapshot(
                        &g_renderTargetSnapshots[index], surface, &description);
                }
                else
                {
                    ClearSurfaceSnapshot(&g_renderTargetSnapshots[index]);
                }
                surface->Release();
            }
        }

        if (getDepthStencilSurface)
        {
            IDirect3DSurface9* surface = NULL;
            const HRESULT hr = getDepthStencilSurface(device, &surface);
            if (SUCCEEDED(hr) && surface)
            {
                D3DSURFACE_DESC description = {};
                const HRESULT descHr = surface->GetDesc(&description);
                if (SUCCEEDED(descHr))
                {
                    UpdateSurfaceSnapshot(
                        &g_depthStencilSnapshot, surface, &description);
                }
                else
                {
                    ClearSurfaceSnapshot(&g_depthStencilSnapshot);
                }
                surface->Release();
            }
            else
            {
                ClearSurfaceSnapshot(&g_depthStencilSnapshot);
            }
        }
    }

    void AcquireViewportSnapshotLock()
    {
        while (InterlockedCompareExchange(&g_observedViewport.lock, 1, 0) != 0)
            Sleep(0);
    }

    void ReleaseViewportSnapshotLock()
    {
        InterlockedExchange(&g_observedViewport.lock, 0);
    }

    void ClearObservedViewportSnapshot()
    {
        AcquireViewportSnapshotLock();
        InterlockedExchange(&g_observedViewport.known, 0);
        ReleaseViewportSnapshotLock();
    }

    void UpdateObservedViewportSnapshot(const D3DVIEWPORT9* viewport)
    {
        if (!viewport)
        {
            ClearObservedViewportSnapshot();
            return;
        }

        AcquireViewportSnapshotLock();
        CopyMemory(&g_observedViewport.value, viewport, sizeof(D3DVIEWPORT9));
        InterlockedExchange(&g_observedViewport.known, 1);
        ReleaseViewportSnapshotLock();
    }

    BOOL CaptureCurrentViewport(IDirect3DDevice9* device)
    {
        if (!g_drawTelemetryEnabled || !device)
        {
            ClearObservedViewportSnapshot();
            return FALSE;
        }

        D3DVIEWPORT9 viewport = {};
        HRESULT hr = D3DERR_INVALIDCALL;
        BOOL queryCompleted = FALSE;
        __try
        {
            // As above, keep the ASI's own observation out of the game-call
            // trace by bypassing the vtable wrapper for this internal read.
            hr = g_realDeviceGetViewport
                ? g_realDeviceGetViewport(device, &viewport)
                : D3DERR_INVALIDCALL;
            queryCompleted = TRUE;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            if (InterlockedIncrement(&g_viewportCaptureFailureCount) <= 8)
            {
                Log("GET_VIEWPORT_CAPTURE_EXCEPTION code=0x%08lX",
                    static_cast<unsigned long>(GetExceptionCode()));
            }
        }

        if (queryCompleted && SUCCEEDED(hr))
        {
            UpdateObservedViewportSnapshot(&viewport);
            return TRUE;
        }

        ClearObservedViewportSnapshot();
        if (queryCompleted &&
            InterlockedIncrement(&g_viewportCaptureFailureCount) <= 8)
        {
            Log("GET_VIEWPORT_CAPTURE_FAILED hr=0x%08lX",
                static_cast<unsigned long>(hr));
        }
        return FALSE;
    }

    BOOL FormatObservedViewportSnapshot(
        char* output,
        size_t outputCount)
    {
        if (!output || outputCount == 0)
            return FALSE;

        D3DVIEWPORT9 viewport = {};
        AcquireViewportSnapshotLock();
        const BOOL known =
            InterlockedCompareExchange(&g_observedViewport.known, 0, 0) != 0;
        if (known)
            CopyMemory(&viewport, &g_observedViewport.value, sizeof(viewport));
        ReleaseViewportSnapshotLock();

        if (!known)
        {
            strcpy_s(output, outputCount, "unknown");
            return FALSE;
        }

        DWORD minZBits = 0;
        DWORD maxZBits = 0;
        CopyMemory(&minZBits, &viewport.MinZ, sizeof(minZBits));
        CopyMemory(&maxZBits, &viewport.MaxZ, sizeof(maxZBits));
        _snprintf_s(
            output,
            outputCount,
            _TRUNCATE,
            "%lu:%lu:%lu:%lu:%08lX:%08lX",
            static_cast<unsigned long>(viewport.X),
            static_cast<unsigned long>(viewport.Y),
            static_cast<unsigned long>(viewport.Width),
            static_cast<unsigned long>(viewport.Height),
            static_cast<unsigned long>(minZBits),
            static_cast<unsigned long>(maxZBits));
        return TRUE;
    }

    BOOL FormatSurfaceSnapshot(
        SurfaceSnapshot* snapshot,
        char* output,
        size_t outputCount,
        BOOL includeIndex,
        DWORD index)
    {
        if (!snapshot || !output || outputCount == 0 ||
            InterlockedCompareExchange(&snapshot->known, 0, 0) == 0)
        {
            if (output && outputCount)
                output[0] = '\0';
            return FALSE;
        }

        const PVOID object =
            InterlockedCompareExchangePointer(&snapshot->object, NULL, NULL);
        const DWORD width = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->width, 0, 0));
        const DWORD height = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->height, 0, 0));
        const DWORD format = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->format, 0, 0));
        const DWORD type = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->type, 0, 0));
        const DWORD usage = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->usage, 0, 0));
        const DWORD pool = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->pool, 0, 0));
        const DWORD multisampleType = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->multisampleType, 0, 0));
        const DWORD multisampleQuality = static_cast<DWORD>(
            InterlockedCompareExchange(&snapshot->multisampleQuality, 0, 0));

        if (includeIndex)
        {
            _snprintf_s(
                output, outputCount, _TRUNCATE,
                "%lu:%p:%lu:%lu:%lu:%lu:%lu:%lu:%lu:%lu",
                static_cast<unsigned long>(index),
                object,
                static_cast<unsigned long>(width),
                static_cast<unsigned long>(height),
                static_cast<unsigned long>(format),
                static_cast<unsigned long>(type),
                static_cast<unsigned long>(usage),
                static_cast<unsigned long>(pool),
                static_cast<unsigned long>(multisampleType),
                static_cast<unsigned long>(multisampleQuality));
        }
        else
        {
            _snprintf_s(
                output, outputCount, _TRUNCATE,
                "%p:%lu:%lu:%lu:%lu:%lu:%lu:%lu:%lu",
                object,
                static_cast<unsigned long>(width),
                static_cast<unsigned long>(height),
                static_cast<unsigned long>(format),
                static_cast<unsigned long>(type),
                static_cast<unsigned long>(usage),
                static_cast<unsigned long>(pool),
                static_cast<unsigned long>(multisampleType),
                static_cast<unsigned long>(multisampleQuality));
        }
        return TRUE;
    }

    bool GetShaderBytecodeInfo(
        const DWORD* function,
        BOOL pixelStage,
        DWORD* versionToken,
        DWORD* byteCount,
        unsigned __int64* hash)
    {
        if (!function || !versionToken || !byteCount || !hash)
            return false;

        bool valid = false;
        __try
        {
            const DWORD version = function[0];
            const DWORD expectedMarker = pixelStage ? 0xFFFF0000UL : 0xFFFE0000UL;
            if ((version & 0xFFFF0000UL) != expectedMarker)
                __leave;

            const DWORD major = (version >> 8) & 0xFF;
            if (major < 2 || major > 3)
                __leave;

            const DWORD maxTokens = 65536;
            DWORD index = 1;
            bool foundEnd = false;

            while (index < maxTokens)
            {
                const DWORD instruction = function[index++];
                const DWORD opcode = instruction & 0xFFFFUL;

                if (opcode == 0xFFFFUL) // D3DSIO_END
                {
                    foundEnd = true;
                    break;
                }

                if (opcode == 0xFFFEUL) // D3DSIO_COMMENT
                {
                    const DWORD commentTokens = (instruction >> 16) & 0x7FFFUL;
                    if (commentTokens > maxTokens - index)
                        __leave;
                    index += commentTokens;
                    continue;
                }

                // For SM2/SM3, the instruction token carries the count of
                // following parameter tokens in bits 24..27.
                const DWORD parameterTokens = (instruction >> 24) & 0x0FUL;
                if (parameterTokens > maxTokens - index)
                    __leave;
                index += parameterTokens;
            }

            if (!foundEnd)
                __leave;

            const DWORD sizeBytes = index * sizeof(DWORD);
            const BYTE* bytes = reinterpret_cast<const BYTE*>(function);
            unsigned __int64 hashValue = 14695981039346656037ULL;
            for (DWORD i = 0; i < sizeBytes; ++i)
            {
                hashValue ^= bytes[i];
                hashValue *= 1099511628211ULL;
            }

            *versionToken = version;
            *byteCount = sizeBytes;
            *hash = hashValue;
            valid = true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            valid = false;
        }

        return valid;
    }

    void CaptureShaderBytecode(const wchar_t* stage, BOOL pixelStage, const DWORD* function)
    {
        if (!g_captureShaderBytecode || !stage || !function)
            return;

        DWORD versionToken = 0;
        DWORD byteCount = 0;
        unsigned __int64 hash = 0;
        if (!GetShaderBytecodeInfo(
            function, pixelStage, &versionToken, &byteCount, &hash))
        {
            return;
        }

        // Reserve a unique-file slot atomically before touching the filesystem.
        // Multiple render/resource threads may create shaders concurrently.
        const LONG reservedSlot = InterlockedIncrement(&g_captureUniqueCount);
        if (reservedSlot > static_cast<LONG>(g_captureMaxFiles))
        {
            InterlockedDecrement(&g_captureUniqueCount);
            return;
        }

        const DWORD major = (versionToken >> 8) & 0xFF;
        const DWORD minor = versionToken & 0xFF;
        wchar_t filePath[MAX_PATH] = {};
        _snwprintf_s(
            filePath,
            MAX_PATH,
            _TRUNCATE,
            L"%s\\%s_%u_%u_%016llX.bin",
            g_captureDirectory,
            stage,
            major,
            minor,
            hash);

        HANDLE file = CreateFileW(
            filePath,
            GENERIC_WRITE,
            FILE_SHARE_READ,
            NULL,
            CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL,
            NULL);

        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            InterlockedDecrement(&g_captureUniqueCount);

            // Existing content-addressed capture means this shader was
            // already recorded. Do not log every repeated material use.
            if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS)
            {
                Log(
                    "SHADER_CAPTURE_FAILED stage=%ls hash=%016llX create_error=%lu",
                    stage, hash, static_cast<unsigned long>(error));
            }
            return;
        }

        DWORD written = 0;
        BOOL writeSucceeded = FALSE;
        __try
        {
            writeSucceeded = WriteFile(file, function, byteCount, &written, NULL);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            writeSucceeded = FALSE;
        }

        CloseHandle(file);

        if (!writeSucceeded || written != byteCount)
        {
            DeleteFileW(filePath);
            InterlockedDecrement(&g_captureUniqueCount);
            Log(
                "SHADER_CAPTURE_FAILED stage=%ls hash=%016llX bytes=%lu",
                stage, hash, static_cast<unsigned long>(byteCount));
            return;
        }

        Log(
            "SHADER_CAPTURED stage=%ls profile=%u_%u hash=%016llX bytes=%lu",
            stage,
            major,
            minor,
            hash,
            static_cast<unsigned long>(byteCount));
    }

    bool QueryFileVersion(
        const wchar_t* path,
        DWORD* versionMS,
        DWORD* versionLS)
    {
        DWORD ignored = 0;
        const DWORD size = GetFileVersionInfoSizeW(path, &ignored);
        if (size == 0)
            return false;

        void* data = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
        if (!data)
            return false;

        bool success = false;
        if (GetFileVersionInfoW(path, 0, size, data))
        {
            VS_FIXEDFILEINFO* fixed = NULL;
            UINT fixedSize = 0;
            if (VerQueryValueW(data, L"\\", reinterpret_cast<void**>(&fixed), &fixedSize) &&
                fixed && fixedSize >= sizeof(VS_FIXEDFILEINFO) &&
                fixed->dwSignature == VS_FFI_SIGNATURE)
            {
                *versionMS = fixed->dwFileVersionMS;
                *versionLS = fixed->dwFileVersionLS;
                success = true;
            }
        }

        HeapFree(GetProcessHeap(), 0, data);
        return success;
    }

    bool Is32BitPE(HMODULE module)
    {
        if (!module)
            return false;

        const BYTE* base = reinterpret_cast<const BYTE*>(module);
        const IMAGE_DOS_HEADER* dos =
            reinterpret_cast<const IMAGE_DOS_HEADER*>(base);

        if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
            dos->e_lfanew <= 0 ||
            dos->e_lfanew > 0x100000)
            return false;

        const IMAGE_NT_HEADERS32* nt =
            reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);

        return nt->Signature == IMAGE_NT_SIGNATURE &&
            nt->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
            nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    }

    DWORD GetMainExecutableRva(const void* address)
    {
        const HMODULE executable = GetModuleHandleW(NULL);
        if (!address || !Is32BitPE(executable))
            return 0xFFFFFFFFUL;

        const BYTE* base = reinterpret_cast<const BYTE*>(executable);
        const IMAGE_DOS_HEADER* dos =
            reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const IMAGE_NT_HEADERS32* nt =
            reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
        const ULONG_PTR caller = reinterpret_cast<ULONG_PTR>(address);
        const ULONG_PTR imageBase = reinterpret_cast<ULONG_PTR>(base);

        if (caller < imageBase)
            return 0xFFFFFFFFUL;

        const ULONG_PTR offset = caller - imageBase;
        if (offset >= nt->OptionalHeader.SizeOfImage ||
            offset > 0xFFFFFFFFUL)
            return 0xFFFFFFFFUL;

        return static_cast<DWORD>(offset);
    }

    // Log failed HRESULTs from installed D3D9 hooks without changing the
    // original call's return value. The first entry is the first failure
    // observed among instrumented calls, not proof that the game treated it
    // as fatal. CheckDeviceType/CheckDeviceFormat/CheckDepthStencilMatch
    // candidate-support results stay in their dedicated logs because a
    // failure for one tested format may be an ordinary capability rejection.
    void TraceD3D9ApiFailure(
        const char* api,
        const void* callerAddress,
        HRESULT hr)
    {
        if (!g_telemetryEnabled || SUCCEEDED(hr))
            return;

        LARGE_INTEGER failureQpc = {};
        QueryPerformanceCounter(&failureQpc);
        const LONG failureIndex = InterlockedIncrement(&g_d3d9ApiFailureCount);
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        const DWORD callerVa = static_cast<DWORD>(
            reinterpret_cast<ULONG_PTR>(callerAddress));
        // The atomic failure index is the ordering authority. A separate
        // first-marker exchange can be won by a later-index thread if the
        // index-1 thread is pre-empted between the two atomic operations.
        const DWORD first = failureIndex == 1 ? 1U : 0U;

        if (failureIndex <= 256)
        {
            Log(
                "D3D9_API_FAILURE failure_index=%ld api=%s caller=0x%08lX "
                "caller_rva=0x%08lX thread=%lu qpc_ticks=%I64d hr=0x%08lX first=%u",
                failureIndex,
                api ? api : "unknown",
                static_cast<unsigned long>(callerVa),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(GetCurrentThreadId()),
                static_cast<__int64>(failureQpc.QuadPart),
                static_cast<unsigned long>(hr),
                first);
        }

        if (first)
        {
            Log(
                "D3D9_API_FIRST_FAILURE api=%s caller=0x%08lX "
                "caller_rva=0x%08lX thread=%lu qpc_ticks=%I64d hr=0x%08lX",
                api ? api : "unknown",
                static_cast<unsigned long>(callerVa),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(GetCurrentThreadId()),
                static_cast<__int64>(failureQpc.QuadPart),
                static_cast<unsigned long>(hr));
        }
    }

    void OpenLogAndPaths()
    {
        DWORD length = GetModuleFileNameW(NULL, g_gamePath, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
        {
            OutputDebugStringA("[IVLegacy] Could not resolve GTAIV.exe path.\n");
            return;
        }

        wcscpy_s(g_gameDirectory, MAX_PATH, g_gamePath);
        wchar_t* slash = wcsrchr(g_gameDirectory, L'\\');
        if (!slash)
            return;

        *slash = L'\0';
        _snwprintf_s(g_logPath, MAX_PATH, _TRUNCATE, L"%s\\IVLegacy.log", g_gameDirectory);
        _snwprintf_s(g_iniPath, MAX_PATH, _TRUNCATE, L"%s\\IVLegacy.ini", g_gameDirectory);
        _snwprintf_s(
            g_shaderFallbackIniPath,
            MAX_PATH,
            _TRUNCATE,
            L"%s\\IVLegacyShaderFallbacks.ini",
            g_gameDirectory);

        g_logFile = CreateFileW(
            g_logPath,
            FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL);

        if (g_logFile == INVALID_HANDLE_VALUE)
            OutputDebugStringA("[IVLegacy] Could not open IVLegacy.log.\n");

        if (GetFileAttributesW(g_iniPath) == INVALID_FILE_ATTRIBUTES)
        {
            WritePrivateProfileStringW(
                L"General", L"EnableD3D9Telemetry", L"1", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"StrictGTAIV1040", L"1", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableSoftwareVertexProcessingRetry", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"ForceWindowedCreateDevice", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"ForceWindowedCreateDeviceWidth", L"800", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"ForceWindowedCreateDeviceHeight", L"600", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureShaderBytecode", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureDrawTelemetry", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureDrawMaxCalls", L"4096", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureMaterialStateMaxRecords", L"4096", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureShaderConstants", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"CaptureShaderConstantMaxRecords", L"2048", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableShaderFallbacks", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnablePS30CapabilityProbe", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"BypassSpecularEnableOnce", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableFrameProfiler", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"FrameProfilerWindowFrames", L"120", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableRedundantStateCache", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableBindingCache", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"EnableShaderConstantCache", L"0", g_iniPath);
            WritePrivateProfileStringW(
                L"General", L"StateCacheReportFrames", L"120", g_iniPath);
        }
    }

    bool ValidateTargetExecutable(BOOL strictVersion)
    {
        HMODULE exe = GetModuleHandleW(NULL);
        if (!exe || !Is32BitPE(exe))
        {
            Log("TARGET_REJECTED reason=process_is_not_32bit_PE");
            return false;
        }

        const wchar_t* fileName = wcsrchr(g_gamePath, L'\\');
        fileName = fileName ? fileName + 1 : g_gamePath;
        if (_wcsicmp(fileName, L"GTAIV.exe") != 0)
        {
            Log("TARGET_REJECTED reason=unexpected_executable name=%ls", fileName);
            return false;
        }

        DWORD versionMS = 0;
        DWORD versionLS = 0;
        if (!QueryFileVersion(g_gamePath, &versionMS, &versionLS))
        {
            Log("TARGET_REJECTED reason=file_version_resource_unavailable");
            return false;
        }

        const unsigned major = HIWORD(versionMS);
        const unsigned minor = LOWORD(versionMS);
        const unsigned build = HIWORD(versionLS);
        const unsigned revision = LOWORD(versionLS);

        Log(
            "EXECUTABLE path=%ls PE=I386 file_version=%u.%u.%u.%u",
            g_gamePath, major, minor, build, revision);

        if (major != 1 || minor != 0 || build != 4 || revision != 0)
        {
            Log("TARGET_VERSION_MISMATCH expected=1.0.4.0 actual=%u.%u.%u.%u",
                major, minor, build, revision);
            if (strictVersion)
                return false;
            Log("WARNING strict version gate disabled; telemetry-only mode");
            return true;
        }

        Log("TARGET_VERSION_GATE passed=1.0.4.0");
        return true;
    }

    void LogShaderProfile(const char* stage, const DWORD* function, HRESULT result)
    {
        DWORD token = function ? function[0] : 0;
        const unsigned marker = token >> 16;
        const unsigned major = (token >> 8) & 0xff;
        const unsigned minor = token & 0xff;
        const char* tokenStage = marker == 0xFFFF ? "PS" :
            (marker == 0xFFFE ? "VS" : "UNKNOWN");

        if (strcmp(stage, "VS") == 0)
        {
            if (InterlockedIncrement(&g_vertexShaderLogCount) <= 256)
                Log(
                    "CREATE_VERTEX_SHADER profile=%s_%u_%u token=0x%08lX hr=0x%08lX",
                    tokenStage, major, minor, token, static_cast<unsigned long>(result));
        }
        else
        {
            if (InterlockedIncrement(&g_pixelShaderLogCount) <= 512)
                Log(
                    "CREATE_PIXEL_SHADER profile=%s_%u_%u token=0x%08lX hr=0x%08lX",
                    tokenStage, major, minor, token, static_cast<unsigned long>(result));
        }
    }

    void LogShaderCreateResult(
        LONG sequence,
        const char* stage,
        BOOL sourceValid,
        DWORD sourceVersion,
        DWORD sourceByteCount,
        unsigned __int64 sourceHash,
        const void* callerAddress,
        HRESULT result,
        PVOID shaderObject,
        BOOL fallbackUsed)
    {
        if (!g_telemetryEnabled || sequence <= 0 || sequence > 512)
            return;

        Log(
            "D3D9_SHADER_CREATE_RESULT seq=%ld stage=%s source_valid=%u "
            "source_hash=%016llX source_version=0x%08lX source_bytes=%lu "
            "caller=0x%08lX caller_rva=0x%08lX thread=%lu "
            "hr=0x%08lX object=%p fallback_used=%u",
            sequence,
            stage ? stage : "unknown",
            sourceValid ? 1U : 0U,
            sourceHash,
            static_cast<unsigned long>(sourceVersion),
            static_cast<unsigned long>(sourceByteCount),
            static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
            static_cast<unsigned long>(GetMainExecutableRva(callerAddress)),
            static_cast<unsigned long>(GetCurrentThreadId()),
            static_cast<unsigned long>(result),
            shaderObject,
            fallbackUsed ? 1U : 0U);
    }

    HRESULT WINAPI HookD3D9GetDeviceCaps(
        IDirect3D9* self,
        UINT adapter,
        D3DDEVTYPE deviceType,
        D3DCAPS9* caps)
    {
        const void* callerAddress = _ReturnAddress();
        if (!g_realD3D9GetDeviceCaps)
        {
            TraceD3D9ApiFailure(
                "IDirect3D9::GetDeviceCaps", callerAddress, D3DERR_INVALIDCALL);
            return D3DERR_INVALIDCALL;
        }

        const DWORD threadId = GetCurrentThreadId();
        const BOOL duringReset =
            InterlockedCompareExchange(&g_resetInProgress, 0, 0) != 0 &&
            static_cast<DWORD>(InterlockedCompareExchange(&g_resetThreadId, 0, 0)) == threadId;
        if (duringReset)
        {
            Log(
                "D3D9_GET_DEVICE_CAPS_DURING_RESET_ENTER adapter=%u type=%u "
                "thread=%lu caller=0x%08lX caller_rva=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned long>(threadId),
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(GetMainExecutableRva(callerAddress)));
        }
        const HRESULT hr =
            g_realD3D9GetDeviceCaps(self, adapter, deviceType, caps);
        if (duringReset)
            Log(
                "D3D9_GET_DEVICE_CAPS_DURING_RESET_RETURN hr=0x%08lX thread=%lu",
                static_cast<unsigned long>(hr),
                static_cast<unsigned long>(threadId));

        // Record the driver's unmodified result first. The optional SM2
        // compatibility layer may change the caller-visible caps afterward.
        if (SUCCEEDED(hr) && caps)
        {
            if (InterlockedIncrement(&g_capsLogCount) <= 32)
            {
                Log(
                    "D3D9_GET_DEVICE_CAPS_NATIVE adapter=%u type=%u "
                    "native_vs=0x%08lX native_ps=0x%08lX "
                    "MaxSimTextures=%u MaxTextureStages=%u MaxRTs=%u MaxVSConst=%u "
                    "VS20Temps=%u VS20DynamicFlow=%u VS20StaticFlow=%u "
                    "PS20Caps=0x%08lX PS20Temps=%u PS20Slots=%u "
                    "PS20DynamicFlow=%u PS20StaticFlow=%u "
                    "DevCaps=0x%08lX HWTransformAndLight=%u "
                    "VertexProcessingCaps=0x%08lX MaxStreams=%u MaxStreamStride=%u "
                    "MaxVertexIndex=%lu MaxPrimitiveCount=%lu",
                    adapter,
                    static_cast<unsigned>(deviceType),
                    static_cast<unsigned long>(caps->VertexShaderVersion),
                    static_cast<unsigned long>(caps->PixelShaderVersion),
                    caps->MaxSimultaneousTextures,
                    caps->MaxTextureBlendStages,
                    caps->NumSimultaneousRTs,
                    caps->MaxVertexShaderConst,
                    caps->VS20Caps.NumTemps,
                    caps->VS20Caps.DynamicFlowControlDepth,
                    caps->VS20Caps.StaticFlowControlDepth,
                    static_cast<unsigned long>(caps->PS20Caps.Caps),
                    caps->PS20Caps.NumTemps,
                    caps->PS20Caps.NumInstructionSlots,
                    caps->PS20Caps.DynamicFlowControlDepth,
                    caps->PS20Caps.StaticFlowControlDepth,
                    static_cast<unsigned long>(caps->DevCaps),
                    (caps->DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ? 1 : 0,
                    static_cast<unsigned long>(caps->VertexProcessingCaps),
                    caps->MaxStreams,
                    caps->MaxStreamStride,
                    static_cast<unsigned long>(caps->MaxVertexIndex),
                    static_cast<unsigned long>(caps->MaxPrimitiveCount));
            }

            ApplySM2CompatibilityCaps(caps, "IDirect3D9");
        }
        else if (FAILED(hr))
        {
            Log(
                "D3D9_GET_DEVICE_CAPS_FAILED adapter=%u type=%u hr=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned long>(hr));
        }
        else
        {
            Log(
                "D3D9_GET_DEVICE_CAPS_NULL_OUTPUT adapter=%u type=%u hr=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned long>(hr));
        }

        TraceD3D9ApiFailure("IDirect3D9::GetDeviceCaps", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookD3D9GetAdapterIdentifier(
        IDirect3D9* self,
        UINT adapter,
        DWORD flags,
        D3DADAPTER_IDENTIFIER9* identifier)
    {
        const void* callerAddress = _ReturnAddress();
        if (!g_realD3D9GetAdapterIdentifier)
        {
            TraceD3D9ApiFailure(
                "IDirect3D9::GetAdapterIdentifier", callerAddress, D3DERR_INVALIDCALL);
            return D3DERR_INVALIDCALL;
        }

        const HRESULT hr =
            g_realD3D9GetAdapterIdentifier(self, adapter, flags, identifier);
        if (SUCCEEDED(hr) && identifier &&
            InterlockedIncrement(&g_adapterLogCount) <= 16)
        {
            Log(
                "D3D9_ADAPTER adapter=%u vendor=0x%04lX device=0x%04lX "
                "subsys=0x%08lX revision=0x%08lX driver_version=%08lX:%08lX "
                "description=%s driver=%s",
                adapter,
                static_cast<unsigned long>(identifier->VendorId),
                static_cast<unsigned long>(identifier->DeviceId),
                static_cast<unsigned long>(identifier->SubSysId),
                static_cast<unsigned long>(identifier->Revision),
                static_cast<unsigned long>(identifier->DriverVersion.HighPart),
                static_cast<unsigned long>(identifier->DriverVersion.LowPart),
                identifier->Description,
                identifier->Driver);
        }
        else if (FAILED(hr))
        {
            Log(
                "D3D9_ADAPTER_IDENTIFIER_FAILED adapter=%u hr=0x%08lX",
                adapter, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3D9::GetAdapterIdentifier", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookD3D9GetAdapterDisplayMode(
        IDirect3D9* self,
        UINT adapter,
        D3DDISPLAYMODE* mode)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realD3D9GetAdapterDisplayMode
            ? g_realD3D9GetAdapterDisplayMode(self, adapter, mode)
            : D3DERR_INVALIDCALL;

        if (SUCCEEDED(hr) && mode &&
            InterlockedIncrement(&g_adapterDisplayModeLogCount) <= 64)
        {
            Log(
                "D3D9_GET_ADAPTER_DISPLAY_MODE adapter=%u width=%u height=%u "
                "refresh=%u format=%u hr=0x%08lX",
                adapter, mode->Width, mode->Height, mode->RefreshRate,
                static_cast<unsigned>(mode->Format),
                static_cast<unsigned long>(hr));
        }
        else if (FAILED(hr))
        {
            Log(
                "D3D9_GET_ADAPTER_DISPLAY_MODE_FAILED adapter=%u hr=0x%08lX",
                adapter, static_cast<unsigned long>(hr));
        }
        else if (!mode)
        {
            Log("D3D9_GET_ADAPTER_DISPLAY_MODE_NULL_OUTPUT adapter=%u hr=0x%08lX",
                adapter, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3D9::GetAdapterDisplayMode", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookD3D9CheckDeviceType(
        IDirect3D9* self,
        UINT adapter,
        D3DDEVTYPE deviceType,
        D3DFORMAT adapterFormat,
        D3DFORMAT backBufferFormat,
        BOOL windowed)
    {
        const HRESULT hr = g_realD3D9CheckDeviceType
            ? g_realD3D9CheckDeviceType(
                self, adapter, deviceType, adapterFormat,
                backBufferFormat, windowed)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_deviceTypeCheckLogCount) <= 512)
        {
            Log(
                "D3D9_CHECK_DEVICE_TYPE adapter=%u type=%u adapter_format=%u "
                "backbuffer_format=%u windowed=%u thread=%lu reset_thread=%u hr=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned>(adapterFormat),
                static_cast<unsigned>(backBufferFormat),
                windowed ? 1 : 0,
                static_cast<unsigned long>(GetCurrentThreadId()),
                InterlockedCompareExchange(&g_resetInProgress, 0, 0) != 0 &&
                    static_cast<DWORD>(InterlockedCompareExchange(&g_resetThreadId, 0, 0)) == GetCurrentThreadId()
                    ? 1U : 0U,
                static_cast<unsigned long>(hr));
        }
        return hr;
    }

    HRESULT WINAPI HookD3D9CheckDeviceFormat(
        IDirect3D9* self,
        UINT adapter,
        D3DDEVTYPE deviceType,
        D3DFORMAT adapterFormat,
        DWORD usage,
        D3DRESOURCETYPE resourceType,
        D3DFORMAT checkFormat)
    {
        const HRESULT hr = g_realD3D9CheckDeviceFormat
            ? g_realD3D9CheckDeviceFormat(
                self, adapter, deviceType, adapterFormat,
                usage, resourceType, checkFormat)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_formatCheckLogCount) <= 512)
        {
            Log(
                "D3D9_CHECK_DEVICE_FORMAT adapter=%u type=%u adapter_format=%u "
                "usage=0x%08lX resource_type=%u check_format=%u hr=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned>(adapterFormat),
                static_cast<unsigned long>(usage),
                static_cast<unsigned>(resourceType),
                static_cast<unsigned>(checkFormat),
                static_cast<unsigned long>(hr));
        }
        return hr;
    }

    HRESULT WINAPI HookD3D9CheckDepthStencilMatch(
        IDirect3D9* self,
        UINT adapter,
        D3DDEVTYPE deviceType,
        D3DFORMAT adapterFormat,
        D3DFORMAT renderTargetFormat,
        D3DFORMAT depthStencilFormat)
    {
        const HRESULT hr = g_realD3D9CheckDepthStencilMatch
            ? g_realD3D9CheckDepthStencilMatch(
                self, adapter, deviceType, adapterFormat,
                renderTargetFormat, depthStencilFormat)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_depthMatchLogCount) <= 256)
        {
            Log(
                "D3D9_CHECK_DEPTH_MATCH adapter=%u type=%u adapter_format=%u "
                "render_format=%u depth_format=%u hr=0x%08lX",
                adapter, static_cast<unsigned>(deviceType),
                static_cast<unsigned>(adapterFormat),
                static_cast<unsigned>(renderTargetFormat),
                static_cast<unsigned>(depthStencilFormat),
                static_cast<unsigned long>(hr));
        }
        return hr;
    }

    HRESULT WINAPI HookDeviceGetDeviceCaps(
        IDirect3DDevice9* self,
        D3DCAPS9* caps)
    {
        if (!g_realDeviceGetDeviceCaps)
            return D3DERR_INVALIDCALL;

        // _ReturnAddress is evaluated in the hook itself, so it records the
        // instruction after GTA IV's (or another caller's) COM vtable call.
        const void* callerAddress = _ReturnAddress();
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        const HRESULT hr = g_realDeviceGetDeviceCaps(self, caps);

        if (SUCCEEDED(hr) && caps)
        {
            // Preserve and log the driver's response before running the
            // optional virtual capability layer.
            const D3DCAPS9 nativeCaps = *caps;
            const LONG logIndex = InterlockedIncrement(&g_deviceCapsLogCount);
            if (logIndex <= 64)
            {
                Log(
                    "DEVICE_GET_DEVICE_CAPS_NATIVE hr=0x%08lX device=%p caller=0x%08lX "
                    "caller_rva=0x%08lX native_vs=0x%08lX native_ps=0x%08lX "
                    "native_max_vs_const=%u native_vs20_caps=0x%08lX "
                    "native_vs20_temps=%u native_vs20_dynamic=%u native_vs20_static=%u "
                    "native_devcaps=0x%08lX native_hw_tnl=%u "
                    "native_ps20_caps=0x%08lX native_ps20_temps=%u "
                    "native_ps20_slots=%u",
                    static_cast<unsigned long>(hr),
                    self,
                    static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                    static_cast<unsigned long>(callerRva),
                    static_cast<unsigned long>(nativeCaps.VertexShaderVersion),
                    static_cast<unsigned long>(nativeCaps.PixelShaderVersion),
                    nativeCaps.MaxVertexShaderConst,
                    static_cast<unsigned long>(nativeCaps.VS20Caps.Caps),
                    nativeCaps.VS20Caps.NumTemps,
                    nativeCaps.VS20Caps.DynamicFlowControlDepth,
                    nativeCaps.VS20Caps.StaticFlowControlDepth,
                    static_cast<unsigned long>(nativeCaps.DevCaps),
                    (nativeCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ? 1 : 0,
                    static_cast<unsigned long>(nativeCaps.PS20Caps.Caps),
                    nativeCaps.PS20Caps.NumTemps,
                    nativeCaps.PS20Caps.NumInstructionSlots);
            }

            ApplySM2CompatibilityCaps(caps, "IDirect3DDevice9");

            if (logIndex <= 64)
            {
                Log(
                    "DEVICE_GET_DEVICE_CAPS_RETURNED hr=0x%08lX device=%p caller=0x%08lX "
                    "caller_rva=0x%08lX returned_vs=0x%08lX returned_ps=0x%08lX "
                    "returned_max_vs_const=%u returned_vs20_caps=0x%08lX "
                    "returned_vs20_temps=%u returned_vs20_dynamic=%u returned_vs20_static=%u "
                    "returned_devcaps=0x%08lX returned_hw_tnl=%u "
                    "returned_ps20_caps=0x%08lX returned_ps20_temps=%u "
                    "returned_ps20_slots=%u",
                    static_cast<unsigned long>(hr),
                    self,
                    static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                    static_cast<unsigned long>(callerRva),
                    static_cast<unsigned long>(caps->VertexShaderVersion),
                    static_cast<unsigned long>(caps->PixelShaderVersion),
                    caps->MaxVertexShaderConst,
                    static_cast<unsigned long>(caps->VS20Caps.Caps),
                    caps->VS20Caps.NumTemps,
                    caps->VS20Caps.DynamicFlowControlDepth,
                    caps->VS20Caps.StaticFlowControlDepth,
                    static_cast<unsigned long>(caps->DevCaps),
                    (caps->DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ? 1 : 0,
                    static_cast<unsigned long>(caps->PS20Caps.Caps),
                    caps->PS20Caps.NumTemps,
                    caps->PS20Caps.NumInstructionSlots);
            }
        }
        else if (InterlockedIncrement(&g_deviceCapsLogCount) <= 64)
        {
            if (FAILED(hr))
            {
                Log(
                    "DEVICE_GET_DEVICE_CAPS_FAILED hr=0x%08lX caller=0x%08lX "
                    "caller_rva=0x%08lX",
                    static_cast<unsigned long>(hr),
                    static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                    static_cast<unsigned long>(callerRva));
            }
            else
            {
                Log(
                    "DEVICE_GET_DEVICE_CAPS_NULL_OUTPUT hr=0x%08lX caller=0x%08lX "
                    "caller_rva=0x%08lX",
                    static_cast<unsigned long>(hr),
                    static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                    static_cast<unsigned long>(callerRva));
            }
        }
        TraceD3D9ApiFailure("HookDeviceGetDeviceCaps", callerAddress, hr);
        return hr;
    }




    HRESULT WINAPI HookDeviceGetRenderTarget(
        IDirect3DDevice9* self,
        DWORD index,
        IDirect3DSurface9** surface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetRenderTarget
            ? g_realDeviceGetRenderTarget(self, index, surface)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetRenderTarget index=%lu "
                "surface_out=%p hr=0x%08lX",
                sequence, static_cast<unsigned long>(index), surface,
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetRenderTarget", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetDepthStencilSurface(
        IDirect3DDevice9* self,
        IDirect3DSurface9** surface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetDepthStencilSurface
            ? g_realDeviceGetDepthStencilSurface(self, surface)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetDepthStencilSurface "
                "surface_out=%p hr=0x%08lX",
                sequence, surface, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetDepthStencilSurface", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetViewport(
        IDirect3DDevice9* self,
        D3DVIEWPORT9* viewport)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetViewport
            ? g_realDeviceGetViewport(self, viewport)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            if (SUCCEEDED(hr) && viewport)
            {
                Log(
                    "D3D9_DEVICE_QUERY seq=%ld api=GetViewport "
                    "x=%lu y=%lu width=%lu height=%lu min_z=%.6f max_z=%.6f hr=0x%08lX",
                    sequence,
                    static_cast<unsigned long>(viewport->X),
                    static_cast<unsigned long>(viewport->Y),
                    static_cast<unsigned long>(viewport->Width),
                    static_cast<unsigned long>(viewport->Height),
                    static_cast<double>(viewport->MinZ),
                    static_cast<double>(viewport->MaxZ),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "D3D9_DEVICE_QUERY seq=%ld api=GetViewport viewport_out=%p hr=0x%08lX",
                    sequence, viewport, static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetViewport", callerAddress, hr);
        return hr;
    }

    UINT WINAPI HookDeviceGetAvailableTextureMem(IDirect3DDevice9* self)
    {
        // Observe only calls made by the game. Do not issue a separate query:
        // on legacy drivers even an apparently harmless extra probe can be
        // disruptive, and the returned value is advisory rather than a VRAM
        // capacity measurement.
        const UINT availableBytes = g_realDeviceGetAvailableTextureMem
            ? g_realDeviceGetAvailableTextureMem(self)
            : 0;
        const LONG sequence = InterlockedIncrement(&g_availableTextureMemoryLogCount);
        if (g_drawTelemetryEnabled && sequence <= 64)
        {
            const double availableMiB =
                static_cast<double>(availableBytes) / (1024.0 * 1024.0);
            Log(
                "D3D9_AVAILABLE_TEXTURE_MEMORY seq=%ld available_bytes=%lu "
                "available_mib=%.2f source=%s device=%p thread=%lu",
                sequence,
                static_cast<unsigned long>(availableBytes),
                availableMiB,
                g_realDeviceGetAvailableTextureMem ? "driver" : "missing_original",
                self,
                static_cast<unsigned long>(GetCurrentThreadId()));
        }
        return availableBytes;
    }

    HRESULT WINAPI HookDeviceTestCooperativeLevel(IDirect3DDevice9* self)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceTestCooperativeLevel
            ? g_realDeviceTestCooperativeLevel(self)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=TestCooperativeLevel hr=0x%08lX",
                sequence, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::TestCooperativeLevel", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetDisplayMode(
        IDirect3DDevice9* self,
        UINT swapChain,
        D3DDISPLAYMODE* mode)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetDisplayMode
            ? g_realDeviceGetDisplayMode(self, swapChain, mode)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetDisplayMode swap_chain=%u "
                "mode_out=%p hr=0x%08lX",
                sequence, swapChain, mode, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetDisplayMode", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetBackBuffer(
        IDirect3DDevice9* self,
        UINT swapChain,
        UINT backBuffer,
        D3DBACKBUFFER_TYPE type,
        IDirect3DSurface9** surface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetBackBuffer
            ? g_realDeviceGetBackBuffer(self, swapChain, backBuffer, type, surface)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetBackBuffer swap_chain=%u "
                "back_buffer=%u type=%u surface_out=%p hr=0x%08lX",
                sequence, swapChain, backBuffer, static_cast<unsigned>(type),
                surface, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetBackBuffer", callerAddress, hr);
        return hr;
    }



    HRESULT WINAPI HookDeviceSetTransform(
        IDirect3DDevice9* self, D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceSetTransform
            ? g_realDeviceSetTransform(self, state, matrix) : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::SetTransform", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetTransform(
        IDirect3DDevice9* self, D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetTransform
            ? g_realDeviceGetTransform(self, state, matrix) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log("D3D9_DEVICE_QUERY seq=%ld api=GetTransform state=%u output=%p hr=0x%08lX",
                sequence, static_cast<unsigned>(state), matrix, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetTransform", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceMultiplyTransform(
        IDirect3DDevice9* self, D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceMultiplyTransform
            ? g_realDeviceMultiplyTransform(self, state, matrix) : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::MultiplyTransform", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetTexture(
        IDirect3DDevice9* self, DWORD stage, IDirect3DBaseTexture9** texture)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetTexture
            ? g_realDeviceGetTexture(self, stage, texture) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log("D3D9_DEVICE_QUERY seq=%ld api=GetTexture stage=%lu output=%p hr=0x%08lX",
                sequence, static_cast<unsigned long>(stage), texture, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetTextureStageState(
        IDirect3DDevice9* self,
        DWORD stage,
        D3DTEXTURESTAGESTATETYPE state,
        DWORD* value)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetTextureStageState
            ? g_realDeviceGetTextureStageState(self, stage, state, value)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetTextureStageState stage=%lu state=%u "
                "output=%p hr=0x%08lX",
                sequence, static_cast<unsigned long>(stage), static_cast<unsigned>(state),
                value, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetTextureStageState", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetSamplerState(
        IDirect3DDevice9* self,
        DWORD sampler,
        D3DSAMPLERSTATETYPE state,
        DWORD* value)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetSamplerState
            ? g_realDeviceGetSamplerState(self, sampler, state, value)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetSamplerState sampler=%lu state=%u "
                "output=%p hr=0x%08lX",
                sequence, static_cast<unsigned long>(sampler), static_cast<unsigned>(state),
                value, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetSamplerState", callerAddress, hr);
        return hr;
    }

    // Include callsite identity on successful as well as failed getters.
    // This lets target-PC traces correlate state queries to the executable path.
    void LogStateReadbackEvent(const void* callerAddress, const char* format, ...)
    {
        char details[1024] = {};
        va_list args;
        va_start(args, format);
        _vsnprintf_s(details, sizeof(details), _TRUNCATE, format, args);
        va_end(args);

        const DWORD callerVa = static_cast<DWORD>(
            reinterpret_cast<ULONG_PTR>(callerAddress));
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        Log(
            "D3D9_STATE_READBACK %s caller=0x%08lX caller_rva=0x%08lX thread=%lu",
            details,
            static_cast<unsigned long>(callerVa),
            static_cast<unsigned long>(callerRva),
            static_cast<unsigned long>(GetCurrentThreadId()));
    }

    // State/shader readback hooks are observational: they preserve the
    // original output buffers and HRESULTs, and never capture constant values.
    HRESULT WINAPI HookDeviceGetRenderState(
        IDirect3DDevice9* self, D3DRENDERSTATETYPE state, DWORD* value)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetRenderState
            ? g_realDeviceGetRenderState(self, state, value) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
        {
            if (SUCCEEDED(hr) && value)
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetRenderState state=%u value=0x%08lX hr=0x%08lX",
                    sequence, static_cast<unsigned>(state),
                    static_cast<unsigned long>(*value), static_cast<unsigned long>(hr));
            else
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetRenderState state=%u output=%p hr=0x%08lX",
                    sequence, static_cast<unsigned>(state), value, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::GetRenderState", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetFVF(IDirect3DDevice9* self, DWORD* fvf)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetFVF
            ? g_realDeviceGetFVF(self, fvf) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
        {
            if (SUCCEEDED(hr) && fvf)
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetFVF fvf=0x%08lX hr=0x%08lX",
                    sequence, static_cast<unsigned long>(*fvf), static_cast<unsigned long>(hr));
            else
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetFVF output=%p hr=0x%08lX",
                    sequence, fvf, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::GetFVF", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetIndices(IDirect3DDevice9* self, IDirect3DIndexBuffer9** indices)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetIndices
            ? g_realDeviceGetIndices(self, indices) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetIndices value=%p output=%p hr=0x%08lX",
                sequence, SUCCEEDED(hr) && indices ? *indices : NULL,
                indices, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetIndices", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetStreamSource(
        IDirect3DDevice9* self, UINT stream, IDirect3DVertexBuffer9** data,
        UINT* offset, UINT* stride)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetStreamSource
            ? g_realDeviceGetStreamSource(self, stream, data, offset, stride)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
        {
            if (SUCCEEDED(hr))
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetStreamSource stream=%u buffer=%p offset=%u stride=%u hr=0x%08lX",
                    sequence, stream, data ? *data : NULL,
                    offset ? *offset : 0, stride ? *stride : 0,
                    static_cast<unsigned long>(hr));
            else
                LogStateReadbackEvent(callerAddress, "seq=%ld api=GetStreamSource stream=%u outputs=%p/%p/%p hr=0x%08lX",
                    sequence, stream, data, offset, stride, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::GetStreamSource", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetStreamSourceFreq(
        IDirect3DDevice9* self, UINT stream, UINT* setting)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetStreamSourceFreq
            ? g_realDeviceGetStreamSourceFreq(self, stream, setting) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetStreamSourceFreq stream=%u value=%u output=%p hr=0x%08lX",
                sequence, stream, SUCCEEDED(hr) && setting ? *setting : 0,
                setting, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetStreamSourceFreq", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetVertexDeclaration(
        IDirect3DDevice9* self, IDirect3DVertexDeclaration9** declaration)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetVertexDeclaration
            ? g_realDeviceGetVertexDeclaration(self, declaration) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetVertexDeclaration value=%p output=%p hr=0x%08lX",
                sequence, SUCCEEDED(hr) && declaration ? *declaration : NULL,
                declaration, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetVertexDeclaration", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetVertexShader(IDirect3DDevice9* self, IDirect3DVertexShader9** shader)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetVertexShader
            ? g_realDeviceGetVertexShader(self, shader) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetVertexShader value=%p output=%p hr=0x%08lX",
                sequence, SUCCEEDED(hr) && shader ? *shader : NULL,
                shader, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetVertexShader", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetPixelShader(IDirect3DDevice9* self, IDirect3DPixelShader9** shader)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetPixelShader
            ? g_realDeviceGetPixelShader(self, shader) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetPixelShader value=%p output=%p hr=0x%08lX",
                sequence, SUCCEEDED(hr) && shader ? *shader : NULL,
                shader, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetPixelShader", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetVertexShaderConstantF(
        IDirect3DDevice9* self, UINT startRegister, float* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetVertexShaderConstantF
            ? g_realDeviceGetVertexShaderConstantF(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetVertexShaderConstantF start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetVertexShaderConstantF", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetVertexShaderConstantI(
        IDirect3DDevice9* self, UINT startRegister, int* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetVertexShaderConstantI
            ? g_realDeviceGetVertexShaderConstantI(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetVertexShaderConstantI start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetVertexShaderConstantI", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetVertexShaderConstantB(
        IDirect3DDevice9* self, UINT startRegister, BOOL* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetVertexShaderConstantB
            ? g_realDeviceGetVertexShaderConstantB(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetVertexShaderConstantB start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetVertexShaderConstantB", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetPixelShaderConstantF(
        IDirect3DDevice9* self, UINT startRegister, float* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetPixelShaderConstantF
            ? g_realDeviceGetPixelShaderConstantF(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetPixelShaderConstantF start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetPixelShaderConstantF", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetPixelShaderConstantI(
        IDirect3DDevice9* self, UINT startRegister, int* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetPixelShaderConstantI
            ? g_realDeviceGetPixelShaderConstantI(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetPixelShaderConstantI start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetPixelShaderConstantI", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetPixelShaderConstantB(
        IDirect3DDevice9* self, UINT startRegister, BOOL* data, UINT registerCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetPixelShaderConstantB
            ? g_realDeviceGetPixelShaderConstantB(self, startRegister, data, registerCount)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_stateReadbackLogCount);
        if (g_drawTelemetryEnabled && sequence <= kStateReadbackTraceMaxRecords)
            LogStateReadbackEvent(callerAddress, "seq=%ld api=GetPixelShaderConstantB start=%u count=%u output=%p hr=0x%08lX",
                sequence, startRegister, registerCount, data, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetPixelShaderConstantB", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetScissorRect(IDirect3DDevice9* self, const RECT* rect)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceSetScissorRect
            ? g_realDeviceSetScissorRect(self, rect) : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::SetScissorRect", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetScissorRect(IDirect3DDevice9* self, RECT* rect)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetScissorRect
            ? g_realDeviceGetScissorRect(self, rect) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log("D3D9_DEVICE_QUERY seq=%ld api=GetScissorRect output=%p hr=0x%08lX",
                sequence, rect, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetScissorRect", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetSoftwareVertexProcessing(
        IDirect3DDevice9* self, BOOL softwareProcessing)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceSetSoftwareVertexProcessing
            ? g_realDeviceSetSoftwareVertexProcessing(self, softwareProcessing)
            : D3DERR_INVALIDCALL;
        Log(
            "D3D9_SOFTWARE_VERTEX_PROCESSING requested=%u hr=0x%08lX",
            softwareProcessing ? 1U : 0U, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::SetSoftwareVertexProcessing", callerAddress, hr);
        return hr;
    }

    BOOL WINAPI HookDeviceGetSoftwareVertexProcessing(IDirect3DDevice9* self)
    {
        const BOOL enabled = g_realDeviceGetSoftwareVertexProcessing
            ? g_realDeviceGetSoftwareVertexProcessing(self) : FALSE;
        Log("D3D9_SOFTWARE_VERTEX_PROCESSING_CURRENT enabled=%u", enabled ? 1U : 0U);
        return enabled;
    }

    HRESULT WINAPI HookDeviceEvictManagedResources(IDirect3DDevice9* self)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceEvictManagedResources
            ? g_realDeviceEvictManagedResources(self) : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::EvictManagedResources", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetDirect3D(IDirect3DDevice9* self, IDirect3D9** d3d)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetDirect3D
            ? g_realDeviceGetDirect3D(self, d3d) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log("D3D9_DEVICE_QUERY seq=%ld api=GetDirect3D output=%p hr=0x%08lX",
                sequence, d3d, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetDirect3D", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetCreationParameters(
        IDirect3DDevice9* self, D3DDEVICE_CREATION_PARAMETERS* parameters)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetCreationParameters
            ? g_realDeviceGetCreationParameters(self, parameters) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log("D3D9_DEVICE_QUERY seq=%ld api=GetCreationParameters output=%p hr=0x%08lX",
                sequence, parameters, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::GetCreationParameters", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateAdditionalSwapChain(
        IDirect3DDevice9* self,
        D3DPRESENT_PARAMETERS* parameters,
        IDirect3DSwapChain9** swapChain)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateAdditionalSwapChain
            ? g_realDeviceCreateAdditionalSwapChain(self, parameters, swapChain)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=CreateAdditionalSwapChain "
                "width=%u height=%u format=%u windowed=%u output=%p hr=0x%08lX",
                sequence,
                parameters ? parameters->BackBufferWidth : 0,
                parameters ? parameters->BackBufferHeight : 0,
                parameters ? static_cast<unsigned>(parameters->BackBufferFormat) : 0,
                parameters ? parameters->Windowed : 0,
                swapChain, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::CreateAdditionalSwapChain", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetSwapChain(
        IDirect3DDevice9* self, UINT index, IDirect3DSwapChain9** swapChain)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetSwapChain
            ? g_realDeviceGetSwapChain(self, index, swapChain) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetSwapChain index=%u output=%p hr=0x%08lX",
                sequence, index, swapChain, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetSwapChain", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetRasterStatus(
        IDirect3DDevice9* self, UINT swapChain, D3DRASTER_STATUS* rasterStatus)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceGetRasterStatus
            ? g_realDeviceGetRasterStatus(self, swapChain, rasterStatus)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=GetRasterStatus swap_chain=%u "
                "output=%p hr=0x%08lX",
                sequence, swapChain, rasterStatus, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::GetRasterStatus", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetDialogBoxMode(IDirect3DDevice9* self, BOOL enabled)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceSetDialogBoxMode
            ? g_realDeviceSetDialogBoxMode(self, enabled) : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::SetDialogBoxMode", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceValidateDevice(IDirect3DDevice9* self, DWORD* passes)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceValidateDevice
            ? g_realDeviceValidateDevice(self, passes) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=ValidateDevice passes_out=%p hr=0x%08lX",
                sequence, passes, static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::ValidateDevice", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceProcessVertices(
        IDirect3DDevice9* self,
        UINT sourceStart,
        UINT destinationIndex,
        UINT vertexCount,
        IDirect3DVertexBuffer9* destinationBuffer,
        IDirect3DVertexDeclaration9* declaration,
        DWORD flags)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceProcessVertices
            ? g_realDeviceProcessVertices(
                self, sourceStart, destinationIndex, vertexCount,
                destinationBuffer, declaration, flags)
            : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=ProcessVertices source_start=%u "
                "destination_index=%u vertex_count=%u destination_buffer=%p "
                "declaration=%p flags=0x%08lX hr=0x%08lX",
                sequence, sourceStart, destinationIndex, vertexCount,
                destinationBuffer, declaration, static_cast<unsigned long>(flags),
                static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::ProcessVertices", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateQuery(
        IDirect3DDevice9* self, D3DQUERYTYPE type, IDirect3DQuery9** query)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateQuery
            ? g_realDeviceCreateQuery(self, type, query) : D3DERR_INVALIDCALL;
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
            Log(
                "D3D9_DEVICE_QUERY seq=%ld api=CreateQuery type=%u output=%p hr=0x%08lX",
                sequence, static_cast<unsigned>(type), query,
                static_cast<unsigned long>(hr));
        TraceD3D9ApiFailure("IDirect3DDevice9::CreateQuery", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceBeginScene(IDirect3DDevice9* self)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_sceneApiLogCount);
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_ENTER seq=%ld api=BeginScene caller=0x%08lX "
                "caller_rva=0x%08lX thread=%lu",
                sequence,
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(GetCurrentThreadId()));
        }

        const HRESULT hr = g_realDeviceBeginScene
            ? g_realDeviceBeginScene(self)
            : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::BeginScene", callerAddress, hr);

        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_RETURN seq=%ld api=BeginScene hr=0x%08lX",
                sequence,
                static_cast<unsigned long>(hr));
        }
        return hr;
    }

    HRESULT WINAPI HookDeviceEndScene(IDirect3DDevice9* self)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_sceneApiLogCount);
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_ENTER seq=%ld api=EndScene caller=0x%08lX "
                "caller_rva=0x%08lX thread=%lu",
                sequence,
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(GetCurrentThreadId()));
        }

        const HRESULT hr = g_realDeviceEndScene
            ? g_realDeviceEndScene(self)
            : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::EndScene", callerAddress, hr);

        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_RETURN seq=%ld api=EndScene hr=0x%08lX",
                sequence,
                static_cast<unsigned long>(hr));
        }
        return hr;
    }

    HRESULT WINAPI HookDeviceClear(
        IDirect3DDevice9* self,
        DWORD count,
        const D3DRECT* rects,
        DWORD flags,
        D3DCOLOR color,
        float z,
        DWORD stencil)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_sceneApiLogCount);
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_ENTER seq=%ld api=Clear rect_count=%lu "
                "flags=0x%08lX color=0x%08lX z=%.6f stencil=%lu "
                "caller=0x%08lX caller_rva=0x%08lX thread=%lu",
                sequence,
                static_cast<unsigned long>(count),
                static_cast<unsigned long>(flags),
                static_cast<unsigned long>(color),
                static_cast<double>(z),
                static_cast<unsigned long>(stencil),
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(GetCurrentThreadId()));
        }

        const HRESULT hr = g_realDeviceClear
            ? g_realDeviceClear(self, count, rects, flags, color, z, stencil)
            : D3DERR_INVALIDCALL;
        TraceD3D9ApiFailure("IDirect3DDevice9::Clear", callerAddress, hr);

        if (g_drawTelemetryEnabled && sequence <= kSceneApiTraceMaxRecords)
        {
            Log(
                "D3D9_SCENE_CALL_RETURN seq=%ld api=Clear hr=0x%08lX",
                sequence,
                static_cast<unsigned long>(hr));
        }
        return hr;
    }


    HRESULT WINAPI HookDeviceUpdateSurface(
        IDirect3DDevice9* self,
        IDirect3DSurface9* sourceSurface,
        const RECT* sourceRect,
        IDirect3DSurface9* destinationSurface,
        const POINT* destinationPoint)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceUpdateSurface
            ? g_realDeviceUpdateSurface(
                self, sourceSurface, sourceRect, destinationSurface, destinationPoint)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=UpdateSurface src=%p src_rect=%p "
                "dst=%p dst_point=%p hr=0x%08lX",
                sequence, sourceSurface, sourceRect, destinationSurface, destinationPoint,
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::UpdateSurface", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceUpdateTexture(
        IDirect3DDevice9* self,
        IDirect3DBaseTexture9* sourceTexture,
        IDirect3DBaseTexture9* destinationTexture)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceUpdateTexture
            ? g_realDeviceUpdateTexture(self, sourceTexture, destinationTexture)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=UpdateTexture src=%p dst=%p hr=0x%08lX",
                sequence, sourceTexture, destinationTexture, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::UpdateTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetRenderTargetData(
        IDirect3DDevice9* self,
        IDirect3DSurface9* renderTarget,
        IDirect3DSurface9* destinationSurface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetRenderTargetData
            ? g_realDeviceGetRenderTargetData(self, renderTarget, destinationSurface)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=GetRenderTargetData src=%p dst=%p hr=0x%08lX",
                sequence, renderTarget, destinationSurface, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::GetRenderTargetData", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceGetFrontBufferData(
        IDirect3DDevice9* self,
        UINT swapChain,
        IDirect3DSurface9* destinationSurface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceGetFrontBufferData
            ? g_realDeviceGetFrontBufferData(self, swapChain, destinationSurface)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=GetFrontBufferData swap_chain=%u dst=%p hr=0x%08lX",
                sequence, swapChain, destinationSurface, static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::GetFrontBufferData", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceStretchRect(
        IDirect3DDevice9* self,
        IDirect3DSurface9* sourceSurface,
        const RECT* sourceRect,
        IDirect3DSurface9* destinationSurface,
        const RECT* destinationRect,
        D3DTEXTUREFILTERTYPE filter)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceStretchRect
            ? g_realDeviceStretchRect(
                self, sourceSurface, sourceRect, destinationSurface, destinationRect, filter)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=StretchRect src=%p src_rect=%p "
                "dst=%p dst_rect=%p filter=%u hr=0x%08lX",
                sequence, sourceSurface, sourceRect, destinationSurface, destinationRect,
                static_cast<unsigned>(filter), static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::StretchRect", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceColorFill(
        IDirect3DDevice9* self,
        IDirect3DSurface9* surface,
        const RECT* rect,
        D3DCOLOR color)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceColorFill
            ? g_realDeviceColorFill(self, surface, rect, color)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=ColorFill surface=%p rect=%p "
                "color=0x%08lX hr=0x%08lX",
                sequence, surface, rect, static_cast<unsigned long>(color),
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("IDirect3DDevice9::ColorFill", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateOffscreenPlainSurface(
        IDirect3DDevice9* self,
        UINT width,
        UINT height,
        D3DFORMAT format,
        D3DPOOL pool,
        IDirect3DSurface9** surface,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG sequence = InterlockedIncrement(&g_resourceTransferLogCount);
        const HRESULT hr = g_realDeviceCreateOffscreenPlainSurface
            ? g_realDeviceCreateOffscreenPlainSurface(
                self, width, height, format, pool, surface, sharedHandle)
            : D3DERR_INVALIDCALL;
        if (g_drawTelemetryEnabled && sequence <= kResourceTransferTraceMaxRecords)
        {
            Log(
                "D3D9_RESOURCE_TRANSFER seq=%ld api=CreateOffscreenPlainSurface "
                "width=%u height=%u format=%u pool=%u surface_out=%p hr=0x%08lX",
                sequence, width, height, static_cast<unsigned>(format),
                static_cast<unsigned>(pool), surface,
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure(
            "IDirect3DDevice9::CreateOffscreenPlainSurface", callerAddress, hr);
        return hr;
    }

    LONG WINAPI LogDeviceResetExceptionFilter(EXCEPTION_POINTERS* exceptionInfo)
    {
        if (!exceptionInfo || !exceptionInfo->ExceptionRecord)
            return EXCEPTION_CONTINUE_SEARCH;

        const EXCEPTION_RECORD* record = exceptionInfo->ExceptionRecord;
        const ULONG_PTR accessType = record->NumberParameters >= 1
            ? record->ExceptionInformation[0]
            : static_cast<ULONG_PTR>(0xFFFFFFFFUL);
        const ULONG_PTR attemptedAddress = record->NumberParameters >= 2
            ? record->ExceptionInformation[1]
            : 0;
        const DWORD instructionAddress = exceptionInfo->ContextRecord
            ? exceptionInfo->ContextRecord->Eip
            : 0;

        MEMORY_BASIC_INFORMATION instructionMemory = {};
        const SIZE_T instructionQuery = record->ExceptionAddress
            ? VirtualQuery(record->ExceptionAddress, &instructionMemory, sizeof(instructionMemory))
            : 0;
        char instructionModule[MAX_PATH] = {};
        if (instructionQuery == sizeof(instructionMemory) && instructionMemory.AllocationBase)
            GetModuleFileNameA(
                static_cast<HMODULE>(instructionMemory.AllocationBase),
                instructionModule,
                static_cast<DWORD>(_countof(instructionModule)));

        MEMORY_BASIC_INFORMATION faultMemory = {};
        const SIZE_T faultQuery = attemptedAddress
            ? VirtualQuery(reinterpret_cast<LPCVOID>(attemptedAddress), &faultMemory, sizeof(faultMemory))
            : 0;

        Log(
            "DEVICE_RESET_EXCEPTION code=0x%08lX flags=0x%08lX exception_address=%p "
            "access_type=%lu attempted_address=%p eip=0x%08lX instruction_module=%s "
            "fault_query=%lu fault_region=%p fault_state=0x%08lX fault_protect=0x%08lX",
            static_cast<unsigned long>(record->ExceptionCode),
            static_cast<unsigned long>(record->ExceptionFlags),
            record->ExceptionAddress,
            static_cast<unsigned long>(accessType),
            reinterpret_cast<PVOID>(attemptedAddress),
            static_cast<unsigned long>(instructionAddress),
            instructionModule,
            static_cast<unsigned long>(faultQuery),
            faultMemory.BaseAddress,
            static_cast<unsigned long>(faultMemory.State),
            static_cast<unsigned long>(faultMemory.Protect));

        // Only recover from access violations raised while forwarding Reset.
        // Other structured exceptions continue to the process's normal handler.
        return record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
            ? EXCEPTION_EXECUTE_HANDLER
            : EXCEPTION_CONTINUE_SEARCH;
    }

    BOOL TryBypassStartupWindowedReset(
        IDirect3DDevice9* self,
        D3DPRESENT_PARAMETERS* parameters,
        DWORD callerRva,
        DWORD threadId,
        LONG sequence,
        LONG* bypassOrdinal)
    {
        if (bypassOrdinal)
            *bypassOrdinal = 0;
        if (!g_bypassInitialWindowedResetsEnabled ||
            !g_forceWindowedCreateDeviceEnabled || !self || !parameters ||
            callerRva == 0xFFFFFFFFUL)
            return FALSE;

        const PVOID startupDevice =
            InterlockedCompareExchangePointer(&g_startupWindowedDevice, NULL, NULL);
        if (startupDevice != self ||
            threadId != static_cast<DWORD>(
                InterlockedCompareExchange(&g_startupWindowedCreateThreadId, 0, 0)))
            return FALSE;

        const DWORD createTick = static_cast<DWORD>(
            InterlockedCompareExchange(&g_startupWindowedCreateTick, 0, 0));
        const DWORD ageMs = GetTickCount() - createTick;
        if (ageMs > 30000)
            return FALSE;

        const D3DPRESENT_PARAMETERS startupParameters =
            g_startupWindowedPresentParameters;
        if (!startupParameters.Windowed ||
            startupParameters.BackBufferWidth != g_forcedWindowedBackBufferWidth ||
            startupParameters.BackBufferHeight != g_forcedWindowedBackBufferHeight ||
            !IsWindow(startupParameters.hDeviceWindow))
            return FALSE;

        const LONG ordinal = InterlockedIncrement(&g_startupWindowedResetBypassCount);
        if (ordinal > 2)
            return FALSE;

        const D3DPRESENT_PARAMETERS requestedParameters = *parameters;
        const BOOL invariantFieldsMatch =
            requestedParameters.BackBufferFormat == startupParameters.BackBufferFormat &&
            requestedParameters.BackBufferCount == startupParameters.BackBufferCount &&
            requestedParameters.MultiSampleType == startupParameters.MultiSampleType &&
            requestedParameters.MultiSampleQuality == startupParameters.MultiSampleQuality &&
            requestedParameters.SwapEffect == startupParameters.SwapEffect &&
            requestedParameters.hDeviceWindow == startupParameters.hDeviceWindow &&
            requestedParameters.EnableAutoDepthStencil == startupParameters.EnableAutoDepthStencil &&
            requestedParameters.AutoDepthStencilFormat == startupParameters.AutoDepthStencilFormat &&
            requestedParameters.Flags == startupParameters.Flags &&
            requestedParameters.PresentationInterval == startupParameters.PresentationInterval;
        const BOOL expectedRequest = ordinal == 1
            ? (requestedParameters.BackBufferWidth == startupParameters.BackBufferWidth &&
               requestedParameters.BackBufferHeight == startupParameters.BackBufferHeight &&
               requestedParameters.Windowed == startupParameters.Windowed &&
               requestedParameters.FullScreen_RefreshRateInHz ==
                   startupParameters.FullScreen_RefreshRateInHz)
            : (requestedParameters.BackBufferWidth == 640 &&
               requestedParameters.BackBufferHeight == 480 &&
               !requestedParameters.Windowed &&
               requestedParameters.FullScreen_RefreshRateInHz == 60);
        if (!invariantFieldsMatch || !expectedRequest)
        {
            InterlockedExchange(&g_startupWindowedResetBypassCount, 2);
            Log(
                "DEVICE_RESET_STARTUP_BYPASS_REJECTED seq=%ld ordinal=%ld "
                "reason=unexpected_presentation_parameters invariant_match=%u "
                "requested_width=%u requested_height=%u requested_windowed=%u "
                "requested_refresh=%u",
                sequence, ordinal, invariantFieldsMatch ? 1U : 0U,
                requestedParameters.BackBufferWidth,
                requestedParameters.BackBufferHeight,
                requestedParameters.Windowed ? 1U : 0U,
                requestedParameters.FullScreen_RefreshRateInHz);
            return FALSE;
        }

        // The device was just created successfully, on this same thread, and
        // the startup Reset is being virtualized rather than performed. Do not
        // call driver entry points or mutate device state here: on the target
        // Intel D3D9 driver either probe can fault, and a no-op Reset must keep
        // the already initialized viewport and other state untouched.
        Log(
            "DEVICE_RESET_STARTUP_BYPASS_STATE_PRESERVED seq=%ld ordinal=%ld "
            "cooperative_probe=skipped viewport_mutation=skipped "
            "reason=fresh_device_no_reset_state_change",
            sequence, ordinal);

        *parameters = startupParameters;
        if (bypassOrdinal)
            *bypassOrdinal = ordinal;
        Log(
            "DEVICE_RESET_STARTUP_BYPASS seq=%ld ordinal=%ld age_ms=%lu "
            "requested_width=%u requested_height=%u requested_windowed=%u "
            "requested_refresh=%u effective_width=%u effective_height=%u "
            "effective_windowed=%u effective_refresh=%u device=%p thread=%lu "
            "policy=preserve_initial_windowed_device state_mutation=none",
            sequence, ordinal, static_cast<unsigned long>(ageMs),
            requestedParameters.BackBufferWidth,
            requestedParameters.BackBufferHeight,
            requestedParameters.Windowed ? 1U : 0U,
            requestedParameters.FullScreen_RefreshRateInHz,
            startupParameters.BackBufferWidth,
            startupParameters.BackBufferHeight,
            startupParameters.Windowed ? 1U : 0U,
            startupParameters.FullScreen_RefreshRateInHz,
            self, static_cast<unsigned long>(threadId));
        return TRUE;
    }

    HRESULT WINAPI HookDeviceReset(
        IDirect3DDevice9* self,
        D3DPRESENT_PARAMETERS* parameters)
    {
        const void* callerAddress = _ReturnAddress();
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        const DWORD threadId = GetCurrentThreadId();
        DWORD resetWindowProcessId = 0;
        const HWND resetWindow = parameters ? parameters->hDeviceWindow : NULL;
        const DWORD resetWindowThreadId = IsWindow(resetWindow)
            ? GetWindowThreadProcessId(resetWindow, &resetWindowProcessId)
            : 0;
        const BOOL sameWindowThread =
            resetWindowThreadId != 0 && resetWindowThreadId == threadId;
        const LONG sequence = InterlockedIncrement(&g_resetApiLogCount);
        LARGE_INTEGER resetStart = {};
        const BOOL haveResetStart = QueryPerformanceCounter(&resetStart);
        const BOOL traceReset = sequence <= kResetApiTraceMaxRecords;
        // Snapshot and validate the saved original Reset target before calling
        // through it. A non-null pointer is not necessarily a valid function.
        const DeviceResetFn realReset = g_realDeviceReset;
        const PVOID resetTargetAddress = reinterpret_cast<PVOID>(realReset);
        MEMORY_BASIC_INFORMATION resetTargetMemory = {};
        const SIZE_T resetTargetQueryBytes = resetTargetAddress
            ? VirtualQuery(resetTargetAddress, &resetTargetMemory, sizeof(resetTargetMemory))
            : 0;
        const DWORD resetTargetProtection = resetTargetMemory.Protect & 0xFF;
        const BOOL resetTargetExecutable =
            resetTargetQueryBytes == sizeof(resetTargetMemory) &&
            resetTargetMemory.State == MEM_COMMIT &&
            (resetTargetMemory.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0 &&
            (resetTargetProtection == PAGE_EXECUTE ||
             resetTargetProtection == PAGE_EXECUTE_READ ||
             resetTargetProtection == PAGE_EXECUTE_READWRITE ||
             resetTargetProtection == PAGE_EXECUTE_WRITECOPY) &&
            resetTargetAddress != reinterpret_cast<PVOID>(HookDeviceReset);

        InterlockedExchange(&g_resetThreadId, static_cast<LONG>(threadId));
        InterlockedExchange(&g_resetInProgress, 1);
        if (traceReset)
        {
            Log(
                "DEVICE_RESET_REQUEST seq=%ld device=%p width=%u height=%u format=%u count=%u "
                "multisample=%u multisample_quality=%lu swap_effect=%u windowed=%u "
                "auto_depth=%u depth_format=%u flags=0x%08lX refresh=%u interval=0x%08lX "
                "window=%p window_thread_id=%lu window_process_id=%lu same_window_thread=%u "
                "caller=0x%08lX caller_rva=0x%08lX thread=%lu",
                sequence, self,
                parameters ? parameters->BackBufferWidth : 0,
                parameters ? parameters->BackBufferHeight : 0,
                parameters ? static_cast<unsigned>(parameters->BackBufferFormat) : 0,
                parameters ? parameters->BackBufferCount : 0,
                parameters ? static_cast<unsigned>(parameters->MultiSampleType) : 0,
                parameters ? static_cast<unsigned long>(parameters->MultiSampleQuality) : 0,
                parameters ? static_cast<unsigned>(parameters->SwapEffect) : 0,
                parameters ? parameters->Windowed : 0,
                parameters ? parameters->EnableAutoDepthStencil : 0,
                parameters ? static_cast<unsigned>(parameters->AutoDepthStencilFormat) : 0,
                parameters ? static_cast<unsigned long>(parameters->Flags) : 0,
                parameters ? parameters->FullScreen_RefreshRateInHz : 0,
                parameters ? static_cast<unsigned long>(parameters->PresentationInterval) : 0,
                parameters ? parameters->hDeviceWindow : NULL,
                static_cast<unsigned long>(resetWindowThreadId),
                static_cast<unsigned long>(resetWindowProcessId),
                sameWindowThread ? 1U : 0U,
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(callerRva),
                static_cast<unsigned long>(threadId));
            Log(
                "DEVICE_RESET_TARGET device=%p parameters=%p original_reset=%p "
                "query_bytes=%lu region_base=%p region_size=%lu state=0x%08lX "
                "protect=0x%08lX executable=%u",
                self, parameters, resetTargetAddress,
                static_cast<unsigned long>(resetTargetQueryBytes),
                resetTargetMemory.BaseAddress,
                static_cast<unsigned long>(resetTargetMemory.RegionSize),
                static_cast<unsigned long>(resetTargetMemory.State),
                static_cast<unsigned long>(resetTargetMemory.Protect),
                resetTargetExecutable ? 1U : 0U);
            Log(
                "DEVICE_RESET_CALL_ENTER seq=%ld real_available=%u original_reset=%p "
                "target_executable=%u qpc_start=%lld thread=%lu",
                sequence, realReset ? 1U : 0U, resetTargetAddress,
                resetTargetExecutable ? 1U : 0U,
                static_cast<long long>(haveResetStart ? resetStart.QuadPart : 0),
                static_cast<unsigned long>(threadId));
        }

        LONG startupBypassOrdinal = 0;
        const BOOL startupResetBypassed = TryBypassStartupWindowedReset(
            self, parameters, callerRva, threadId, sequence,
            &startupBypassOrdinal);
        HRESULT hr = D3DERR_INVALIDCALL;
        if (startupResetBypassed)
            hr = D3D_OK;
        else if (realReset && resetTargetExecutable)
        {
            __try
            {
                hr = realReset(self, parameters);
            }
            __except (LogDeviceResetExceptionFilter(GetExceptionInformation()))
            {
                // A trapped access violation means the device reset did not
                // complete. Report device-lost so the caller can take its
                // existing lost-device path; do not pretend Reset succeeded.
                hr = D3DERR_DEVICELOST;
                Log(
                    "DEVICE_RESET_EXCEPTION_HANDLED hr=0x%08lX original_reset=%p thread=%lu",
                    static_cast<unsigned long>(hr), resetTargetAddress,
                    static_cast<unsigned long>(threadId));
            }
        }
        else
            Log(
                "DEVICE_RESET_TARGET_REJECTED original_reset=%p executable=%u "
                "query_bytes=%lu state=0x%08lX protect=0x%08lX",
                resetTargetAddress, resetTargetExecutable ? 1U : 0U,
                static_cast<unsigned long>(resetTargetQueryBytes),
                static_cast<unsigned long>(resetTargetMemory.State),
                static_cast<unsigned long>(resetTargetMemory.Protect));
        InterlockedExchange(&g_resetInProgress, 0);
        InterlockedExchange(&g_resetThreadId, 0);

        LARGE_INTEGER resetEnd = {};
        const BOOL haveResetEnd = QueryPerformanceCounter(&resetEnd);
        const LONGLONG elapsedQpcTicks =
            haveResetStart && haveResetEnd
                ? resetEnd.QuadPart - resetStart.QuadPart
                : 0;
        if (traceReset)
        {
            Log(
                "DEVICE_RESET_RESULT seq=%ld hr=0x%08lX elapsed_qpc_ticks=%lld qpc_end=%lld thread=%lu",
                sequence, static_cast<unsigned long>(hr),
                static_cast<long long>(elapsedQpcTicks),
                static_cast<long long>(haveResetEnd ? resetEnd.QuadPart : 0),
                static_cast<unsigned long>(threadId));
        }
        if (SUCCEEDED(hr))
        {
            InterlockedExchangePointer(&g_currentVertexShader, NULL);
            InterlockedExchangePointer(&g_currentPixelShader, NULL);
            InterlockedExchangePointer(&g_currentVertexDeclaration, NULL);
            InterlockedExchangePointer(&g_currentIndexBuffer, NULL);
            InterlockedExchange(&g_currentFVF, 0);
            for (DWORD target = 0; target < _countof(g_renderTargetSnapshots); ++target)
                ClearSurfaceSnapshot(&g_renderTargetSnapshots[target]);
            ClearSurfaceSnapshot(&g_depthStencilSnapshot);
            CaptureCurrentSurfaceState(self);
            CaptureCurrentViewport(self);
            InterlockedExchange64(&g_previousPresentEndQpc, 0);
            InterlockedExchange64(&g_frameDrawQpcTicks, 0);
            InterlockedExchange(&g_frameDrawCalls, 0);
            InterlockedExchange(&g_frameDrawFailures, 0);
            g_profileSampleCount = 0;
            for (DWORD stream = 0; stream < 16; ++stream)
            {
                InterlockedExchangePointer(&g_streamBuffers[stream], NULL);
                InterlockedExchange(&g_streamOffsets[stream], 0);
                InterlockedExchange(&g_streamStrides[stream], 0);
                InterlockedExchange(&g_streamFrequencies[stream], 0);
                InterlockedExchange(&g_streamKnown[stream], 0);
            }
            for (DWORD stage = 0; stage < 16; ++stage)
            {
                InterlockedExchangePointer(&g_currentTextures[stage], NULL);
                for (DWORD state = 0; state < 14; ++state)
                {
                    InterlockedExchange(&g_samplerStates[stage][state], 0);
                    InterlockedExchange(&g_samplerStateKnown[stage][state], 0);
                }
                for (DWORD state = 0; state < 64; ++state)
                {
                    InterlockedExchange(&g_textureStageStates[stage][state], 0);
                    InterlockedExchange(&g_textureStageStateKnown[stage][state], 0);
                }
            }
            for (DWORD state = 0; state < 256; ++state)
            {
                InterlockedExchange(&g_renderStates[state], 0);
                InterlockedExchange(&g_renderStateKnown[state], 0);
            }
        }
        // A Reset attempt is a conservative cache boundary even when the
        // runtime reports failure. Re-sending later state is safer than
        // trusting values across a lost-device transition.
        InvalidateRedundantStateCache(self);
        InvalidateBindingCache(self, FALSE);
        InvalidateShaderConstantCache();
        TraceD3D9ApiFailure("HookDeviceReset", callerAddress, hr);
        return hr;
    }

    double QpcTicksToMilliseconds(LONGLONG ticks)
    {
        if (ticks <= 0 || g_qpcFrequency <= 0)
            return 0.0;
        return (static_cast<double>(ticks) * 1000.0) /
            static_cast<double>(g_qpcFrequency);
    }

    void SummarizeFrameMetric(
        const LONGLONG* samples,
        LONG count,
        double* averageMs,
        double* p50Ms,
        double* p95Ms,
        double* p99Ms,
        double* maximumMs)
    {
        if (!samples || count <= 0 || count > kMaxFrameProfilerWindow ||
            !averageMs || !p50Ms || !p95Ms || !p99Ms || !maximumMs)
            return;

        LONGLONG sorted[kMaxFrameProfilerWindow] = {};
        LONGLONG total = 0;
        for (LONG i = 0; i < count; ++i)
        {
            sorted[i] = samples[i];
            total += samples[i];
        }
        std::sort(sorted, sorted + count);

        const LONG p50Index = ((count * 50 + 99) / 100) - 1;
        const LONG p95Index = ((count * 95 + 99) / 100) - 1;
        const LONG p99Index = ((count * 99 + 99) / 100) - 1;
        *averageMs = QpcTicksToMilliseconds(total / count);
        *p50Ms = QpcTicksToMilliseconds(sorted[p50Index < 0 ? 0 : p50Index]);
        *p95Ms = QpcTicksToMilliseconds(sorted[p95Index < 0 ? 0 : p95Index]);
        *p99Ms = QpcTicksToMilliseconds(sorted[p99Index < 0 ? 0 : p99Index]);
        *maximumMs = QpcTicksToMilliseconds(sorted[count - 1]);
    }

    void LogFrameProfilerWindow()
    {
        const LONG count = g_profileSampleCount;
        if (count <= 0)
            return;

        double frameAverage = 0.0, frameP50 = 0.0, frameP95 = 0.0;
        double frameP99 = 0.0, frameMaximum = 0.0;
        double presentAverage = 0.0, presentP50 = 0.0, presentP95 = 0.0;
        double presentP99 = 0.0, presentMaximum = 0.0;
        double drawAverage = 0.0, drawP50 = 0.0, drawP95 = 0.0;
        double drawP99 = 0.0, drawMaximum = 0.0;
        double otherAverage = 0.0, otherP50 = 0.0, otherP95 = 0.0;
        double otherP99 = 0.0, otherMaximum = 0.0;
        LONGLONG drawCalls = 0;
        LONGLONG drawFailures = 0;

        SummarizeFrameMetric(g_profileFrameTicks, count, &frameAverage,
            &frameP50, &frameP95, &frameP99, &frameMaximum);
        SummarizeFrameMetric(g_profilePresentTicks, count, &presentAverage,
            &presentP50, &presentP95, &presentP99, &presentMaximum);
        SummarizeFrameMetric(g_profileDrawTicks, count, &drawAverage,
            &drawP50, &drawP95, &drawP99, &drawMaximum);
        SummarizeFrameMetric(g_profileOtherTicks, count, &otherAverage,
            &otherP50, &otherP95, &otherP99, &otherMaximum);

        for (LONG i = 0; i < count; ++i)
        {
            drawCalls += g_profileDrawCalls[i];
            drawFailures += g_profileDrawFailures[i];
        }

        Log(
            "FRAME_PROFILE_WINDOW samples=%ld target_30fps_ms=33.333 "
            "avg_frame_ms=%.3f p50_frame_ms=%.3f p95_frame_ms=%.3f "
            "p99_frame_ms=%.3f max_frame_ms=%.3f "
            "avg_present_ms=%.3f p95_present_ms=%.3f "
            "avg_draw_api_ms=%.3f p95_draw_api_ms=%.3f "
            "avg_unattributed_ms=%.3f p95_unattributed_ms=%.3f "
            "avg_draw_calls=%.2f draw_failures=%lld gpu_time=not_measured",
            count,
            frameAverage, frameP50, frameP95, frameP99, frameMaximum,
            presentAverage, presentP95,
            drawAverage, drawP95,
            otherAverage, otherP95,
            static_cast<double>(drawCalls) / static_cast<double>(count),
            static_cast<long long>(drawFailures));
        g_profileSampleCount = 0;
    }

    void RecordFrameProfile(
        LONGLONG presentStartQpc,
        LONGLONG presentEndQpc,
        HRESULT presentResult)
    {
        if (!g_frameProfilerEnabled || g_qpcFrequency <= 0)
            return;

        const LONGLONG drawTicks = InterlockedExchange64(&g_frameDrawQpcTicks, 0);
        const LONG drawCalls = InterlockedExchange(&g_frameDrawCalls, 0);
        const LONG drawFailures = InterlockedExchange(&g_frameDrawFailures, 0);

        if (FAILED(presentResult))
        {
            InterlockedExchange64(&g_previousPresentEndQpc, 0);
            g_profileSampleCount = 0;
            Log("FRAME_PROFILE_DISCONTINUITY reason=present_failed hr=0x%08lX",
                static_cast<unsigned long>(presentResult));
            return;
        }

        const LONGLONG previousEnd =
            InterlockedExchange64(&g_previousPresentEndQpc, presentEndQpc);
        if (previousEnd <= 0 || presentEndQpc <= previousEnd ||
            presentStartQpc < previousEnd)
            return;

        const LONGLONG frameTicks = presentEndQpc - previousEnd;
        const LONGLONG presentTicks = presentEndQpc - presentStartQpc;
        const LONGLONG safeDrawTicks = drawTicks > 0 ? drawTicks : 0;
        const LONGLONG occupiedTicks = presentTicks + safeDrawTicks;
        const LONGLONG otherTicks =
            frameTicks > occupiedTicks ? frameTicks - occupiedTicks : 0;

        if (g_profileSampleCount >= kMaxFrameProfilerWindow)
            g_profileSampleCount = 0;
        const LONG index = g_profileSampleCount++;
        g_profileFrameTicks[index] = frameTicks;
        g_profilePresentTicks[index] = presentTicks;
        g_profileDrawTicks[index] = safeDrawTicks;
        g_profileOtherTicks[index] = otherTicks;
        g_profileDrawCalls[index] = drawCalls;
        g_profileDrawFailures[index] = drawFailures;

        if (g_profileSampleCount >= static_cast<LONG>(g_frameProfilerWindowFrames))
            LogFrameProfilerWindow();
    }

    BOOL BeginDrawTiming(LARGE_INTEGER* start)
    {
        return g_frameProfilerEnabled && start &&
            QueryPerformanceCounter(start) ? TRUE : FALSE;
    }

    void EndDrawTiming(BOOL started, const LARGE_INTEGER* start, HRESULT drawResult)
    {
        if (!started || !start)
            return;

        LARGE_INTEGER end = {};
        if (!QueryPerformanceCounter(&end) || end.QuadPart < start->QuadPart)
            return;

        InterlockedExchangeAdd64(&g_frameDrawQpcTicks, end.QuadPart - start->QuadPart);
        InterlockedIncrement(&g_frameDrawCalls);
        if (FAILED(drawResult))
            InterlockedIncrement(&g_frameDrawFailures);
    }

    void RecordBindingCacheWindow(IDirect3DDevice9* self)
    {
        if (!g_bindingCacheEnabled || g_bindingCacheDevice != self)
            return;

        const LONG frames = InterlockedIncrement(&g_bindingCacheWindowFrameCount);
        if (frames < static_cast<LONG>(g_stateCacheReportFrames))
            return;

        InterlockedExchange(&g_bindingCacheWindowFrameCount, 0);
        const LONG textureForwarded = InterlockedExchange(&g_bindingCacheForwarded[0], 0);
        const LONG textureSkipped = InterlockedExchange(&g_bindingCacheSkipped[0], 0);
        const LONG streamForwarded = InterlockedExchange(&g_bindingCacheForwarded[1], 0);
        const LONG streamSkipped = InterlockedExchange(&g_bindingCacheSkipped[1], 0);
        const LONG indexForwarded = InterlockedExchange(&g_bindingCacheForwarded[2], 0);
        const LONG indexSkipped = InterlockedExchange(&g_bindingCacheSkipped[2], 0);
        const LONG vertexShaderForwarded = InterlockedExchange(&g_bindingCacheForwarded[3], 0);
        const LONG vertexShaderSkipped = InterlockedExchange(&g_bindingCacheSkipped[3], 0);
        const LONG pixelShaderForwarded = InterlockedExchange(&g_bindingCacheForwarded[4], 0);
        const LONG pixelShaderSkipped = InterlockedExchange(&g_bindingCacheSkipped[4], 0);
        const LONG vertexFormatForwarded = InterlockedExchange(&g_bindingCacheForwarded[5], 0);
        const LONG vertexFormatSkipped = InterlockedExchange(&g_bindingCacheSkipped[5], 0);
        const LONG streamFrequencyForwarded = InterlockedExchange(&g_bindingCacheForwarded[6], 0);
        const LONG streamFrequencySkipped = InterlockedExchange(&g_bindingCacheSkipped[6], 0);
        const LONG viewportForwarded = InterlockedExchange(&g_bindingCacheForwarded[7], 0);
        const LONG viewportSkipped = InterlockedExchange(&g_bindingCacheSkipped[7], 0);
        Log(
            "D3D9_BINDING_CACHE_WINDOW frames=%ld texture_forwarded=%ld texture_skipped=%ld "
            "stream_forwarded=%ld stream_skipped=%ld index_forwarded=%ld index_skipped=%ld "
            "vs_forwarded=%ld vs_skipped=%ld ps_forwarded=%ld ps_skipped=%ld "
            "vertex_format_forwarded=%ld vertex_format_skipped=%ld "
            "stream_freq_forwarded=%ld stream_freq_skipped=%ld "
            "viewport_forwarded=%ld viewport_skipped=%ld",
            frames, textureForwarded, textureSkipped,
            streamForwarded, streamSkipped, indexForwarded, indexSkipped,
            vertexShaderForwarded, vertexShaderSkipped,
            pixelShaderForwarded, pixelShaderSkipped,
            vertexFormatForwarded, vertexFormatSkipped,
            streamFrequencyForwarded, streamFrequencySkipped,
            viewportForwarded, viewportSkipped);
    }

    HRESULT WINAPI HookDevicePresent(
        IDirect3DDevice9* self,
        const RECT* source,
        const RECT* destination,
        HWND overrideWindow,
        const RGNDATA* dirtyRegion)
    {
        const void* callerAddress = _ReturnAddress();
        const DWORD callerRva = GetMainExecutableRva(callerAddress);
        const LONG sequence = InterlockedIncrement(&g_presentApiLogCount);
        const BOOL tracePresent =
            g_drawTelemetryEnabled &&
            sequence <= kPresentApiTraceMaxRecords &&
            sequence <= static_cast<LONG>(g_drawTelemetryMaxCalls);
        LARGE_INTEGER presentStart = {};
        const BOOL havePresentStart =
            (g_frameProfilerEnabled || tracePresent) &&
            QueryPerformanceCounter(&presentStart);
        const BOOL profilePresent = g_frameProfilerEnabled && havePresentStart;

        if (tracePresent)
        {
            Log(
                "DEVICE_PRESENT_CALL_ENTER seq=%ld device=%p frame=%ld source=%p destination=%p "
                "window=%p dirty=%p caller=0x%08lX caller_rva=0x%08lX qpc_start=%lld thread=%lu",
                sequence, self, InterlockedCompareExchange(&g_presentFrameIndex, 0, 0),
                source, destination, overrideWindow, dirtyRegion,
                static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(callerAddress)),
                static_cast<unsigned long>(callerRva),
                static_cast<long long>(havePresentStart ? presentStart.QuadPart : 0),
                static_cast<unsigned long>(GetCurrentThreadId()));
        }

        const HRESULT hr = g_realDevicePresent
            ? g_realDevicePresent(self, source, destination, overrideWindow, dirtyRegion)
            : D3DERR_INVALIDCALL;

        LARGE_INTEGER presentEnd = {};
        const BOOL havePresentEnd =
            (g_frameProfilerEnabled || tracePresent) &&
            QueryPerformanceCounter(&presentEnd);
        if (tracePresent)
        {
            const LONGLONG elapsedQpcTicks = havePresentStart && havePresentEnd
                ? presentEnd.QuadPart - presentStart.QuadPart
                : 0;
            Log(
                "DEVICE_PRESENT_CALL_RETURN seq=%ld hr=0x%08lX elapsed_qpc_ticks=%lld "
                "qpc_end=%lld frame=%ld thread=%lu",
                sequence, static_cast<unsigned long>(hr),
                static_cast<long long>(elapsedQpcTicks),
                static_cast<long long>(havePresentEnd ? presentEnd.QuadPart : 0),
                InterlockedCompareExchange(&g_presentFrameIndex, 0, 0),
                static_cast<unsigned long>(GetCurrentThreadId()));
        }

        if (profilePresent && havePresentEnd)
            RecordFrameProfile(presentStart.QuadPart, presentEnd.QuadPart, hr);

        if (FAILED(hr))
        {
            InvalidateRedundantStateCache(self);
            InvalidateBindingCache(self, FALSE);
            InvalidateShaderConstantCache();
            Log("DEVICE_PRESENT_FAILED hr=0x%08lX", static_cast<unsigned long>(hr));
        }
        else
        {
            RecordRedundantStateCacheWindow(self);
            RecordBindingCacheWindow(self);
            RecordShaderConstantCacheWindow(self);
            if (g_drawTelemetryEnabled || g_frameProfilerEnabled)
                InterlockedIncrement(&g_presentFrameIndex);
        }

        TraceD3D9ApiFailure("HookDevicePresent", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateRenderTarget(
        IDirect3DDevice9* self,
        UINT width,
        UINT height,
        D3DFORMAT format,
        D3DMULTISAMPLE_TYPE multisample,
        DWORD quality,
        BOOL lockable,
        IDirect3DSurface9** surface,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateRenderTarget
            ? g_realDeviceCreateRenderTarget(
                self, width, height, format, multisample,
                quality, lockable, surface, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_renderTargetLogCount) <= 256)
        {
            Log(
                "CREATE_RENDER_TARGET width=%u height=%u format=%u "
                "multisample=%u quality=%lu lockable=%u hr=0x%08lX",
                width, height, static_cast<unsigned>(format),
                static_cast<unsigned>(multisample),
                static_cast<unsigned long>(quality),
                lockable ? 1 : 0,
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("HookDeviceCreateRenderTarget", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateDepthStencilSurface(
        IDirect3DDevice9* self,
        UINT width,
        UINT height,
        D3DFORMAT format,
        D3DMULTISAMPLE_TYPE multisample,
        DWORD quality,
        BOOL discard,
        IDirect3DSurface9** surface,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateDepthStencilSurface
            ? g_realDeviceCreateDepthStencilSurface(
                self, width, height, format, multisample,
                quality, discard, surface, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_depthTargetCreateLogCount) <= 256)
        {
            Log(
                "CREATE_DEPTH_STENCIL_SURFACE width=%u height=%u format=%u "
                "multisample=%u quality=%lu discard=%u hr=0x%08lX",
                width, height, static_cast<unsigned>(format),
                static_cast<unsigned>(multisample),
                static_cast<unsigned long>(quality),
                discard ? 1 : 0,
                static_cast<unsigned long>(hr));
        }
        TraceD3D9ApiFailure("HookDeviceCreateDepthStencilSurface", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetDepthStencilSurface(
        IDirect3DDevice9* self,
        IDirect3DSurface9* surface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG logSequence = InterlockedIncrement(&g_setDepthTargetLogCount);
        D3DSURFACE_DESC desc = {};
        BOOL hasDescription = FALSE;
        if (surface && (g_drawTelemetryEnabled || logSequence <= 512))
            hasDescription = SUCCEEDED(surface->GetDesc(&desc));

        const HRESULT hr = g_realDeviceSetDepthStencilSurface
            ? g_realDeviceSetDepthStencilSurface(self, surface)
            : D3DERR_INVALIDCALL;

        if (SUCCEEDED(hr) && g_drawTelemetryEnabled)
            UpdateSurfaceSnapshot(
                &g_depthStencilSnapshot,
                surface,
                hasDescription ? &desc : NULL);

        if (logSequence <= 512)
        {
            if (surface && hasDescription)
            {
                Log(
                    "SET_DEPTH_STENCIL_SURFACE object=%p width=%u height=%u "
                    "format=%u type=%u usage=0x%08lX pool=%u multisample=%u "
                    "quality=%lu hr=0x%08lX",
                    surface,
                    desc.Width,
                    desc.Height,
                    static_cast<unsigned>(desc.Format),
                    static_cast<unsigned>(desc.Type),
                    static_cast<unsigned long>(desc.Usage),
                    static_cast<unsigned>(desc.Pool),
                    static_cast<unsigned>(desc.MultiSampleType),
                    static_cast<unsigned long>(desc.MultiSampleQuality),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "SET_DEPTH_STENCIL_SURFACE object=%p desc_available=%u hr=0x%08lX",
                    surface,
                    hasDescription ? 1 : 0,
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceSetDepthStencilSurface", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetViewport(
        IDirect3DDevice9* self,
        const D3DVIEWPORT9* viewport)
    {
        const void* callerAddress = _ReturnAddress();
        D3DVIEWPORT9 requestedViewport = {};
        BOOL readable = FALSE;
        if (viewport)
        {
            __try
            {
                CopyMemory(&requestedViewport, viewport, sizeof(requestedViewport));
                readable = TRUE;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                readable = FALSE;
            }
        }

        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (g_bindingCacheEnabled && viewport && readable &&
            BindingCacheThreadAllowed(self))
        {
            const BOOL identical =
                InterlockedCompareExchange(&g_viewportBindingKnown, 0, 0) != 0 &&
                memcmp(&g_cachedViewport, &requestedViewport, sizeof(D3DVIEWPORT9)) == 0;
            if (identical)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[7]);
            }
            else
            {
                hr = g_realDeviceSetViewport
                    ? g_realDeviceSetViewport(self, viewport)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    CopyMemory(&g_cachedViewport, &requestedViewport, sizeof(D3DVIEWPORT9));
                    InterlockedExchange(&g_viewportBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[7]);
                }
                else
                {
                    InterlockedExchange(&g_viewportBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetViewport
                ? g_realDeviceSetViewport(self, viewport)
                : D3DERR_INVALIDCALL;
            if (g_bindingCacheEnabled && (!viewport || !readable))
                InterlockedExchange(&g_viewportBindingKnown, 0);
        }

        if (g_drawTelemetryEnabled)
        {
            if (SUCCEEDED(hr) && readable)
                UpdateObservedViewportSnapshot(&requestedViewport);
            else
                ClearObservedViewportSnapshot();

            if (InterlockedIncrement(&g_viewportLogCount) <= 4096)
            {
                if (readable)
                {
                    Log(
                        "SET_VIEWPORT x=%lu y=%lu width=%lu height=%lu min_z=%.6f max_z=%.6f hr=0x%08lX cached=%u",
                        static_cast<unsigned long>(requestedViewport.X),
                        static_cast<unsigned long>(requestedViewport.Y),
                        static_cast<unsigned long>(requestedViewport.Width),
                        static_cast<unsigned long>(requestedViewport.Height),
                        static_cast<double>(requestedViewport.MinZ),
                        static_cast<double>(requestedViewport.MaxZ),
                        static_cast<unsigned long>(hr),
                        skipped ? 1 : 0);
                }
                else
                {
                    Log("SET_VIEWPORT unreadable=1 hr=0x%08lX cached=0",
                        static_cast<unsigned long>(hr));
                }
            }
        }
        TraceD3D9ApiFailure("HookDeviceSetViewport", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetRenderTarget(
        IDirect3DDevice9* self,
        DWORD index,
        IDirect3DSurface9* surface)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG logSequence = InterlockedIncrement(&g_setRenderTargetLogCount);
        D3DSURFACE_DESC desc = {};
        BOOL hasDescription = FALSE;
        if (surface && (g_drawTelemetryEnabled || logSequence <= 512))
            hasDescription = SUCCEEDED(surface->GetDesc(&desc));

        const HRESULT hr = g_realDeviceSetRenderTarget
            ? g_realDeviceSetRenderTarget(self, index, surface)
            : D3DERR_INVALIDCALL;

        // SetRenderTarget resets the viewport to the full target extent;
        // discard the viewport shadow before any later duplicate check.
        if (SUCCEEDED(hr) && index == 0 && g_bindingCacheEnabled)
            InterlockedExchange(&g_viewportBindingKnown, 0);
        if (SUCCEEDED(hr) && index == 0 && g_drawTelemetryEnabled)
            CaptureCurrentViewport(self);

        if (SUCCEEDED(hr) && g_drawTelemetryEnabled &&
            index < _countof(g_renderTargetSnapshots))
        {
            UpdateSurfaceSnapshot(
                &g_renderTargetSnapshots[index],
                surface,
                hasDescription ? &desc : NULL);
        }

        if (logSequence <= 512)
        {
            if (surface && hasDescription)
            {
                Log(
                    "SET_RENDER_TARGET index=%lu object=%p width=%u height=%u "
                    "format=%u type=%u usage=0x%08lX pool=%u multisample=%u "
                    "quality=%lu hr=0x%08lX",
                    static_cast<unsigned long>(index),
                    surface,
                    desc.Width,
                    desc.Height,
                    static_cast<unsigned>(desc.Format),
                    static_cast<unsigned>(desc.Type),
                    static_cast<unsigned long>(desc.Usage),
                    static_cast<unsigned>(desc.Pool),
                    static_cast<unsigned>(desc.MultiSampleType),
                    static_cast<unsigned long>(desc.MultiSampleQuality),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "SET_RENDER_TARGET index=%lu object=%p desc_available=%u hr=0x%08lX",
                    static_cast<unsigned long>(index),
                    surface,
                    hasDescription ? 1 : 0,
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceSetRenderTarget", callerAddress, hr);
        return hr;
    }

    void LogShaderObject(
        const char* stage,
        BOOL pixelStage,
        const DWORD* function,
        HRESULT result,
        const void* shaderObject)
    {
        if (!g_drawTelemetryEnabled && !g_captureShaderBytecode)
            return;

        DWORD versionToken = 0;
        DWORD byteCount = 0;
        unsigned __int64 hash = 0;
        if (GetShaderBytecodeInfo(
            function, pixelStage, &versionToken, &byteCount, &hash))
        {
            const unsigned major = (versionToken >> 8) & 0xFF;
            const unsigned minor = versionToken & 0xFF;
            Log(
                "SHADER_OBJECT_CREATED stage=%s object=%p profile=%s_%u_%u "
                "bytes=%lu hash=%016llX hr=0x%08lX",
                stage,
                shaderObject,
                stage,
                major,
                minor,
                static_cast<unsigned long>(byteCount),
                hash,
                static_cast<unsigned long>(result));
        }
        else
        {
            Log(
                "SHADER_OBJECT_CREATED stage=%s object=%p profile=unparsed hr=0x%08lX",
                stage, shaderObject, static_cast<unsigned long>(result));
        }
    }

    bool LoadConfiguredVS2Fallback(
        unsigned __int64 sourceHash,
        BYTE** fallbackBytes,
        DWORD* fallbackByteCount,
        wchar_t* resolvedPath,
        DWORD resolvedPathCount);

    HRESULT WINAPI HookDeviceCreateVertexShader(
        IDirect3DDevice9* self,
        const DWORD* function,
        IDirect3DVertexShader9** shader)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG shaderCreateSequence =
            InterlockedIncrement(&g_shaderCreateTelemetrySequence);
        HRESULT hr = D3DERR_INVALIDCALL;
        BOOL fallbackUsed = FALSE;
        BYTE* fallbackBytes = NULL;
        DWORD fallbackByteCount = 0;
        DWORD sourceVersion = 0;
        DWORD sourceByteCount = 0;
        unsigned __int64 sourceHash = 0;
        BOOL fallbackObjectLogged = FALSE;
        wchar_t fallbackPath[MAX_PATH] = {};

        const bool validSource = GetShaderBytecodeInfo(
            function, FALSE, &sourceVersion, &sourceByteCount, &sourceHash);
        if (g_realDeviceCreateVertexShader &&
            g_shaderFallbacksEnabled &&
            validSource &&
            sourceVersion == 0xFFFE0300UL &&
            LoadConfiguredVS2Fallback(
                sourceHash,
                &fallbackBytes,
                &fallbackByteCount,
                fallbackPath,
                _countof(fallbackPath)))
        {
            Log(
                "VERTEX_SHADER_FALLBACK_ATTEMPT source_hash=%016llX source_bytes=%lu "
                "fallback_bytes=%lu path=%ls",
                sourceHash,
                static_cast<unsigned long>(sourceByteCount),
                static_cast<unsigned long>(fallbackByteCount),
                fallbackPath);

            hr = g_realDeviceCreateVertexShader(
                self,
                reinterpret_cast<const DWORD*>(fallbackBytes),
                shader);
            if (SUCCEEDED(hr))
            {
                fallbackUsed = TRUE;
                InterlockedIncrement(&g_shaderFallbackAppliedCount);

                DWORD fallbackVersion = 0;
                DWORD fallbackActualBytes = 0;
                unsigned __int64 fallbackHash = 0;
                const DWORD* actualBytecode =
                    reinterpret_cast<const DWORD*>(fallbackBytes);
                const bool validFallback = GetShaderBytecodeInfo(
                    actualBytecode, FALSE,
                    &fallbackVersion, &fallbackActualBytes, &fallbackHash);

                Log(
                    "VERTEX_SHADER_FALLBACK_APPLIED source_hash=%016llX target_hash=%016llX "
                    "source_bytes=%lu target_bytes=%lu target_profile=vs_2_0 hr=0x%08lX",
                    sourceHash,
                    validFallback ? fallbackHash : 0ULL,
                    static_cast<unsigned long>(sourceByteCount),
                    static_cast<unsigned long>(fallbackActualBytes),
                    static_cast<unsigned long>(hr));

                if (shader && *shader)
                {
                    LogShaderObject("VS", FALSE, actualBytecode, hr, *shader);
                    Log(
                        "VERTEX_SHADER_FALLBACK_OBJECT_MAP object=%p source_hash=%016llX "
                        "target_hash=%016llX target_profile=vs_2_0",
                        *shader,
                        sourceHash,
                        validFallback ? fallbackHash : 0ULL);
                    fallbackObjectLogged = TRUE;
                }

                CaptureShaderBytecode(L"VS_FALLBACK", FALSE, actualBytecode);
            }
            else
            {
                Log(
                    "VERTEX_SHADER_FALLBACK_CREATE_FAILED source_hash=%016llX hr=0x%08lX; "
                    "retrying original bytecode",
                    sourceHash,
                    static_cast<unsigned long>(hr));
                if (shader)
                    *shader = NULL;
                hr = g_realDeviceCreateVertexShader(self, function, shader);
            }

            HeapFree(GetProcessHeap(), 0, fallbackBytes);
        }
        else
        {
            hr = g_realDeviceCreateVertexShader
                ? g_realDeviceCreateVertexShader(self, function, shader)
                : D3DERR_INVALIDCALL;
        }

        LogShaderProfile("VS", function, hr);
        if (SUCCEEDED(hr) && shader && *shader && !fallbackObjectLogged)
            LogShaderObject("VS", FALSE, function, hr, *shader);
        LogShaderCreateResult(
            shaderCreateSequence, "VS", validSource ? TRUE : FALSE,
            sourceVersion, sourceByteCount, sourceHash, callerAddress, hr,
            shader && *shader ? *shader : NULL, fallbackUsed);
        CaptureShaderBytecode(L"VS", FALSE, function);
        TraceD3D9ApiFailure("HookDeviceCreateVertexShader", callerAddress, hr);
        return hr;
    }

    bool ValidateSM20FallbackBytecode(
        const DWORD* words,
        DWORD byteCount,
        DWORD expectedVersion)
    {
        if (!words || byteCount < sizeof(DWORD) * 2 ||
            (byteCount % sizeof(DWORD)) != 0 ||
            words[0] != expectedVersion)
        {
            return false;
        }

        const DWORD wordCount = byteCount / sizeof(DWORD);
        DWORD index = 1;
        while (index < wordCount)
        {
            const DWORD instruction = words[index++];
            const DWORD opcode = instruction & 0xFFFFUL;
            if (opcode == 0xFFFFUL) // D3DSIO_END
                return index == wordCount;

            if (opcode == 0xFFFEUL) // D3DSIO_COMMENT
            {
                const DWORD commentWords = (instruction >> 16) & 0x7FFFUL;
                if (commentWords > wordCount - index)
                    return false;
                index += commentWords;
                continue;
            }

            const DWORD parameterWords = (instruction >> 24) & 0x0FUL;
            if (parameterWords > wordCount - index)
                return false;
            index += parameterWords;
        }
        return false;
    }

    bool LoadConfiguredSM20Fallback(
        const wchar_t* mappingSection,
        DWORD expectedVersion,
        unsigned __int64 sourceHash,
        BYTE** fallbackBytes,
        DWORD* fallbackByteCount,
        wchar_t* resolvedPath,
        DWORD resolvedPathCount)
    {
        if (!g_shaderFallbacksEnabled || !mappingSection || !fallbackBytes ||
            !fallbackByteCount || !resolvedPath || resolvedPathCount == 0 ||
            g_shaderFallbackIniPath[0] == L'\0')
        {
            return false;
        }

        *fallbackBytes = NULL;
        *fallbackByteCount = 0;
        resolvedPath[0] = L'\0';

        wchar_t key[32] = {};
        _snwprintf_s(
            key, _countof(key), _TRUNCATE,
            L"%016llX", sourceHash);

        wchar_t relativePath[MAX_PATH] = {};
        const DWORD copied = GetPrivateProfileStringW(
            mappingSection,
            key,
            L"",
            relativePath,
            _countof(relativePath),
            g_shaderFallbackIniPath);
        if (copied == 0)
        {
            const LONG misses = InterlockedIncrement(&g_shaderFallbackMissCount);
            if (misses <= 128)
                Log("SHADER_FALLBACK_NOT_MAPPED section=%ls source_hash=%016llX",
                    mappingSection, sourceHash);
            return false;
        }
        if (copied >= _countof(relativePath) - 1)
        {
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=map_path_too_long",
                sourceHash);
            return false;
        }

        // Only game-directory-relative paths are accepted. Reject absolute,
        // drive-qualified and parent-traversal paths from the external INI.
        if (relativePath[0] == L'\\' || relativePath[0] == L'/' ||
            wcschr(relativePath, L':') != NULL ||
            wcsstr(relativePath, L"..") != NULL)
        {
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=unsafe_relative_path",
                sourceHash);
            return false;
        }

        for (wchar_t* ch = relativePath; *ch; ++ch)
        {
            if (*ch == L'/')
                *ch = L'\\';
        }

        if (_snwprintf_s(
                resolvedPath,
                resolvedPathCount,
                _TRUNCATE,
                L"%s\\%s",
                g_gameDirectory,
                relativePath) < 0)
        {
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=path_too_long",
                sourceHash);
            return false;
        }

        HANDLE file = CreateFileW(
            resolvedPath,
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=file_open_failed error=%lu",
                sourceHash,
                static_cast<unsigned long>(GetLastError()));
            return false;
        }

        LARGE_INTEGER fileSize = {};
        if (!GetFileSizeEx(file, &fileSize) ||
            fileSize.QuadPart < sizeof(DWORD) * 2 ||
            fileSize.QuadPart > 1024 * 1024 ||
            (fileSize.QuadPart % sizeof(DWORD)) != 0)
        {
            CloseHandle(file);
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=invalid_file_size",
                sourceHash);
            return false;
        }

        const DWORD byteCount = static_cast<DWORD>(fileSize.QuadPart);
        BYTE* buffer = static_cast<BYTE*>(
            HeapAlloc(GetProcessHeap(), 0, byteCount));
        if (!buffer)
        {
            CloseHandle(file);
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=out_of_memory",
                sourceHash);
            return false;
        }

        DWORD bytesRead = 0;
        const BOOL readSucceeded =
            ReadFile(file, buffer, byteCount, &bytesRead, NULL);
        CloseHandle(file);

        if (!readSucceeded || bytesRead != byteCount ||
            !ValidateSM20FallbackBytecode(
                reinterpret_cast<const DWORD*>(buffer), byteCount, expectedVersion))
        {
            HeapFree(GetProcessHeap(), 0, buffer);
            Log(
                "SHADER_FALLBACK_REJECTED source_hash=%016llX reason=invalid_sm2_bytecode profile=0x%08lX",
                sourceHash, static_cast<unsigned long>(expectedVersion));
            return false;
        }

        *fallbackBytes = buffer;
        *fallbackByteCount = byteCount;
        return true;
    }

    bool LoadConfiguredPS2Fallback(
        unsigned __int64 sourceHash,
        BYTE** fallbackBytes,
        DWORD* fallbackByteCount,
        wchar_t* resolvedPath,
        DWORD resolvedPathCount)
    {
        return LoadConfiguredSM20Fallback(
            L"ShaderFallbacks", 0xFFFF0200UL, sourceHash,
            fallbackBytes, fallbackByteCount, resolvedPath, resolvedPathCount);
    }

    bool LoadConfiguredVS2Fallback(
        unsigned __int64 sourceHash,
        BYTE** fallbackBytes,
        DWORD* fallbackByteCount,
        wchar_t* resolvedPath,
        DWORD resolvedPathCount)
    {
        return LoadConfiguredSM20Fallback(
            L"VertexShaderFallbacks", 0xFFFE0200UL, sourceHash,
            fallbackBytes, fallbackByteCount, resolvedPath, resolvedPathCount);
    }

    HRESULT WINAPI HookDeviceCreatePixelShader(
        IDirect3DDevice9* self,
        const DWORD* function,
        IDirect3DPixelShader9** shader)
    {
        const void* callerAddress = _ReturnAddress();
        const LONG shaderCreateSequence =
            InterlockedIncrement(&g_shaderCreateTelemetrySequence);
        HRESULT hr = D3DERR_INVALIDCALL;
        BOOL fallbackUsed = FALSE;
        BYTE* fallbackBytes = NULL;
        DWORD fallbackByteCount = 0;
        DWORD sourceVersion = 0;
        DWORD sourceByteCount = 0;
        unsigned __int64 sourceHash = 0;
        BOOL fallbackObjectLogged = FALSE;
        wchar_t fallbackPath[MAX_PATH] = {};

        const bool validSource = GetShaderBytecodeInfo(
            function, TRUE, &sourceVersion, &sourceByteCount, &sourceHash);
        if (g_realDeviceCreatePixelShader &&
            g_shaderFallbacksEnabled &&
            validSource &&
            sourceVersion == 0xFFFF0300UL &&
            LoadConfiguredPS2Fallback(
                sourceHash,
                &fallbackBytes,
                &fallbackByteCount,
                fallbackPath,
                _countof(fallbackPath)))
        {
            Log(
                "SHADER_FALLBACK_ATTEMPT source_hash=%016llX source_bytes=%lu "
                "fallback_bytes=%lu path=%ls",
                sourceHash,
                static_cast<unsigned long>(sourceByteCount),
                static_cast<unsigned long>(fallbackByteCount),
                fallbackPath);

            hr = g_realDeviceCreatePixelShader(
                self,
                reinterpret_cast<const DWORD*>(fallbackBytes),
                shader);
            if (SUCCEEDED(hr))
            {
                fallbackUsed = TRUE;
                InterlockedIncrement(&g_shaderFallbackAppliedCount);

                DWORD fallbackVersion = 0;
                DWORD fallbackActualBytes = 0;
                unsigned __int64 fallbackHash = 0;
                const DWORD* actualBytecode =
                    reinterpret_cast<const DWORD*>(fallbackBytes);
                const bool validFallback = GetShaderBytecodeInfo(
                    actualBytecode, TRUE,
                    &fallbackVersion, &fallbackActualBytes, &fallbackHash);

                Log(
                    "SHADER_FALLBACK_APPLIED source_hash=%016llX target_hash=%016llX "
                    "source_bytes=%lu target_bytes=%lu target_profile=ps_2_0 hr=0x%08lX",
                    sourceHash,
                    validFallback ? fallbackHash : 0ULL,
                    static_cast<unsigned long>(sourceByteCount),
                    static_cast<unsigned long>(fallbackActualBytes),
                    static_cast<unsigned long>(hr));

                if (shader && *shader)
                {
                    LogShaderObject(
                        "PS", TRUE, actualBytecode, hr, *shader);
                    Log(
                        "SHADER_FALLBACK_OBJECT_MAP object=%p source_hash=%016llX "
                        "target_hash=%016llX target_profile=ps_2_0",
                        *shader,
                        sourceHash,
                        validFallback ? fallbackHash : 0ULL);
                    fallbackObjectLogged = TRUE;
                }

                // Preserve both the submitted source shader and the actual
                // replacement bytecode for offline inspection.
                CaptureShaderBytecode(L"PS_FALLBACK", TRUE, actualBytecode);
            }
            else
            {
                Log(
                    "SHADER_FALLBACK_CREATE_FAILED source_hash=%016llX hr=0x%08lX; "
                    "retrying original bytecode",
                    sourceHash,
                    static_cast<unsigned long>(hr));
                if (shader)
                    *shader = NULL;
                hr = g_realDeviceCreatePixelShader(self, function, shader);
            }

            HeapFree(GetProcessHeap(), 0, fallbackBytes);
        }
        else
        {
            hr = g_realDeviceCreatePixelShader
                ? g_realDeviceCreatePixelShader(self, function, shader)
                : D3DERR_INVALIDCALL;
        }

        LogShaderProfile("PS", function, hr);
        if (SUCCEEDED(hr) && shader && *shader && !fallbackObjectLogged)
            LogShaderObject("PS", TRUE, function, hr, *shader);
        LogShaderCreateResult(
            shaderCreateSequence, "PS", validSource ? TRUE : FALSE,
            sourceVersion, sourceByteCount, sourceHash, callerAddress, hr,
            shader && *shader ? *shader : NULL, fallbackUsed);
        CaptureShaderBytecode(L"PS", TRUE, function);
        TraceD3D9ApiFailure("HookDeviceCreatePixelShader", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetVertexShader(
        IDirect3DDevice9* self,
        IDirect3DVertexShader9* shader)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_vertexShaderBindingKnown, 0, 0) != 0;
            const PVOID current = InterlockedCompareExchangePointer(
                &g_currentVertexShader, NULL, NULL);
            if (known && current == shader)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[3]);
            }
            else
            {
                hr = g_realDeviceSetVertexShader
                    ? g_realDeviceSetVertexShader(self, shader)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentVertexShader, shader);
                    InterlockedExchange(&g_vertexShaderBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[3]);
                }
                else
                {
                    InterlockedExchange(&g_vertexShaderBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetVertexShader
                ? g_realDeviceSetVertexShader(self, shader)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
                InterlockedExchangePointer(&g_currentVertexShader, shader);
        }

        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_setVertexShaderLogCount) <= 2048)
        {
            Log("SET_VERTEX_SHADER object=%p hr=0x%08lX cached=%u",
                shader, static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetVertexShader", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetPixelShader(
        IDirect3DDevice9* self,
        IDirect3DPixelShader9* shader)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_pixelShaderBindingKnown, 0, 0) != 0;
            const PVOID current = InterlockedCompareExchangePointer(
                &g_currentPixelShader, NULL, NULL);
            if (known && current == shader)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[4]);
            }
            else
            {
                hr = g_realDeviceSetPixelShader
                    ? g_realDeviceSetPixelShader(self, shader)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentPixelShader, shader);
                    InterlockedExchange(&g_pixelShaderBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[4]);
                }
                else
                {
                    InterlockedExchange(&g_pixelShaderBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetPixelShader
                ? g_realDeviceSetPixelShader(self, shader)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
                InterlockedExchangePointer(&g_currentPixelShader, shader);
        }

        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_setPixelShaderLogCount) <= 2048)
        {
            Log("SET_PIXEL_SHADER object=%p hr=0x%08lX cached=%u",
                shader, static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetPixelShader", callerAddress, hr);
        return hr;
    }



#pragma pack(push, 1)
    struct ShaderConstantCaptureHeader
    {
        char magic[4];
        WORD version;
        WORD stage; // 0 = vertex shader, 1 = pixel shader
        DWORD frameIndex;
        DWORD shaderObject;
        DWORD sequence;
        DWORD startRegister;
        DWORD vectorCount;
        DWORD dataByteCount;
    };
#pragma pack(pop)

    LONG ReserveShaderConstantCaptureRecord(BOOL pixelStage)
    {
        const LONG stageIndex = pixelStage ? 1 : 0;
        const LONG stageCount = InterlockedIncrement(
            &g_shaderConstantCaptureStageCounts[stageIndex]);
        if (stageCount > static_cast<LONG>(g_captureShaderConstantMaxRecords))
        {
            InterlockedDecrement(&g_shaderConstantCaptureStageCounts[stageIndex]);
            if (InterlockedCompareExchange(
                    &g_shaderConstantCaptureLimitLogged[stageIndex], 1, 0) == 0)
            {
                Log(
                    "SHADER_CONSTANT_CAPTURE_LIMIT_REACHED stage=%s "
                    "max_records_per_stage=%lu",
                    pixelStage ? "PS" : "VS",
                    static_cast<unsigned long>(g_captureShaderConstantMaxRecords));
            }
            return 0;
        }
        return InterlockedIncrement(&g_shaderConstantCaptureCount);
    }

    void ReleaseShaderConstantCaptureRecord(BOOL pixelStage)
    {
        const LONG stageIndex = pixelStage ? 1 : 0;
        InterlockedDecrement(&g_shaderConstantCaptureStageCounts[stageIndex]);
    }

    void CaptureShaderConstantRange(
        BOOL pixelStage,
        UINT startRegister,
        const float* values,
        UINT vectorCount)
    {
        if (!g_captureShaderConstants || !values || vectorCount == 0)
            return;

        // D3D9 float shader constants are four floats per register.
        // A single call is bounded to 256 vector registers.
        if (vectorCount > 256 || startRegister > 255 ||
            vectorCount > 256 - startRegister)
        {
            Log(
                "SHADER_CONSTANT_CAPTURE_SKIPPED stage=%s start=%u vectors=%u reason=range_limit",
                pixelStage ? "PS" : "VS", startRegister, vectorCount);
            return;
        }

        const LONG sequence = ReserveShaderConstantCaptureRecord(pixelStage);
        if (sequence <= 0)
            return;

        const DWORD dataByteCount = vectorCount * 4 * sizeof(float);
        ShaderConstantCaptureHeader header = {};
        memcpy(header.magic, "IVCF", 4);
        header.version = 2;
        header.stage = pixelStage ? 1 : 0;
        header.frameIndex = static_cast<DWORD>(
            InterlockedCompareExchange(&g_presentFrameIndex, 0, 0));
        PVOID activeShader = pixelStage
            ? InterlockedCompareExchangePointer(&g_currentPixelShader, NULL, NULL)
            : InterlockedCompareExchangePointer(&g_currentVertexShader, NULL, NULL);
        header.shaderObject = static_cast<DWORD>(
            reinterpret_cast<ULONG_PTR>(activeShader));
        header.sequence = static_cast<DWORD>(sequence);
        header.startRegister = startRegister;
        header.vectorCount = vectorCount;
        header.dataByteCount = dataByteCount;

        wchar_t filePath[MAX_PATH] = {};
        _snwprintf_s(
            filePath,
            _countof(filePath),
            _TRUNCATE,
            L"%s\\%s_%016llX_%06lu.bin",
            g_shaderConstantCaptureDirectory,
            pixelStage ? L"PS" : L"VS",
            g_shaderConstantCaptureSession,
            static_cast<unsigned long>(sequence));

        HANDLE file = CreateFileW(
            filePath,
            GENERIC_WRITE,
            FILE_SHARE_READ,
            NULL,
            CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL,
            NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log(
                "SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=F sequence=%ld reason=create_file error=%lu",
                pixelStage ? "PS" : "VS",
                sequence,
                static_cast<unsigned long>(GetLastError()));
            return;
        }

        DWORD headerWritten = 0;
        DWORD dataWritten = 0;
        BOOL writeSucceeded = FALSE;
        __try
        {
            const BOOL headerOk = WriteFile(
                file, &header, sizeof(header), &headerWritten, NULL);
            const BOOL dataOk = headerOk && WriteFile(
                file, values, dataByteCount, &dataWritten, NULL);
            writeSucceeded = headerOk && dataOk &&
                headerWritten == sizeof(header) &&
                dataWritten == dataByteCount;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            writeSucceeded = FALSE;
        }
        CloseHandle(file);

        if (!writeSucceeded)
        {
            DeleteFileW(filePath);
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log(
                "SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=F sequence=%ld reason=write",
                pixelStage ? "PS" : "VS", sequence);
            return;
        }

        Log(
            "SHADER_CONSTANT_CAPTURED stage=%s kind=F sequence=%ld frame=%lu shader_object=%p start=%u vectors=%u bytes=%lu",
            pixelStage ? "PS" : "VS",
            sequence,
            static_cast<unsigned long>(header.frameIndex),
            activeShader,
            startRegister,
            vectorCount,
            static_cast<unsigned long>(dataByteCount));
    }


    HRESULT WINAPI HookDeviceCreateVertexBuffer(
        IDirect3DDevice9* self,
        UINT length,
        DWORD usage,
        DWORD fvf,
        D3DPOOL pool,
        IDirect3DVertexBuffer9** buffer,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateVertexBuffer
            ? g_realDeviceCreateVertexBuffer(
                self, length, usage, fvf, pool, buffer, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_bufferCreateLogCount) <= 2048)
        {
            if (SUCCEEDED(hr) && buffer && *buffer)
            {
                Log(
                    "BUFFER_OBJECT_CREATED type=VB object=%p length=%u usage=0x%08lX "
                    "fvf=0x%08lX pool=%u hr=0x%08lX",
                    *buffer, length,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned long>(fvf),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "BUFFER_CREATE_FAILED type=VB length=%u usage=0x%08lX "
                    "fvf=0x%08lX pool=%u hr=0x%08lX",
                    length,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned long>(fvf),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateVertexBuffer", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateIndexBuffer(
        IDirect3DDevice9* self,
        UINT length,
        DWORD usage,
        D3DFORMAT format,
        D3DPOOL pool,
        IDirect3DIndexBuffer9** buffer,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateIndexBuffer
            ? g_realDeviceCreateIndexBuffer(
                self, length, usage, format, pool, buffer, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_bufferCreateLogCount) <= 2048)
        {
            if (SUCCEEDED(hr) && buffer && *buffer)
            {
                Log(
                    "BUFFER_OBJECT_CREATED type=IB object=%p length=%u usage=0x%08lX "
                    "format=%u pool=%u hr=0x%08lX",
                    *buffer, length,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "BUFFER_CREATE_FAILED type=IB length=%u usage=0x%08lX "
                    "format=%u pool=%u hr=0x%08lX",
                    length,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateIndexBuffer", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateVertexDeclaration(
        IDirect3DDevice9* self,
        const D3DVERTEXELEMENT9* elements,
        IDirect3DVertexDeclaration9** declaration)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateVertexDeclaration
            ? g_realDeviceCreateVertexDeclaration(self, elements, declaration)
            : D3DERR_INVALIDCALL;

        if (SUCCEEDED(hr) && declaration && *declaration)
        {
            Log("VERTEX_DECL_OBJECT_CREATED object=%p hr=0x%08lX",
                *declaration, static_cast<unsigned long>(hr));
            if (g_drawTelemetryEnabled && elements)
            {
                __try
                {
                    for (UINT index = 0; index < 64; ++index)
                    {
                        D3DVERTEXELEMENT9 element = elements[index];
                        if (element.Stream == 0xFF)
                            break;
                        Log(
                            "VERTEX_DECL_ELEMENT object=%p index=%u stream=%u offset=%u type=%u method=%u usage=%u usage_index=%u",
                            *declaration,
                            index,
                            static_cast<unsigned>(element.Stream),
                            static_cast<unsigned>(element.Offset),
                            static_cast<unsigned>(element.Type),
                            static_cast<unsigned>(element.Method),
                            static_cast<unsigned>(element.Usage),
                            static_cast<unsigned>(element.UsageIndex));
                    }
                }
                __except (EXCEPTION_EXECUTE_HANDLER)
                {
                    Log("VERTEX_DECL_ELEMENTS_UNREADABLE object=%p", *declaration);
                }
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateVertexDeclaration", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetVertexDeclaration(
        IDirect3DDevice9* self,
        IDirect3DVertexDeclaration9* declaration)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_vertexFormatBindingKnown, 0, 0) != 0;
            const PVOID current = InterlockedCompareExchangePointer(
                &g_currentVertexDeclaration, NULL, NULL);
            const DWORD currentFVF = static_cast<DWORD>(InterlockedCompareExchange(
                &g_currentFVF, 0, 0));
            if (known && current == declaration && currentFVF == 0)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[5]);
            }
            else
            {
                hr = g_realDeviceSetVertexDeclaration
                    ? g_realDeviceSetVertexDeclaration(self, declaration)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentVertexDeclaration, declaration);
                    InterlockedExchange(&g_currentFVF, 0);
                    InterlockedExchange(&g_vertexFormatBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[5]);
                }
                else
                {
                    InterlockedExchange(&g_vertexFormatBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetVertexDeclaration
                ? g_realDeviceSetVertexDeclaration(self, declaration)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchangePointer(&g_currentVertexDeclaration, declaration);
                InterlockedExchange(&g_currentFVF, 0);
            }
        }
        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log("SET_VERTEX_DECLARATION object=%p hr=0x%08lX cached=%u",
                declaration, static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetVertexDeclaration", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetFVF(IDirect3DDevice9* self, DWORD fvf)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_vertexFormatBindingKnown, 0, 0) != 0;
            const PVOID currentDeclaration = InterlockedCompareExchangePointer(
                &g_currentVertexDeclaration, NULL, NULL);
            const DWORD currentFVF = static_cast<DWORD>(InterlockedCompareExchange(
                &g_currentFVF, 0, 0));
            if (known && currentDeclaration == NULL && currentFVF == fvf)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[5]);
            }
            else
            {
                hr = g_realDeviceSetFVF
                    ? g_realDeviceSetFVF(self, fvf)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentVertexDeclaration, NULL);
                    InterlockedExchange(&g_currentFVF, static_cast<LONG>(fvf));
                    InterlockedExchange(&g_vertexFormatBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[5]);
                }
                else
                {
                    InterlockedExchange(&g_vertexFormatBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetFVF
                ? g_realDeviceSetFVF(self, fvf)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
            {
                InterlockedExchangePointer(&g_currentVertexDeclaration, NULL);
                InterlockedExchange(&g_currentFVF, static_cast<LONG>(fvf));
            }
        }
        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log("SET_FVF value=0x%08lX hr=0x%08lX cached=%u",
                static_cast<unsigned long>(fvf),
                static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetFVF", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetStreamSource(
        IDirect3DDevice9* self,
        UINT stream,
        IDirect3DVertexBuffer9* buffer,
        UINT offset,
        UINT stride)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (stream < 16 && BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(&g_streamKnown[stream], 0, 0) != 0;
            const PVOID currentBuffer = InterlockedCompareExchangePointer(
                &g_streamBuffers[stream], NULL, NULL);
            const UINT currentOffset = static_cast<UINT>(InterlockedCompareExchange(
                &g_streamOffsets[stream], 0, 0));
            const UINT currentStride = static_cast<UINT>(InterlockedCompareExchange(
                &g_streamStrides[stream], 0, 0));
            if (known && currentBuffer == buffer &&
                currentOffset == offset && currentStride == stride)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[1]);
            }
            else
            {
                hr = g_realDeviceSetStreamSource
                    ? g_realDeviceSetStreamSource(self, stream, buffer, offset, stride)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_streamBuffers[stream], buffer);
                    InterlockedExchange(&g_streamOffsets[stream], static_cast<LONG>(offset));
                    InterlockedExchange(&g_streamStrides[stream], static_cast<LONG>(stride));
                    InterlockedExchange(&g_streamKnown[stream], 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[1]);
                }
                else
                {
                    InterlockedExchange(&g_streamKnown[stream], 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetStreamSource
                ? g_realDeviceSetStreamSource(self, stream, buffer, offset, stride)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && stream < 16)
            {
                InterlockedExchangePointer(&g_streamBuffers[stream], buffer);
                InterlockedExchange(&g_streamOffsets[stream], static_cast<LONG>(offset));
                InterlockedExchange(&g_streamStrides[stream], static_cast<LONG>(stride));
                InterlockedExchange(&g_streamKnown[stream], 1);
            }
        }
        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log(
                "SET_STREAM_SOURCE stream=%u buffer=%p offset=%u stride=%u hr=0x%08lX cached=%u",
                stream, buffer, offset, stride, static_cast<unsigned long>(hr),
                skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetStreamSource", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetStreamSourceFreq(
        IDirect3DDevice9* self,
        UINT stream,
        UINT divider)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (stream < 16 && BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_streamFrequencyKnown[stream], 0, 0) != 0;
            const UINT current = static_cast<UINT>(InterlockedCompareExchange(
                &g_streamFrequencies[stream], 0, 0));
            if (known && current == divider)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[6]);
            }
            else
            {
                hr = g_realDeviceSetStreamSourceFreq
                    ? g_realDeviceSetStreamSourceFreq(self, stream, divider)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchange(&g_streamFrequencies[stream], static_cast<LONG>(divider));
                    InterlockedExchange(&g_streamFrequencyKnown[stream], 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[6]);
                }
                else
                {
                    InterlockedExchange(&g_streamFrequencyKnown[stream], 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetStreamSourceFreq
                ? g_realDeviceSetStreamSourceFreq(self, stream, divider)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && stream < 16)
                InterlockedExchange(&g_streamFrequencies[stream], static_cast<LONG>(divider));
        }
        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log("SET_STREAM_SOURCE_FREQ stream=%u divider=%u hr=0x%08lX cached=%u",
                stream, divider, static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetStreamSourceFreq", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetIndices(
        IDirect3DDevice9* self,
        IDirect3DIndexBuffer9* indices)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_indicesBindingKnown, 0, 0) != 0;
            const PVOID current = InterlockedCompareExchangePointer(
                &g_currentIndexBuffer, NULL, NULL);
            if (known && current == indices)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[2]);
            }
            else
            {
                hr = g_realDeviceSetIndices
                    ? g_realDeviceSetIndices(self, indices)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentIndexBuffer, indices);
                    InterlockedExchange(&g_indicesBindingKnown, 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[2]);
                }
                else
                {
                    InterlockedExchange(&g_indicesBindingKnown, 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetIndices
                ? g_realDeviceSetIndices(self, indices)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr))
                InterlockedExchangePointer(&g_currentIndexBuffer, indices);
        }
        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log("SET_INDICES object=%p hr=0x%08lX cached=%u",
                indices, static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetIndices", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetRenderState(
        IDirect3DDevice9* self,
        D3DRENDERSTATETYPE state,
        DWORD value)
    {
        const void* callerAddress = _ReturnAddress();
        const DWORD stateIndex = static_cast<DWORD>(state);
        LONG traceSequence = 0;
        BOOL traceCall = FALSE;
        if (g_drawTelemetryEnabled)
        {
            // Keep this trace independent of the shared material-state
            // telemetry budget so earlier texture/viewport calls cannot hide
            // the first SetRenderState calls during device startup.
            traceSequence = InterlockedIncrement(&g_setRenderStateTraceCount);
            traceCall = traceSequence <= kSetRenderStateTraceMaxRecords;
            if (traceCall)
            {
                Log(
                    "SET_RENDER_STATE_ENTER seq=%ld device=%p original=%p state=%u value=%lu",
                    traceSequence,
                    self,
                    reinterpret_cast<PVOID>(g_realDeviceSetRenderState),
                    stateIndex,
                    static_cast<unsigned long>(value));
            }
        }

        if (g_specularEnableBypassOnceEnabled &&
            state == D3DRS_SPECULARENABLE &&
            value == TRUE &&
            InterlockedCompareExchange(&g_specularEnableBypassUsed, 1, 0) == 0)
        {
            // Diagnostic only: acknowledge this exact first call without
            // changing the device state or recording the state as applied.
            Log(
                "SET_RENDER_STATE_BYPASSED seq=%ld device=%p original=%p "
                "state=29 value=1 hr=0x00000000 original_called=0 one_shot=1",
                traceSequence,
                self,
                reinterpret_cast<PVOID>(g_realDeviceSetRenderState));
            return D3D_OK;
        }

        BOOL skipped = FALSE;
        const HRESULT hr = SetRenderStateWithCache(self, state, value, &skipped);

        if (traceCall)
        {
            Log(
                "SET_RENDER_STATE_RETURN seq=%ld device=%p original=%p state=%u value=%lu hr=0x%08lX cached=%u",
                traceSequence,
                self,
                reinterpret_cast<PVOID>(g_realDeviceSetRenderState),
                stateIndex,
                static_cast<unsigned long>(value),
                static_cast<unsigned long>(hr),
                skipped ? 1 : 0);
            Log(
                "SET_RENDER_STATE state=%u value=%lu hr=0x%08lX cached=%u",
                stateIndex,
                static_cast<unsigned long>(value),
                static_cast<unsigned long>(hr),
                skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetRenderState", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetTextureStageState(
        IDirect3DDevice9* self,
        DWORD stage,
        D3DTEXTURESTAGESTATETYPE state,
        DWORD value)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        const HRESULT hr = SetTextureStageStateWithCache(
            self, stage, state, value, &skipped);
        const DWORD stateIndex = static_cast<DWORD>(state);

        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log(
                "SET_TEXTURE_STAGE_STATE stage=%lu state=%u value=%lu hr=0x%08lX cached=%u",
                static_cast<unsigned long>(stage),
                stateIndex,
                static_cast<unsigned long>(value),
                static_cast<unsigned long>(hr),
                skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetTextureStageState", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateTexture(
        IDirect3DDevice9* self,
        UINT width,
        UINT height,
        UINT levels,
        DWORD usage,
        D3DFORMAT format,
        D3DPOOL pool,
        IDirect3DTexture9** texture,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateTexture
            ? g_realDeviceCreateTexture(
                self, width, height, levels, usage, format, pool,
                texture, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_textureCreateLogCount) <= 2048)
        {
            if (SUCCEEDED(hr) && texture && *texture)
            {
                Log(
                    "TEXTURE_OBJECT_CREATED type=2D object=%p width=%u height=%u "
                    "levels=%u usage=0x%08lX format=%u pool=%u hr=0x%08lX",
                    *texture, width, height, levels,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "TEXTURE_CREATE_FAILED type=2D width=%u height=%u "
                    "levels=%u format=%u pool=%u hr=0x%08lX",
                    width, height, levels,
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateVolumeTexture(
        IDirect3DDevice9* self,
        UINT width,
        UINT height,
        UINT depth,
        UINT levels,
        DWORD usage,
        D3DFORMAT format,
        D3DPOOL pool,
        IDirect3DVolumeTexture9** texture,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateVolumeTexture
            ? g_realDeviceCreateVolumeTexture(
                self, width, height, depth, levels, usage, format, pool,
                texture, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_textureCreateLogCount) <= 2048)
        {
            if (SUCCEEDED(hr) && texture && *texture)
            {
                Log(
                    "TEXTURE_OBJECT_CREATED type=3D object=%p width=%u height=%u depth=%u "
                    "levels=%u usage=0x%08lX format=%u pool=%u hr=0x%08lX",
                    *texture, width, height, depth, levels,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "TEXTURE_CREATE_FAILED type=3D width=%u height=%u depth=%u "
                    "levels=%u usage=0x%08lX format=%u pool=%u hr=0x%08lX",
                    width, height, depth, levels,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateVolumeTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceCreateCubeTexture(
        IDirect3DDevice9* self,
        UINT edgeLength,
        UINT levels,
        DWORD usage,
        D3DFORMAT format,
        D3DPOOL pool,
        IDirect3DCubeTexture9** texture,
        HANDLE* sharedHandle)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = g_realDeviceCreateCubeTexture
            ? g_realDeviceCreateCubeTexture(
                self, edgeLength, levels, usage, format, pool,
                texture, sharedHandle)
            : D3DERR_INVALIDCALL;

        if (InterlockedIncrement(&g_textureCreateLogCount) <= 2048)
        {
            if (SUCCEEDED(hr) && texture && *texture)
            {
                Log(
                    "TEXTURE_OBJECT_CREATED type=CUBE object=%p edge=%u "
                    "levels=%u usage=0x%08lX format=%u pool=%u hr=0x%08lX",
                    *texture, edgeLength, levels,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "TEXTURE_CREATE_FAILED type=CUBE edge=%u levels=%u "
                    "usage=0x%08lX format=%u pool=%u hr=0x%08lX",
                    edgeLength, levels,
                    static_cast<unsigned long>(usage),
                    static_cast<unsigned>(format),
                    static_cast<unsigned>(pool),
                    static_cast<unsigned long>(hr));
            }
        }
        TraceD3D9ApiFailure("HookDeviceCreateCubeTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetTexture(
        IDirect3DDevice9* self,
        DWORD stage,
        IDirect3DBaseTexture9* texture)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        HRESULT hr = D3DERR_INVALIDCALL;
        if (stage < 16 && BindingCacheThreadAllowed(self))
        {
            const BOOL known = InterlockedCompareExchange(
                &g_textureBindingKnown[stage], 0, 0) != 0;
            const PVOID current = InterlockedCompareExchangePointer(
                &g_currentTextures[stage], NULL, NULL);
            if (known && current == texture)
            {
                skipped = TRUE;
                hr = D3D_OK;
                InterlockedIncrement(&g_bindingCacheSkipped[0]);
            }
            else
            {
                hr = g_realDeviceSetTexture
                    ? g_realDeviceSetTexture(self, stage, texture)
                    : D3DERR_INVALIDCALL;
                if (SUCCEEDED(hr))
                {
                    InterlockedExchangePointer(&g_currentTextures[stage], texture);
                    InterlockedExchange(&g_textureBindingKnown[stage], 1);
                    InterlockedIncrement(&g_bindingCacheForwarded[0]);
                }
                else
                {
                    InterlockedExchange(&g_textureBindingKnown[stage], 0);
                }
            }
        }
        else
        {
            hr = g_realDeviceSetTexture
                ? g_realDeviceSetTexture(self, stage, texture)
                : D3DERR_INVALIDCALL;
            if (SUCCEEDED(hr) && stage < 16)
                InterlockedExchangePointer(&g_currentTextures[stage], texture);
        }

        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log(
                "SET_TEXTURE stage=%lu object=%p hr=0x%08lX cached=%u",
                static_cast<unsigned long>(stage), texture,
                static_cast<unsigned long>(hr), skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetTexture", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetSamplerState(
        IDirect3DDevice9* self,
        DWORD sampler,
        D3DSAMPLERSTATETYPE type,
        DWORD value)
    {
        const void* callerAddress = _ReturnAddress();
        BOOL skipped = FALSE;
        const HRESULT hr = SetSamplerStateWithCache(
            self, sampler, type, value, &skipped);
        const DWORD stateIndex = static_cast<DWORD>(type);

        if (g_drawTelemetryEnabled &&
            InterlockedIncrement(&g_materialStateLogCount) <= g_materialStateLogMaxRecords)
        {
            Log(
                "SET_SAMPLER_STATE sampler=%lu type=%u value=%lu hr=0x%08lX cached=%u",
                static_cast<unsigned long>(sampler),
                stateIndex,
                static_cast<unsigned long>(value),
                static_cast<unsigned long>(hr),
                skipped ? 1 : 0);
        }
        TraceD3D9ApiFailure("HookDeviceSetSamplerState", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetVertexShaderConstantF(
        IDirect3DDevice9* self,
        UINT startRegister,
        const float* data,
        UINT vectorCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderFloatConstantsWithCache(
            self, FALSE, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
            CaptureShaderConstantRange(FALSE, startRegister, data, vectorCount);
        TraceD3D9ApiFailure("HookDeviceSetVertexShaderConstantF", callerAddress, hr);
        return hr;
    }


    void CaptureShaderIntegerConstantRange(
        BOOL pixelStage, UINT startRegister, const int* values, UINT vectorCount)
    {
        if (!g_captureShaderConstants || !values || vectorCount == 0)
            return;
        if (vectorCount > 16 || startRegister > 15 ||
            vectorCount > 16 - startRegister)
        {
            Log("SHADER_CONSTANT_CAPTURE_SKIPPED stage=%s kind=I start=%u vectors=%u reason=range_limit",
                pixelStage ? "PS" : "VS", startRegister, vectorCount);
            return;
        }
        const LONG sequence = ReserveShaderConstantCaptureRecord(pixelStage);
        if (sequence <= 0)
            return;

        const DWORD byteCount = vectorCount * 4 * sizeof(int);
        ShaderConstantCaptureHeader header = {};
        memcpy(header.magic, "IVCI", 4);
        header.version = 2;
        header.stage = pixelStage ? 1 : 0;
        header.frameIndex = static_cast<DWORD>(
            InterlockedCompareExchange(&g_presentFrameIndex, 0, 0));
        PVOID activeShader = pixelStage
            ? InterlockedCompareExchangePointer(&g_currentPixelShader, NULL, NULL)
            : InterlockedCompareExchangePointer(&g_currentVertexShader, NULL, NULL);
        header.shaderObject = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(activeShader));
        header.sequence = static_cast<DWORD>(sequence);
        header.startRegister = startRegister;
        header.vectorCount = vectorCount;
        header.dataByteCount = byteCount;

        wchar_t path[MAX_PATH] = {};
        _snwprintf_s(path, _countof(path), _TRUNCATE,
            L"%s\\%s_I_%016llX_%06lu.bin",
            g_shaderConstantCaptureDirectory, pixelStage ? L"PS" : L"VS",
            g_shaderConstantCaptureSession, static_cast<unsigned long>(sequence));
        HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log("SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=I sequence=%ld error=%lu",
                pixelStage ? "PS" : "VS", sequence,
                static_cast<unsigned long>(GetLastError()));
            return;
        }
        DWORD headerWritten = 0, dataWritten = 0;
        BOOL success = FALSE;
        __try
        {
            const BOOL headerOk = WriteFile(file, &header, sizeof(header), &headerWritten, NULL);
            const BOOL dataOk = headerOk && WriteFile(file, values, byteCount, &dataWritten, NULL);
            success = headerOk && dataOk && headerWritten == sizeof(header) && dataWritten == byteCount;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { success = FALSE; }
        CloseHandle(file);
        if (!success)
        {
            DeleteFileW(path);
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log("SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=I sequence=%ld reason=write",
                pixelStage ? "PS" : "VS", sequence);
            return;
        }
        Log("SHADER_CONSTANT_CAPTURED stage=%s kind=I sequence=%ld frame=%lu shader_object=%p start=%u vectors=%u bytes=%lu",
            pixelStage ? "PS" : "VS", sequence,
            static_cast<unsigned long>(header.frameIndex), activeShader,
            startRegister, vectorCount, static_cast<unsigned long>(byteCount));
    }

    void CaptureShaderBooleanConstantRange(
        BOOL pixelStage, UINT startRegister, const BOOL* values, UINT boolCount)
    {
        if (!g_captureShaderConstants || !values || boolCount == 0)
            return;
        if (boolCount > 16 || startRegister > 15 ||
            boolCount > 16 - startRegister)
        {
            Log("SHADER_CONSTANT_CAPTURE_SKIPPED stage=%s kind=B start=%u count=%u reason=range_limit",
                pixelStage ? "PS" : "VS", startRegister, boolCount);
            return;
        }
        const LONG sequence = ReserveShaderConstantCaptureRecord(pixelStage);
        if (sequence <= 0)
            return;

        const DWORD byteCount = boolCount * sizeof(BOOL);
        ShaderConstantCaptureHeader header = {};
        memcpy(header.magic, "IVCB", 4);
        header.version = 2;
        header.stage = pixelStage ? 1 : 0;
        header.frameIndex = static_cast<DWORD>(
            InterlockedCompareExchange(&g_presentFrameIndex, 0, 0));
        PVOID activeShader = pixelStage
            ? InterlockedCompareExchangePointer(&g_currentPixelShader, NULL, NULL)
            : InterlockedCompareExchangePointer(&g_currentVertexShader, NULL, NULL);
        header.shaderObject = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(activeShader));
        header.sequence = static_cast<DWORD>(sequence);
        header.startRegister = startRegister;
        header.vectorCount = boolCount;
        header.dataByteCount = byteCount;

        wchar_t path[MAX_PATH] = {};
        _snwprintf_s(path, _countof(path), _TRUNCATE,
            L"%s\\%s_B_%016llX_%06lu.bin",
            g_shaderConstantCaptureDirectory, pixelStage ? L"PS" : L"VS",
            g_shaderConstantCaptureSession, static_cast<unsigned long>(sequence));
        HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log("SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=B sequence=%ld error=%lu",
                pixelStage ? "PS" : "VS", sequence,
                static_cast<unsigned long>(GetLastError()));
            return;
        }
        DWORD headerWritten = 0, dataWritten = 0;
        BOOL success = FALSE;
        __try
        {
            const BOOL headerOk = WriteFile(file, &header, sizeof(header), &headerWritten, NULL);
            const BOOL dataOk = headerOk && WriteFile(file, values, byteCount, &dataWritten, NULL);
            success = headerOk && dataOk && headerWritten == sizeof(header) && dataWritten == byteCount;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { success = FALSE; }
        CloseHandle(file);
        if (!success)
        {
            DeleteFileW(path);
            ReleaseShaderConstantCaptureRecord(pixelStage);
            Log("SHADER_CONSTANT_CAPTURE_FAILED stage=%s kind=B sequence=%ld reason=write",
                pixelStage ? "PS" : "VS", sequence);
            return;
        }
        Log("SHADER_CONSTANT_CAPTURED stage=%s kind=B sequence=%ld frame=%lu shader_object=%p start=%u count=%u bytes=%lu",
            pixelStage ? "PS" : "VS", sequence,
            static_cast<unsigned long>(header.frameIndex), activeShader,
            startRegister, boolCount, static_cast<unsigned long>(byteCount));
    }

    HRESULT WINAPI HookDeviceSetVertexShaderConstantI(
        IDirect3DDevice9* self, UINT startRegister, const int* data, UINT vectorCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderIntegerConstantsWithCache(
            self, FALSE, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
            CaptureShaderIntegerConstantRange(FALSE, startRegister, data, vectorCount);
        TraceD3D9ApiFailure("HookDeviceSetVertexShaderConstantI", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetPixelShaderConstantI(
        IDirect3DDevice9* self, UINT startRegister, const int* data, UINT vectorCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderIntegerConstantsWithCache(
            self, TRUE, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
            CaptureShaderIntegerConstantRange(TRUE, startRegister, data, vectorCount);
        TraceD3D9ApiFailure("HookDeviceSetPixelShaderConstantI", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetVertexShaderConstantB(
        IDirect3DDevice9* self, UINT startRegister, const BOOL* data, UINT boolCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderBooleanConstantsWithCache(
            self, FALSE, startRegister, data, boolCount);
        if (SUCCEEDED(hr))
            CaptureShaderBooleanConstantRange(FALSE, startRegister, data, boolCount);
        TraceD3D9ApiFailure("HookDeviceSetVertexShaderConstantB", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetPixelShaderConstantB(
        IDirect3DDevice9* self, UINT startRegister, const BOOL* data, UINT boolCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderBooleanConstantsWithCache(
            self, TRUE, startRegister, data, boolCount);
        if (SUCCEEDED(hr))
            CaptureShaderBooleanConstantRange(TRUE, startRegister, data, boolCount);
        TraceD3D9ApiFailure("HookDeviceSetPixelShaderConstantB", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceSetPixelShaderConstantF(
        IDirect3DDevice9* self,
        UINT startRegister,
        const float* data,
        UINT vectorCount)
    {
        const void* callerAddress = _ReturnAddress();
        const HRESULT hr = SetShaderFloatConstantsWithCache(
            self, TRUE, startRegister, data, vectorCount);
        if (SUCCEEDED(hr))
            CaptureShaderConstantRange(TRUE, startRegister, data, vectorCount);
        TraceD3D9ApiFailure("HookDeviceSetPixelShaderConstantF", callerAddress, hr);
        return hr;
    }

    void LogDrawTelemetry(
        const char* kind,
        IDirect3DDevice9* device,
        D3DPRIMITIVETYPE primitiveType,
        UINT primitiveCount,
        HRESULT result,
        UINT startVertex,
        INT baseVertex,
        UINT minVertex,
        UINT numVertices,
        UINT startIndex)
    {
        if (!g_drawTelemetryEnabled)
            return;

        const LONG sequence = InterlockedIncrement(&g_drawCallCount);
        if (sequence > static_cast<LONG>(g_drawTelemetryMaxCalls))
            return;

        PVOID vertexShader =
            InterlockedCompareExchangePointer(&g_currentVertexShader, NULL, NULL);
        PVOID pixelShader =
            InterlockedCompareExchangePointer(&g_currentPixelShader, NULL, NULL);
        const LONG frameIndex =
            InterlockedCompareExchange(&g_presentFrameIndex, 0, 0);

        // State-block application and other implicit device-state changes can
        // restore the viewport without a SetViewport call. Query it at draw
        // time so this record reflects the actual active viewport.
        CaptureCurrentViewport(device);

        char textureBindings[512] = {};
        size_t textureOffset = 0;
        for (DWORD stage = 0; stage < 16; ++stage)
        {
            PVOID texture = InterlockedCompareExchangePointer(
                &g_currentTextures[stage], NULL, NULL);
            const int appended = _snprintf_s(
                textureBindings + textureOffset,
                _countof(textureBindings) - textureOffset,
                _TRUNCATE,
                "%lu:%p;",
                static_cast<unsigned long>(stage),
                texture);
            if (appended < 0)
                break;
            textureOffset += static_cast<size_t>(appended);
            if (textureOffset >= _countof(textureBindings) - 1)
                break;
        }

        char streamBindings[768] = {};
        size_t streamOffset = 0;
        for (UINT stream = 0; stream < 16; ++stream)
        {
            if (InterlockedCompareExchange(&g_streamKnown[stream], 0, 0) == 0)
                continue;
            PVOID buffer = InterlockedCompareExchangePointer(
                &g_streamBuffers[stream], NULL, NULL);
            const int appended = _snprintf_s(
                streamBindings + streamOffset,
                _countof(streamBindings) - streamOffset,
                _TRUNCATE,
                "%u:%p:%lu:%lu:%lu;",
                stream,
                buffer,
                static_cast<unsigned long>(InterlockedCompareExchange(&g_streamOffsets[stream], 0, 0)),
                static_cast<unsigned long>(InterlockedCompareExchange(&g_streamStrides[stream], 0, 0)),
                static_cast<unsigned long>(InterlockedCompareExchange(&g_streamFrequencies[stream], 0, 0)));
            if (appended < 0)
                break;
            streamOffset += static_cast<size_t>(appended);
            if (streamOffset >= _countof(streamBindings) - 1)
                break;
        }
        PVOID vertexDeclaration =
            InterlockedCompareExchangePointer(&g_currentVertexDeclaration, NULL, NULL);
        PVOID indexBuffer =
            InterlockedCompareExchangePointer(&g_currentIndexBuffer, NULL, NULL);
        char renderTargetBindings[512] = {};
        size_t renderTargetOffset = 0;
        for (DWORD target = 0; target < _countof(g_renderTargetSnapshots); ++target)
        {
            char targetBinding[128] = {};
            if (!FormatSurfaceSnapshot(
                    &g_renderTargetSnapshots[target],
                    targetBinding,
                    _countof(targetBinding),
                    TRUE,
                    target))
                continue;

            const int appended = _snprintf_s(
                renderTargetBindings + renderTargetOffset,
                _countof(renderTargetBindings) - renderTargetOffset,
                _TRUNCATE,
                "%s;",
                targetBinding);
            if (appended < 0)
                break;
            renderTargetOffset += static_cast<size_t>(appended);
            if (renderTargetOffset >= _countof(renderTargetBindings) - 1)
                break;
        }
        char depthTargetBinding[192] = "unknown";
        FormatSurfaceSnapshot(
            &g_depthStencilSnapshot,
            depthTargetBinding,
            _countof(depthTargetBinding),
            FALSE,
            0);
        if (depthTargetBinding[0] == '\0')
            strcpy_s(depthTargetBinding, _countof(depthTargetBinding), "unknown");

        char viewportBinding[128] = "unknown";
        FormatObservedViewportSnapshot(viewportBinding, _countof(viewportBinding));

        const DWORD currentFVF = static_cast<DWORD>(
            InterlockedCompareExchange(&g_currentFVF, 0, 0));

        unsigned __int64 samplerHash = 14695981039346656037ULL;
        DWORD samplerStateCount = 0;
        for (DWORD sampler = 0; sampler < 16; ++sampler)
        {
            for (DWORD state = 0; state < 14; ++state)
            {
                if (InterlockedCompareExchange(
                    &g_samplerStateKnown[sampler][state], 0, 0) == 0)
                    continue;
                const DWORD value = static_cast<DWORD>(
                    InterlockedCompareExchange(
                        &g_samplerStates[sampler][state], 0, 0));
                samplerHash ^= sampler;
                samplerHash *= 1099511628211ULL;
                samplerHash ^= state;
                samplerHash *= 1099511628211ULL;
                samplerHash ^= value;
                samplerHash *= 1099511628211ULL;
                ++samplerStateCount;
            }
        }

        unsigned __int64 renderStateHash = 14695981039346656037ULL;
        DWORD renderStateCount = 0;
        for (DWORD state = 0; state < 256; ++state)
        {
            if (InterlockedCompareExchange(&g_renderStateKnown[state], 0, 0) == 0)
                continue;
            const DWORD value = static_cast<DWORD>(
                InterlockedCompareExchange(&g_renderStates[state], 0, 0));
            renderStateHash ^= state;
            renderStateHash *= 1099511628211ULL;
            renderStateHash ^= value;
            renderStateHash *= 1099511628211ULL;
            ++renderStateCount;
        }

        unsigned __int64 textureStageHash = 14695981039346656037ULL;
        DWORD textureStageStateCount = 0;
        for (DWORD stage = 0; stage < 16; ++stage)
        {
            for (DWORD state = 0; state < 64; ++state)
            {
                if (InterlockedCompareExchange(
                    &g_textureStageStateKnown[stage][state], 0, 0) == 0)
                    continue;
                const DWORD value = static_cast<DWORD>(
                    InterlockedCompareExchange(
                        &g_textureStageStates[stage][state], 0, 0));
                textureStageHash ^= stage;
                textureStageHash *= 1099511628211ULL;
                textureStageHash ^= state;
                textureStageHash *= 1099511628211ULL;
                textureStageHash ^= value;
                textureStageHash *= 1099511628211ULL;
                ++textureStageStateCount;
            }
        }

        Log(
            "DRAW_CALL seq=%ld frame=%ld kind=%s device=%p primitive=%u primitives=%u "
            "start_vertex=%u base_vertex=%ld min_vertex=%u num_vertices=%u "
            "start_index=%u bound_vs=%p bound_ps=%p vertex_decl=%p fvf=0x%08lX "
            "index_buffer=%p streams=%s textures=%s render_targets=%s "
            "depth_target=%s viewport=%s sampler_hash=%016llX "
            "sampler_count=%lu render_state_hash=%016llX render_state_count=%lu "
            "texture_stage_hash=%016llX texture_stage_count=%lu hr=0x%08lX",
            sequence,
            frameIndex,
            kind,
            device,
            static_cast<unsigned>(primitiveType),
            primitiveCount,
            startVertex,
            static_cast<long>(baseVertex),
            minVertex,
            numVertices,
            startIndex,
            vertexShader,
            pixelShader,
            vertexDeclaration,
            static_cast<unsigned long>(currentFVF),
            indexBuffer,
            streamBindings,
            textureBindings,
            renderTargetBindings,
            depthTargetBinding,
            viewportBinding,
            samplerHash,
            static_cast<unsigned long>(samplerStateCount),
            renderStateHash,
            static_cast<unsigned long>(renderStateCount),
            textureStageHash,
            static_cast<unsigned long>(textureStageStateCount),
            static_cast<unsigned long>(result));
    }

    HRESULT WINAPI HookDeviceDrawPrimitive(
        IDirect3DDevice9* self,
        D3DPRIMITIVETYPE primitiveType,
        UINT startVertex,
        UINT primitiveCount)
    {
        const void* callerAddress = _ReturnAddress();
        LARGE_INTEGER drawStart = {};
        const BOOL profileDraw = BeginDrawTiming(&drawStart);
        const HRESULT hr = g_realDeviceDrawPrimitive
            ? g_realDeviceDrawPrimitive(self, primitiveType, startVertex, primitiveCount)
            : D3DERR_INVALIDCALL;
        EndDrawTiming(profileDraw, &drawStart, hr);

        LogDrawTelemetry(
            "DrawPrimitive", self, primitiveType, primitiveCount, hr,
            startVertex, 0, 0, 0, 0);
        TraceD3D9ApiFailure("HookDeviceDrawPrimitive", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceDrawIndexedPrimitive(
        IDirect3DDevice9* self,
        D3DPRIMITIVETYPE primitiveType,
        INT baseVertexIndex,
        UINT minVertexIndex,
        UINT numVertices,
        UINT startIndex,
        UINT primitiveCount)
    {
        const void* callerAddress = _ReturnAddress();
        LARGE_INTEGER drawStart = {};
        const BOOL profileDraw = BeginDrawTiming(&drawStart);
        const HRESULT hr = g_realDeviceDrawIndexedPrimitive
            ? g_realDeviceDrawIndexedPrimitive(
                self, primitiveType, baseVertexIndex, minVertexIndex,
                numVertices, startIndex, primitiveCount)
            : D3DERR_INVALIDCALL;
        EndDrawTiming(profileDraw, &drawStart, hr);

        LogDrawTelemetry(
            "DrawIndexedPrimitive", self, primitiveType, primitiveCount, hr,
            0, baseVertexIndex, minVertexIndex, numVertices, startIndex);
        TraceD3D9ApiFailure("HookDeviceDrawIndexedPrimitive", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceDrawPrimitiveUP(
        IDirect3DDevice9* self,
        D3DPRIMITIVETYPE primitiveType,
        UINT primitiveCount,
        const void* vertexStreamZeroData,
        UINT vertexStreamZeroStride)
    {
        const void* callerAddress = _ReturnAddress();
        LARGE_INTEGER drawStart = {};
        const BOOL profileDraw = BeginDrawTiming(&drawStart);
        const HRESULT hr = g_realDeviceDrawPrimitiveUP
            ? g_realDeviceDrawPrimitiveUP(
                self, primitiveType, primitiveCount,
                vertexStreamZeroData, vertexStreamZeroStride)
            : D3DERR_INVALIDCALL;
        EndDrawTiming(profileDraw, &drawStart, hr);

        LogDrawTelemetry(
            "DrawPrimitiveUP", self, primitiveType, primitiveCount, hr,
            0, 0, 0, 0, 0);
        TraceD3D9ApiFailure("HookDeviceDrawPrimitiveUP", callerAddress, hr);
        return hr;
    }

    HRESULT WINAPI HookDeviceDrawIndexedPrimitiveUP(
        IDirect3DDevice9* self,
        D3DPRIMITIVETYPE primitiveType,
        UINT minVertexIndex,
        UINT numVertices,
        UINT primitiveCount,
        const void* indexData,
        D3DFORMAT indexDataFormat,
        const void* vertexStreamZeroData,
        UINT vertexStreamZeroStride)
    {
        const void* callerAddress = _ReturnAddress();
        LARGE_INTEGER drawStart = {};
        const BOOL profileDraw = BeginDrawTiming(&drawStart);
        const HRESULT hr = g_realDeviceDrawIndexedPrimitiveUP
            ? g_realDeviceDrawIndexedPrimitiveUP(
                self, primitiveType, minVertexIndex, numVertices,
                primitiveCount, indexData, indexDataFormat,
                vertexStreamZeroData, vertexStreamZeroStride)
            : D3DERR_INVALIDCALL;
        EndDrawTiming(profileDraw, &drawStart, hr);

        LogDrawTelemetry(
            "DrawIndexedPrimitiveUP", self, primitiveType, primitiveCount, hr,
            0, 0, minVertexIndex, numVertices, 0);
        TraceD3D9ApiFailure("HookDeviceDrawIndexedPrimitiveUP", callerAddress, hr);
        return hr;
    }

    bool HookD3D9Device(IDirect3DDevice9* device)
    {
        if (!device)
            return false;

        void*** objectVTable = reinterpret_cast<void***>(device);
        if (!objectVTable || !*objectVTable)
            return false;

        void** original = *objectVTable;
        Log("D3D9_DEVICE_HOOK_BEGIN device=%p vtable=%p", device, original);
        if (original[kDeviceGetDeviceCapsSlot] == reinterpret_cast<void*>(HookDeviceGetDeviceCaps))
            return true;

        // A newly-created device may reuse a previous COM address. Never
        // carry the preceding device's state shadow into it.
        InvalidateRedundantStateCache(device);
        InvalidateBindingCache(device);
        InvalidateShaderConstantCache();

        const SIZE_T vtableBytes =
            sizeof(void*) * kD3D9DeviceInterfaceSlots;
        MEMORY_BASIC_INFORMATION vtableMemory = {};
        if (VirtualQuery(original, &vtableMemory, sizeof(vtableMemory)) != sizeof(vtableMemory) ||
            vtableMemory.State != MEM_COMMIT ||
            (vtableMemory.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0)
        {
            Log("D3D9_DEVICE_HOOK_FAILED reason=invalid_vtable_memory");
            return false;
        }

        const BYTE* vtableEnd =
            static_cast<const BYTE*>(vtableMemory.BaseAddress) + vtableMemory.RegionSize;
        if (reinterpret_cast<const BYTE*>(original) + vtableBytes > vtableEnd)
        {
            Log("D3D9_DEVICE_HOOK_FAILED reason=vtable_region_too_small required=%lu",
                static_cast<unsigned long>(vtableBytes));
            return false;
        }

        void** hooked = static_cast<void**>(
            HeapAlloc(GetProcessHeap(), 0, vtableBytes));
        if (!hooked)
        {
            Log("D3D9_DEVICE_HOOK_FAILED reason=out_of_memory");
            return false;
        }

        CopyMemory(hooked, original, vtableBytes);
        Log("D3D9_DEVICE_VTABLE_COPIED bytes=%lu", static_cast<unsigned long>(vtableBytes));

        g_realDeviceTestCooperativeLevel =
            reinterpret_cast<DeviceTestCooperativeLevelFn>(original[kDeviceTestCooperativeLevelSlot]);
        g_realDeviceGetAvailableTextureMem =
            reinterpret_cast<DeviceGetAvailableTextureMemFn>(original[kDeviceGetAvailableTextureMemSlot]);
        g_realDeviceEvictManagedResources =
            reinterpret_cast<DeviceEvictManagedResourcesFn>(original[kDeviceEvictManagedResourcesSlot]);
        g_realDeviceGetDirect3D =
            reinterpret_cast<DeviceGetDirect3DFn>(original[kDeviceGetDirect3DSlot]);
        g_realDeviceGetCreationParameters =
            reinterpret_cast<DeviceGetCreationParametersFn>(original[kDeviceGetCreationParametersSlot]);
        g_realDeviceCreateAdditionalSwapChain =
            reinterpret_cast<DeviceCreateAdditionalSwapChainFn>(original[kDeviceCreateAdditionalSwapChainSlot]);
        g_realDeviceGetSwapChain =
            reinterpret_cast<DeviceGetSwapChainFn>(original[kDeviceGetSwapChainSlot]);
        g_realDeviceGetRasterStatus =
            reinterpret_cast<DeviceGetRasterStatusFn>(original[kDeviceGetRasterStatusSlot]);
        g_realDeviceSetDialogBoxMode =
            reinterpret_cast<DeviceSetDialogBoxModeFn>(original[kDeviceSetDialogBoxModeSlot]);
        g_realDeviceValidateDevice =
            reinterpret_cast<DeviceValidateDeviceFn>(original[kDeviceValidateDeviceSlot]);
        g_realDeviceProcessVertices =
            reinterpret_cast<DeviceProcessVerticesFn>(original[kDeviceProcessVerticesSlot]);
        g_realDeviceCreateQuery =
            reinterpret_cast<DeviceCreateQueryFn>(original[kDeviceCreateQuerySlot]);
        g_realDeviceGetDeviceCaps =
            reinterpret_cast<DeviceGetDeviceCapsFn>(original[kDeviceGetDeviceCapsSlot]);
        g_realDeviceGetDisplayMode =
            reinterpret_cast<DeviceGetDisplayModeFn>(original[kDeviceGetDisplayModeSlot]);
        g_realDeviceReset = reinterpret_cast<DeviceResetFn>(original[kDeviceResetSlot]);
        Log(
            "D3D9_DEVICE_RESET_ORIGINAL device=%p original_vtable=%p slot=%u "
            "original_reset=%p hook_reset=%p",
            device, original, static_cast<unsigned>(kDeviceResetSlot),
            reinterpret_cast<PVOID>(g_realDeviceReset),
            reinterpret_cast<PVOID>(HookDeviceReset));
        g_realDevicePresent = reinterpret_cast<DevicePresentFn>(original[kDevicePresentSlot]);
        g_realDeviceGetBackBuffer =
            reinterpret_cast<DeviceGetBackBufferFn>(original[kDeviceGetBackBufferSlot]);
        g_realDeviceBeginScene =
            reinterpret_cast<DeviceBeginSceneFn>(original[kDeviceBeginSceneSlot]);
        g_realDeviceEndScene =
            reinterpret_cast<DeviceEndSceneFn>(original[kDeviceEndSceneSlot]);
        g_realDeviceClear =
            reinterpret_cast<DeviceClearFn>(original[kDeviceClearSlot]);
        g_realDeviceSetTransform =
            reinterpret_cast<DeviceSetTransformFn>(original[kDeviceSetTransformSlot]);
        g_realDeviceGetTransform =
            reinterpret_cast<DeviceGetTransformFn>(original[kDeviceGetTransformSlot]);
        g_realDeviceMultiplyTransform =
            reinterpret_cast<DeviceMultiplyTransformFn>(original[kDeviceMultiplyTransformSlot]);
        g_realDeviceGetTexture =
            reinterpret_cast<DeviceGetTextureFn>(original[kDeviceGetTextureSlot]);
        g_realDeviceGetTextureStageState =
            reinterpret_cast<DeviceGetTextureStageStateFn>(original[kDeviceGetTextureStageStateSlot]);
        g_realDeviceGetSamplerState =
            reinterpret_cast<DeviceGetSamplerStateFn>(original[kDeviceGetSamplerStateSlot]);
        g_realDeviceGetRenderState =
            reinterpret_cast<DeviceGetRenderStateFn>(original[kDeviceGetRenderStateSlot]);
        g_realDeviceGetFVF = reinterpret_cast<DeviceGetFVFFn>(original[kDeviceGetFVFSlot]);
        g_realDeviceGetIndices = reinterpret_cast<DeviceGetIndicesFn>(original[kDeviceGetIndicesSlot]);
        g_realDeviceGetStreamSource =
            reinterpret_cast<DeviceGetStreamSourceFn>(original[kDeviceGetStreamSourceSlot]);
        g_realDeviceGetStreamSourceFreq =
            reinterpret_cast<DeviceGetStreamSourceFreqFn>(original[kDeviceGetStreamSourceFreqSlot]);
        g_realDeviceGetVertexDeclaration =
            reinterpret_cast<DeviceGetVertexDeclarationFn>(original[kDeviceGetVertexDeclarationSlot]);
        g_realDeviceGetVertexShader =
            reinterpret_cast<DeviceGetVertexShaderFn>(original[kDeviceGetVertexShaderSlot]);
        g_realDeviceGetPixelShader =
            reinterpret_cast<DeviceGetPixelShaderFn>(original[kDeviceGetPixelShaderSlot]);
        g_realDeviceGetVertexShaderConstantF =
            reinterpret_cast<DeviceGetShaderConstantFFn>(original[kDeviceGetVertexShaderConstantFSlot]);
        g_realDeviceGetVertexShaderConstantI =
            reinterpret_cast<DeviceGetShaderConstantIFn>(original[kDeviceGetVertexShaderConstantISlot]);
        g_realDeviceGetVertexShaderConstantB =
            reinterpret_cast<DeviceGetShaderConstantBFn>(original[kDeviceGetVertexShaderConstantBSlot]);
        g_realDeviceGetPixelShaderConstantF =
            reinterpret_cast<DeviceGetShaderConstantFFn>(original[kDeviceGetPixelShaderConstantFSlot]);
        g_realDeviceGetPixelShaderConstantI =
            reinterpret_cast<DeviceGetShaderConstantIFn>(original[kDeviceGetPixelShaderConstantISlot]);
        g_realDeviceGetPixelShaderConstantB =
            reinterpret_cast<DeviceGetShaderConstantBFn>(original[kDeviceGetPixelShaderConstantBSlot]);
        g_realDeviceSetScissorRect =
            reinterpret_cast<DeviceSetScissorRectFn>(original[kDeviceSetScissorRectSlot]);
        g_realDeviceGetScissorRect =
            reinterpret_cast<DeviceGetScissorRectFn>(original[kDeviceGetScissorRectSlot]);
        g_realDeviceSetSoftwareVertexProcessing =
            reinterpret_cast<DeviceSetSoftwareVertexProcessingFn>(original[kDeviceSetSoftwareVertexProcessingSlot]);
        g_realDeviceGetSoftwareVertexProcessing =
            reinterpret_cast<DeviceGetSoftwareVertexProcessingFn>(original[kDeviceGetSoftwareVertexProcessingSlot]);
        g_realDeviceUpdateSurface =
            reinterpret_cast<DeviceUpdateSurfaceFn>(original[kDeviceUpdateSurfaceSlot]);
        g_realDeviceUpdateTexture =
            reinterpret_cast<DeviceUpdateTextureFn>(original[kDeviceUpdateTextureSlot]);
        g_realDeviceGetRenderTargetData =
            reinterpret_cast<DeviceGetRenderTargetDataFn>(original[kDeviceGetRenderTargetDataSlot]);
        g_realDeviceGetFrontBufferData =
            reinterpret_cast<DeviceGetFrontBufferDataFn>(original[kDeviceGetFrontBufferDataSlot]);
        g_realDeviceStretchRect =
            reinterpret_cast<DeviceStretchRectFn>(original[kDeviceStretchRectSlot]);
        g_realDeviceColorFill =
            reinterpret_cast<DeviceColorFillFn>(original[kDeviceColorFillSlot]);
        g_realDeviceCreateOffscreenPlainSurface =
            reinterpret_cast<DeviceCreateOffscreenPlainSurfaceFn>(original[kDeviceCreateOffscreenPlainSurfaceSlot]);
        g_realDeviceSetViewport = reinterpret_cast<DeviceSetViewportFn>(original[kDeviceSetViewportSlot]);
        g_realDeviceGetViewport =
            reinterpret_cast<DeviceGetViewportFn>(original[kDeviceGetViewportSlot]);
        g_realDeviceGetRenderTarget =
            reinterpret_cast<DeviceGetRenderTargetFn>(original[kDeviceGetRenderTargetSlot]);
        g_realDeviceGetDepthStencilSurface =
            reinterpret_cast<DeviceGetDepthStencilSurfaceFn>(original[kDeviceGetDepthStencilSurfaceSlot]);
        g_realDeviceCreateRenderTarget =
            reinterpret_cast<DeviceCreateRenderTargetFn>(original[kDeviceCreateRenderTargetSlot]);
        g_realDeviceCreateDepthStencilSurface =
            reinterpret_cast<DeviceCreateDepthStencilSurfaceFn>(original[kDeviceCreateDepthStencilSurfaceSlot]);
        g_realDeviceSetRenderTarget =
            reinterpret_cast<DeviceSetRenderTargetFn>(original[kDeviceSetRenderTargetSlot]);
        g_realDeviceSetDepthStencilSurface =
            reinterpret_cast<DeviceSetDepthStencilSurfaceFn>(original[kDeviceSetDepthStencilSurfaceSlot]);
        g_realDeviceCreateVertexShader =
            reinterpret_cast<DeviceCreateVertexShaderFn>(original[kDeviceCreateVertexShaderSlot]);
        g_realDeviceCreatePixelShader =
            reinterpret_cast<DeviceCreatePixelShaderFn>(original[kDeviceCreatePixelShaderSlot]);
        g_realDeviceSetVertexShader =
            reinterpret_cast<DeviceSetVertexShaderFn>(original[kDeviceSetVertexShaderSlot]);
        g_realDeviceSetPixelShader =
            reinterpret_cast<DeviceSetPixelShaderFn>(original[kDeviceSetPixelShaderSlot]);
        g_realDeviceDrawPrimitive =
            reinterpret_cast<DeviceDrawPrimitiveFn>(original[kDeviceDrawPrimitiveSlot]);
        g_realDeviceDrawIndexedPrimitive =
            reinterpret_cast<DeviceDrawIndexedPrimitiveFn>(original[kDeviceDrawIndexedPrimitiveSlot]);
        g_realDeviceDrawPrimitiveUP =
            reinterpret_cast<DeviceDrawPrimitiveUPFn>(original[kDeviceDrawPrimitiveUPSlot]);
        g_realDeviceDrawIndexedPrimitiveUP =
            reinterpret_cast<DeviceDrawIndexedPrimitiveUPFn>(original[kDeviceDrawIndexedPrimitiveUPSlot]);
        g_realDeviceSetTexture =
            reinterpret_cast<DeviceSetTextureFn>(original[kDeviceSetTextureSlot]);
        g_realDeviceSetSamplerState =
            reinterpret_cast<DeviceSetSamplerStateFn>(original[kDeviceSetSamplerStateSlot]);
        g_realDeviceSetVertexShaderConstantF =
            reinterpret_cast<DeviceSetShaderConstantFFn>(original[kDeviceSetVertexShaderConstantFSlot]);
        g_realDeviceSetPixelShaderConstantF =
            reinterpret_cast<DeviceSetShaderConstantFFn>(original[kDeviceSetPixelShaderConstantFSlot]);
        g_realDeviceSetVertexShaderConstantI =
            reinterpret_cast<DeviceSetShaderConstantIFn>(original[kDeviceSetVertexShaderConstantISlot]);
        g_realDeviceSetVertexShaderConstantB =
            reinterpret_cast<DeviceSetShaderConstantBFn>(original[kDeviceSetVertexShaderConstantBSlot]);
        g_realDeviceSetPixelShaderConstantI =
            reinterpret_cast<DeviceSetShaderConstantIFn>(original[kDeviceSetPixelShaderConstantISlot]);
        g_realDeviceSetPixelShaderConstantB =
            reinterpret_cast<DeviceSetShaderConstantBFn>(original[kDeviceSetPixelShaderConstantBSlot]);
        g_realDeviceCreateTexture =
            reinterpret_cast<DeviceCreateTextureFn>(original[kDeviceCreateTextureSlot]);
        g_realDeviceCreateVolumeTexture =
            reinterpret_cast<DeviceCreateVolumeTextureFn>(original[kDeviceCreateVolumeTextureSlot]);
        g_realDeviceCreateCubeTexture =
            reinterpret_cast<DeviceCreateCubeTextureFn>(original[kDeviceCreateCubeTextureSlot]);
        g_realDeviceSetRenderState =
            reinterpret_cast<DeviceSetRenderStateFn>(original[kDeviceSetRenderStateSlot]);
        g_realDeviceCreateStateBlock =
            reinterpret_cast<DeviceCreateStateBlockFn>(original[kDeviceCreateStateBlockSlot]);
        g_realDeviceBeginStateBlock =
            reinterpret_cast<DeviceBeginStateBlockFn>(original[kDeviceBeginStateBlockSlot]);
        g_realDeviceEndStateBlock =
            reinterpret_cast<DeviceEndStateBlockFn>(original[kDeviceEndStateBlockSlot]);
        Log(
            "D3D9_STATE_BLOCK_ORIGINALS create=%p begin=%p end=%p "
            "slots=%p/%p/%p",
            reinterpret_cast<PVOID>(g_realDeviceCreateStateBlock),
            reinterpret_cast<PVOID>(g_realDeviceBeginStateBlock),
            reinterpret_cast<PVOID>(g_realDeviceEndStateBlock),
            original[kDeviceCreateStateBlockSlot],
            original[kDeviceBeginStateBlockSlot],
            original[kDeviceEndStateBlockSlot]);
        g_realDeviceSetTextureStageState =
            reinterpret_cast<DeviceSetTextureStageStateFn>(original[kDeviceSetTextureStageStateSlot]);
        g_realDeviceCreateVertexDeclaration =
            reinterpret_cast<DeviceCreateVertexDeclarationFn>(original[kDeviceCreateVertexDeclarationSlot]);
        g_realDeviceSetVertexDeclaration =
            reinterpret_cast<DeviceSetVertexDeclarationFn>(original[kDeviceSetVertexDeclarationSlot]);
        g_realDeviceSetFVF =
            reinterpret_cast<DeviceSetFVFFn>(original[kDeviceSetFVFSlot]);
        g_realDeviceSetStreamSource =
            reinterpret_cast<DeviceSetStreamSourceFn>(original[kDeviceSetStreamSourceSlot]);
        g_realDeviceSetStreamSourceFreq =
            reinterpret_cast<DeviceSetStreamSourceFreqFn>(original[kDeviceSetStreamSourceFreqSlot]);
        g_realDeviceSetIndices =
            reinterpret_cast<DeviceSetIndicesFn>(original[kDeviceSetIndicesSlot]);
        g_realDeviceCreateVertexBuffer =
            reinterpret_cast<DeviceCreateVertexBufferFn>(original[kDeviceCreateVertexBufferSlot]);
        g_realDeviceCreateIndexBuffer =
            reinterpret_cast<DeviceCreateIndexBufferFn>(original[kDeviceCreateIndexBufferSlot]);

        hooked[kDeviceGetDeviceCapsSlot] = reinterpret_cast<void*>(HookDeviceGetDeviceCaps);
        hooked[kDeviceResetSlot] = reinterpret_cast<void*>(HookDeviceReset);
        hooked[kDevicePresentSlot] = reinterpret_cast<void*>(HookDevicePresent);
        hooked[kDeviceCreateRenderTargetSlot] = reinterpret_cast<void*>(HookDeviceCreateRenderTarget);
        hooked[kDeviceCreateDepthStencilSurfaceSlot] = reinterpret_cast<void*>(HookDeviceCreateDepthStencilSurface);
        hooked[kDeviceSetRenderTargetSlot] = reinterpret_cast<void*>(HookDeviceSetRenderTarget);
        hooked[kDeviceSetDepthStencilSurfaceSlot] = reinterpret_cast<void*>(HookDeviceSetDepthStencilSurface);
        hooked[kDeviceCreateVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceCreateVertexShader);
        hooked[kDeviceCreatePixelShaderSlot] = reinterpret_cast<void*>(HookDeviceCreatePixelShader);
        if (g_redundantStateCacheEnabled)
        {
            hooked[kDeviceSetRenderStateSlot] = reinterpret_cast<void*>(HookDeviceSetRenderState);
            hooked[kDeviceSetTextureStageStateSlot] =
                reinterpret_cast<void*>(HookDeviceSetTextureStageState);
            hooked[kDeviceSetSamplerStateSlot] = reinterpret_cast<void*>(HookDeviceSetSamplerState);
        }
        if (g_redundantStateCacheEnabled || g_bindingCacheEnabled ||
            g_shaderConstantCacheEnabled)
        {
            hooked[kDeviceCreateStateBlockSlot] = reinterpret_cast<void*>(HookDeviceCreateStateBlock);
            hooked[kDeviceBeginStateBlockSlot] = reinterpret_cast<void*>(HookDeviceBeginStateBlock);
            hooked[kDeviceEndStateBlockSlot] = reinterpret_cast<void*>(HookDeviceEndStateBlock);
        }
        if (g_bindingCacheEnabled && !g_drawTelemetryEnabled)
        {
            hooked[kDeviceSetViewportSlot] = reinterpret_cast<void*>(HookDeviceSetViewport);
            hooked[kDeviceSetTextureSlot] = reinterpret_cast<void*>(HookDeviceSetTexture);
            hooked[kDeviceSetStreamSourceSlot] = reinterpret_cast<void*>(HookDeviceSetStreamSource);
            hooked[kDeviceSetStreamSourceFreqSlot] =
                reinterpret_cast<void*>(HookDeviceSetStreamSourceFreq);
            hooked[kDeviceSetIndicesSlot] = reinterpret_cast<void*>(HookDeviceSetIndices);
            hooked[kDeviceSetVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceSetVertexShader);
            hooked[kDeviceSetPixelShaderSlot] = reinterpret_cast<void*>(HookDeviceSetPixelShader);
            hooked[kDeviceSetVertexDeclarationSlot] =
                reinterpret_cast<void*>(HookDeviceSetVertexDeclaration);
            hooked[kDeviceSetFVFSlot] = reinterpret_cast<void*>(HookDeviceSetFVF);
        }
        if (g_drawTelemetryEnabled)
        {
            hooked[kDeviceSetTransformSlot] =
                reinterpret_cast<void*>(HookDeviceSetTransform);
            hooked[kDeviceGetTransformSlot] =
                reinterpret_cast<void*>(HookDeviceGetTransform);
            hooked[kDeviceMultiplyTransformSlot] =
                reinterpret_cast<void*>(HookDeviceMultiplyTransform);
            hooked[kDeviceGetTextureSlot] =
                reinterpret_cast<void*>(HookDeviceGetTexture);
            hooked[kDeviceGetTextureStageStateSlot] =
                reinterpret_cast<void*>(HookDeviceGetTextureStageState);
            hooked[kDeviceGetSamplerStateSlot] =
                reinterpret_cast<void*>(HookDeviceGetSamplerState);
            hooked[kDeviceGetRenderStateSlot] =
                reinterpret_cast<void*>(HookDeviceGetRenderState);
            hooked[kDeviceGetFVFSlot] = reinterpret_cast<void*>(HookDeviceGetFVF);
            hooked[kDeviceGetIndicesSlot] = reinterpret_cast<void*>(HookDeviceGetIndices);
            hooked[kDeviceGetStreamSourceSlot] =
                reinterpret_cast<void*>(HookDeviceGetStreamSource);
            hooked[kDeviceGetStreamSourceFreqSlot] =
                reinterpret_cast<void*>(HookDeviceGetStreamSourceFreq);
            hooked[kDeviceGetVertexDeclarationSlot] =
                reinterpret_cast<void*>(HookDeviceGetVertexDeclaration);
            hooked[kDeviceGetVertexShaderSlot] =
                reinterpret_cast<void*>(HookDeviceGetVertexShader);
            hooked[kDeviceGetPixelShaderSlot] =
                reinterpret_cast<void*>(HookDeviceGetPixelShader);
            hooked[kDeviceGetVertexShaderConstantFSlot] =
                reinterpret_cast<void*>(HookDeviceGetVertexShaderConstantF);
            hooked[kDeviceGetVertexShaderConstantISlot] =
                reinterpret_cast<void*>(HookDeviceGetVertexShaderConstantI);
            hooked[kDeviceGetVertexShaderConstantBSlot] =
                reinterpret_cast<void*>(HookDeviceGetVertexShaderConstantB);
            hooked[kDeviceGetPixelShaderConstantFSlot] =
                reinterpret_cast<void*>(HookDeviceGetPixelShaderConstantF);
            hooked[kDeviceGetPixelShaderConstantISlot] =
                reinterpret_cast<void*>(HookDeviceGetPixelShaderConstantI);
            hooked[kDeviceGetPixelShaderConstantBSlot] =
                reinterpret_cast<void*>(HookDeviceGetPixelShaderConstantB);
            hooked[kDeviceSetScissorRectSlot] =
                reinterpret_cast<void*>(HookDeviceSetScissorRect);
            hooked[kDeviceGetScissorRectSlot] =
                reinterpret_cast<void*>(HookDeviceGetScissorRect);
            hooked[kDeviceSetSoftwareVertexProcessingSlot] =
                reinterpret_cast<void*>(HookDeviceSetSoftwareVertexProcessing);
            hooked[kDeviceGetSoftwareVertexProcessingSlot] =
                reinterpret_cast<void*>(HookDeviceGetSoftwareVertexProcessing);
            hooked[kDeviceEvictManagedResourcesSlot] =
                reinterpret_cast<void*>(HookDeviceEvictManagedResources);
            hooked[kDeviceGetDirect3DSlot] =
                reinterpret_cast<void*>(HookDeviceGetDirect3D);
            hooked[kDeviceGetCreationParametersSlot] =
                reinterpret_cast<void*>(HookDeviceGetCreationParameters);
            hooked[kDeviceCreateAdditionalSwapChainSlot] =
                reinterpret_cast<void*>(HookDeviceCreateAdditionalSwapChain);
            hooked[kDeviceGetSwapChainSlot] =
                reinterpret_cast<void*>(HookDeviceGetSwapChain);
            hooked[kDeviceGetRasterStatusSlot] =
                reinterpret_cast<void*>(HookDeviceGetRasterStatus);
            hooked[kDeviceSetDialogBoxModeSlot] =
                reinterpret_cast<void*>(HookDeviceSetDialogBoxMode);
            hooked[kDeviceValidateDeviceSlot] =
                reinterpret_cast<void*>(HookDeviceValidateDevice);
            hooked[kDeviceProcessVerticesSlot] =
                reinterpret_cast<void*>(HookDeviceProcessVertices);
            hooked[kDeviceCreateQuerySlot] =
                reinterpret_cast<void*>(HookDeviceCreateQuery);
            hooked[kDeviceTestCooperativeLevelSlot] =
                reinterpret_cast<void*>(HookDeviceTestCooperativeLevel);
            hooked[kDeviceGetAvailableTextureMemSlot] =
                reinterpret_cast<void*>(HookDeviceGetAvailableTextureMem);
            hooked[kDeviceGetDisplayModeSlot] =
                reinterpret_cast<void*>(HookDeviceGetDisplayMode);
            hooked[kDeviceGetBackBufferSlot] =
                reinterpret_cast<void*>(HookDeviceGetBackBuffer);
            hooked[kDeviceGetRenderTargetSlot] =
                reinterpret_cast<void*>(HookDeviceGetRenderTarget);
            hooked[kDeviceGetDepthStencilSurfaceSlot] =
                reinterpret_cast<void*>(HookDeviceGetDepthStencilSurface);
            hooked[kDeviceGetViewportSlot] =
                reinterpret_cast<void*>(HookDeviceGetViewport);
            hooked[kDeviceBeginSceneSlot] = reinterpret_cast<void*>(HookDeviceBeginScene);
            hooked[kDeviceEndSceneSlot] = reinterpret_cast<void*>(HookDeviceEndScene);
            hooked[kDeviceClearSlot] = reinterpret_cast<void*>(HookDeviceClear);
            hooked[kDeviceUpdateSurfaceSlot] = reinterpret_cast<void*>(HookDeviceUpdateSurface);
            hooked[kDeviceUpdateTextureSlot] = reinterpret_cast<void*>(HookDeviceUpdateTexture);
            hooked[kDeviceGetRenderTargetDataSlot] = reinterpret_cast<void*>(HookDeviceGetRenderTargetData);
            hooked[kDeviceGetFrontBufferDataSlot] = reinterpret_cast<void*>(HookDeviceGetFrontBufferData);
            hooked[kDeviceStretchRectSlot] = reinterpret_cast<void*>(HookDeviceStretchRect);
            hooked[kDeviceColorFillSlot] = reinterpret_cast<void*>(HookDeviceColorFill);
            hooked[kDeviceCreateOffscreenPlainSurfaceSlot] =
                reinterpret_cast<void*>(HookDeviceCreateOffscreenPlainSurface);
            hooked[kDeviceSetViewportSlot] = reinterpret_cast<void*>(HookDeviceSetViewport);
            hooked[kDeviceSetVertexShaderSlot] = reinterpret_cast<void*>(HookDeviceSetVertexShader);
            hooked[kDeviceSetPixelShaderSlot] = reinterpret_cast<void*>(HookDeviceSetPixelShader);
            hooked[kDeviceSetTextureSlot] = reinterpret_cast<void*>(HookDeviceSetTexture);
            hooked[kDeviceSetSamplerStateSlot] = reinterpret_cast<void*>(HookDeviceSetSamplerState);
            hooked[kDeviceCreateTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateTexture);
            hooked[kDeviceCreateVolumeTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateVolumeTexture);
            hooked[kDeviceCreateCubeTextureSlot] = reinterpret_cast<void*>(HookDeviceCreateCubeTexture);
            hooked[kDeviceSetRenderStateSlot] = reinterpret_cast<void*>(HookDeviceSetRenderState);
            hooked[kDeviceSetTextureStageStateSlot] = reinterpret_cast<void*>(HookDeviceSetTextureStageState);
            hooked[kDeviceCreateVertexDeclarationSlot] =
                reinterpret_cast<void*>(HookDeviceCreateVertexDeclaration);
            hooked[kDeviceSetVertexDeclarationSlot] =
                reinterpret_cast<void*>(HookDeviceSetVertexDeclaration);
            hooked[kDeviceSetFVFSlot] = reinterpret_cast<void*>(HookDeviceSetFVF);
            hooked[kDeviceSetStreamSourceSlot] = reinterpret_cast<void*>(HookDeviceSetStreamSource);
            hooked[kDeviceSetStreamSourceFreqSlot] =
                reinterpret_cast<void*>(HookDeviceSetStreamSourceFreq);
            hooked[kDeviceSetIndicesSlot] = reinterpret_cast<void*>(HookDeviceSetIndices);
            hooked[kDeviceCreateVertexBufferSlot] =
                reinterpret_cast<void*>(HookDeviceCreateVertexBuffer);
            hooked[kDeviceCreateIndexBufferSlot] =
                reinterpret_cast<void*>(HookDeviceCreateIndexBuffer);
        }
        if (g_drawTelemetryEnabled || g_frameProfilerEnabled)
        {
            hooked[kDeviceDrawPrimitiveSlot] =
                reinterpret_cast<void*>(HookDeviceDrawPrimitive);
            hooked[kDeviceDrawIndexedPrimitiveSlot] =
                reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitive);
            hooked[kDeviceDrawPrimitiveUPSlot] =
                reinterpret_cast<void*>(HookDeviceDrawPrimitiveUP);
            hooked[kDeviceDrawIndexedPrimitiveUPSlot] =
                reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitiveUP);
        }
        if (g_captureShaderConstants || g_shaderConstantCacheEnabled)
        {
            hooked[kDeviceSetVertexShaderConstantFSlot] =
                reinterpret_cast<void*>(HookDeviceSetVertexShaderConstantF);
            hooked[kDeviceSetPixelShaderConstantFSlot] =
                reinterpret_cast<void*>(HookDeviceSetPixelShaderConstantF);
            hooked[kDeviceSetVertexShaderConstantISlot] =
                reinterpret_cast<void*>(HookDeviceSetVertexShaderConstantI);
            hooked[kDeviceSetVertexShaderConstantBSlot] =
                reinterpret_cast<void*>(HookDeviceSetVertexShaderConstantB);
            hooked[kDeviceSetPixelShaderConstantISlot] =
                reinterpret_cast<void*>(HookDeviceSetPixelShaderConstantI);
            hooked[kDeviceSetPixelShaderConstantBSlot] =
                reinterpret_cast<void*>(HookDeviceSetPixelShaderConstantB);
        }

        DWORD oldProtection = 0;
        if (!VirtualProtect(objectVTable, sizeof(void*), PAGE_READWRITE, &oldProtection))
        {
            HeapFree(GetProcessHeap(), 0, hooked);
            Log("D3D9_DEVICE_HOOK_FAILED reason=vtable_pointer_protect");
            return false;
        }

        *objectVTable = hooked;
        DWORD ignored = 0;
        const BOOL restoreProtection =
            VirtualProtect(objectVTable, sizeof(void*), oldProtection, &ignored);
        FlushInstructionCache(GetCurrentProcess(), NULL, 0);

        Log(
            "D3D9_DEVICE_HOOK_INSTALLED device=%p vtable=%p restore_protection=%u",
            device, hooked, restoreProtection ? 1 : 0);
        if (g_drawTelemetryEnabled)
        {
            Log(
                "D3D9_RENDER_TRACE_HOOKS device=%p reset=%u present=%u begin_scene=%u end_scene=%u "
                "clear=%u draw_primitive=%u draw_indexed=%u draw_primitive_up=%u draw_indexed_up=%u max_calls=%lu",
                device,
                (*objectVTable)[kDeviceResetSlot] == reinterpret_cast<void*>(HookDeviceReset) ? 1U : 0U,
                (*objectVTable)[kDevicePresentSlot] == reinterpret_cast<void*>(HookDevicePresent) ? 1U : 0U,
                (*objectVTable)[kDeviceBeginSceneSlot] == reinterpret_cast<void*>(HookDeviceBeginScene) ? 1U : 0U,
                (*objectVTable)[kDeviceEndSceneSlot] == reinterpret_cast<void*>(HookDeviceEndScene) ? 1U : 0U,
                (*objectVTable)[kDeviceClearSlot] == reinterpret_cast<void*>(HookDeviceClear) ? 1U : 0U,
                (*objectVTable)[kDeviceDrawPrimitiveSlot] == reinterpret_cast<void*>(HookDeviceDrawPrimitive) ? 1U : 0U,
                (*objectVTable)[kDeviceDrawIndexedPrimitiveSlot] == reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitive) ? 1U : 0U,
                (*objectVTable)[kDeviceDrawPrimitiveUPSlot] == reinterpret_cast<void*>(HookDeviceDrawPrimitiveUP) ? 1U : 0U,
                (*objectVTable)[kDeviceDrawIndexedPrimitiveUPSlot] == reinterpret_cast<void*>(HookDeviceDrawIndexedPrimitiveUP) ? 1U : 0U,
                static_cast<unsigned long>(g_drawTelemetryMaxCalls));
        }
        if (g_drawTelemetryEnabled)
        {
            void* installedSetRenderState =
                (*objectVTable)[kDeviceSetRenderStateSlot];
            void* expectedSetRenderState =
                reinterpret_cast<void*>(HookDeviceSetRenderState);
            Log(
                "D3D9_DEVICE_HOOK_SLOT_INSTALLED device=%p slot=%u name=SetRenderState "
                "expected=%p actual=%p original=%p verified=%u",
                device,
                static_cast<unsigned>(kDeviceSetRenderStateSlot),
                expectedSetRenderState,
                installedSetRenderState,
                original[kDeviceSetRenderStateSlot],
                installedSetRenderState == expectedSetRenderState ? 1U : 0U);
        }
        return true;
    }

    HRESULT WINAPI HookD3D9CreateDevice(
        IDirect3D9* self,
        UINT adapter,
        D3DDEVTYPE deviceType,
        HWND focusWindow,
        DWORD behaviorFlags,
        D3DPRESENT_PARAMETERS* parameters,
        IDirect3DDevice9** device)
    {
        const void* callerAddress = _ReturnAddress();
        const DWORD createThreadId = GetCurrentThreadId();
        DWORD focusWindowProcessId = 0;
        const DWORD focusWindowThreadId = IsWindow(focusWindow)
            ? GetWindowThreadProcessId(focusWindow, &focusWindowProcessId)
            : 0;

        if (g_forceWindowedCreateDeviceEnabled &&
            parameters &&
            (behaviorFlags & D3DCREATE_ADAPTERGROUP_DEVICE) == 0)
        {
            HWND targetWindow = IsWindow(parameters->hDeviceWindow)
                ? parameters->hDeviceWindow
                : focusWindow;
            if (IsWindow(targetWindow))
            {
                const DWORD oldWidth = parameters->BackBufferWidth;
                const DWORD oldHeight = parameters->BackBufferHeight;
                const BOOL oldWindowed = parameters->Windowed;
                const UINT oldRefresh = parameters->FullScreen_RefreshRateInHz;
                const HWND oldWindow = parameters->hDeviceWindow;
                parameters->BackBufferWidth = g_forcedWindowedBackBufferWidth;
                parameters->BackBufferHeight = g_forcedWindowedBackBufferHeight;
                parameters->Windowed = TRUE;
                parameters->FullScreen_RefreshRateInHz = 0;
                parameters->hDeviceWindow = targetWindow;
                const BOOL changed =
                    oldWidth != parameters->BackBufferWidth ||
                    oldHeight != parameters->BackBufferHeight ||
                    oldWindowed != parameters->Windowed ||
                    oldRefresh != parameters->FullScreen_RefreshRateInHz ||
                    oldWindow != parameters->hDeviceWindow;
                Log(
                    "D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE applied=%u "
                    "old_width=%u old_height=%u old_windowed=%u old_refresh=%u old_window=%p "
                    "new_width=%u new_height=%u new_windowed=1 new_refresh=0 new_window=%p "
                    "focus_window=%p create_thread=%lu focus_window_thread=%lu",
                    changed ? 1U : 0U,
                    oldWidth, oldHeight, oldWindowed ? 1U : 0U,
                    oldRefresh, oldWindow,
                    parameters->BackBufferWidth, parameters->BackBufferHeight,
                    parameters->hDeviceWindow, focusWindow,
                    static_cast<unsigned long>(createThreadId),
                    static_cast<unsigned long>(focusWindowThreadId));
            }
            else
            {
                Log(
                    "D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE_SKIPPED reason=no_valid_window "
                    "focus_window=%p device_window=%p create_thread=%lu",
                    focusWindow, parameters->hDeviceWindow,
                    static_cast<unsigned long>(createThreadId));
            }
        }
        else if (g_forceWindowedCreateDeviceEnabled && parameters &&
                 (behaviorFlags & D3DCREATE_ADAPTERGROUP_DEVICE) != 0)
        {
            Log(
                "D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE_SKIPPED reason=adapter_group_device "
                "flags=0x%08lX",
                static_cast<unsigned long>(behaviorFlags));
        }

        const HWND effectiveDeviceWindow = parameters ? parameters->hDeviceWindow : NULL;
        DWORD effectiveWindowProcessId = 0;
        const DWORD effectiveWindowThreadId = IsWindow(effectiveDeviceWindow)
            ? GetWindowThreadProcessId(effectiveDeviceWindow, &effectiveWindowProcessId)
            : 0;
        Log(
            "D3D9_CREATE_DEVICE_THREAD create_thread=%lu focus_window=%p "
            "focus_window_thread=%lu focus_window_pid=%lu device_window=%p "
            "device_window_thread=%lu device_window_pid=%lu same_focus_window_thread=%u",
            static_cast<unsigned long>(createThreadId), focusWindow,
            static_cast<unsigned long>(focusWindowThreadId),
            static_cast<unsigned long>(focusWindowProcessId), effectiveDeviceWindow,
            static_cast<unsigned long>(effectiveWindowThreadId),
            static_cast<unsigned long>(effectiveWindowProcessId),
            focusWindowThreadId != 0 && focusWindowThreadId == createThreadId ? 1U : 0U);

        if ((g_bindingCacheEnabled || g_shaderConstantCacheEnabled) &&
            (behaviorFlags & D3DCREATE_MULTITHREADED) != 0)
        {
            if (InterlockedExchange(&g_bindingCacheEnabled, FALSE))
                Log("BINDING_CACHE_DISABLED reason=d3dcreate_multithreaded");
            if (InterlockedExchange(&g_shaderConstantCacheEnabled, FALSE))
                Log("SHADER_CONSTANT_CACHE_DISABLED reason=d3dcreate_multithreaded");
        }

        Log(
            "D3D9_CREATE_DEVICE_REQUEST adapter=%u type=%u flags=0x%08lX "
            "width=%u height=%u backbuffer_format=%u windowed=%u "
            "device_window=%p focus_window=%p thread=%lu "
            "request_hardware_vp=%u request_mixed_vp=%u request_software_vp=%u",
            adapter,
            static_cast<unsigned>(deviceType),
            static_cast<unsigned long>(behaviorFlags),
            parameters ? parameters->BackBufferWidth : 0,
            parameters ? parameters->BackBufferHeight : 0,
            parameters ? static_cast<unsigned>(parameters->BackBufferFormat) : 0,
            parameters ? parameters->Windowed : 0,
            parameters ? parameters->hDeviceWindow : NULL,
            focusWindow,
            static_cast<unsigned long>(createThreadId),
            (behaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING) ? 1 : 0,
            (behaviorFlags & D3DCREATE_MIXED_VERTEXPROCESSING) ? 1 : 0,
            (behaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING) ? 1 : 0);

        DWORD finalBehaviorFlags = behaviorFlags;
        BOOL usedSoftwareVertexProcessingRetry = FALSE;
        HRESULT hr = g_realD3D9CreateDevice
            ? g_realD3D9CreateDevice(
                self, adapter, deviceType, focusWindow,
                behaviorFlags, parameters, device)
            : D3DERR_INVALIDCALL;

        Log("D3D9_CREATE_DEVICE_RESULT hr=0x%08lX", static_cast<unsigned long>(hr));

        // Some GMA-class adapters do not advertise hardware transform & lighting.
        // Retry only an explicit HW-VP request rejected as unavailable, only when
        // native caps confirm no HW T&L, and only when the opt-in is enabled.
        // Do not rewrite mixed/software/pure-device requests or retry other errors.
        const DWORD incompatibleVpFlags =
            D3DCREATE_MIXED_VERTEXPROCESSING |
            D3DCREATE_SOFTWARE_VERTEXPROCESSING |
            D3DCREATE_PUREDEVICE;
        if (hr == D3DERR_NOTAVAILABLE &&
            g_softwareVertexProcessingRetryEnabled &&
            g_realD3D9CreateDevice &&
            g_realD3D9GetDeviceCaps &&
            (behaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING) != 0 &&
            (behaviorFlags & incompatibleVpFlags) == 0)
        {
            D3DCAPS9 nativeCaps = {};
            const HRESULT capsHr =
                g_realD3D9GetDeviceCaps(self, adapter, deviceType, &nativeCaps);
            if (SUCCEEDED(capsHr) &&
                (nativeCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) == 0)
            {
                const DWORD retryFlags =
                    (behaviorFlags & ~D3DCREATE_HARDWARE_VERTEXPROCESSING) |
                    D3DCREATE_SOFTWARE_VERTEXPROCESSING;
                if (device)
                    *device = NULL;
                finalBehaviorFlags = retryFlags;
                usedSoftwareVertexProcessingRetry = TRUE;
                Log(
                    "D3D9_CREATE_DEVICE_SWVP_RETRY original_hr=0x%08lX "
                    "native_hw_tnl=0 caps_hr=0x%08lX original_flags=0x%08lX "
                    "retry_flags=0x%08lX",
                    static_cast<unsigned long>(hr),
                    static_cast<unsigned long>(capsHr),
                    static_cast<unsigned long>(behaviorFlags),
                    static_cast<unsigned long>(retryFlags));
                hr = g_realD3D9CreateDevice(
                    self, adapter, deviceType, focusWindow,
                    retryFlags, parameters, device);
                Log(
                    "D3D9_CREATE_DEVICE_SWVP_RETRY_RESULT hr=0x%08lX",
                    static_cast<unsigned long>(hr));
            }
            else
            {
                Log(
                    "D3D9_CREATE_DEVICE_SWVP_RETRY_SKIPPED reason=native_hw_tnl_present_or_caps_failed "
                    "caps_hr=0x%08lX native_dev_caps=0x%08lX",
                    static_cast<unsigned long>(capsHr),
                    static_cast<unsigned long>(nativeCaps.DevCaps));
            }
        }

        if (SUCCEEDED(hr) && device && *device)
        {
            HookD3D9Device(*device);
            if (g_bypassInitialWindowedResetsEnabled &&
                g_forceWindowedCreateDeviceEnabled && parameters &&
                parameters->Windowed &&
                parameters->BackBufferWidth == g_forcedWindowedBackBufferWidth &&
                parameters->BackBufferHeight == g_forcedWindowedBackBufferHeight &&
                IsWindow(parameters->hDeviceWindow))
            {
                g_startupWindowedPresentParameters = *parameters;
                InterlockedExchangePointer(&g_startupWindowedDevice, reinterpret_cast<PVOID>(*device));
                InterlockedExchange(&g_startupWindowedCreateThreadId, static_cast<LONG>(GetCurrentThreadId()));
                InterlockedExchange(&g_startupWindowedCreateTick, static_cast<LONG>(GetTickCount()));
                InterlockedExchange(&g_startupWindowedResetBypassCount, 0);
                Log("STARTUP_WINDOWED_DEVICE_CAPTURED device=%p width=%u height=%u format=%u window=%p thread=%lu",
                    *device, parameters->BackBufferWidth, parameters->BackBufferHeight,
                    static_cast<unsigned>(parameters->BackBufferFormat), parameters->hDeviceWindow,
                    static_cast<unsigned long>(GetCurrentThreadId()));
            }
            CaptureCurrentSurfaceState(*device);
            CaptureCurrentViewport(*device);
            // A non-multithreaded D3D9 device belongs to its creation thread.
            // Seed the binding-cache owner here instead of trusting whichever
            // thread happens to issue the first setter.
            if (g_bindingCacheEnabled || g_shaderConstantCacheEnabled)
                InterlockedExchange(
                    &g_bindingCacheThreadId,
                    static_cast<LONG>(GetCurrentThreadId()));
        }

        Log(
            "D3D9_CREATE_DEVICE_FINAL_RESULT hr=0x%08lX "
            "initial_flags=0x%08lX actual_flags=0x%08lX "
            "vertex_processing_mode=%s software_vp_retry=%u device=%p",
            static_cast<unsigned long>(hr),
            static_cast<unsigned long>(behaviorFlags),
            static_cast<unsigned long>(finalBehaviorFlags),
            (finalBehaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING) ? "software" :
                ((finalBehaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING) ? "hardware" :
                    ((finalBehaviorFlags & D3DCREATE_MIXED_VERTEXPROCESSING) ? "mixed" : "unspecified")),
            usedSoftwareVertexProcessingRetry ? 1U : 0U,
            SUCCEEDED(hr) && device ? *device : NULL);

        TraceD3D9ApiFailure("HookD3D9CreateDevice", callerAddress, hr);
        return hr;
    }

    IDirect3D9* WINAPI HookDirect3DCreate9(UINT sdkVersion)
    {
        IDirect3D9* d3d = g_realDirect3DCreate9
            ? g_realDirect3DCreate9(sdkVersion)
            : NULL;

        Log("DIRECT3DCREATE9 sdk=%u result=%p", sdkVersion, d3d);
        if (!d3d)
            return NULL;

        void*** objectVTable = reinterpret_cast<void***>(d3d);
        if (!objectVTable || !*objectVTable)
            return d3d;

        void** original = *objectVTable;
        if (original[kD3D9CreateDeviceSlot] == reinterpret_cast<void*>(HookD3D9CreateDevice))
            return d3d;

        void** hooked = static_cast<void**>(
            HeapAlloc(GetProcessHeap(), 0, sizeof(void*) * kD3D9InterfaceSlots));
        if (!hooked)
        {
            Log("D3D9_INTERFACE_HOOK_FAILED reason=out_of_memory");
            return d3d;
        }

        CopyMemory(hooked, original, sizeof(void*) * kD3D9InterfaceSlots);
        g_realD3D9GetAdapterIdentifier =
            reinterpret_cast<D3D9GetAdapterIdentifierFn>(original[kD3D9GetAdapterIdentifierSlot]);
        g_realD3D9GetAdapterDisplayMode =
            reinterpret_cast<D3D9GetAdapterDisplayModeFn>(original[kD3D9GetAdapterDisplayModeSlot]);
        g_realD3D9CheckDeviceType =
            reinterpret_cast<D3D9CheckDeviceTypeFn>(original[kD3D9CheckDeviceTypeSlot]);
        g_realD3D9CheckDeviceFormat =
            reinterpret_cast<D3D9CheckDeviceFormatFn>(original[kD3D9CheckDeviceFormatSlot]);
        g_realD3D9CheckDepthStencilMatch =
            reinterpret_cast<D3D9CheckDepthStencilMatchFn>(original[kD3D9CheckDepthStencilMatchSlot]);
        g_realD3D9GetDeviceCaps =
            reinterpret_cast<D3D9GetDeviceCapsFn>(original[kD3D9GetDeviceCapsSlot]);
        g_realD3D9CreateDevice =
            reinterpret_cast<D3D9CreateDeviceFn>(original[kD3D9CreateDeviceSlot]);

        hooked[kD3D9GetAdapterIdentifierSlot] = reinterpret_cast<void*>(HookD3D9GetAdapterIdentifier);
        hooked[kD3D9GetAdapterDisplayModeSlot] = reinterpret_cast<void*>(HookD3D9GetAdapterDisplayMode);
        hooked[kD3D9CheckDeviceTypeSlot] = reinterpret_cast<void*>(HookD3D9CheckDeviceType);
        hooked[kD3D9CheckDeviceFormatSlot] = reinterpret_cast<void*>(HookD3D9CheckDeviceFormat);
        hooked[kD3D9CheckDepthStencilMatchSlot] = reinterpret_cast<void*>(HookD3D9CheckDepthStencilMatch);
        hooked[kD3D9GetDeviceCapsSlot] = reinterpret_cast<void*>(HookD3D9GetDeviceCaps);
        hooked[kD3D9CreateDeviceSlot] = reinterpret_cast<void*>(HookD3D9CreateDevice);

        DWORD oldProtection = 0;
        if (!VirtualProtect(objectVTable, sizeof(void*), PAGE_READWRITE, &oldProtection))
        {
            HeapFree(GetProcessHeap(), 0, hooked);
            Log("D3D9_INTERFACE_HOOK_FAILED reason=vtable_pointer_protect");
            return d3d;
        }

        *objectVTable = hooked;
        DWORD ignored = 0;
        VirtualProtect(objectVTable, sizeof(void*), oldProtection, &ignored);
        FlushInstructionCache(GetCurrentProcess(), NULL, 0);

        Log("D3D9_INTERFACE_HOOK_INSTALLED interface=%p", d3d);
        return d3d;
    }

    bool HookD3D9Import()
    {
        HMODULE exe = GetModuleHandleW(NULL);
        if (!exe || !Is32BitPE(exe))
            return false;

        BYTE* base = reinterpret_cast<BYTE*>(exe);
        IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        IMAGE_NT_HEADERS32* nt =
            reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);

        const IMAGE_DATA_DIRECTORY importDirectory =
            nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (importDirectory.VirtualAddress == 0)
        {
            Log("D3D9_IAT_HOOK_NOT_INSTALLED reason=no_import_directory");
            return false;
        }

        IMAGE_IMPORT_DESCRIPTOR* descriptor =
            reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
                base + importDirectory.VirtualAddress);

        bool foundD3D9 = false;
        bool installed = false;

        for (; descriptor->Name != 0; ++descriptor)
        {
            const char* moduleName =
                reinterpret_cast<const char*>(base + descriptor->Name);

            if (_stricmp(moduleName, "d3d9.dll") != 0)
                continue;

            foundD3D9 = true;
            if (descriptor->OriginalFirstThunk == 0)
            {
                Log("D3D9_IAT_HOOK_SKIPPED reason=no_original_thunk");
                continue;
            }

            IMAGE_THUNK_DATA32* names =
                reinterpret_cast<IMAGE_THUNK_DATA32*>(
                    base + descriptor->OriginalFirstThunk);
            IMAGE_THUNK_DATA32* addresses =
                reinterpret_cast<IMAGE_THUNK_DATA32*>(
                    base + descriptor->FirstThunk);

            for (; names->u1.AddressOfData != 0; ++names, ++addresses)
            {
                if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal))
                    continue;

                IMAGE_IMPORT_BY_NAME* importByName =
                    reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(
                        base + names->u1.AddressOfData);

                if (strcmp(
                    reinterpret_cast<const char*>(importByName->Name),
                    "Direct3DCreate9") != 0)
                    continue;

                void* current = reinterpret_cast<void*>(
                    static_cast<ULONG_PTR>(addresses->u1.Function));
                if (current == reinterpret_cast<void*>(HookDirect3DCreate9))
                {
                    installed = true;
                    continue;
                }

                g_realDirect3DCreate9 =
                    reinterpret_cast<Direct3DCreate9Fn>(current);

                DWORD oldProtection = 0;
                if (!VirtualProtect(
                    &addresses->u1.Function,
                    sizeof(addresses->u1.Function),
                    PAGE_READWRITE,
                    &oldProtection))
                {
                    Log("D3D9_IAT_HOOK_FAILED reason=iat_protect");
                    continue;
                }

                InterlockedExchange(
                    reinterpret_cast<volatile LONG*>(&addresses->u1.Function),
                    static_cast<LONG>(
                        reinterpret_cast<ULONG_PTR>(HookDirect3DCreate9)));

                DWORD ignored = 0;
                VirtualProtect(
                    &addresses->u1.Function,
                    sizeof(addresses->u1.Function),
                    oldProtection,
                    &ignored);

                FlushInstructionCache(
                    GetCurrentProcess(),
                    &addresses->u1.Function,
                    sizeof(addresses->u1.Function));

                installed = true;
                Log(
                    "D3D9_IAT_HOOK_INSTALLED original=%p replacement=%p",
                    current, reinterpret_cast<void*>(HookDirect3DCreate9));
            }
        }

        if (!foundD3D9)
            Log("D3D9_IAT_HOOK_NOT_INSTALLED reason=d3d9_import_not_found");
        else if (!installed)
            Log("D3D9_IAT_HOOK_NOT_INSTALLED reason=direct3dcreate9_not_patched");

        return installed;
    }

    DWORD WINAPI BootstrapThread(void*)
    {
        OpenLogAndPaths();
        Log("IV LEGACY SHADER ENGINE instrumentation build starting");
        Log("PROCESS pointer_size=%u", static_cast<unsigned>(sizeof(void*)));

        g_telemetryEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnableD3D9Telemetry", 1, g_iniPath) != 0;
        g_shaderFallbacksEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnableShaderFallbacks", 0, g_iniPath) != 0;

        g_captureShaderBytecode =
            GetPrivateProfileIntW(
                L"General", L"CaptureShaderBytecode", 0, g_iniPath) != 0;
        g_sm2CompatibilityModeEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnableSM2CompatibilityMode", 0, g_iniPath) != 0;
        g_pixelShader30CapabilityProbeEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnablePS30CapabilityProbe", 0, g_iniPath) != 0;

        if (g_pixelShader30CapabilityProbeEnabled)
        {
            if (g_shaderFallbacksEnabled)
                Log("SHADER_FALLBACKS_SUPPRESSED reason=ps30_capability_probe_is_diagnostic_only");
            if (g_sm2CompatibilityModeEnabled)
                Log("SM2_COMPATIBILITY_MODE_SUPPRESSED reason=ps30_capability_probe_is_pixel_only");
            g_shaderFallbacksEnabled = FALSE;
            g_sm2CompatibilityModeEnabled = FALSE;
            g_telemetryEnabled = TRUE;
            g_captureShaderBytecode = TRUE;
            Log(
                "PS30_CAPABILITY_PROBE_ENABLED pixel_shader_only=1 "
                "vertex_shader_caps_unchanged=1 shader_fallbacks=0 "
                "bytecode_capture=1 requires_strict_gtaiv_1_0_4_0=1");
        }
        else
        {
            if (g_shaderFallbacksEnabled)
                Log("SHADER_FALLBACKS_ENABLED map=IVLegacyShaderFallbacks.ini");

            if (g_sm2CompatibilityModeEnabled)
            {
                g_telemetryEnabled = TRUE;
                g_captureShaderBytecode = TRUE;
                Log(
                    "SM2_COMPATIBILITY_MODE_ENABLED virtual_caps=vs_3_0,ps_3_0 "
                    "native_shader_hardware_unchanged=1 bytecode_capture=1 "
                    "requires_strict_gtaiv_1_0_4_0=1");
            }
        }
        g_captureMaxFiles = GetPrivateProfileIntW(
            L"General", L"CaptureMaxFiles", 1024, g_iniPath);
        g_drawTelemetryEnabled =
            GetPrivateProfileIntW(
                L"General", L"CaptureDrawTelemetry", 0, g_iniPath) != 0;
        g_specularEnableBypassOnceEnabled =
            GetPrivateProfileIntW(
                L"General", L"BypassSpecularEnableOnce", 0, g_iniPath) != 0;
        if (g_specularEnableBypassOnceEnabled)
        {
            // The bypass is installed through the device-vtable hook, so make
            // sure the diagnostic path is active even if ordinary telemetry
            // was disabled in the user's INI.
            g_telemetryEnabled = TRUE;
            g_drawTelemetryEnabled = TRUE;
            Log("SPECULAR_ENABLE_BYPASS_REQUESTED state=29 value=1 one_shot=1 default=off");
        }
        g_drawTelemetryMaxCalls = GetPrivateProfileIntW(
            L"General", L"CaptureDrawMaxCalls", 4096, g_iniPath);
        g_materialStateLogMaxRecords = GetPrivateProfileIntW(
            L"General", L"CaptureMaterialStateMaxRecords", 4096, g_iniPath);
        if (g_materialStateLogMaxRecords == 0)
            g_materialStateLogMaxRecords = 1;
        if (g_materialStateLogMaxRecords > 4096)
            g_materialStateLogMaxRecords = 4096;
        if (g_pixelShader30CapabilityProbeEnabled && g_drawTelemetryEnabled)
        {
            Log(
                "STARTUP_D3D_TRACE_ENABLED material_state_records=%lu draw_calls=%lu",
                static_cast<unsigned long>(g_materialStateLogMaxRecords),
                static_cast<unsigned long>(g_drawTelemetryMaxCalls));
        }
        g_redundantStateCacheEnabled = GetPrivateProfileIntW(
            L"General", L"EnableRedundantStateCache", 0, g_iniPath) != 0;
        g_bindingCacheEnabled = GetPrivateProfileIntW(
            L"General", L"EnableBindingCache", 0, g_iniPath) != 0;
        g_shaderConstantCacheEnabled = GetPrivateProfileIntW(
            L"General", L"EnableShaderConstantCache", 0, g_iniPath) != 0;
        if (g_bindingCacheEnabled)
        {
            InvalidateBindingCache(NULL);
            Log("BINDING_CACHE_ENABLED groups=texture,vertex_stream,index_buffer,vertex_shader,pixel_shader,vertex_format "
                "thread_policy=single_device_single_thread state_block_policy=disable default=off");
        }
        if (g_shaderConstantCacheEnabled)
        {
            InvalidateShaderConstantCache();
            Log("SHADER_CONSTANT_CACHE_ENABLED groups=vs_float,ps_float,vs_int,ps_int,vs_bool,ps_bool "
                "range_compare=bitwise state_block_policy=disable default=off");
        }
        g_stateCacheReportFrames = GetPrivateProfileIntW(
            L"General", L"StateCacheReportFrames", 120, g_iniPath);
        if (g_stateCacheReportFrames == 0)
            g_stateCacheReportFrames = 1;
        if (g_stateCacheReportFrames > 600)
            g_stateCacheReportFrames = 600;
        if (g_redundantStateCacheEnabled)
        {
            InvalidateRedundantStateCache(NULL);
            Log(
                "REDUNDANT_STATE_CACHE_ENABLED groups=render_state,texture_stage,sampler "
                "report_frames=%lu state_block_policy=disable_on_use default=off",
                static_cast<unsigned long>(g_stateCacheReportFrames));
        }
        g_frameProfilerEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnableFrameProfiler", 0, g_iniPath) != 0;
        g_frameProfilerWindowFrames = GetPrivateProfileIntW(
            L"General", L"FrameProfilerWindowFrames", 120, g_iniPath);
        if (g_frameProfilerWindowFrames == 0)
            g_frameProfilerWindowFrames = 1;
        if (g_frameProfilerWindowFrames > kMaxFrameProfilerWindow)
            g_frameProfilerWindowFrames = kMaxFrameProfilerWindow;
        if (g_frameProfilerEnabled)
        {
            LARGE_INTEGER frequency = {};
            if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0)
            {
                g_qpcFrequency = frequency.QuadPart;
                Log(
                    "FRAME_PROFILER_ENABLED qpc_frequency=%lld window_frames=%lu "
                    "draw_methods=4 gpu_time=not_measured",
                    static_cast<long long>(g_qpcFrequency),
                    static_cast<unsigned long>(g_frameProfilerWindowFrames));
            }
            else
            {
                g_frameProfilerEnabled = FALSE;
                Log("FRAME_PROFILER_DISABLED reason=qpc_frequency_unavailable");
            }
        }
        g_captureShaderConstants =
            GetPrivateProfileIntW(
                L"General", L"CaptureShaderConstants", 0, g_iniPath) != 0;
        g_captureShaderConstantMaxRecords = GetPrivateProfileIntW(
            L"General", L"CaptureShaderConstantMaxRecords", 2048, g_iniPath);
        if (g_captureShaderConstantMaxRecords == 0)
            g_captureShaderConstantMaxRecords = 1;
        if (g_captureShaderConstantMaxRecords > 8192)
            g_captureShaderConstantMaxRecords = 8192;
        if (g_drawTelemetryMaxCalls == 0)
            g_drawTelemetryMaxCalls = 1;
        if (g_drawTelemetryMaxCalls > 65536)
            g_drawTelemetryMaxCalls = 65536;
        if (g_drawTelemetryEnabled)
        {
            Log(
                "DRAW_TELEMETRY_ENABLED max_calls=%lu",
                static_cast<unsigned long>(g_drawTelemetryMaxCalls));
        }
        if (g_captureMaxFiles == 0)
            g_captureMaxFiles = 1;
        if (g_captureMaxFiles > 4096)
            g_captureMaxFiles = 4096;

        if (g_captureShaderConstants)
        {
            FILETIME captureTime = {};
            GetSystemTimeAsFileTime(&captureTime);
            g_shaderConstantCaptureSession =
                (static_cast<unsigned __int64>(captureTime.dwHighDateTime) << 32) |
                captureTime.dwLowDateTime;
            g_shaderConstantCaptureSession ^=
                static_cast<unsigned __int64>(GetCurrentProcessId()) << 17;

            _snwprintf_s(
                g_shaderConstantCaptureDirectory,
                MAX_PATH,
                _TRUNCATE,
                L"%s\\IVLegacyConstants",
                g_gameDirectory);
            if (CreateDirectoryW(g_shaderConstantCaptureDirectory, NULL) ||
                GetLastError() == ERROR_ALREADY_EXISTS)
            {
                Log(
                    "SHADER_CONSTANT_CAPTURE_ENABLED directory=IVLegacyConstants max_records_per_stage=%lu",
                    static_cast<unsigned long>(g_captureShaderConstantMaxRecords));
            }
            else
            {
                g_captureShaderConstants = FALSE;
                Log("SHADER_CONSTANT_CAPTURE_DISABLED reason=cannot_create_capture_directory");
            }
        }

        if (g_captureShaderBytecode)
        {
            _snwprintf_s(
                g_captureDirectory,
                MAX_PATH,
                _TRUNCATE,
                L"%s\\IVLegacyCaptures",
                g_gameDirectory);
            if (CreateDirectoryW(g_captureDirectory, NULL) ||
                GetLastError() == ERROR_ALREADY_EXISTS)
            {
                Log(
                    "SHADER_CAPTURE_ENABLED directory=IVLegacyCaptures max_files=%lu",
                    static_cast<unsigned long>(g_captureMaxFiles));
            }
            else
            {
                g_captureShaderBytecode = FALSE;
                Log("SHADER_CAPTURE_DISABLED reason=cannot_create_capture_directory");
            }
        }

        g_softwareVertexProcessingRetryEnabled =
            GetPrivateProfileIntW(
                L"General", L"EnableSoftwareVertexProcessingRetry", 0, g_iniPath) != 0;
        if (g_softwareVertexProcessingRetryEnabled)
            Log("SOFTWARE_VERTEX_PROCESSING_RETRY_ENABLED default=off policy=hardware_request_rejected_no_hw_tnl_only");

        g_forceWindowedCreateDeviceEnabled =
            GetPrivateProfileIntW(
                L"General", L"ForceWindowedCreateDevice", 0, g_iniPath) != 0;
        g_forcedWindowedBackBufferWidth = GetPrivateProfileIntW(
            L"General", L"ForceWindowedCreateDeviceWidth", 800, g_iniPath);
        g_forcedWindowedBackBufferHeight = GetPrivateProfileIntW(
            L"General", L"ForceWindowedCreateDeviceHeight", 600, g_iniPath);
        g_bypassInitialWindowedResetsEnabled =
            GetPrivateProfileIntW(
                L"General", L"PreserveWindowedDeviceOnStartupReset", 0, g_iniPath) != 0;
        if (g_forcedWindowedBackBufferWidth < 320 ||
            g_forcedWindowedBackBufferWidth > 4096)
            g_forcedWindowedBackBufferWidth = 800;
        if (g_forcedWindowedBackBufferHeight < 240 ||
            g_forcedWindowedBackBufferHeight > 2160)
            g_forcedWindowedBackBufferHeight = 600;
        if (g_forceWindowedCreateDeviceEnabled)
            Log(
                "FORCE_WINDOWED_CREATE_DEVICE_ENABLED width=%lu height=%lu "
                "policy=valid_window_required adapter_group_skipped default=off",
                static_cast<unsigned long>(g_forcedWindowedBackBufferWidth),
                static_cast<unsigned long>(g_forcedWindowedBackBufferHeight));

        const BOOL strictVersion =
            GetPrivateProfileIntW(
                L"General", L"StrictGTAIV1040", 1, g_iniPath) != 0;

        if (g_bypassInitialWindowedResetsEnabled &&
            (!strictVersion || !g_forceWindowedCreateDeviceEnabled))
        {
            g_bypassInitialWindowedResetsEnabled = FALSE;
            Log("STARTUP_WINDOWED_RESET_BYPASS_DISABLED reason=strict_target_or_forced_windowed_create_required");
        }
        if (g_bypassInitialWindowedResetsEnabled)
            Log("STARTUP_WINDOWED_RESET_BYPASS_ENABLED max_resets=2 max_age_ms=30000 requires_same_device_thread_and_expected_reset_parameters default=off");

        if (!strictVersion && g_softwareVertexProcessingRetryEnabled)
        {
            g_softwareVertexProcessingRetryEnabled = FALSE;
            Log("SOFTWARE_VERTEX_PROCESSING_RETRY_DISABLED reason=strict_version_gate_disabled");
        }
        if (!strictVersion && g_forceWindowedCreateDeviceEnabled)
        {
            g_forceWindowedCreateDeviceEnabled = FALSE;
            Log("FORCE_WINDOWED_CREATE_DEVICE_DISABLED reason=strict_version_gate_disabled");
        }
        if (!strictVersion && g_specularEnableBypassOnceEnabled)
        {
            g_specularEnableBypassOnceEnabled = FALSE;
            Log("SPECULAR_ENABLE_BYPASS_DISABLED reason=strict_version_gate_disabled");
        }

        if (!strictVersion && g_sm2CompatibilityModeEnabled)
        {
            g_sm2CompatibilityModeEnabled = FALSE;
            Log("SM2_COMPATIBILITY_MODE_DISABLED reason=strict_version_gate_disabled");
        }

        if (!strictVersion && g_shaderFallbacksEnabled)
        {
            g_shaderFallbacksEnabled = FALSE;
            Log("SHADER_FALLBACKS_DISABLED reason=strict_version_gate_disabled");
        }
        if (!strictVersion)
        {
            if (g_bindingCacheEnabled)
            {
                g_bindingCacheEnabled = FALSE;
                Log("BINDING_CACHE_DISABLED reason=strict_version_gate_disabled");
            }
            if (g_shaderConstantCacheEnabled)
            {
                g_shaderConstantCacheEnabled = FALSE;
                Log("SHADER_CONSTANT_CACHE_DISABLED reason=strict_version_gate_disabled");
            }
            if (g_redundantStateCacheEnabled)
            {
                g_redundantStateCacheEnabled = FALSE;
                Log("STATE_CACHE_DISABLED reason=strict_version_gate_disabled");
            }
        }

        if (!ValidateTargetExecutable(strictVersion))
        {
            Log("BOOTSTRAP_STOP reason=target_validation_failed");
            return 0;
        }

        if (g_specularEnableBypassOnceEnabled)
        {
            Log("SPECULAR_ENABLE_BYPASS_ARMED state=29 value=1 one_shot=1 strict_target=GTAIV_1.0.4.0");
        }

        if (!strictVersion)
            Log("WARNING non-1.0.4.0 executable may use different runtime behavior; telemetry only");

        if (!g_telemetryEnabled)
        {
            Log("BOOTSTRAP_STOP reason=telemetry_disabled_in_ini");
            return 0;
        }

        if (!HookD3D9Import())
            Log("BOOTSTRAP_WARNING D3D9 import hook could not be installed");

        Log(
            "BOOTSTRAP_COMPLETE target=GTAIV_1.0.4.0 telemetry=%u",
            g_telemetryEnabled ? 1 : 0);
        return 0;
    }

    void InitializePluginOnce()
    {
        if (InterlockedCompareExchange(&g_bootstrapStarted, 1, 0) == 0)
        {
            BootstrapThread(NULL);
            InterlockedExchange(&g_bootstrapCompleted, 1);
            return;
        }

        // Ultimate ASI Loader calls InitializeASI immediately after LoadLibrary.
        // Another loader may already have started the DllMain fallback worker.
        while (InterlockedCompareExchange(&g_bootstrapCompleted, 0, 0) == 0)
            Sleep(0);
    }

    DWORD WINAPI BootstrapWorkerThread(void*)
    {
        InitializePluginOnce();
        return 0;
    }
}

extern "C" __declspec(dllexport) void InitializeASI()
{
    // Official Ultimate ASI Loader entry point; called outside the loader lock.
    InitializePluginOnce();
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);

        // Compatibility fallback for ASI loaders that only call LoadLibrary.
        // Keep DllMain limited to creating the worker; initialization runs later.
        HANDLE thread = CreateThread(NULL, 0, BootstrapWorkerThread, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
        else
            OutputDebugStringA("[IVLegacy] Failed to create bootstrap thread.\n");
    }

    return TRUE;
}
