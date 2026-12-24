#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace
{
    struct FakeComObject
    {
        void** vtable;
    };

    void* g_fakeD3D9VTable[17] = {};
    void* g_fakeDeviceVTable[119] = {};
    FakeComObject g_fakeD3D9 = {};
    FakeComObject g_fakeDevice = {};
    FakeComObject g_fakeVertexShader = {};
    FakeComObject g_fakePixelShaderObjects[4] = {};
    FakeComObject g_fakeTexture = {};
    FakeComObject g_fakeVertexDeclaration = {};
    FakeComObject g_fakeVertexBuffer = {};
    FakeComObject g_fakeIndexBuffer = {};
    D3DVIEWPORT9 g_fakeViewport = { 0, 0, 64, 64, 0.0f, 1.0f };
    void* g_fakeShaderVTable[3] = {};
    void* g_fakeTextureVTable[3] = {};
    DWORD g_fakeLastPixelShaderVersion = 0;
    DWORD g_fakeLastVertexShaderVersion = 0;
    volatile LONG g_fakePixelShaderCreateCount = 0;
    volatile LONG g_fakeHardwareTnlEnabled = TRUE;
    volatile LONG g_fakeCreateDeviceCalls = 0;
    volatile LONG g_fakeLastCreateDeviceFlags = 0;
    volatile LONG g_fakeCreateDeviceWindowed[4] = {};
    volatile LONG g_fakeCreateDeviceWidth[4] = {};
    volatile LONG g_fakeCreateDeviceHeight[4] = {};
    volatile LONG g_fakeCreateDeviceRefresh[4] = {};
    volatile LONG g_fakeVertexShaderCreateCount = 0;
    volatile LONG g_fakePixelShaderObjectCount = 0;
    volatile LONG g_fakeGetRenderTargetCount = 0;
    volatile LONG g_fakeGetDepthStencilSurfaceCount = 0;
    volatile LONG g_fakeRaiseResetException = 0;
    volatile LONG g_fakeDeviceResetCalls = 0;
    volatile LONG g_fakeSetRenderStateCalls = 0;
    volatile LONG g_fakeSetTextureStageStateCalls = 0;
    volatile LONG g_fakeSetSamplerStateCalls = 0;
    volatile LONG g_fakeBeginStateBlockCalls = 0;
    volatile LONG g_fakeCreateStateBlockCalls = 0;
    volatile LONG g_fakeEndStateBlockCalls = 0;
    volatile LONG g_fakeGetRenderStateCalls = 0;
    enum FakeReadbackIndex
    {
        kFakeReadbackGetRenderState = 0,
        kFakeReadbackGetFVF,
        kFakeReadbackGetIndices,
        kFakeReadbackGetStreamSource,
        kFakeReadbackGetStreamSourceFreq,
        kFakeReadbackGetVertexDeclaration,
        kFakeReadbackGetVertexShader,
        kFakeReadbackGetPixelShader,
        kFakeReadbackGetVertexShaderConstantF,
        kFakeReadbackGetVertexShaderConstantI,
        kFakeReadbackGetVertexShaderConstantB,
        kFakeReadbackGetPixelShaderConstantF,
        kFakeReadbackGetPixelShaderConstantI,
        kFakeReadbackGetPixelShaderConstantB,
        kFakeReadbackCount
    };
    volatile LONG g_fakeReadbackFailureMask = 0;
    volatile LONG g_fakeReadbackCalls[kFakeReadbackCount] = {};
    HRESULT FakeReadbackResult(FakeReadbackIndex index);
    volatile LONG g_fakeSetViewportCalls = 0;
    volatile LONG g_fakeBeginSceneCalls = 0;
    volatile LONG g_fakeEndSceneCalls = 0;
    volatile LONG g_fakeClearCalls = 0;
    volatile LONG g_fakeFailBeginScene = 0;
    volatile LONG g_fakeFailEndScene = 0;
    volatile LONG g_fakeFailUpdateSurface = 0;
    volatile LONG g_fakeFailUpdateTexture = 0;
    volatile LONG g_fakeFailGetFrontBufferData = 0;
    volatile LONG g_fakeFailStretchRect = 0;
    volatile LONG g_fakeFailColorFill = 0;
    volatile LONG g_fakeFailCreateOffscreenPlainSurface = 0;
    volatile LONG g_fakeFailClear = 0;
    volatile LONG g_fakeUpdateSurfaceCalls = 0;
    volatile LONG g_fakeUpdateTextureCalls = 0;
    volatile LONG g_fakeGetRenderTargetDataCalls = 0;
    volatile LONG g_fakeGetFrontBufferDataCalls = 0;
    volatile LONG g_fakeStretchRectCalls = 0;
    volatile LONG g_fakeColorFillCalls = 0;
    volatile LONG g_fakeCreateOffscreenPlainSurfaceCalls = 0;
    volatile LONG g_fakeFailGetRenderTargetData = 0;
    volatile LONG g_fakeTestCooperativeLevelCalls = 0;
    volatile LONG g_fakeGetAvailableTextureMemCalls = 0;
    volatile LONG g_fakeFailTestCooperativeLevel = 0;
    volatile LONG g_fakeGetDisplayModeCalls = 0;
    volatile LONG g_fakeGetBackBufferCalls = 0;
    volatile LONG g_fakeGetViewportCalls = 0;
    volatile LONG g_fakeEvictManagedResourcesCalls = 0;
    volatile LONG g_fakeGetDirect3DCalls = 0;
    volatile LONG g_fakeGetCreationParametersCalls = 0;
    volatile LONG g_fakeCreateAdditionalSwapChainCalls = 0;
    volatile LONG g_fakeGetSwapChainCalls = 0;
    volatile LONG g_fakeGetRasterStatusCalls = 0;
    volatile LONG g_fakeSetDialogBoxModeCalls = 0;
    volatile LONG g_fakeValidateDeviceCalls = 0;
    volatile LONG g_fakeProcessVerticesCalls = 0;
    volatile LONG g_fakeCreateQueryCalls = 0;
    volatile LONG g_fakeSetVertexFloatConstantsCalls = 0;
    volatile LONG g_fakeSetPixelFloatConstantsCalls = 0;
    volatile LONG g_fakeSetVertexIntegerConstantsCalls = 0;
    volatile LONG g_fakeSetPixelIntegerConstantsCalls = 0;
    volatile LONG g_fakeSetVertexBooleanConstantsCalls = 0;
    volatile LONG g_fakeSetPixelBooleanConstantsCalls = 0;
    volatile LONG g_fakeSetTextureCalls = 0;
    volatile LONG g_fakeSetStreamSourceCalls = 0;
    volatile LONG g_fakeSetStreamSourceFreqCalls = 0;
    volatile LONG g_fakeSetIndicesCalls = 0;
    volatile LONG g_fakeSetVertexShaderCalls = 0;
    volatile LONG g_fakeSetPixelShaderCalls = 0;
    volatile LONG g_fakeSetVertexDeclarationCalls = 0;
    volatile LONG g_fakeSetFVFCalls = 0;
    DWORD g_syntheticPs3PixelShader[18] = {};
    DWORD g_syntheticPs3PixelShaderAlt[18] = {};
    DWORD g_syntheticVs3VertexShader[11] = {};

    DWORD MakeShaderRegisterToken(DWORD registerType, DWORD registerIndex)
    {
        return 0x80000000UL
            | ((registerIndex & 0x7FFUL))
            | (0xFUL << 16)
            | ((registerType & 0x7UL) << 28)
            | ((registerType & 0x18UL) << 8);
    }

    DWORD MakeShaderSourceToken(
        DWORD registerType,
        DWORD registerIndex,
        DWORD swizzle = 0xE4)
    {
        return 0x80000000UL
            | ((registerIndex & 0x7FFUL))
            | ((swizzle & 0xFFUL) << 16)
            | ((registerType & 0x7UL) << 28)
            | ((registerType & 0x18UL) << 8);
    }

    void BuildSyntheticVs3Shader()
    {
        DWORD index = 0;
        g_syntheticVs3VertexShader[index++] = 0xFFFE0300UL;
        // dcl_position v0
        g_syntheticVs3VertexShader[index++] = (2UL << 24) | 31UL;
        g_syntheticVs3VertexShader[index++] = 0x80000000UL;
        g_syntheticVs3VertexShader[index++] = MakeShaderRegisterToken(1, 0);
        // dcl_position o0
        g_syntheticVs3VertexShader[index++] = (2UL << 24) | 31UL;
        g_syntheticVs3VertexShader[index++] = 0x80000000UL;
        g_syntheticVs3VertexShader[index++] = MakeShaderRegisterToken(6, 0);
        // mov o0, v0
        g_syntheticVs3VertexShader[index++] = (2UL << 24) | 1UL;
        g_syntheticVs3VertexShader[index++] = MakeShaderRegisterToken(6, 0);
        g_syntheticVs3VertexShader[index++] = MakeShaderSourceToken(1, 0);
        g_syntheticVs3VertexShader[index++] = 0x0000FFFFUL;

        if (index != _countof(g_syntheticVs3VertexShader))
            std::abort();
    }

    void BuildSyntheticPs3Shader()
    {
        DWORD index = 0;
        g_syntheticPs3PixelShader[index++] = 0xFFFF0300UL;
        g_syntheticPs3PixelShader[index++] = (2UL << 24) | 31UL;
        g_syntheticPs3PixelShader[index++] = 5UL;
        g_syntheticPs3PixelShader[index++] = MakeShaderRegisterToken(1, 0);
        g_syntheticPs3PixelShader[index++] = (2UL << 24) | 31UL;
        g_syntheticPs3PixelShader[index++] = (2UL << 27);
        g_syntheticPs3PixelShader[index++] = MakeShaderRegisterToken(10, 0);
        g_syntheticPs3PixelShader[index++] = (2UL << 24) | 1UL;
        g_syntheticPs3PixelShader[index++] = MakeShaderRegisterToken(0, 0);
        g_syntheticPs3PixelShader[index++] = MakeShaderSourceToken(1, 0);
        g_syntheticPs3PixelShader[index++] = (3UL << 24) | 66UL;
        g_syntheticPs3PixelShader[index++] = MakeShaderRegisterToken(0, 1);
        g_syntheticPs3PixelShader[index++] = MakeShaderSourceToken(0, 0);
        g_syntheticPs3PixelShader[index++] = MakeShaderSourceToken(10, 0);
        g_syntheticPs3PixelShader[index++] = (2UL << 24) | 1UL;
        g_syntheticPs3PixelShader[index++] = MakeShaderRegisterToken(8, 0);
        g_syntheticPs3PixelShader[index++] = MakeShaderSourceToken(0, 1);
        g_syntheticPs3PixelShader[index++] = 0x0000FFFFUL;

        if (index != _countof(g_syntheticPs3PixelShader))
            std::abort();

        CopyMemory(
            g_syntheticPs3PixelShaderAlt,
            g_syntheticPs3PixelShader,
            sizeof(g_syntheticPs3PixelShader));
        g_syntheticPs3PixelShaderAlt[16] = MakeShaderSourceToken(0, 1, 0x55);
    }

    unsigned __int64 HashShaderBytes(const BYTE* bytes, DWORD byteCount)
    {
        unsigned __int64 hash = 14695981039346656037ULL;
        for (DWORD i = 0; i < byteCount; ++i)
        {
            hash ^= bytes[i];
            hash *= 1099511628211ULL;
        }
        return hash;
    }

    bool ReadLog(char* buffer, DWORD capacity)
    {
        if (!buffer || capacity < 2)
            return false;

        HANDLE file = CreateFileW(
            L"build\\bin\\IVLegacy.log",
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL);
        if (file == INVALID_HANDLE_VALUE)
            return false;

        // Read the newest bounded window. The expanded synthetic trace can
        // exceed small log buffers; retain a 128 KB tail so late assertions can still see capability records
        // from HasText() and falsely reported missing wrapper telemetry.
        LARGE_INTEGER fileSize = {};
        if (!GetFileSizeEx(file, &fileSize))
        {
            CloseHandle(file);
            return false;
        }

        LARGE_INTEGER start = {};
        const LONGLONG windowBytes = static_cast<LONGLONG>(capacity - 1);
        if (fileSize.QuadPart > windowBytes)
            start.QuadPart = fileSize.QuadPart - windowBytes;
        if (!SetFilePointerEx(file, start, NULL, FILE_BEGIN))
        {
            CloseHandle(file);
            return false;
        }

        DWORD read = 0;
        const BOOL ok = ReadFile(file, buffer, capacity - 1, &read, NULL);
        CloseHandle(file);
        if (!ok)
            return false;

        buffer[read] = '\0';
        return true;
    }

    bool WaitForLog(const char* marker, DWORD timeoutMs)
    {
        const DWORD start = GetTickCount();
        char buffer[131072] = {};

        do
        {
            if (ReadLog(buffer, sizeof(buffer)) && strstr(buffer, marker))
                return true;
            Sleep(50);
        } while (GetTickCount() - start < timeoutMs);

        return false;
    }

    bool HasText(const char* marker)
    {
        char buffer[131072] = {};
        if (!ReadLog(buffer, sizeof(buffer)))
            return false;
        return strstr(buffer, marker) != NULL;
    }

    void SmokeMark(const char* message)
    {
        std::fprintf(stderr, "SMOKE: %s\n", message);
        std::fflush(stderr);
    }

    LONG WINAPI SmokeUnhandledExceptionFilter(EXCEPTION_POINTERS* exception)
    {
        const DWORD code = exception && exception->ExceptionRecord
            ? exception->ExceptionRecord->ExceptionCode : 0;
        const void* address = exception && exception->ExceptionRecord
            ? exception->ExceptionRecord->ExceptionAddress : NULL;
        std::fprintf(stderr,
            "SMOKE_UNHANDLED_EXCEPTION code=0x%08lX address=%p\n",
            static_cast<unsigned long>(code), address);
        std::fflush(stderr);

        char logBuffer[131072] = {};
        if (ReadLog(logBuffer, sizeof(logBuffer)))
        {
            std::fprintf(stderr, "SMOKE_LOG_DUMP_BEGIN\n%s\nSMOKE_LOG_DUMP_END\n",
                logBuffer);
            std::fflush(stderr);
        }
        return EXCEPTION_EXECUTE_HANDLER;
    }

    int Fail(const char* message)
    {
        std::fprintf(stderr, "FAIL: %s\n", message);
        char buffer[131072] = {};
        if (ReadLog(buffer, sizeof(buffer)))
            std::fprintf(stderr, "%s\n", buffer);
        return 1;
    }

    HRESULT WINAPI FakeQueryInterface(void*, REFIID, void** output)
    {
        if (output)
            *output = NULL;
        return E_NOINTERFACE;
    }

    ULONG WINAPI FakeAddRef(void*)
    {
        return 1;
    }

    ULONG WINAPI FakeRelease(void*)
    {
        return 1;
    }

    HRESULT WINAPI FakeUnused()
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeGetAdapterIdentifier(
        IDirect3D9*,
        UINT,
        DWORD,
        D3DADAPTER_IDENTIFIER9* identifier)
    {
        if (!identifier)
            return D3DERR_INVALIDCALL;

        ZeroMemory(identifier, sizeof(*identifier));
        strcpy_s(identifier->Description, "Synthetic GMA 3100 test adapter");
        strcpy_s(identifier->Driver, "IVLegacy synthetic D3D9 test");
        identifier->VendorId = 0x8086;
        identifier->DeviceId = 0x29C2;
        identifier->SubSysId = 0;
        identifier->Revision = 1;
        identifier->DriverVersion.HighPart = 1;
        identifier->DriverVersion.LowPart = 1;
        return D3D_OK;
    }

    HRESULT WINAPI FakeGetAdapterDisplayMode(
        IDirect3D9*,
        UINT,
        D3DDISPLAYMODE* mode)
    {
        if (!mode)
            return D3DERR_INVALIDCALL;
        mode->Width = 800;
        mode->Height = 600;
        mode->RefreshRate = 60;
        mode->Format = D3DFMT_X8R8G8B8;
        return D3D_OK;
    }

    HRESULT WINAPI FakeCheckDeviceType(
        IDirect3D9*,
        UINT,
        D3DDEVTYPE,
        D3DFORMAT,
        D3DFORMAT,
        BOOL)
    {
        return D3D_OK;
    }

    void FillFakeCaps(D3DCAPS9* caps)
    {
        if (!caps)
            return;

        ZeroMemory(caps, sizeof(*caps));
        caps->DeviceType = D3DDEVTYPE_HAL;
        caps->AdapterOrdinal = 0;
        caps->Caps = D3DCAPS_READ_SCANLINE;
        caps->MaxTextureWidth = 2048;
        caps->MaxTextureHeight = 2048;
        caps->MaxSimultaneousTextures = 2;
        caps->MaxTextureBlendStages = 2;
        caps->NumSimultaneousRTs = 1;
        caps->DevCaps = InterlockedCompareExchange(&g_fakeHardwareTnlEnabled, 0, 0)
            ? D3DDEVCAPS_HWTRANSFORMANDLIGHT : 0;
        caps->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN;
        caps->MaxStreams = 16;
        caps->MaxStreamStride = 255;
        caps->MaxVertexShaderConst = 96;
        caps->VertexShaderVersion = D3DVS_VERSION(2, 0);
        caps->PixelShaderVersion = D3DPS_VERSION(2, 0);
        caps->VS20Caps.NumTemps = 12;
        caps->VS20Caps.DynamicFlowControlDepth = 0;
        caps->VS20Caps.StaticFlowControlDepth = 1;
        caps->PS20Caps.NumTemps = 12;
        caps->PS20Caps.NumInstructionSlots = 96;
        caps->PS20Caps.DynamicFlowControlDepth = 0;
        caps->PS20Caps.StaticFlowControlDepth = 0;
    }

    HRESULT WINAPI FakeGetDeviceCaps(
        IDirect3D9*,
        UINT,
        D3DDEVTYPE,
        D3DCAPS9* caps)
    {
        if (!caps)
            return D3DERR_INVALIDCALL;
        FillFakeCaps(caps);
        return D3D_OK;
    }

    HRESULT WINAPI FakeCheckDeviceFormat(
        IDirect3D9*,
        UINT,
        D3DDEVTYPE,
        D3DFORMAT,
        DWORD,
        D3DRESOURCETYPE,
        D3DFORMAT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeCheckDepthStencilMatch(
        IDirect3D9*,
        UINT,
        D3DDEVTYPE,
        D3DFORMAT,
        D3DFORMAT,
        D3DFORMAT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetDeviceCaps(
        IDirect3DDevice9*,
        D3DCAPS9* caps)
    {
        if (!caps)
            return D3DERR_INVALIDCALL;
        FillFakeCaps(caps);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceReset(
        IDirect3DDevice9*,
        D3DPRESENT_PARAMETERS* parameters)
    {
        InterlockedIncrement(&g_fakeDeviceResetCalls);
        if (InterlockedCompareExchange(&g_fakeRaiseResetException, 0, 0))
        {
            const ULONG_PTR exceptionInformation[2] = { 8, 0xDEADC0DEUL };
            RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 2, exceptionInformation);
        }
        if (parameters)
        {
            g_fakeViewport.X = 0;
            g_fakeViewport.Y = 0;
            g_fakeViewport.Width = parameters->BackBufferWidth;
            g_fakeViewport.Height = parameters->BackBufferHeight;
            g_fakeViewport.MinZ = 0.0f;
            g_fakeViewport.MaxZ = 1.0f;
        }
        return D3D_OK;
    }

    HRESULT WINAPI FakeDevicePresent(
        IDirect3DDevice9*,
        const RECT*,
        const RECT*,
        HWND,
        const RGNDATA*)
    {
        return D3D_OK;
    }


    HRESULT WINAPI FakeDeviceEvictManagedResources(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeEvictManagedResourcesCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetDirect3D(IDirect3DDevice9*, IDirect3D9** d3d)
    {
        InterlockedIncrement(&g_fakeGetDirect3DCalls);
        if (d3d)
            *d3d = NULL;
        return d3d ? D3D_OK : D3DERR_INVALIDCALL;
    }

    HRESULT WINAPI FakeDeviceGetCreationParameters(
        IDirect3DDevice9*, D3DDEVICE_CREATION_PARAMETERS* parameters)
    {
        InterlockedIncrement(&g_fakeGetCreationParametersCalls);
        if (!parameters)
            return D3DERR_INVALIDCALL;
        parameters->AdapterOrdinal = 0;
        parameters->DeviceType = D3DDEVTYPE_HAL;
        parameters->hFocusWindow = NULL;
        parameters->BehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateAdditionalSwapChain(
        IDirect3DDevice9*, D3DPRESENT_PARAMETERS*, IDirect3DSwapChain9** swapChain)
    {
        InterlockedIncrement(&g_fakeCreateAdditionalSwapChainCalls);
        if (swapChain)
            *swapChain = NULL;
        return D3DERR_NOTAVAILABLE;
    }

    HRESULT WINAPI FakeDeviceGetSwapChain(
        IDirect3DDevice9*, UINT, IDirect3DSwapChain9** swapChain)
    {
        InterlockedIncrement(&g_fakeGetSwapChainCalls);
        if (swapChain)
            *swapChain = NULL;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetRasterStatus(
        IDirect3DDevice9*, UINT, D3DRASTER_STATUS* status)
    {
        InterlockedIncrement(&g_fakeGetRasterStatusCalls);
        if (!status)
            return D3DERR_INVALIDCALL;
        status->InVBlank = FALSE;
        status->ScanLine = 12;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetDialogBoxMode(IDirect3DDevice9*, BOOL)
    {
        InterlockedIncrement(&g_fakeSetDialogBoxModeCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceValidateDevice(IDirect3DDevice9*, DWORD* passes)
    {
        InterlockedIncrement(&g_fakeValidateDeviceCalls);
        if (passes)
            *passes = 1;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceProcessVertices(
        IDirect3DDevice9*, UINT, UINT, UINT, IDirect3DVertexBuffer9*,
        IDirect3DVertexDeclaration9*, DWORD)
    {
        InterlockedIncrement(&g_fakeProcessVerticesCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateQuery(
        IDirect3DDevice9*, D3DQUERYTYPE, IDirect3DQuery9** query)
    {
        InterlockedIncrement(&g_fakeCreateQueryCalls);
        if (query)
            *query = NULL;
        return D3DERR_NOTAVAILABLE;
    }

    UINT WINAPI FakeDeviceGetAvailableTextureMem(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeGetAvailableTextureMemCalls);
        return 48U * 1024U * 1024U;
    }

    HRESULT WINAPI FakeDeviceTestCooperativeLevel(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeTestCooperativeLevelCalls);
        return InterlockedCompareExchange(&g_fakeFailTestCooperativeLevel, 0, 0)
            ? D3DERR_DEVICELOST
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetDisplayMode(
        IDirect3DDevice9*, UINT, D3DDISPLAYMODE* mode)
    {
        InterlockedIncrement(&g_fakeGetDisplayModeCalls);
        if (!mode)
            return D3DERR_INVALIDCALL;
        mode->Width = 64;
        mode->Height = 64;
        mode->RefreshRate = 60;
        mode->Format = D3DFMT_X8R8G8B8;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetBackBuffer(
        IDirect3DDevice9*, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9** surface)
    {
        InterlockedIncrement(&g_fakeGetBackBufferCalls);
        if (surface)
            *surface = NULL;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceBeginScene(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeBeginSceneCalls);
        return InterlockedCompareExchange(&g_fakeFailBeginScene, 0, 0)
            ? D3DERR_DEVICELOST
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceEndScene(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeEndSceneCalls);
        return InterlockedCompareExchange(&g_fakeFailEndScene, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceClear(
        IDirect3DDevice9*,
        DWORD,
        const D3DRECT*,
        DWORD,
        D3DCOLOR,
        float,
        DWORD)
    {
        InterlockedIncrement(&g_fakeClearCalls);
        return InterlockedCompareExchange(&g_fakeFailClear, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceUpdateSurface(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*,
        IDirect3DSurface9*, const POINT*)
    {
        InterlockedIncrement(&g_fakeUpdateSurfaceCalls);
        return InterlockedCompareExchange(&g_fakeFailUpdateSurface, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceUpdateTexture(
        IDirect3DDevice9*, IDirect3DBaseTexture9*, IDirect3DBaseTexture9*)
    {
        InterlockedIncrement(&g_fakeUpdateTextureCalls);
        return InterlockedCompareExchange(&g_fakeFailUpdateTexture, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetRenderTargetData(
        IDirect3DDevice9*, IDirect3DSurface9*, IDirect3DSurface9*)
    {
        InterlockedIncrement(&g_fakeGetRenderTargetDataCalls);
        return InterlockedCompareExchange(&g_fakeFailGetRenderTargetData, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetFrontBufferData(
        IDirect3DDevice9*, UINT, IDirect3DSurface9*)
    {
        InterlockedIncrement(&g_fakeGetFrontBufferDataCalls);
        return InterlockedCompareExchange(&g_fakeFailGetFrontBufferData, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceStretchRect(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*,
        IDirect3DSurface9*, const RECT*, D3DTEXTUREFILTERTYPE)
    {
        InterlockedIncrement(&g_fakeStretchRectCalls);
        return InterlockedCompareExchange(&g_fakeFailStretchRect, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceColorFill(
        IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, D3DCOLOR)
    {
        InterlockedIncrement(&g_fakeColorFillCalls);
        return InterlockedCompareExchange(&g_fakeFailColorFill, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateOffscreenPlainSurface(
        IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DPOOL,
        IDirect3DSurface9** surface, HANDLE*)
    {
        InterlockedIncrement(&g_fakeCreateOffscreenPlainSurfaceCalls);
        if (surface)
            *surface = NULL;
        return InterlockedCompareExchange(&g_fakeFailCreateOffscreenPlainSurface, 0, 0)
            ? D3DERR_INVALIDCALL
            : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateRenderTarget(
        IDirect3DDevice9*,
        UINT,
        UINT,
        D3DFORMAT,
        D3DMULTISAMPLE_TYPE,
        DWORD,
        BOOL,
        IDirect3DSurface9** surface,
        HANDLE*)
    {
        if (surface)
            *surface = NULL;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateDepthStencilSurface(
        IDirect3DDevice9*,
        UINT,
        UINT,
        D3DFORMAT,
        D3DMULTISAMPLE_TYPE,
        DWORD,
        BOOL,
        IDirect3DSurface9** surface,
        HANDLE*)
    {
        if (surface)
            *surface = NULL;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetViewport(
        IDirect3DDevice9*,
        D3DVIEWPORT9* viewport)
    {
        InterlockedIncrement(&g_fakeGetViewportCalls);
        if (!viewport)
            return D3DERR_INVALIDCALL;
        *viewport = g_fakeViewport;
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetViewport(
        IDirect3DDevice9*,
        const D3DVIEWPORT9* viewport)
    {
        if (!viewport ||
            !((viewport->Width == 64 || viewport->Width == 63) &&
              viewport->Height == 48) &&
            !(viewport->Width == 800 && viewport->Height == 600))
            return D3DERR_INVALIDCALL;
        g_fakeViewport = *viewport;
        InterlockedIncrement(&g_fakeSetViewportCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetRenderTarget(
        IDirect3DDevice9*,
        DWORD index,
        IDirect3DSurface9*)
    {
        if (index == 0)
        {
            g_fakeViewport.X = 0;
            g_fakeViewport.Y = 0;
            g_fakeViewport.Width = 64;
            g_fakeViewport.Height = 64;
            g_fakeViewport.MinZ = 0.0f;
            g_fakeViewport.MaxZ = 1.0f;
        }
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetDepthStencilSurface(
        IDirect3DDevice9*,
        IDirect3DSurface9*)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetRenderTarget(
        IDirect3DDevice9*,
        DWORD,
        IDirect3DSurface9** surface)
    {
        InterlockedIncrement(&g_fakeGetRenderTargetCount);
        if (!surface)
            return D3DERR_INVALIDCALL;
        *surface = NULL;
        return D3DERR_NOTFOUND;
    }

    HRESULT WINAPI FakeDeviceGetDepthStencilSurface(
        IDirect3DDevice9*,
        IDirect3DSurface9** surface)
    {
        InterlockedIncrement(&g_fakeGetDepthStencilSurfaceCount);
        if (!surface)
            return D3DERR_INVALIDCALL;
        *surface = NULL;
        return D3DERR_NOTFOUND;
    }

    HRESULT WINAPI FakeDeviceCreateVertexShader(
        IDirect3DDevice9*,
        const DWORD* function,
        IDirect3DVertexShader9** shader)
    {
        if (!shader || !function)
            return D3DERR_INVALIDCALL;
        g_fakeLastVertexShaderVersion = function[0];
        InterlockedIncrement(&g_fakeVertexShaderCreateCount);
        *shader = reinterpret_cast<IDirect3DVertexShader9*>(&g_fakeVertexShader);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreatePixelShader(
        IDirect3DDevice9*,
        const DWORD* function,
        IDirect3DPixelShader9** shader)
    {
        if (!shader || !function)
            return D3DERR_INVALIDCALL;
        g_fakeLastPixelShaderVersion = function[0];
        InterlockedIncrement(&g_fakePixelShaderCreateCount);
        const LONG objectIndex =
            InterlockedIncrement(&g_fakePixelShaderObjectCount) - 1;
        if (objectIndex < 0 || objectIndex >= 4)
            return D3DERR_OUTOFVIDEOMEMORY;
        *shader = reinterpret_cast<IDirect3DPixelShader9*>(
            &g_fakePixelShaderObjects[objectIndex]);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceDrawPrimitive(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceDrawIndexedPrimitive(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceDrawPrimitiveUP(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceDrawIndexedPrimitiveUP(
        IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT,
        const void*, D3DFORMAT, const void*, UINT)
    {
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetVertexShader(
        IDirect3DDevice9*,
        IDirect3DVertexShader9*)
    {
        InterlockedIncrement(&g_fakeSetVertexShaderCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetPixelShader(
        IDirect3DDevice9*,
        IDirect3DPixelShader9*)
    {
        InterlockedIncrement(&g_fakeSetPixelShaderCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateVertexDeclaration(
        IDirect3DDevice9*,
        const D3DVERTEXELEMENT9*,
        IDirect3DVertexDeclaration9** declaration)
    {
        if (!declaration)
            return D3DERR_INVALIDCALL;
        *declaration = reinterpret_cast<IDirect3DVertexDeclaration9*>(&g_fakeVertexDeclaration);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetVertexDeclaration(
        IDirect3DDevice9*, IDirect3DVertexDeclaration9*)
    {
        InterlockedIncrement(&g_fakeSetVertexDeclarationCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetFVF(IDirect3DDevice9*, DWORD)
    {
        InterlockedIncrement(&g_fakeSetFVFCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetStreamSource(
        IDirect3DDevice9*, UINT, IDirect3DVertexBuffer9*, UINT, UINT)
    {
        InterlockedIncrement(&g_fakeSetStreamSourceCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetStreamSourceFreq(IDirect3DDevice9*, UINT, UINT)
    {
        InterlockedIncrement(&g_fakeSetStreamSourceFreqCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetIndices(IDirect3DDevice9*, IDirect3DIndexBuffer9*)
    {
        InterlockedIncrement(&g_fakeSetIndicesCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateVertexBuffer(
        IDirect3DDevice9*,
        UINT,
        DWORD,
        DWORD,
        D3DPOOL,
        IDirect3DVertexBuffer9** buffer,
        HANDLE*)
    {
        if (!buffer)
            return D3DERR_INVALIDCALL;
        *buffer = reinterpret_cast<IDirect3DVertexBuffer9*>(&g_fakeVertexBuffer);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateIndexBuffer(
        IDirect3DDevice9*,
        UINT,
        DWORD,
        D3DFORMAT,
        D3DPOOL,
        IDirect3DIndexBuffer9** buffer,
        HANDLE*)
    {
        if (!buffer)
            return D3DERR_INVALIDCALL;
        *buffer = reinterpret_cast<IDirect3DIndexBuffer9*>(&g_fakeIndexBuffer);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateTexture(
        IDirect3DDevice9*,
        UINT,
        UINT,
        UINT,
        DWORD,
        D3DFORMAT,
        D3DPOOL,
        IDirect3DTexture9** texture,
        HANDLE*)
    {
        if (!texture)
            return D3DERR_INVALIDCALL;
        *texture = reinterpret_cast<IDirect3DTexture9*>(&g_fakeTexture);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetRenderState(
        IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD)
    {
        InterlockedIncrement(&g_fakeSetRenderStateCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetRenderState(
        IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD* value)
    {
        InterlockedIncrement(&g_fakeGetRenderStateCalls);
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetRenderState);
        if (FAILED(hr) || !value)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *value = 0;
        return hr;
    }

    HRESULT FakeReadbackResult(FakeReadbackIndex index)
    {
        InterlockedIncrement(&g_fakeReadbackCalls[index]);
        const LONG mask = InterlockedCompareExchange(&g_fakeReadbackFailureMask, 0, 0);
        return (mask & (1L << index)) ? D3DERR_INVALIDCALL : D3D_OK;
    }

    HRESULT WINAPI FakeDeviceGetFVF(IDirect3DDevice9*, DWORD* fvf)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetFVF);
        if (FAILED(hr) || !fvf)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *fvf = D3DFVF_XYZ;
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetIndices(IDirect3DDevice9*, IDirect3DIndexBuffer9** indices)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetIndices);
        if (FAILED(hr) || !indices)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *indices = reinterpret_cast<IDirect3DIndexBuffer9*>(&g_fakeIndexBuffer);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetStreamSource(
        IDirect3DDevice9*, UINT, IDirect3DVertexBuffer9** data, UINT* offset, UINT* stride)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetStreamSource);
        if (FAILED(hr) || !data || !offset || !stride)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *data = reinterpret_cast<IDirect3DVertexBuffer9*>(&g_fakeVertexBuffer);
        *offset = 12;
        *stride = 20;
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetStreamSourceFreq(IDirect3DDevice9*, UINT, UINT* setting)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetStreamSourceFreq);
        if (FAILED(hr) || !setting)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *setting = 1;
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetVertexDeclaration(
        IDirect3DDevice9*, IDirect3DVertexDeclaration9** declaration)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetVertexDeclaration);
        if (FAILED(hr) || !declaration)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *declaration = reinterpret_cast<IDirect3DVertexDeclaration9*>(&g_fakeVertexDeclaration);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetVertexShader(IDirect3DDevice9*, IDirect3DVertexShader9** shader)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetVertexShader);
        if (FAILED(hr) || !shader)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *shader = reinterpret_cast<IDirect3DVertexShader9*>(&g_fakeVertexShader);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetPixelShader(IDirect3DDevice9*, IDirect3DPixelShader9** shader)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetPixelShader);
        if (FAILED(hr) || !shader)
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        *shader = reinterpret_cast<IDirect3DPixelShader9*>(&g_fakePixelShaderObjects[0]);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetVertexShaderConstantF(
        IDirect3DDevice9*, UINT, float* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetVertexShaderConstantF);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count * 4; ++i)
            data[i] = static_cast<float>(i + 1);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetVertexShaderConstantI(
        IDirect3DDevice9*, UINT, int* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetVertexShaderConstantI);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count * 4; ++i)
            data[i] = static_cast<int>(i + 1);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetVertexShaderConstantB(
        IDirect3DDevice9*, UINT, BOOL* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetVertexShaderConstantB);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count; ++i)
            data[i] = TRUE;
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetPixelShaderConstantF(
        IDirect3DDevice9*, UINT, float* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetPixelShaderConstantF);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count * 4; ++i)
            data[i] = static_cast<float>(i + 11);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetPixelShaderConstantI(
        IDirect3DDevice9*, UINT, int* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetPixelShaderConstantI);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count * 4; ++i)
            data[i] = static_cast<int>(i + 11);
        return hr;
    }

    HRESULT WINAPI FakeDeviceGetPixelShaderConstantB(
        IDirect3DDevice9*, UINT, BOOL* data, UINT count)
    {
        const HRESULT hr = FakeReadbackResult(kFakeReadbackGetPixelShaderConstantB);
        if (FAILED(hr) || (!data && count))
            return FAILED(hr) ? hr : D3DERR_INVALIDCALL;
        for (UINT i = 0; i < count; ++i)
            data[i] = FALSE;
        return hr;
    }

    HRESULT WINAPI FakeDeviceSetTextureStageState(
        IDirect3DDevice9*, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD)
    {
        InterlockedIncrement(&g_fakeSetTextureStageStateCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetTexture(
        IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*)
    {
        InterlockedIncrement(&g_fakeSetTextureCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetSamplerState(
        IDirect3DDevice9*, DWORD, D3DSAMPLERSTATETYPE, DWORD)
    {
        InterlockedIncrement(&g_fakeSetSamplerStateCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceCreateStateBlock(
        IDirect3DDevice9*, D3DSTATEBLOCKTYPE, IDirect3DStateBlock9** stateBlock)
    {
        InterlockedIncrement(&g_fakeCreateStateBlockCalls);
        if (stateBlock)
            *stateBlock = NULL;
        return D3DERR_INVALIDCALL;
    }

    HRESULT WINAPI FakeDeviceBeginStateBlock(IDirect3DDevice9*)
    {
        InterlockedIncrement(&g_fakeBeginStateBlockCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceEndStateBlock(
        IDirect3DDevice9*, IDirect3DStateBlock9** stateBlock)
    {
        InterlockedIncrement(&g_fakeEndStateBlockCalls);
        if (stateBlock)
            *stateBlock = NULL;
        return D3DERR_INVALIDCALL;
    }

    HRESULT WINAPI FakeDeviceSetVertexShaderConstantF(
        IDirect3DDevice9*, UINT, const float*, UINT)
    {
        InterlockedIncrement(&g_fakeSetVertexFloatConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetPixelShaderConstantF(
        IDirect3DDevice9*, UINT, const float*, UINT)
    {
        InterlockedIncrement(&g_fakeSetPixelFloatConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetVertexShaderConstantI(
        IDirect3DDevice9*, UINT, const int*, UINT)
    {
        InterlockedIncrement(&g_fakeSetVertexIntegerConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetPixelShaderConstantI(
        IDirect3DDevice9*, UINT, const int*, UINT)
    {
        InterlockedIncrement(&g_fakeSetPixelIntegerConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetVertexShaderConstantB(
        IDirect3DDevice9*, UINT, const BOOL*, UINT)
    {
        InterlockedIncrement(&g_fakeSetVertexBooleanConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeDeviceSetPixelShaderConstantB(
        IDirect3DDevice9*, UINT, const BOOL*, UINT)
    {
        InterlockedIncrement(&g_fakeSetPixelBooleanConstantsCalls);
        return D3D_OK;
    }

    HRESULT WINAPI FakeCreateDevice(
        IDirect3D9*,
        UINT,
        D3DDEVTYPE,
        HWND,
        DWORD behaviorFlags,
        D3DPRESENT_PARAMETERS* parameters,
        IDirect3DDevice9** device)
    {
        const LONG callIndex = InterlockedIncrement(&g_fakeCreateDeviceCalls);
        InterlockedExchange(&g_fakeLastCreateDeviceFlags, static_cast<LONG>(behaviorFlags));
        if (callIndex > 0 && callIndex <= 4 && parameters)
        {
            InterlockedExchange(&g_fakeCreateDeviceWindowed[callIndex - 1],
                parameters->Windowed ? 1 : 0);
            InterlockedExchange(&g_fakeCreateDeviceWidth[callIndex - 1],
                static_cast<LONG>(parameters->BackBufferWidth));
            InterlockedExchange(&g_fakeCreateDeviceHeight[callIndex - 1],
                static_cast<LONG>(parameters->BackBufferHeight));
            InterlockedExchange(&g_fakeCreateDeviceRefresh[callIndex - 1],
                static_cast<LONG>(parameters->FullScreen_RefreshRateInHz));
        }
        if (!device)
            return D3DERR_INVALIDCALL;
        if ((behaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING) != 0)
            return D3DERR_NOTAVAILABLE;
        if ((behaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING) == 0)
            return D3DERR_INVALIDCALL;
        *device = reinterpret_cast<IDirect3DDevice9*>(&g_fakeDevice);
        // IDirect3DDevice9::CreateDevice initializes the default viewport to
        // the full backbuffer. Model that here so startup Reset preservation
        // does not need to fake a redundant SetViewport call.
        if (parameters)
        {
            g_fakeViewport.X = 0;
            g_fakeViewport.Y = 0;
            g_fakeViewport.Width = parameters->BackBufferWidth;
            g_fakeViewport.Height = parameters->BackBufferHeight;
            g_fakeViewport.MinZ = 0.0f;
            g_fakeViewport.MaxZ = 1.0f;
        }
        return D3D_OK;
    }

    IDirect3D9* WINAPI FakeDirect3DCreate9(UINT)
    {
        return reinterpret_cast<IDirect3D9*>(&g_fakeD3D9);
    }

    void InitializeFakeObjects()
    {
        for (unsigned i = 0; i < 17; ++i)
            g_fakeD3D9VTable[i] = reinterpret_cast<void*>(FakeUnused);
        g_fakeD3D9VTable[0] = reinterpret_cast<void*>(FakeQueryInterface);
        g_fakeD3D9VTable[1] = reinterpret_cast<void*>(FakeAddRef);
        g_fakeD3D9VTable[2] = reinterpret_cast<void*>(FakeRelease);
        g_fakeD3D9VTable[5] = reinterpret_cast<void*>(FakeGetAdapterIdentifier);
        g_fakeD3D9VTable[8] = reinterpret_cast<void*>(FakeGetAdapterDisplayMode);
        g_fakeD3D9VTable[9] = reinterpret_cast<void*>(FakeCheckDeviceType);
        g_fakeD3D9VTable[10] = reinterpret_cast<void*>(FakeCheckDeviceFormat);
        g_fakeD3D9VTable[12] = reinterpret_cast<void*>(FakeCheckDepthStencilMatch);
        g_fakeD3D9VTable[14] = reinterpret_cast<void*>(FakeGetDeviceCaps);
        g_fakeD3D9VTable[16] = reinterpret_cast<void*>(FakeCreateDevice);
        g_fakeD3D9.vtable = g_fakeD3D9VTable;

        for (unsigned i = 0; i < 119; ++i)
            g_fakeDeviceVTable[i] = reinterpret_cast<void*>(FakeUnused);
        g_fakeDeviceVTable[0] = reinterpret_cast<void*>(FakeQueryInterface);
        g_fakeDeviceVTable[1] = reinterpret_cast<void*>(FakeAddRef);
        g_fakeDeviceVTable[2] = reinterpret_cast<void*>(FakeRelease);
        g_fakeDeviceVTable[3] = reinterpret_cast<void*>(FakeDeviceTestCooperativeLevel);
        g_fakeDeviceVTable[4] = reinterpret_cast<void*>(FakeDeviceGetAvailableTextureMem);
        g_fakeDeviceVTable[5] = reinterpret_cast<void*>(FakeDeviceEvictManagedResources);
        g_fakeDeviceVTable[6] = reinterpret_cast<void*>(FakeDeviceGetDirect3D);
        g_fakeDeviceVTable[7] = reinterpret_cast<void*>(FakeDeviceGetDeviceCaps);
        g_fakeDeviceVTable[8] = reinterpret_cast<void*>(FakeDeviceGetDisplayMode);
        g_fakeDeviceVTable[9] = reinterpret_cast<void*>(FakeDeviceGetCreationParameters);
        g_fakeDeviceVTable[13] = reinterpret_cast<void*>(FakeDeviceCreateAdditionalSwapChain);
        g_fakeDeviceVTable[14] = reinterpret_cast<void*>(FakeDeviceGetSwapChain);
        g_fakeDeviceVTable[16] = reinterpret_cast<void*>(FakeDeviceReset);
        g_fakeDeviceVTable[17] = reinterpret_cast<void*>(FakeDevicePresent);
        g_fakeDeviceVTable[18] = reinterpret_cast<void*>(FakeDeviceGetBackBuffer);
        g_fakeDeviceVTable[19] = reinterpret_cast<void*>(FakeDeviceGetRasterStatus);
        g_fakeDeviceVTable[20] = reinterpret_cast<void*>(FakeDeviceSetDialogBoxMode);
        g_fakeDeviceVTable[41] = reinterpret_cast<void*>(FakeDeviceBeginScene);
        g_fakeDeviceVTable[42] = reinterpret_cast<void*>(FakeDeviceEndScene);
        g_fakeDeviceVTable[43] = reinterpret_cast<void*>(FakeDeviceClear);
        g_fakeDeviceVTable[28] = reinterpret_cast<void*>(FakeDeviceCreateRenderTarget);
        g_fakeDeviceVTable[29] = reinterpret_cast<void*>(FakeDeviceCreateDepthStencilSurface);
        g_fakeDeviceVTable[30] = reinterpret_cast<void*>(FakeDeviceUpdateSurface);
        g_fakeDeviceVTable[31] = reinterpret_cast<void*>(FakeDeviceUpdateTexture);
        g_fakeDeviceVTable[32] = reinterpret_cast<void*>(FakeDeviceGetRenderTargetData);
        g_fakeDeviceVTable[33] = reinterpret_cast<void*>(FakeDeviceGetFrontBufferData);
        g_fakeDeviceVTable[34] = reinterpret_cast<void*>(FakeDeviceStretchRect);
        g_fakeDeviceVTable[35] = reinterpret_cast<void*>(FakeDeviceColorFill);
        g_fakeDeviceVTable[36] = reinterpret_cast<void*>(FakeDeviceCreateOffscreenPlainSurface);
        g_fakeDeviceVTable[37] = reinterpret_cast<void*>(FakeDeviceSetRenderTarget);
        g_fakeDeviceVTable[47] = reinterpret_cast<void*>(FakeDeviceSetViewport);
        g_fakeDeviceVTable[48] = reinterpret_cast<void*>(FakeDeviceGetViewport);
        g_fakeDeviceVTable[38] = reinterpret_cast<void*>(FakeDeviceGetRenderTarget);
        g_fakeDeviceVTable[39] = reinterpret_cast<void*>(FakeDeviceSetDepthStencilSurface);
        g_fakeDeviceVTable[40] = reinterpret_cast<void*>(FakeDeviceGetDepthStencilSurface);
        g_fakeDeviceVTable[81] = reinterpret_cast<void*>(FakeDeviceDrawPrimitive);
        g_fakeDeviceVTable[82] = reinterpret_cast<void*>(FakeDeviceDrawIndexedPrimitive);
        g_fakeDeviceVTable[83] = reinterpret_cast<void*>(FakeDeviceDrawPrimitiveUP);
        g_fakeDeviceVTable[84] = reinterpret_cast<void*>(FakeDeviceDrawIndexedPrimitiveUP);
        g_fakeDeviceVTable[85] = reinterpret_cast<void*>(FakeDeviceProcessVertices);
        g_fakeDeviceVTable[91] = reinterpret_cast<void*>(FakeDeviceCreateVertexShader);
        g_fakeDeviceVTable[92] = reinterpret_cast<void*>(FakeDeviceSetVertexShader);
        g_fakeDeviceVTable[106] = reinterpret_cast<void*>(FakeDeviceCreatePixelShader);
        g_fakeDeviceVTable[107] = reinterpret_cast<void*>(FakeDeviceSetPixelShader);
        g_fakeDeviceVTable[65] = reinterpret_cast<void*>(FakeDeviceSetTexture);
        g_fakeDeviceVTable[69] = reinterpret_cast<void*>(FakeDeviceSetSamplerState);
        g_fakeDeviceVTable[94] = reinterpret_cast<void*>(FakeDeviceSetVertexShaderConstantF);
        g_fakeDeviceVTable[96] = reinterpret_cast<void*>(FakeDeviceSetVertexShaderConstantI);
        g_fakeDeviceVTable[98] = reinterpret_cast<void*>(FakeDeviceSetVertexShaderConstantB);
        g_fakeDeviceVTable[109] = reinterpret_cast<void*>(FakeDeviceSetPixelShaderConstantF);
        g_fakeDeviceVTable[111] = reinterpret_cast<void*>(FakeDeviceSetPixelShaderConstantI);
        g_fakeDeviceVTable[113] = reinterpret_cast<void*>(FakeDeviceSetPixelShaderConstantB);
        g_fakeDeviceVTable[23] = reinterpret_cast<void*>(FakeDeviceCreateTexture);
        g_fakeDeviceVTable[57] = reinterpret_cast<void*>(FakeDeviceSetRenderState);
        g_fakeDeviceVTable[58] = reinterpret_cast<void*>(FakeDeviceGetRenderState);
        g_fakeDeviceVTable[88] = reinterpret_cast<void*>(FakeDeviceGetVertexDeclaration);
        g_fakeDeviceVTable[90] = reinterpret_cast<void*>(FakeDeviceGetFVF);
        g_fakeDeviceVTable[93] = reinterpret_cast<void*>(FakeDeviceGetVertexShader);
        g_fakeDeviceVTable[95] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantF);
        g_fakeDeviceVTable[97] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantI);
        g_fakeDeviceVTable[99] = reinterpret_cast<void*>(FakeDeviceGetVertexShaderConstantB);
        g_fakeDeviceVTable[101] = reinterpret_cast<void*>(FakeDeviceGetStreamSource);
        g_fakeDeviceVTable[103] = reinterpret_cast<void*>(FakeDeviceGetStreamSourceFreq);
        g_fakeDeviceVTable[105] = reinterpret_cast<void*>(FakeDeviceGetIndices);
        g_fakeDeviceVTable[108] = reinterpret_cast<void*>(FakeDeviceGetPixelShader);
        g_fakeDeviceVTable[110] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantF);
        g_fakeDeviceVTable[112] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantI);
        g_fakeDeviceVTable[114] = reinterpret_cast<void*>(FakeDeviceGetPixelShaderConstantB);
        g_fakeDeviceVTable[59] = reinterpret_cast<void*>(FakeDeviceCreateStateBlock);
        g_fakeDeviceVTable[70] = reinterpret_cast<void*>(FakeDeviceValidateDevice);
        g_fakeDeviceVTable[60] = reinterpret_cast<void*>(FakeDeviceBeginStateBlock);
        g_fakeDeviceVTable[61] = reinterpret_cast<void*>(FakeDeviceEndStateBlock);
        g_fakeDeviceVTable[67] = reinterpret_cast<void*>(FakeDeviceSetTextureStageState);
        g_fakeDeviceVTable[86] = reinterpret_cast<void*>(FakeDeviceCreateVertexDeclaration);
        g_fakeDeviceVTable[87] = reinterpret_cast<void*>(FakeDeviceSetVertexDeclaration);
        g_fakeDeviceVTable[89] = reinterpret_cast<void*>(FakeDeviceSetFVF);
        g_fakeDeviceVTable[100] = reinterpret_cast<void*>(FakeDeviceSetStreamSource);
        g_fakeDeviceVTable[102] = reinterpret_cast<void*>(FakeDeviceSetStreamSourceFreq);
        g_fakeDeviceVTable[104] = reinterpret_cast<void*>(FakeDeviceSetIndices);
        g_fakeDeviceVTable[26] = reinterpret_cast<void*>(FakeDeviceCreateVertexBuffer);
        g_fakeDeviceVTable[27] = reinterpret_cast<void*>(FakeDeviceCreateIndexBuffer);
        g_fakeDeviceVTable[118] = reinterpret_cast<void*>(FakeDeviceCreateQuery);
        g_fakeDevice.vtable = g_fakeDeviceVTable;

        g_fakeShaderVTable[0] = reinterpret_cast<void*>(FakeQueryInterface);
        g_fakeShaderVTable[1] = reinterpret_cast<void*>(FakeAddRef);
        g_fakeShaderVTable[2] = reinterpret_cast<void*>(FakeRelease);
        g_fakeVertexShader.vtable = g_fakeShaderVTable;
        for (unsigned i = 0; i < 4; ++i)
            g_fakePixelShaderObjects[i].vtable = g_fakeShaderVTable;

        g_fakeTextureVTable[0] = reinterpret_cast<void*>(FakeQueryInterface);
        g_fakeTextureVTable[1] = reinterpret_cast<void*>(FakeAddRef);
        g_fakeTextureVTable[2] = reinterpret_cast<void*>(FakeRelease);
        g_fakeTexture.vtable = g_fakeTextureVTable;
        g_fakeVertexDeclaration.vtable = g_fakeShaderVTable;
        g_fakeVertexBuffer.vtable = g_fakeTextureVTable;
        g_fakeIndexBuffer.vtable = g_fakeTextureVTable;
    }

    bool PatchImportToFakeCreate9()
    {
        HMODULE exe = GetModuleHandleW(NULL);
        if (!exe)
            return false;

        BYTE* base = reinterpret_cast<BYTE*>(exe);
        IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0)
            return false;

        IMAGE_NT_HEADERS32* nt =
            reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE ||
            nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386)
            return false;

        const IMAGE_DATA_DIRECTORY directory =
            nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (!directory.VirtualAddress)
            return false;

        IMAGE_IMPORT_DESCRIPTOR* descriptor =
            reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + directory.VirtualAddress);
        for (; descriptor->Name; ++descriptor)
        {
            const char* moduleName =
                reinterpret_cast<const char*>(base + descriptor->Name);
            if (_stricmp(moduleName, "d3d9.dll") != 0 ||
                !descriptor->OriginalFirstThunk)
                continue;

            IMAGE_THUNK_DATA32* names =
                reinterpret_cast<IMAGE_THUNK_DATA32*>(base + descriptor->OriginalFirstThunk);
            IMAGE_THUNK_DATA32* addresses =
                reinterpret_cast<IMAGE_THUNK_DATA32*>(base + descriptor->FirstThunk);

            for (; names->u1.AddressOfData; ++names, ++addresses)
            {
                if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal))
                    continue;

                IMAGE_IMPORT_BY_NAME* importName =
                    reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
                if (strcmp(reinterpret_cast<const char*>(importName->Name),
                    "Direct3DCreate9") != 0)
                    continue;

                DWORD oldProtection = 0;
                if (!VirtualProtect(
                    &addresses->u1.Function,
                    sizeof(addresses->u1.Function),
                    PAGE_READWRITE,
                    &oldProtection))
                    return false;

                InterlockedExchange(
                    reinterpret_cast<volatile LONG*>(&addresses->u1.Function),
                    static_cast<LONG>(
                        reinterpret_cast<ULONG_PTR>(FakeDirect3DCreate9)));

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
                return true;
            }
        }
        return false;
    }
}

int main()
{
    SetUnhandledExceptionFilter(SmokeUnhandledExceptionFilter);
    InitializeFakeObjects();
    BuildSyntheticVs3Shader();
    BuildSyntheticPs3Shader();

    // First touch the real export so the executable has a normal d3d9.dll
    // import and its IAT points to the system export before we replace it.
    IDirect3D9* realD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!realD3D)
        return Fail("Real Direct3DCreate9 export returned NULL");
    realD3D->Release();

    if (!PatchImportToFakeCreate9())
        return Fail("Could not patch the synthetic host IAT to its fake D3D9 factory");
    std::printf(
        "SMOKE: fake state-block vtable slots create=%p begin=%p end=%p\\n",
        g_fakeDeviceVTable[59], g_fakeDeviceVTable[60], g_fakeDeviceVTable[61]);
    std::fflush(stdout);

    const wchar_t* iniPath = L"build\\bin\\IVLegacy.ini";
    WritePrivateProfileStringW(
        L"General", L"EnableD3D9Telemetry", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"StrictGTAIV1040", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableSoftwareVertexProcessingRetry", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"ForceWindowedCreateDevice", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"ForceWindowedCreateDeviceWidth", L"800", iniPath);
    WritePrivateProfileStringW(
        L"General", L"ForceWindowedCreateDeviceHeight", L"600", iniPath);
    WritePrivateProfileStringW(
        L"General", L"PreserveWindowedDeviceOnStartupReset", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableSM2CompatibilityMode", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureShaderBytecode", L"0", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureMaxFiles", L"16", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureDrawTelemetry", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureDrawMaxCalls", L"8", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableFrameProfiler", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"FrameProfilerWindowFrames", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableRedundantStateCache", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableBindingCache", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableShaderConstantCache", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"StateCacheReportFrames", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureShaderConstants", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"CaptureShaderConstantMaxRecords", L"6", iniPath);
    WritePrivateProfileStringW(
        L"General", L"EnableShaderFallbacks", L"1", iniPath);
    WritePrivateProfileStringW(
        L"General", L"BypassSpecularEnableOnce", L"1", iniPath);

    const wchar_t* fallbackFolder = L"build\\bin\\IVLegacyFallbacks";
    if (!CreateDirectoryW(fallbackFolder, NULL) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
    {
        return Fail("Could not create synthetic shader fallback directory");
    }

    if (!CopyFileW(
        L"build\\out\\basic_ps20.pso",
        L"build\\bin\\IVLegacyFallbacks\\smoke.ps20.pso",
        FALSE))
    {
        return Fail("Could not stage synthetic PS2 fallback bytecode");
    }
    if (!CopyFileW(
        L"build\\out\\basic_vs20.vso",
        L"build\\bin\\IVLegacyFallbacks\\smoke.vs20.vso",
        FALSE))
    {
        return Fail("Could not stage synthetic VS2 fallback bytecode");
    }

    const unsigned __int64 syntheticVertexHash = HashShaderBytes(
        reinterpret_cast<const BYTE*>(g_syntheticVs3VertexShader),
        sizeof(g_syntheticVs3VertexShader));
    wchar_t syntheticVertexHashKey[32] = {};
    _snwprintf_s(
        syntheticVertexHashKey,
        _countof(syntheticVertexHashKey),
        _TRUNCATE,
        L"%016llX",
        syntheticVertexHash);
    const wchar_t* fallbackIniPath = L"build\\bin\\IVLegacyShaderFallbacks.ini";
    const unsigned __int64 syntheticHash = HashShaderBytes(
        reinterpret_cast<const BYTE*>(g_syntheticPs3PixelShader),
        sizeof(g_syntheticPs3PixelShader));
    wchar_t syntheticHashKey[32] = {};
    _snwprintf_s(
        syntheticHashKey,
        _countof(syntheticHashKey),
        _TRUNCATE,
        L"%016llX",
        syntheticHash);
    DeleteFileW(fallbackIniPath);
    if (!WritePrivateProfileStringW(
        L"ShaderFallbacks",
        syntheticHashKey,
        L"IVLegacyFallbacks\\smoke.ps20.pso",
        fallbackIniPath) ||
        !WritePrivateProfileStringW(
            L"VertexShaderFallbacks",
            syntheticVertexHashKey,
            L"IVLegacyFallbacks\\smoke.vs20.vso",
            fallbackIniPath))
    {
        return Fail("Could not write synthetic hash-to-PS2 fallback mapping");
    }

    DeleteFileW(L"build\\bin\\IVLegacy.log");

    SmokeMark("before-LoadLibrary");
    HMODULE asi = LoadLibraryW(L"build\\bin\\IVLegacyASI.asi");
    SmokeMark("after-LoadLibrary");
    if (!asi)
        return Fail("LoadLibrary failed for IVLegacyASI.asi");

    FARPROC initializeAddress = GetProcAddress(asi, "InitializeASI");
    if (!initializeAddress)
        return Fail("ASI does not export the undecorated InitializeASI entry point");

    typedef void (*InitializeASIFn)(void);
    InitializeASIFn initializeASI =
        reinterpret_cast<InitializeASIFn>(initializeAddress);
    SmokeMark("before-InitializeASI");
    initializeASI();
    SmokeMark("after-InitializeASI");

    if (!WaitForLog("D3D9_IAT_HOOK_INSTALLED", 10000))
        return Fail("ASI bootstrap did not install the Direct3DCreate9 IAT hook");

    SmokeMark("before-hooked-Direct3DCreate9");
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    SmokeMark("after-hooked-Direct3DCreate9");
    if (!d3d)
        return Fail("Hooked Direct3DCreate9 returned NULL");

    D3DADAPTER_IDENTIFIER9 identifier = {};
    const HRESULT identifierHr = d3d->GetAdapterIdentifier(0, 0, &identifier);

    D3DDISPLAYMODE displayMode = {};
    const HRESULT displayModeHr = d3d->GetAdapterDisplayMode(0, &displayMode);
    const HRESULT deviceTypeHr = d3d->CheckDeviceType(
        0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8,
        D3DFMT_X8R8G8B8, TRUE);

    if (FAILED(identifierHr) || FAILED(displayModeHr) ||
        displayMode.Width != 800 || displayMode.Height != 600 ||
        displayMode.RefreshRate != 60 ||
        displayMode.Format != D3DFMT_X8R8G8B8 ||
        FAILED(deviceTypeHr))
        return Fail("IDirect3D9 adapter/display-mode/device-type calls were not forwarded");

    D3DCAPS9 caps = {};
    const HRESULT capsHr = d3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps);
    if (FAILED(capsHr) ||
        caps.VertexShaderVersion != D3DVS_VERSION(3, 0) ||
        caps.PixelShaderVersion != D3DPS_VERSION(3, 0))
        return Fail("Opt-in SM2 compatibility mode did not expose the virtual SM3 capability profile");
    const HRESULT formatHr = d3d->CheckDeviceFormat(
        0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8,
        D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A8R8G8B8);
    const HRESULT depthHr = d3d->CheckDepthStencilMatch(
        0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8,
        D3DFMT_A8R8G8B8, D3DFMT_D24S8);

    D3DPRESENT_PARAMETERS parameters = {};
    parameters.BackBufferWidth = 1440;
    parameters.BackBufferHeight = 900;
    parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.Windowed = FALSE;
    parameters.FullScreen_RefreshRateInHz = 60;
    parameters.hDeviceWindow = GetDesktopWindow();
    parameters.EnableAutoDepthStencil = FALSE;
    parameters.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

    IDirect3DDevice9* device = NULL;
    InterlockedExchange(&g_fakeHardwareTnlEnabled, FALSE);
    SmokeMark("before-synthetic-CreateDevice");
    const HRESULT createDeviceHr = d3d->CreateDevice(
        0,
        D3DDEVTYPE_HAL,
        GetDesktopWindow(),
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &parameters,
        &device);
    SmokeMark("after-synthetic-CreateDevice");
    InterlockedExchange(&g_fakeHardwareTnlEnabled, TRUE);

    if (FAILED(createDeviceHr) || !device)
        return Fail("Synthetic IDirect3D9::CreateDevice did not recover through guarded SWVP retry");
    if (InterlockedCompareExchange(&g_fakeCreateDeviceCalls, 0, 0) != 2 ||
        static_cast<DWORD>(InterlockedCompareExchange(&g_fakeLastCreateDeviceFlags, 0, 0)) !=
            D3DCREATE_SOFTWARE_VERTEXPROCESSING)
        return Fail("CreateDevice did not retry exactly once with software vertex processing");
    for (LONG call = 0; call < 2; ++call)
    {
        if (InterlockedCompareExchange(&g_fakeCreateDeviceWindowed[call], 0, 0) != 1 ||
            InterlockedCompareExchange(&g_fakeCreateDeviceWidth[call], 0, 0) != 800 ||
            InterlockedCompareExchange(&g_fakeCreateDeviceHeight[call], 0, 0) != 600 ||
            InterlockedCompareExchange(&g_fakeCreateDeviceRefresh[call], 0, 0) != 0)
            return Fail("CreateDevice did not forward forced 800x600 windowed parameters on both calls");
    }
    if (!parameters.Windowed || parameters.BackBufferWidth != 800 ||
        parameters.BackBufferHeight != 600 ||
        parameters.FullScreen_RefreshRateInHz != 0)
        return Fail("CreateDevice override did not update caller presentation parameters");
    if (!HasText("D3D9_CREATE_DEVICE_WINDOWED_OVERRIDE applied=1") ||
        !HasText("D3D9_CREATE_DEVICE_THREAD create_thread="))
        return Fail("CreateDevice windowed override or thread audit was not logged");

    const UINT availableTextureMemory = device->GetAvailableTextureMem();
    if (availableTextureMemory != 48U * 1024U * 1024U ||
        InterlockedCompareExchange(&g_fakeGetAvailableTextureMemCalls, 0, 0) != 1 ||
        !HasText("D3D9_AVAILABLE_TEXTURE_MEMORY seq=1 available_bytes=50331648"))
        return Fail("GetAvailableTextureMem telemetry did not preserve and record the driver value");

    if (InterlockedCompareExchange(&g_fakeGetRenderTargetCount, 0, 0) < 4 ||
        InterlockedCompareExchange(&g_fakeGetDepthStencilSurfaceCount, 0, 0) < 1)
        return Fail("initial surface inventory did not call the typed D3D9 getter slots");

    D3DCAPS9 deviceCaps = {};
    const HRESULT deviceCapsHr = device->GetDeviceCaps(&deviceCaps);
    if (FAILED(deviceCapsHr) ||
        deviceCaps.VertexShaderVersion != D3DVS_VERSION(3, 0) ||
        deviceCaps.PixelShaderVersion != D3DPS_VERSION(3, 0))
        return Fail("IDirect3DDevice9 did not retain the virtual SM3 capability profile");
    if (!HasText("DEVICE_GET_DEVICE_CAPS_NATIVE hr=0x00000000") ||
        !HasText("native_vs=0xFFFE0200 native_ps=0xFFFF0200") ||
        !HasText("native_max_vs_const=96 native_vs20_caps=0x00000000 native_vs20_temps=12 native_vs20_dynamic=0 native_vs20_static=1") ||
        !HasText("DEVICE_GET_DEVICE_CAPS_RETURNED hr=0x00000000") ||
        !HasText("returned_vs=0xFFFE0300 returned_ps=0xFFFF0300") ||
        !HasText("returned_max_vs_const=96 returned_vs20_caps=0x00000000 returned_vs20_temps=12 returned_vs20_dynamic=0 returned_vs20_static=1") ||
        !HasText("caller_rva=0x") ||
        HasText("caller_rva=0xFFFFFFFF"))
        return Fail("Device GetDeviceCaps did not record native caps, caller RVA and virtual return caps separately");

    const LONG startupCoopCallsBeforeFirstReset =
        InterlockedCompareExchange(&g_fakeTestCooperativeLevelCalls, 0, 0);
    const LONG startupViewportCallsBeforeFirstReset =
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0);
    HRESULT resetHr = device->Reset(&parameters);
    if (resetHr != D3D_OK ||
        InterlockedCompareExchange(&g_fakeDeviceResetCalls, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_fakeTestCooperativeLevelCalls, 0, 0) !=
            startupCoopCallsBeforeFirstReset ||
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) !=
            startupViewportCallsBeforeFirstReset ||
        !HasText("DEVICE_RESET_STARTUP_BYPASS_STATE_PRESERVED seq=1 ordinal=1") ||
        !HasText("DEVICE_RESET_STARTUP_BYPASS seq=1 ordinal=1"))
        return Fail("first startup Reset did not preserve device state without driver probes");
    if (InterlockedCompareExchange(&g_fakeGetRenderTargetCount, 0, 0) < 8 ||
        InterlockedCompareExchange(&g_fakeGetDepthStencilSurfaceCount, 0, 0) < 2)
        return Fail("surface inventory was not refreshed after successful Reset");

    HRESULT presentHr = device->Present(NULL, NULL, NULL, NULL);

    // Exercise the newly installed scene-call hooks and inject one controlled
    // driver failure. This verifies pass-through HRESULT preservation and
    // the diagnostic callsite/RVA record without touching real game state.
    const HRESULT beginSceneHr = device->BeginScene();
    InterlockedExchange(&g_fakeFailClear, TRUE);
    const HRESULT clearHr = device->Clear(
        0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(8, 16, 24), 1.0f, 0);
    InterlockedExchange(&g_fakeFailClear, FALSE);
    const HRESULT endSceneHr = device->EndScene();
    if (beginSceneHr != D3D_OK || clearHr != D3DERR_INVALIDCALL ||
        endSceneHr != D3D_OK ||
        InterlockedCompareExchange(&g_fakeBeginSceneCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeClearCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeEndSceneCalls, 0, 0) != 1)
        return Fail("BeginScene/Clear/EndScene hooks did not forward exactly once and preserve HRESULTs");
    if (!HasText("D3D9_SCENE_CALL_ENTER") ||
        !HasText("D3D9_SCENE_CALL_RETURN") ||
        !HasText("D3D9_API_FAILURE failure_index=1 api=IDirect3DDevice9::Clear") ||
        !HasText("D3D9_API_FIRST_FAILURE api=IDirect3DDevice9::Clear") ||
        !HasText("caller_rva=0x") ||
        HasText("caller_rva=0xFFFFFFFF"))
        return Fail("first failed D3D9 API result did not include Clear, caller RVA and HRESULT");

    // Cover the D3D9 surface copy/readback methods that the game may use
    // after device creation. Inject a second controlled failure specifically
    // in GetRenderTargetData so the general failure tracer is exercised beyond
    // the scene trio.
    const HRESULT updateSurfaceHr = device->UpdateSurface(NULL, NULL, NULL, NULL);
    const HRESULT updateTextureHr = device->UpdateTexture(NULL, NULL);
    InterlockedExchange(&g_fakeFailGetRenderTargetData, TRUE);
    const HRESULT getRenderTargetDataHr = device->GetRenderTargetData(NULL, NULL);
    InterlockedExchange(&g_fakeFailGetRenderTargetData, FALSE);
    const HRESULT getFrontBufferDataHr = device->GetFrontBufferData(0, NULL);
    const HRESULT stretchRectHr = device->StretchRect(
        NULL, NULL, NULL, NULL, D3DTEXF_NONE);
    const HRESULT colorFillHr = device->ColorFill(
        NULL, NULL, D3DCOLOR_XRGB(1, 2, 3));
    IDirect3DSurface9* offscreenSurface = NULL;
    const HRESULT createOffscreenHr = device->CreateOffscreenPlainSurface(
        64, 64, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &offscreenSurface, NULL);
    if (updateSurfaceHr != D3D_OK || updateTextureHr != D3D_OK ||
        getRenderTargetDataHr != D3DERR_INVALIDCALL ||
        getFrontBufferDataHr != D3D_OK || stretchRectHr != D3D_OK ||
        colorFillHr != D3D_OK || createOffscreenHr != D3D_OK ||
        offscreenSurface != NULL ||
        InterlockedCompareExchange(&g_fakeUpdateSurfaceCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeUpdateTextureCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetRenderTargetDataCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetFrontBufferDataCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeStretchRectCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeColorFillCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeCreateOffscreenPlainSurfaceCalls, 0, 0) != 1)
        return Fail("surface transfer/readback hooks did not forward exactly once and preserve HRESULTs");
    if (!HasText("api=UpdateSurface") ||
        !HasText("api=UpdateTexture") ||
        !HasText("api=GetRenderTargetData") ||
        !HasText("api=GetFrontBufferData") ||
        !HasText("api=StretchRect") ||
        !HasText("api=ColorFill") ||
        !HasText("api=CreateOffscreenPlainSurface") ||
        !HasText("D3D9_API_FAILURE failure_index=2 api=IDirect3DDevice9::GetRenderTargetData"))
        return Fail("surface-transfer trace omitted a method or its failed HRESULT");

    D3DDISPLAYMODE deviceDisplayMode = {};
    IDirect3DSurface9* backBuffer = NULL;
    InterlockedExchange(&g_fakeFailTestCooperativeLevel, TRUE);
    const HRESULT testCooperativeLevelHr = device->TestCooperativeLevel();
    InterlockedExchange(&g_fakeFailTestCooperativeLevel, FALSE);
    const HRESULT getDisplayModeHr = device->GetDisplayMode(0, &deviceDisplayMode);
    const HRESULT getBackBufferHr = device->GetBackBuffer(
        0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
    if (testCooperativeLevelHr != D3DERR_DEVICELOST ||
        getDisplayModeHr != D3D_OK || getBackBufferHr != D3D_OK ||
        deviceDisplayMode.Width != 64 || deviceDisplayMode.Height != 64 ||
        deviceDisplayMode.Format != D3DFMT_X8R8G8B8 || backBuffer != NULL ||
        InterlockedCompareExchange(&g_fakeTestCooperativeLevelCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetDisplayModeCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetBackBufferCalls, 0, 0) != 1)
        return Fail("device status/display/back-buffer queries were not forwarded exactly once");
    if (!HasText("api=TestCooperativeLevel") ||
        !HasText("api=GetDisplayMode") ||
        !HasText("api=GetBackBuffer") ||
        !HasText("D3D9_API_FAILURE failure_index=3 api=IDirect3DDevice9::TestCooperativeLevel"))
        return Fail("device query trace missed the injected device-lost HRESULT");

    IDirect3DSurface9* queriedRenderTarget = NULL;
    IDirect3DSurface9* queriedDepthSurface = NULL;
    D3DVIEWPORT9 queriedViewport = {};
    const HRESULT getRenderTargetHr =
        device->GetRenderTarget(0, &queriedRenderTarget);
    const HRESULT getDepthSurfaceHr =
        device->GetDepthStencilSurface(&queriedDepthSurface);
    const HRESULT getViewportHr = device->GetViewport(&queriedViewport);
    if (getRenderTargetHr != D3DERR_NOTFOUND ||
        getDepthSurfaceHr != D3DERR_NOTFOUND ||
        getViewportHr != D3D_OK ||
        queriedRenderTarget != NULL || queriedDepthSurface != NULL ||
        queriedViewport.Width != 800 || queriedViewport.Height != 600 ||
        InterlockedCompareExchange(&g_fakeGetRenderTargetCount, 0, 0) < 9 ||
        InterlockedCompareExchange(&g_fakeGetDepthStencilSurfaceCount, 0, 0) < 3)
        return Fail("render-target/depth/viewport getters did not preserve fake results");
    if (!HasText("api=GetRenderTarget") ||
        !HasText("api=GetDepthStencilSurface") ||
        !HasText("api=GetViewport") ||
        !HasText("D3D9_API_FAILURE failure_index=4 api=IDirect3DDevice9::GetRenderTarget") ||
        !HasText("D3D9_API_FAILURE failure_index=5 api=IDirect3DDevice9::GetDepthStencilSurface"))
        return Fail("render-target/depth/viewport query failure trace is incomplete");

    IDirect3D9* owningD3D = NULL;
    D3DDEVICE_CREATION_PARAMETERS creationParameters = {};
    D3DPRESENT_PARAMETERS additionalParameters = {};
    IDirect3DSwapChain9* additionalSwapChain = NULL;
    IDirect3DSwapChain9* swapChain = NULL;
    D3DRASTER_STATUS rasterStatus = {};
    DWORD validationPasses = 0;
    IDirect3DQuery9* queryObject = NULL;
    const HRESULT evictHr = device->EvictManagedResources();
    const HRESULT getDirect3DHr = device->GetDirect3D(&owningD3D);
    const HRESULT getCreationParametersHr = device->GetCreationParameters(&creationParameters);
    const HRESULT createAdditionalSwapChainHr =
        device->CreateAdditionalSwapChain(&additionalParameters, &additionalSwapChain);
    const HRESULT getSwapChainHr = device->GetSwapChain(0, &swapChain);
    const HRESULT getRasterStatusHr = device->GetRasterStatus(0, &rasterStatus);
    const HRESULT setDialogBoxModeHr = device->SetDialogBoxMode(FALSE);
    const HRESULT validateDeviceHr = device->ValidateDevice(&validationPasses);
    const HRESULT processVerticesHr = device->ProcessVertices(
        0, 0, 0, NULL, NULL, 0);
    const HRESULT createQueryHr = device->CreateQuery(D3DQUERYTYPE_EVENT, &queryObject);
    if (evictHr != D3D_OK || getDirect3DHr != D3D_OK ||
        getCreationParametersHr != D3D_OK ||
        createAdditionalSwapChainHr != D3DERR_NOTAVAILABLE ||
        getSwapChainHr != D3D_OK || getRasterStatusHr != D3D_OK ||
        setDialogBoxModeHr != D3D_OK || validateDeviceHr != D3D_OK ||
        processVerticesHr != D3D_OK || createQueryHr != D3DERR_NOTAVAILABLE ||
        owningD3D != NULL || additionalSwapChain != NULL || swapChain != NULL ||
        creationParameters.DeviceType != D3DDEVTYPE_HAL ||
        creationParameters.BehaviorFlags != D3DCREATE_SOFTWARE_VERTEXPROCESSING ||
        rasterStatus.ScanLine != 12 || validationPasses != 1 || queryObject != NULL ||
        InterlockedCompareExchange(&g_fakeEvictManagedResourcesCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetDirect3DCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetCreationParametersCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeCreateAdditionalSwapChainCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetSwapChainCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeGetRasterStatusCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeSetDialogBoxModeCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeValidateDeviceCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeProcessVerticesCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeCreateQueryCalls, 0, 0) != 1)
        return Fail("device lifecycle/validation methods did not forward and preserve their results");
    if (!HasText("api=GetDirect3D") ||
        !HasText("api=GetCreationParameters") ||
        !HasText("api=CreateAdditionalSwapChain") ||
        !HasText("api=GetSwapChain") ||
        !HasText("api=GetRasterStatus") ||
        !HasText("api=ValidateDevice") ||
        !HasText("api=ProcessVertices") ||
        !HasText("api=CreateQuery") ||
        !HasText("D3D9_API_FAILURE failure_index=6 api=IDirect3DDevice9::CreateAdditionalSwapChain") ||
        !HasText("D3D9_API_FAILURE failure_index=7 api=IDirect3DDevice9::CreateQuery"))
        return Fail("device lifecycle/validation failure trace is incomplete");

    IDirect3DSurface9* renderTarget = NULL;
    const HRESULT renderTargetHr = device->CreateRenderTarget(
        32, 32, D3DFMT_A8R8G8B8,
        D3DMULTISAMPLE_NONE, 0, FALSE, &renderTarget, NULL);

    IDirect3DSurface9* depthSurface = NULL;
    const HRESULT depthSurfaceHr = device->CreateDepthStencilSurface(
        32, 32, D3DFMT_D24S8,
        D3DMULTISAMPLE_NONE, 0, TRUE, &depthSurface, NULL);

    D3DVIEWPORT9 viewport = {};
    viewport.X = 0;
    viewport.Y = 0;
    viewport.Width = 64;
    viewport.Height = 48;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    const HRESULT setViewportHr = device->SetViewport(&viewport);
    if (FAILED(setViewportHr) ||
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) != 1)
        return Fail("SetViewport slot 47 was not forwarded through the telemetry hook");

    const HRESULT setRenderTargetHr = device->SetRenderTarget(0, NULL);
    const HRESULT setDepthSurfaceHr = device->SetDepthStencilSurface(NULL);

    BYTE* vertexBytecode = NULL;
    BYTE* pixelBytecode = NULL;
    DWORD vertexBytecodeSize = 0;
    DWORD pixelBytecodeSize = 0;

    HANDLE vertexFile = CreateFileW(
        L"build\\out\\basic_vs20.vso",
        GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, NULL);
    if (vertexFile != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER fileSize = {};
        if (GetFileSizeEx(vertexFile, &fileSize) &&
            fileSize.QuadPart > 0 &&
            fileSize.QuadPart <= 1024 * 1024 &&
            (fileSize.QuadPart % sizeof(DWORD)) == 0)
        {
            vertexBytecodeSize = static_cast<DWORD>(fileSize.QuadPart);
            vertexBytecode = static_cast<BYTE*>(
                HeapAlloc(GetProcessHeap(), 0, vertexBytecodeSize));
            DWORD read = 0;
            if (!vertexBytecode ||
                !ReadFile(vertexFile, vertexBytecode, vertexBytecodeSize, &read, NULL) ||
                read != vertexBytecodeSize)
            {
                if (vertexBytecode)
                    HeapFree(GetProcessHeap(), 0, vertexBytecode);
                vertexBytecode = NULL;
            }
        }
        CloseHandle(vertexFile);
    }

    HANDLE pixelFile = CreateFileW(
        L"build\\out\\basic_ps20.pso",
        GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, NULL);
    if (pixelFile != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER fileSize = {};
        if (GetFileSizeEx(pixelFile, &fileSize) &&
            fileSize.QuadPart > 0 &&
            fileSize.QuadPart <= 1024 * 1024 &&
            (fileSize.QuadPart % sizeof(DWORD)) == 0)
        {
            pixelBytecodeSize = static_cast<DWORD>(fileSize.QuadPart);
            pixelBytecode = static_cast<BYTE*>(
                HeapAlloc(GetProcessHeap(), 0, pixelBytecodeSize));
            DWORD read = 0;
            if (!pixelBytecode ||
                !ReadFile(pixelFile, pixelBytecode, pixelBytecodeSize, &read, NULL) ||
                read != pixelBytecodeSize)
            {
                if (pixelBytecode)
                    HeapFree(GetProcessHeap(), 0, pixelBytecode);
                pixelBytecode = NULL;
            }
        }
        CloseHandle(pixelFile);
    }

    IDirect3DVertexShader9* vertexShader = NULL;
    IDirect3DVertexShader9* fallbackVertexShader = NULL;
    IDirect3DPixelShader9* fallbackPixelShader = NULL;
    IDirect3DPixelShader9* unmappedPixelShader = NULL;
    IDirect3DPixelShader9* pixelShader = NULL;
    HRESULT vertexShaderHr = D3DERR_INVALIDCALL;
    HRESULT fallbackVertexShaderHr = D3DERR_INVALIDCALL;
    HRESULT pixelShaderHr = D3DERR_INVALIDCALL;
    HRESULT fallbackShaderHr = D3DERR_INVALIDCALL;
    HRESULT unmappedShaderHr = D3DERR_INVALIDCALL;
    DWORD mappedVertexShaderVersion = 0;
    DWORD mappedShaderVersion = 0;
    DWORD unmappedShaderVersion = 0;

    if (vertexBytecode)
        vertexShaderHr = device->CreateVertexShader(
            reinterpret_cast<const DWORD*>(vertexBytecode), &vertexShader);

    fallbackVertexShaderHr = device->CreateVertexShader(
        g_syntheticVs3VertexShader, &fallbackVertexShader);
    mappedVertexShaderVersion = g_fakeLastVertexShaderVersion;

    fallbackShaderHr = device->CreatePixelShader(
        g_syntheticPs3PixelShader, &fallbackPixelShader);
    mappedShaderVersion = g_fakeLastPixelShaderVersion;

    unmappedShaderHr = device->CreatePixelShader(
        g_syntheticPs3PixelShaderAlt, &unmappedPixelShader);
    unmappedShaderVersion = g_fakeLastPixelShaderVersion;

    if (pixelBytecode)
        pixelShaderHr = device->CreatePixelShader(
            reinterpret_cast<const DWORD*>(pixelBytecode), &pixelShader);

    const HRESULT setVertexShaderHr = device->SetVertexShader(fallbackVertexShader);
    const LONG vsCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0);
    device->SetVertexShader(fallbackVertexShader);
    device->SetVertexShader(fallbackVertexShader);
    device->SetVertexShader(NULL);
    device->SetVertexShader(NULL);
    device->SetVertexShader(fallbackVertexShader);
    if (InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0) -
        vsCallsBeforeCacheTest != 2)
        return Fail("vertex-shader binding cache did not suppress duplicates or forward changes");
    // Draw with the actual PS2 replacement object to test end-to-end correlation.
    const HRESULT setPixelShaderHr = device->SetPixelShader(fallbackPixelShader);
    const LONG psCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetPixelShaderCalls, 0, 0);
    device->SetPixelShader(fallbackPixelShader);
    device->SetPixelShader(fallbackPixelShader);
    device->SetPixelShader(NULL);
    device->SetPixelShader(NULL);
    device->SetPixelShader(fallbackPixelShader);
    if (InterlockedCompareExchange(&g_fakeSetPixelShaderCalls, 0, 0) -
        psCallsBeforeCacheTest != 2)
        return Fail("pixel-shader binding cache did not suppress duplicates or forward changes");

    const float vertexConstants[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
    const float pixelConstants[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
    const int vertexIntegerConstants[4] = { 1, -2, 3, -4 };
    const int pixelIntegerConstants[4] = { -5, 6, -7, 8 };
    const BOOL vertexBooleanConstants[2] = { FALSE, TRUE };
    const BOOL pixelBooleanConstants[2] = { TRUE, FALSE };
    IDirect3DTexture9* fakeTexture = NULL;
    const HRESULT createTextureHr = device->CreateTexture(
        64, 32, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
        &fakeTexture, NULL);
    const HRESULT setTextureHr = device->SetTexture(
        0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    const LONG textureCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0);
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    device->SetTexture(0, NULL);
    device->SetTexture(0, NULL);
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    if (InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0) -
        textureCallsBeforeCacheTest != 2)
        return Fail("texture binding cache did not suppress duplicate bindings and preserve changed bindings");
    const HRESULT setSamplerStateHr = device->SetSamplerState(
        0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    const HRESULT setRenderStateHr = device->SetRenderState(
        D3DRS_ALPHABLENDENABLE, TRUE);

    const LONG specularCallsBeforeBypass =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    const HRESULT specularBypassHr = device->SetRenderState(
        D3DRS_SPECULARENABLE, TRUE);
    const LONG specularCallsAfterBypass =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    const HRESULT specularForwardHr = device->SetRenderState(
        D3DRS_SPECULARENABLE, TRUE);
    const LONG specularCallsAfterForward =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    const HRESULT specularCachedHr = device->SetRenderState(
        D3DRS_SPECULARENABLE, TRUE);
    const LONG specularCallsAfterCache =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    if (specularBypassHr != D3D_OK ||
        specularCallsAfterBypass != specularCallsBeforeBypass)
        return Fail("specular state bypass did not suppress exactly the first matching original call");
    if (specularForwardHr != D3D_OK ||
        specularCallsAfterForward != specularCallsBeforeBypass + 1)
        return Fail("one-shot specular bypass incorrectly suppressed the second matching call");
    if (specularCachedHr != D3D_OK ||
        specularCallsAfterCache != specularCallsAfterForward)
        return Fail("specular state cache did not observe the forwarded second call");
    if (!WaitForLog("SET_RENDER_STATE_BYPASSED", 5000))
        return Fail("one-shot specular bypass event was not logged");

    const HRESULT setTextureStageStateHr = device->SetTextureStageState(
        0, D3DTSS_COLOROP, D3DTOP_MODULATE);

    // GetRenderState slot 58 now passes through the readback wrapper. Verify
    // the original fake device method is still reached exactly once.
    DWORD queriedRenderState = 0xFFFFFFFFUL;
    const LONG getRenderStateCallsBefore =
        InterlockedCompareExchange(&g_fakeGetRenderStateCalls, 0, 0);
    const HRESULT getRenderStateHr = device->GetRenderState(
        D3DRS_ZENABLE, &queriedRenderState);
    if (FAILED(getRenderStateHr) || queriedRenderState != 0 ||
        InterlockedCompareExchange(&g_fakeGetRenderStateCalls, 0, 0) -
            getRenderStateCallsBefore != 1 ||
        !HasText("api=GetRenderState"))
        return Fail("GetRenderState readback wrapper did not forward and log slot 58");

    // Each group submits one new value, repeats it (cache hit), changes it,
    // then repeats the changed value (second cache hit).
    const LONG renderCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    device->SetRenderState(D3DRS_ZENABLE, TRUE);
    device->SetRenderState(D3DRS_ZENABLE, TRUE);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    if (InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0) -
        renderCallsBeforeCacheTest != 2)
        return Fail("redundant render-state calls were not suppressed exactly twice");

    const LONG stageCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetTextureStageStateCalls, 0, 0);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_ADD);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_ADD);
    if (InterlockedCompareExchange(&g_fakeSetTextureStageStateCalls, 0, 0) -
        stageCallsBeforeCacheTest != 2)
        return Fail("redundant texture-stage calls were not suppressed exactly twice");

    const LONG samplerCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetSamplerStateCalls, 0, 0);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    if (InterlockedCompareExchange(&g_fakeSetSamplerStateCalls, 0, 0) -
        samplerCallsBeforeCacheTest != 2)
        return Fail("redundant sampler-state calls were not suppressed exactly twice");

    const HRESULT setVertexConstantsHr = device->SetVertexShaderConstantF(
        4, vertexConstants, 1);
    const HRESULT setPixelConstantsHr = device->SetPixelShaderConstantF(
        7, pixelConstants, 1);
    const HRESULT setVertexIntegerConstantsHr = device->SetVertexShaderConstantI(
        2, vertexIntegerConstants, 1);
    const HRESULT setPixelIntegerConstantsHr = device->SetPixelShaderConstantI(
        1, pixelIntegerConstants, 1);
    const HRESULT setVertexBooleanConstantsHr = device->SetVertexShaderConstantB(
        4, vertexBooleanConstants, 2);
    const HRESULT setPixelBooleanConstantsHr = device->SetPixelShaderConstantB(
        5, pixelBooleanConstants, 2);

    const float changedVertexConstants[4] = { 9.0f, 8.0f, 7.0f, 6.0f };
    const float changedPixelConstants[4] = { 0.9f, 0.8f, 0.7f, 0.6f };
    const int changedVertexIntegerConstants[4] = { 9, 8, 7, 6 };
    const int changedPixelIntegerConstants[4] = { 5, 4, 3, 2 };
    const BOOL changedVertexBooleanConstants[2] = { TRUE, TRUE };
    const BOOL changedPixelBooleanConstants[2] = { FALSE, FALSE };

    const LONG vsFloatCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    device->SetVertexShaderConstantF(4, changedVertexConstants, 1);
    device->SetVertexShaderConstantF(4, changedVertexConstants, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0) -
        vsFloatCallsBeforeCache != 2)
        return Fail("vertex float-constant cache did not skip exact ranges and forward changed values");

    const LONG psFloatCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetPixelFloatConstantsCalls, 0, 0);
    device->SetPixelShaderConstantF(7, pixelConstants, 1);
    device->SetPixelShaderConstantF(7, pixelConstants, 1);
    device->SetPixelShaderConstantF(7, changedPixelConstants, 1);
    device->SetPixelShaderConstantF(7, changedPixelConstants, 1);
    device->SetPixelShaderConstantF(7, pixelConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetPixelFloatConstantsCalls, 0, 0) -
        psFloatCallsBeforeCache != 2)
        return Fail("pixel float-constant cache did not skip exact ranges and forward changed values");

    const LONG vsIntegerCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetVertexIntegerConstantsCalls, 0, 0);
    device->SetVertexShaderConstantI(2, vertexIntegerConstants, 1);
    device->SetVertexShaderConstantI(2, vertexIntegerConstants, 1);
    device->SetVertexShaderConstantI(2, changedVertexIntegerConstants, 1);
    device->SetVertexShaderConstantI(2, changedVertexIntegerConstants, 1);
    device->SetVertexShaderConstantI(2, vertexIntegerConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetVertexIntegerConstantsCalls, 0, 0) -
        vsIntegerCallsBeforeCache != 2)
        return Fail("vertex integer-constant cache did not skip exact ranges and forward changed values");

    const LONG psIntegerCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetPixelIntegerConstantsCalls, 0, 0);
    device->SetPixelShaderConstantI(1, pixelIntegerConstants, 1);
    device->SetPixelShaderConstantI(1, pixelIntegerConstants, 1);
    device->SetPixelShaderConstantI(1, changedPixelIntegerConstants, 1);
    device->SetPixelShaderConstantI(1, changedPixelIntegerConstants, 1);
    device->SetPixelShaderConstantI(1, pixelIntegerConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetPixelIntegerConstantsCalls, 0, 0) -
        psIntegerCallsBeforeCache != 2)
        return Fail("pixel integer-constant cache did not skip exact ranges and forward changed values");

    const LONG vsBooleanCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetVertexBooleanConstantsCalls, 0, 0);
    device->SetVertexShaderConstantB(4, vertexBooleanConstants, 2);
    device->SetVertexShaderConstantB(4, vertexBooleanConstants, 2);
    device->SetVertexShaderConstantB(4, changedVertexBooleanConstants, 2);
    device->SetVertexShaderConstantB(4, changedVertexBooleanConstants, 2);
    device->SetVertexShaderConstantB(4, vertexBooleanConstants, 2);
    if (InterlockedCompareExchange(&g_fakeSetVertexBooleanConstantsCalls, 0, 0) -
        vsBooleanCallsBeforeCache != 2)
        return Fail("vertex boolean-constant cache did not skip exact ranges and forward changed values");

    const LONG psBooleanCallsBeforeCache =
        InterlockedCompareExchange(&g_fakeSetPixelBooleanConstantsCalls, 0, 0);
    device->SetPixelShaderConstantB(5, pixelBooleanConstants, 2);
    device->SetPixelShaderConstantB(5, pixelBooleanConstants, 2);
    device->SetPixelShaderConstantB(5, changedPixelBooleanConstants, 2);
    device->SetPixelShaderConstantB(5, changedPixelBooleanConstants, 2);
    device->SetPixelShaderConstantB(5, pixelBooleanConstants, 2);
    if (InterlockedCompareExchange(&g_fakeSetPixelBooleanConstantsCalls, 0, 0) -
        psBooleanCallsBeforeCache != 2)
        return Fail("pixel boolean-constant cache did not skip exact ranges and forward changed values");

    D3DVERTEXELEMENT9 declarationElements[3] = {};
    declarationElements[0].Stream = 0;
    declarationElements[0].Offset = 0;
    declarationElements[0].Type = D3DDECLTYPE_FLOAT3;
    declarationElements[0].Method = D3DDECLMETHOD_DEFAULT;
    declarationElements[0].Usage = D3DDECLUSAGE_POSITION;
    declarationElements[0].UsageIndex = 0;
    declarationElements[1].Stream = 0;
    declarationElements[1].Offset = 12;
    declarationElements[1].Type = D3DDECLTYPE_FLOAT2;
    declarationElements[1].Method = D3DDECLMETHOD_DEFAULT;
    declarationElements[1].Usage = D3DDECLUSAGE_TEXCOORD;
    declarationElements[1].UsageIndex = 0;
    declarationElements[2].Stream = 0xFF;
    declarationElements[2].Type = D3DDECLTYPE_UNUSED;

    IDirect3DVertexDeclaration9* vertexDeclaration = NULL;
    const HRESULT createVertexDeclarationHr = device->CreateVertexDeclaration(
        declarationElements, &vertexDeclaration);
    const HRESULT setVertexDeclarationHr = device->SetVertexDeclaration(vertexDeclaration);
    const LONG declarationCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetVertexDeclarationCalls, 0, 0);
    device->SetVertexDeclaration(vertexDeclaration);
    device->SetVertexDeclaration(vertexDeclaration);
    if (InterlockedCompareExchange(&g_fakeSetVertexDeclarationCalls, 0, 0) -
        declarationCallsBeforeCacheTest != 0)
        return Fail("vertex-declaration cache did not suppress identical layout bindings");
    IDirect3DVertexBuffer9* fakeVertexBuffer = NULL;
    IDirect3DIndexBuffer9* fakeIndexBuffer = NULL;
    const HRESULT createVertexBufferHr = device->CreateVertexBuffer(
        4096, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &fakeVertexBuffer, NULL);
    const HRESULT createIndexBufferHr = device->CreateIndexBuffer(
        1024, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &fakeIndexBuffer, NULL);
    const HRESULT setStreamSourceHr = device->SetStreamSource(
        0, fakeVertexBuffer, 0, 20);
    const LONG streamCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetStreamSourceCalls, 0, 0);
    device->SetStreamSource(0, fakeVertexBuffer, 0, 20);
    device->SetStreamSource(0, fakeVertexBuffer, 0, 20);
    device->SetStreamSource(0, fakeVertexBuffer, 4, 20);
    device->SetStreamSource(0, fakeVertexBuffer, 4, 20);
    device->SetStreamSource(0, fakeVertexBuffer, 0, 20);
    if (InterlockedCompareExchange(&g_fakeSetStreamSourceCalls, 0, 0) -
        streamCallsBeforeCacheTest != 2)
        return Fail("vertex-stream cache did not compare buffer, offset and stride correctly");
    const HRESULT setStreamSourceFreqHr = device->SetStreamSourceFreq(0, 1);
    const LONG streamFrequencyCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0);
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(0, 2);
    device->SetStreamSourceFreq(0, 2);
    device->SetStreamSourceFreq(0, 1);
    if (InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0) -
        streamFrequencyCallsBeforeCacheTest != 2)
        return Fail("stream-frequency cache did not suppress identical divider state and forward changes");
    const HRESULT setIndicesHr = device->SetIndices(fakeIndexBuffer);
    const LONG indicesCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetIndicesCalls, 0, 0);
    device->SetIndices(fakeIndexBuffer);
    device->SetIndices(fakeIndexBuffer);
    device->SetIndices(NULL);
    device->SetIndices(NULL);
    device->SetIndices(fakeIndexBuffer);
    if (InterlockedCompareExchange(&g_fakeSetIndicesCalls, 0, 0) -
        indicesCallsBeforeCacheTest != 2)
        return Fail("index-buffer cache did not suppress duplicate and preserve changed bindings");

    const HRESULT drawPrimitiveHr = device->DrawPrimitive(
        D3DPT_TRIANGLELIST, 0, 1);
    const DWORD smokeFVF = D3DFVF_XYZ | D3DFVF_TEX1;
    const HRESULT setFVFHr = device->SetFVF(smokeFVF);
    const LONG fvfCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetFVFCalls, 0, 0);
    device->SetFVF(smokeFVF);
    device->SetFVF(smokeFVF);
    if (InterlockedCompareExchange(&g_fakeSetFVFCalls, 0, 0) -
        fvfCallsBeforeCacheTest != 0)
        return Fail("FVF cache did not suppress identical FVF bindings");
    const HRESULT drawIndexedPrimitiveHr = device->DrawIndexedPrimitive(
        D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
    const HRESULT drawPrimitiveUPHr = device->DrawPrimitiveUP(
        D3DPT_TRIANGLELIST, 1, NULL, sizeof(float) * 3);
    const HRESULT drawIndexedPrimitiveUPHr = device->DrawIndexedPrimitiveUP(
        D3DPT_TRIANGLELIST, 0, 3, 1, NULL, D3DFMT_INDEX16,
        NULL, sizeof(float) * 3);
    const HRESULT profilerPresentHr = device->Present(NULL, NULL, NULL, NULL);
    if (FAILED(profilerPresentHr))
        return Fail("Frame-profiler verification Present call failed");

    // RT0 changes reset the viewport, so the cache must forward the first
    // explicit viewport after that transition and suppress only its duplicate.
    D3DVIEWPORT9 changedViewport = viewport;
    changedViewport.Width = 63;
    const LONG viewportCallsBeforeCacheTest =
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0);
    device->SetViewport(&viewport);
    device->SetViewport(&viewport);
    device->SetViewport(&changedViewport);
    device->SetViewport(&changedViewport);
    if (InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) -
        viewportCallsBeforeCacheTest != 2)
        return Fail("viewport cache did not suppress exact duplicates or forward changed dimensions");

    // A non-readable constant range must be forwarded and invalidate its
    // previous shadow. The next valid upload of that range must not be skipped.
    const LONG floatCallsBeforeInvalidRange =
        InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0);
    device->SetVertexShaderConstantF(4, NULL, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0) -
        floatCallsBeforeInvalidRange != 2)
        return Fail("unreadable shader-constant input did not invalidate the cached range");

    // Reset must discard the shadowed values; the same value after Reset must
    // reach the original D3D9 setter again.
    const LONG renderCallsBeforeReset =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    const LONG startupCoopCallsBeforeSecondReset =
        InterlockedCompareExchange(&g_fakeTestCooperativeLevelCalls, 0, 0);
    const LONG startupViewportCallsBeforeSecondReset =
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0);
    D3DPRESENT_PARAMETERS fullscreenStartupResetParameters = parameters;
    fullscreenStartupResetParameters.BackBufferWidth = 640;
    fullscreenStartupResetParameters.BackBufferHeight = 480;
    fullscreenStartupResetParameters.Windowed = FALSE;
    fullscreenStartupResetParameters.FullScreen_RefreshRateInHz = 60;
    const HRESULT cacheResetHr = device->Reset(&fullscreenStartupResetParameters);
    if (FAILED(cacheResetHr))
        return Fail("State-cache startup Reset bypass did not preserve the windowed device");
    if (fullscreenStartupResetParameters.BackBufferWidth != 800 ||
        fullscreenStartupResetParameters.BackBufferHeight != 600 ||
        !fullscreenStartupResetParameters.Windowed ||
        InterlockedCompareExchange(&g_fakeDeviceResetCalls, 0, 0) != 0 ||
        InterlockedCompareExchange(&g_fakeTestCooperativeLevelCalls, 0, 0) !=
            startupCoopCallsBeforeSecondReset ||
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) !=
            startupViewportCallsBeforeSecondReset ||
        !HasText("DEVICE_RESET_STARTUP_BYPASS_STATE_PRESERVED seq=2 ordinal=2") ||
        !HasText("DEVICE_RESET_STARTUP_BYPASS seq=2 ordinal=2"))
        return Fail("second startup Reset mutated device state or called driver probes");
    const HRESULT resetStateHr = device->SetRenderState(D3DRS_ZENABLE, FALSE);
    if (FAILED(resetStateHr) ||
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0) -
            renderCallsBeforeReset != 1)
        return Fail("successful Reset did not invalidate cached render-state values");
    const LONG viewportCallsBeforeReset =
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0);
    device->SetViewport(&changedViewport);
    device->SetViewport(&changedViewport);
    if (InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) -
        viewportCallsBeforeReset != 1)
        return Fail("Reset did not invalidate viewport cache state");

    const LONG textureCallsBeforeBindingReset =
        InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0);
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    if (InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0) -
        textureCallsBeforeBindingReset != 1)
        return Fail("Reset did not invalidate texture-binding cache state");
    const LONG frequencyCallsBeforeReset =
        InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0);
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(0, 1);
    if (InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0) -
        frequencyCallsBeforeReset != 1)
        return Fail("Reset did not invalidate stream-frequency cache state");
    const LONG vsCallsBeforeBindingReset =
        InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0);
    device->SetVertexShader(fallbackVertexShader);
    device->SetVertexShader(fallbackVertexShader);
    if (InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0) -
        vsCallsBeforeBindingReset != 1)
        return Fail("Reset did not invalidate vertex-shader binding cache state");
    const LONG vsConstantsBeforeResetTest =
        InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0) -
        vsConstantsBeforeResetTest != 1)
        return Fail("Reset did not invalidate shader-constant range cache state");

    const LONG renderCallsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0);
    std::printf("SMOKE: before-BeginStateBlock\\n");
    std::fflush(stdout);
    const HRESULT beginStateBlockHr = device->BeginStateBlock();
    std::printf("SMOKE: after-BeginStateBlock hr=0x%08lX calls=%ld\\n",
        static_cast<unsigned long>(beginStateBlockHr),
        InterlockedCompareExchange(&g_fakeBeginStateBlockCalls, 0, 0));
    std::fflush(stdout);
    const HRESULT stateBlockStateHr = device->SetRenderState(D3DRS_ZENABLE, FALSE);
    std::printf("SMOKE: after-stateblock-SetRenderState hr=0x%08lX\\n",
        static_cast<unsigned long>(stateBlockStateHr));
    std::fflush(stdout);
    if (FAILED(beginStateBlockHr) || FAILED(stateBlockStateHr) ||
        InterlockedCompareExchange(&g_fakeBeginStateBlockCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeSetRenderStateCalls, 0, 0) -
            renderCallsBeforeStateBlock != 1)
        return Fail("state-block API use did not disable redundant state suppression");
    const LONG textureCallsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0);
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    device->SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(fakeTexture));
    if (InterlockedCompareExchange(&g_fakeSetTextureCalls, 0, 0) -
        textureCallsBeforeStateBlock != 2)
        return Fail("state-block API use did not disable texture-binding suppression");
    const LONG viewportCallsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0);
    device->SetViewport(&changedViewport);
    device->SetViewport(&changedViewport);
    if (InterlockedCompareExchange(&g_fakeSetViewportCalls, 0, 0) -
        viewportCallsBeforeStateBlock != 2)
        return Fail("state-block API use did not disable viewport suppression");
    const LONG frequencyCallsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0);
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(0, 1);
    if (InterlockedCompareExchange(&g_fakeSetStreamSourceFreqCalls, 0, 0) -
        frequencyCallsBeforeStateBlock != 2)
        return Fail("state-block API use did not disable stream-frequency suppression");
    const LONG shaderCallsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0);
    device->SetVertexShader(fallbackVertexShader);
    device->SetVertexShader(fallbackVertexShader);
    if (InterlockedCompareExchange(&g_fakeSetVertexShaderCalls, 0, 0) -
        shaderCallsBeforeStateBlock != 2)
        return Fail("state-block API use did not disable shader-binding suppression");
    const LONG constantsBeforeStateBlock =
        InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    device->SetVertexShaderConstantF(4, vertexConstants, 1);
    if (InterlockedCompareExchange(&g_fakeSetVertexFloatConstantsCalls, 0, 0) -
        constantsBeforeStateBlock != 2)
        return Fail("state-block API use did not disable shader-constant suppression");

    IDirect3DStateBlock9* createdStateBlock = NULL;
    const HRESULT createStateBlockHr = device->CreateStateBlock(
        D3DSBT_ALL, &createdStateBlock);
    IDirect3DStateBlock9* endedStateBlock = NULL;
    const HRESULT endStateBlockHr = device->EndStateBlock(&endedStateBlock);
    if (createStateBlockHr != D3DERR_INVALIDCALL || endStateBlockHr != D3DERR_INVALIDCALL ||
        InterlockedCompareExchange(&g_fakeCreateStateBlockCalls, 0, 0) != 1 ||
        InterlockedCompareExchange(&g_fakeEndStateBlockCalls, 0, 0) != 1)
        return Fail("CreateStateBlock/EndStateBlock vtable hooks did not preserve their original signatures");

    if (vertexBytecode)
        HeapFree(GetProcessHeap(), 0, vertexBytecode);
    if (pixelBytecode)
        HeapFree(GetProcessHeap(), 0, pixelBytecode);

    if (renderTarget)
        renderTarget->Release();
    if (depthSurface)
        depthSurface->Release();
    if (vertexShader)
        vertexShader->Release();
    if (pixelShader)
        pixelShader->Release();
    if (unmappedPixelShader)
        unmappedPixelShader->Release();
    if (fallbackVertexShader)
        fallbackVertexShader->Release();
    if (fallbackPixelShader)
        fallbackPixelShader->Release();
    if (fakeTexture)
        fakeTexture->Release();
    if (vertexDeclaration)
        vertexDeclaration->Release();
    if (fakeVertexBuffer)
        fakeVertexBuffer->Release();
    if (fakeIndexBuffer)
        fakeIndexBuffer->Release();
    device->Release();
    d3d->Release();

    if (!WaitForLog("DIRECT3DCREATE9", 5000))
        return Fail("Direct3DCreate9 wrapper was not called");
    if (!HasText("TARGET_VERSION_GATE passed=1.0.4.0") ||
        !HasText("BOOTSTRAP_COMPLETE target=GTAIV_1.0.4.0 telemetry=1"))
        return Fail("strict GTA IV 1.0.4.0 target gate did not complete");
    if (!HasText("D3D9_ADAPTER"))
        return Fail("IDirect3D9::GetAdapterIdentifier hook was not observed");
    if (!HasText("D3D9_GET_ADAPTER_DISPLAY_MODE") ||
        !HasText("D3D9_CHECK_DEVICE_TYPE"))
        return Fail("IDirect3D9 display-mode or device-type hook was not observed");
    if (!HasText("D3D9_GET_DEVICE_CAPS_NATIVE") ||
        !HasText("native_vs=0xFFFE0200 native_ps=0xFFFF0200") ||
        !HasText("HWTransformAndLight=1"))
        return Fail("IDirect3D9 capability audit did not record the synthetic HW T&L bit");
    if (!HasText("SM2_COMPATIBILITY_MODE_ENABLED") ||
        !HasText("SM2_COMPAT_CAPS_REPORTED source=IDirect3D9") ||
        !HasText("SM2_COMPAT_CAPS_REPORTED source=IDirect3DDevice9") ||
        !HasText("warning=virtual_only_not_hardware_support"))
        return Fail("Opt-in SM2 compatibility capability reporting was not logged");
    if (!HasText("D3D9_CHECK_DEVICE_FORMAT"))
        return Fail("IDirect3D9::CheckDeviceFormat hook was not observed");
    if (!HasText("D3D9_CHECK_DEPTH_MATCH"))
        return Fail("IDirect3D9::CheckDepthStencilMatch hook was not observed");
    if (!HasText("D3D9_DEVICE_HOOK_BEGIN") ||
        !HasText("D3D9_DEVICE_VTABLE_COPIED") ||
        !HasText("D3D9_DEVICE_HOOK_INSTALLED"))
        return Fail("IDirect3DDevice9 vtable hook was not installed");

    if (!HasText("DEVICE_GET_DEVICE_CAPS_NATIVE") ||
        !HasText("DEVICE_GET_DEVICE_CAPS_RETURNED"))
        return Fail("IDirect3DDevice9::GetDeviceCaps native/returned telemetry was not observed");
    if (!HasText("request_hardware_vp=1") ||
        !HasText("D3D9_CREATE_DEVICE_SWVP_RETRY original_hr=") ||
        !HasText("D3D9_CREATE_DEVICE_SWVP_RETRY_RESULT hr=0x00000000"))
        return Fail("CreateDevice did not record the guarded hardware-to-software VP retry");
    if (!HasText("DEVICE_RESET_REQUEST seq=1") ||
        !HasText("DEVICE_RESET_CALL_ENTER seq=1 real_available=1") ||
        !HasText("DEVICE_RESET_RESULT seq=1 hr=0x00000000") ||
        !HasText("window_thread_id=") ||
        !HasText("same_window_thread=") ||
        !HasText("elapsed_qpc_ticks="))
        return Fail("IDirect3DDevice9::Reset entry/return and window-thread telemetry was not observed");
    if (!HasText("DEVICE_PRESENT_CALL_ENTER seq=1") ||
        !HasText("DEVICE_PRESENT_CALL_RETURN seq=1 hr=0x00000000"))
        return Fail("successful IDirect3DDevice9::Present entry/return telemetry was not observed");
    if (!HasText("D3D9_RENDER_TRACE_HOOKS") ||
        !HasText("reset=1 present=1 begin_scene=1 end_scene=1 clear=1") ||
        !HasText("draw_primitive=1 draw_indexed=1 draw_primitive_up=1 draw_indexed_up=1"))
        return Fail("Reset/Present/scene/draw vtable hooks were not all verified as installed");
    if (!HasText("CREATE_RENDER_TARGET") || !HasText("CREATE_DEPTH_STENCIL_SURFACE"))
        return Fail("Device render/depth surface creation hooks were not observed");
    if (!HasText("CREATE_VERTEX_SHADER") || !HasText("CREATE_PIXEL_SHADER"))
        return Fail("Device shader creation hooks were not observed");
    if (!HasText("VERTEX_SHADER_FALLBACK_ATTEMPT") ||
        !HasText("VERTEX_SHADER_FALLBACK_APPLIED") ||
        !HasText("VERTEX_SHADER_FALLBACK_OBJECT_MAP"))
        return Fail("Configured VS2 fallback was not applied to the matching VS3 shader");
    if (FAILED(fallbackVertexShaderHr) ||
        mappedVertexShaderVersion != 0xFFFE0200UL)
        return Fail("Hash-mapped VS2 replacement did not preserve the expected VS2 profile");
    if (!HasText("SHADER_FALLBACKS_ENABLED") ||
        !HasText("SHADER_FALLBACK_APPLIED"))
        return Fail("Configured PS2 fallback was not applied to the matching PS3 shader");
    if (!HasText("SHADER_FALLBACK_OBJECT_MAP") ||
        !HasText("target_profile=ps_2_0") ||
        !HasText("SHADER_OBJECT_CREATED stage=PS object=") ||
        !HasText("profile=PS_2_0"))
        return Fail("Fallback shader object was not correlated with its actual PS2 bytecode");
    if (!HasText("SHADER_FALLBACK_NOT_MAPPED"))
        return Fail("Unmapped PS3 shader did not pass through unchanged");
    if (FAILED(fallbackShaderHr) || FAILED(unmappedShaderHr) ||
        mappedShaderVersion != 0xFFFF0200UL ||
        unmappedShaderVersion != 0xFFFF0300UL)
        return Fail("Hash-mapped shader substitution did not preserve fallback/pass-through profiles");
    if (!HasText("SET_VERTEX_SHADER") || !HasText("SET_PIXEL_SHADER"))
        return Fail("Device shader binding hooks were not observed");
    if (!HasText("SHADER_OBJECT_CREATED stage=VS") ||
        !HasText("SHADER_OBJECT_CREATED stage=PS"))
        return Fail("Shader object-to-bytecode hash correlation was not logged");
    if (!HasText("D3D9_SHADER_CREATE_RESULT seq=") ||
        !HasText("stage=VS source_valid=1 source_hash=") ||
        !HasText("stage=PS source_valid=1 source_hash=") ||
        !HasText("caller_rva=0x") ||
        !HasText("fallback_used=1"))
        return Fail("Shader create results were not correlated with source hashes, caller RVAs and fallback status");
    if (!HasText("FRAME_PROFILER_ENABLED") ||
        !HasText("FRAME_PROFILE_WINDOW samples=1") ||
        !HasText("avg_draw_calls=4.00") ||
        !HasText("gpu_time=not_measured"))
        return Fail("Frame-profiler summary did not record the synthetic frame and four draw calls");
    if (!HasText("REDUNDANT_STATE_CACHE_ENABLED") ||
        !HasText("D3D9_STATE_CACHE_WINDOW") ||
        !HasText("render_forwarded=4 render_skipped=3") ||
        !HasText("texture_stage_forwarded=3 texture_stage_skipped=2") ||
        !HasText("sampler_forwarded=3 sampler_skipped=2"))
        return Fail("State-cache counters did not report the expected forwarded and skipped setter calls");
    if (!HasText("BINDING_CACHE_ENABLED") ||
        !HasText("D3D9_BINDING_CACHE_WINDOW") ||
        !HasText("texture_forwarded=3 texture_skipped=3") ||
        !HasText("stream_forwarded=3 stream_skipped=3") ||
        !HasText("stream_freq_forwarded=3 stream_freq_skipped=3") ||
        !HasText("viewport_forwarded=1 viewport_skipped=0") ||
        !HasText("index_forwarded=3 index_skipped=3") ||
        !HasText("vs_forwarded=3 vs_skipped=3") ||
        !HasText("ps_forwarded=3 ps_skipped=3") ||
        !HasText("vertex_format_forwarded=2 vertex_format_skipped=4"))
        return Fail("Binding-cache counters did not report expected texture/stream/index/shader/format suppression");
    if (!HasText("SHADER_CONSTANT_CACHE_ENABLED") ||
        !HasText("D3D9_SHADER_CONSTANT_CACHE_WINDOW") ||
        !HasText("vs_float_forwarded=3 vs_float_skipped=3") ||
        !HasText("ps_float_forwarded=3 ps_float_skipped=3") ||
        !HasText("vs_int_forwarded=3 vs_int_skipped=3") ||
        !HasText("ps_int_forwarded=3 ps_int_skipped=3") ||
        !HasText("vs_bool_forwarded=3 vs_bool_skipped=3") ||
        !HasText("ps_bool_forwarded=3 ps_bool_skipped=3"))
        return Fail("Shader constant cache did not suppress unchanged float/integer/boolean register ranges");
    if (!HasText("STATE_CACHE_DISABLED reason=state_block_api_used") ||
        !HasText("BINDING_CACHE_DISABLED reason=state_block_api_used") ||
        !HasText("SHADER_CONSTANT_CACHE_DISABLED reason=state_block_api_used") ||
        !HasText("STATE_BLOCK_BEGIN_FORWARD") ||
        !HasText("STATE_BLOCK_BEGIN_RETURN") ||
        !HasText("STATE_BLOCK_CREATE_RETURN") ||
        !HasText("STATE_BLOCK_END_RETURN"))
        return Fail("State-block hooks did not preserve the three original D3D9 API call paths");
    if (!HasText("DRAW_TELEMETRY_ENABLED") ||
        !HasText("viewport=0:0:64:64:00000000:3F800000") ||
        !HasText("frame=1") ||
        !HasText("kind=DrawPrimitive") ||
        !HasText("kind=DrawIndexedPrimitive") ||
        !HasText("kind=DrawPrimitiveUP") ||
        !HasText("kind=DrawIndexedPrimitiveUP"))
        return Fail("One or more D3D9 draw telemetry hooks or frame tags were not observed");
    if (!HasText("TEXTURE_OBJECT_CREATED type=2D") ||
        !HasText("SET_TEXTURE") || !HasText("SET_SAMPLER_STATE"))
        return Fail("D3D9 texture creation, binding or sampler-state hooks were not observed");
    // Two distinct indices in each group are established before the first
    // draw: ALPHABLENDENABLE + ZENABLE, and COLOROP + ALPHAOP.
    if (!HasText("D3D9_DEVICE_HOOK_SLOT_INSTALLED") ||
        !HasText("SET_RENDER_STATE_ENTER") ||
        !HasText("SET_RENDER_STATE_RETURN"))
        return Fail("SetRenderState vtable installation or entry/return telemetry was not observed");
    if (!HasText("SET_RENDER_STATE") ||
        !HasText("SET_TEXTURE_STAGE_STATE") ||
        !HasText("render_state_count=3") ||
        !HasText("texture_stage_count=2"))
        return Fail("D3D9 render-state or texture-stage snapshot hooks were not observed");
    if (!HasText("VERTEX_DECL_OBJECT_CREATED") ||
        !HasText("VERTEX_DECL_ELEMENT") ||
        !HasText("BUFFER_OBJECT_CREATED type=VB") ||
        !HasText("BUFFER_OBJECT_CREATED type=IB") ||
        !HasText("SET_VERTEX_DECLARATION") ||
        !HasText("SET_FVF") ||
        !HasText("SET_STREAM_SOURCE") ||
        !HasText("SET_STREAM_SOURCE_FREQ") ||
        !HasText("SET_INDICES") ||
        !HasText("vertex_decl=") ||
        !HasText("streams="))
        return Fail("D3D9 vertex declaration, buffer, FVF, stream or index telemetry was not observed");
    if (!HasText("SHADER_CONSTANT_CAPTURE_ENABLED") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=VS kind=F") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=PS kind=F") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=VS kind=I") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=PS kind=I") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=VS kind=B") ||
        !HasText("SHADER_CONSTANT_CAPTURED stage=PS kind=B"))
        return Fail("Float/integer/boolean VS/PS constant sidecar capture was not observed");
    if (!HasText("SHADER_CAPTURE_ENABLED") ||
        !HasText("SHADER_CAPTURED stage=VS") ||
        !HasText("SHADER_CAPTURED stage=PS"))
    {
        return Fail("Opt-in bounded SM2 shader bytecode capture was not verified");
    }

    WIN32_FIND_DATAW findData = {};
    HANDLE find = FindFirstFileW(
        L"build\\bin\\IVLegacyCaptures\\*.bin", &findData);
    if (find == INVALID_HANDLE_VALUE)
        return Fail("Shader capture output directory contains no bytecode files");

    unsigned captureFiles = 0;
    do
    {
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            ++captureFiles;
    } while (FindNextFileW(find, &findData));
    FindClose(find);

    if (captureFiles < 2 || captureFiles > 16)
        return Fail("Shader capture file count is outside the configured bound");

    WIN32_FIND_DATAW constantFindData = {};
    HANDLE constantFind = FindFirstFileW(
        L"build\\bin\\IVLegacyConstants\\*.bin", &constantFindData);
    if (constantFind == INVALID_HANDLE_VALUE)
        return Fail("Shader constant sidecar directory contains no binary records");
    unsigned constantFiles = 0;
    do
    {
        if ((constantFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            ++constantFiles;
    } while (FindNextFileW(constantFind, &constantFindData));
    FindClose(constantFind);
    if (constantFiles != 12)
        return Fail("Expected six bounded VS and six bounded PS float/integer/boolean shader constant sidecar records");
    if (!HasText("SHADER_CONSTANT_CAPTURE_LIMIT_REACHED stage=VS max_records_per_stage=6") ||
        !HasText("SHADER_CONSTANT_CAPTURE_LIMIT_REACHED stage=PS max_records_per_stage=6"))
        return Fail("Independent VS/PS shader constant capture quotas did not saturate independently");

    // Exercise failure propagation through every scene and surface-transfer
    // wrapper, not merely successful forwarding. The earlier smoke sequence
    // has already produced failure indices 1 through 9, including the
    // state-block failure probes.
    InterlockedExchange(&g_fakeFailBeginScene, TRUE);
    const HRESULT failedBeginSceneHr = device->BeginScene();
    InterlockedExchange(&g_fakeFailBeginScene, FALSE);
    InterlockedExchange(&g_fakeFailEndScene, TRUE);
    const HRESULT failedEndSceneHr = device->EndScene();
    InterlockedExchange(&g_fakeFailEndScene, FALSE);
    InterlockedExchange(&g_fakeFailUpdateSurface, TRUE);
    const HRESULT failedUpdateSurfaceHr = device->UpdateSurface(NULL, NULL, NULL, NULL);
    InterlockedExchange(&g_fakeFailUpdateSurface, FALSE);
    InterlockedExchange(&g_fakeFailUpdateTexture, TRUE);
    const HRESULT failedUpdateTextureHr = device->UpdateTexture(NULL, NULL);
    InterlockedExchange(&g_fakeFailUpdateTexture, FALSE);
    InterlockedExchange(&g_fakeFailGetFrontBufferData, TRUE);
    const HRESULT failedGetFrontBufferDataHr = device->GetFrontBufferData(0, NULL);
    InterlockedExchange(&g_fakeFailGetFrontBufferData, FALSE);
    InterlockedExchange(&g_fakeFailStretchRect, TRUE);
    const HRESULT failedStretchRectHr = device->StretchRect(
        NULL, NULL, NULL, NULL, D3DTEXF_NONE);
    InterlockedExchange(&g_fakeFailStretchRect, FALSE);
    InterlockedExchange(&g_fakeFailColorFill, TRUE);
    const HRESULT failedColorFillHr = device->ColorFill(NULL, NULL, 0);
    InterlockedExchange(&g_fakeFailColorFill, FALSE);
    InterlockedExchange(&g_fakeFailCreateOffscreenPlainSurface, TRUE);
    IDirect3DSurface9* failedOffscreenSurface = NULL;
    const HRESULT failedCreateOffscreenHr = device->CreateOffscreenPlainSurface(
        64, 64, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &failedOffscreenSurface, NULL);
    InterlockedExchange(&g_fakeFailCreateOffscreenPlainSurface, FALSE);

    if (failedBeginSceneHr != D3DERR_DEVICELOST ||
        failedEndSceneHr != D3DERR_INVALIDCALL ||
        failedUpdateSurfaceHr != D3DERR_INVALIDCALL ||
        failedUpdateTextureHr != D3DERR_INVALIDCALL ||
        failedGetFrontBufferDataHr != D3DERR_INVALIDCALL ||
        failedStretchRectHr != D3DERR_INVALIDCALL ||
        failedColorFillHr != D3DERR_INVALIDCALL ||
        failedCreateOffscreenHr != D3DERR_INVALIDCALL ||
        failedOffscreenSurface != NULL)
        return Fail("scene/surface-transfer failure HRESULTs were not preserved");

    if (!HasText("D3D9_API_FAILURE failure_index=10 api=IDirect3DDevice9::BeginScene") ||
        !HasText("D3D9_API_FAILURE failure_index=11 api=IDirect3DDevice9::EndScene") ||
        !HasText("D3D9_API_FAILURE failure_index=12 api=IDirect3DDevice9::UpdateSurface") ||
        !HasText("D3D9_API_FAILURE failure_index=13 api=IDirect3DDevice9::UpdateTexture") ||
        !HasText("D3D9_API_FAILURE failure_index=14 api=IDirect3DDevice9::GetFrontBufferData") ||
        !HasText("D3D9_API_FAILURE failure_index=15 api=IDirect3DDevice9::StretchRect") ||
        !HasText("D3D9_API_FAILURE failure_index=16 api=IDirect3DDevice9::ColorFill") ||
        !HasText("D3D9_API_FAILURE failure_index=17 api=IDirect3DDevice9::CreateOffscreenPlainSurface"))
        return Fail("scene/surface-transfer injected failures were not recorded in order");

    // Exercise successful state/shader readback first so returned values
    // and pointers are checked independently from the failure-injection path.
    DWORD readbackFVF = 0;
    IDirect3DIndexBuffer9* readbackIndices = NULL;
    IDirect3DVertexBuffer9* readbackStream = NULL;
    UINT readbackOffset = 0, readbackStride = 0, readbackFrequency = 0;
    IDirect3DVertexDeclaration9* readbackDeclaration = NULL;
    IDirect3DVertexShader9* readbackVertexShader = NULL;
    IDirect3DPixelShader9* readbackPixelShader = NULL;
    float readbackVsFloat[4] = {};
    int readbackVsInteger[4] = {};
    BOOL readbackVsBoolean[1] = {};
    float readbackPsFloat[4] = {};
    int readbackPsInteger[4] = {};
    BOOL readbackPsBoolean[1] = {};

    if (device->GetFVF(&readbackFVF) != D3D_OK || readbackFVF != D3DFVF_XYZ ||
        device->GetIndices(&readbackIndices) != D3D_OK ||
        readbackIndices != reinterpret_cast<IDirect3DIndexBuffer9*>(&g_fakeIndexBuffer) ||
        device->GetStreamSource(0, &readbackStream, &readbackOffset, &readbackStride) != D3D_OK ||
        readbackStream != reinterpret_cast<IDirect3DVertexBuffer9*>(&g_fakeVertexBuffer) ||
        readbackOffset != 12 || readbackStride != 20 ||
        device->GetStreamSourceFreq(0, &readbackFrequency) != D3D_OK ||
        readbackFrequency != 1 ||
        device->GetVertexDeclaration(&readbackDeclaration) != D3D_OK ||
        readbackDeclaration != reinterpret_cast<IDirect3DVertexDeclaration9*>(&g_fakeVertexDeclaration) ||
        device->GetVertexShader(&readbackVertexShader) != D3D_OK ||
        readbackVertexShader != reinterpret_cast<IDirect3DVertexShader9*>(&g_fakeVertexShader) ||
        device->GetPixelShader(&readbackPixelShader) != D3D_OK ||
        readbackPixelShader != reinterpret_cast<IDirect3DPixelShader9*>(&g_fakePixelShaderObjects[0]) ||
        device->GetVertexShaderConstantF(0, readbackVsFloat, 1) != D3D_OK ||
        readbackVsFloat[0] != 1.0f || readbackVsFloat[3] != 4.0f ||
        device->GetVertexShaderConstantI(0, readbackVsInteger, 1) != D3D_OK ||
        readbackVsInteger[0] != 1 || readbackVsInteger[3] != 4 ||
        device->GetVertexShaderConstantB(0, readbackVsBoolean, 1) != D3D_OK ||
        readbackVsBoolean[0] != TRUE ||
        device->GetPixelShaderConstantF(0, readbackPsFloat, 1) != D3D_OK ||
        readbackPsFloat[0] != 11.0f || readbackPsFloat[3] != 14.0f ||
        device->GetPixelShaderConstantI(0, readbackPsInteger, 1) != D3D_OK ||
        readbackPsInteger[0] != 11 || readbackPsInteger[3] != 14 ||
        device->GetPixelShaderConstantB(0, readbackPsBoolean, 1) != D3D_OK ||
        readbackPsBoolean[0] != FALSE)
        return Fail("state/shader readback wrappers changed successful outputs");

    // Inject one failure into every readback method. Indices 18-31 follow the
    // earlier 17 controlled D3D9 failures in this synthetic process.
#define ASSERT_READBACK_FAILURE(bit, expression, apiName, failureIndex) \
    do { \
        InterlockedExchange(&g_fakeReadbackFailureMask, 1L << (bit)); \
        const HRESULT readbackFailureHr = (expression); \
        InterlockedExchange(&g_fakeReadbackFailureMask, 0); \
        const LONG readbackCallCount = InterlockedCompareExchange(&g_fakeReadbackCalls[(bit)], 0, 0); \
        if (readbackFailureHr != D3DERR_INVALIDCALL) { \
            std::printf("READBACK_HRESULT_MISMATCH api=%s hr=0x%08lX mask=0x%08lX calls=%ld\\n", \
                #apiName, static_cast<unsigned long>(readbackFailureHr), \
                static_cast<unsigned long>(InterlockedCompareExchange(&g_fakeReadbackFailureMask, 0, 0)), readbackCallCount); \
            return Fail("state/shader readback fake did not return its injected HRESULT"); \
        } \
        if (readbackCallCount < 2) { \
            std::printf("READBACK_CALLCOUNT_MISMATCH api=%s calls=%ld\\n", #apiName, readbackCallCount); \
            return Fail("state/shader readback fake was not called for success and failure"); \
        } \
        if (!HasText("D3D9_API_FAILURE failure_index=" #failureIndex " api=IDirect3DDevice9::" #apiName)) { \
            std::printf("READBACK_LOG_MISSING api=%s expected_index=%s\\n", #apiName, #failureIndex); \
            return Fail("state/shader readback failure was not logged by the wrapper"); \
        } \
    } while (0)

    ASSERT_READBACK_FAILURE(kFakeReadbackGetRenderState,
        device->GetRenderState(D3DRS_ZENABLE, &queriedRenderState), GetRenderState, 18);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetFVF,
        device->GetFVF(&readbackFVF), GetFVF, 19);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetIndices,
        device->GetIndices(&readbackIndices), GetIndices, 20);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetStreamSource,
        device->GetStreamSource(0, &readbackStream, &readbackOffset, &readbackStride), GetStreamSource, 21);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetStreamSourceFreq,
        device->GetStreamSourceFreq(0, &readbackFrequency), GetStreamSourceFreq, 22);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetVertexDeclaration,
        device->GetVertexDeclaration(&readbackDeclaration), GetVertexDeclaration, 23);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetVertexShader,
        device->GetVertexShader(&readbackVertexShader), GetVertexShader, 24);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetPixelShader,
        device->GetPixelShader(&readbackPixelShader), GetPixelShader, 25);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetVertexShaderConstantF,
        device->GetVertexShaderConstantF(0, readbackVsFloat, 1), GetVertexShaderConstantF, 26);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetVertexShaderConstantI,
        device->GetVertexShaderConstantI(0, readbackVsInteger, 1), GetVertexShaderConstantI, 27);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetVertexShaderConstantB,
        device->GetVertexShaderConstantB(0, readbackVsBoolean, 1), GetVertexShaderConstantB, 28);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetPixelShaderConstantF,
        device->GetPixelShaderConstantF(0, readbackPsFloat, 1), GetPixelShaderConstantF, 29);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetPixelShaderConstantI,
        device->GetPixelShaderConstantI(0, readbackPsInteger, 1), GetPixelShaderConstantI, 30);
    ASSERT_READBACK_FAILURE(kFakeReadbackGetPixelShaderConstantB,
        device->GetPixelShaderConstantB(0, readbackPsBoolean, 1), GetPixelShaderConstantB, 31);
#undef ASSERT_READBACK_FAILURE

    if (!HasText("D3D9_STATE_READBACK") ||
        !HasText("api=GetFVF") ||
        !HasText("api=GetIndices") ||
        !HasText("api=GetStreamSource") ||
        !HasText("api=GetStreamSourceFreq") ||
        !HasText("api=GetVertexDeclaration") ||
        !HasText("api=GetVertexShader") ||
        !HasText("api=GetPixelShader") ||
        !HasText("api=GetVertexShaderConstantF") ||
        !HasText("api=GetVertexShaderConstantI") ||
        !HasText("api=GetVertexShaderConstantB") ||
        !HasText("api=GetPixelShaderConstantF") ||
        !HasText("api=GetPixelShaderConstantI") ||
        !HasText("api=GetPixelShaderConstantB"))
        return Fail("state/shader readback records are incomplete");

    // Run the intentional Reset access violation last so it cannot disturb
    // the ordered HRESULT-failure assertions above.
    InterlockedExchange(&g_fakeRaiseResetException, TRUE);
    const HRESULT resetExceptionHr = device->Reset(&parameters);
    InterlockedExchange(&g_fakeRaiseResetException, FALSE);
    if (resetExceptionHr != D3DERR_DEVICELOST ||
        InterlockedCompareExchange(&g_fakeDeviceResetCalls, 0, 0) != 1 ||
        !HasText("DEVICE_RESET_EXCEPTION code=0xC0000005") ||
        !HasText("DEVICE_RESET_EXCEPTION_HANDLED hr=0x88760868"))
        return Fail("Reset access violation was not logged and converted to DEVICELOST");

    std::printf("PASS: synthetic D3D9 interface/device hooks, shader capture and constant telemetry executed.\n");
    std::printf("Adapter: %s; vendor=0x%04lX device=0x%04lX\n",
        identifier.Description,
        static_cast<unsigned long>(identifier.VendorId),
        static_cast<unsigned long>(identifier.DeviceId));
    std::printf("CreateDevice HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(createDeviceHr));
    std::printf("Device caps HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(deviceCapsHr));
    std::printf("Reset HRESULT: 0x%08lX; Present HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(resetHr),
        static_cast<unsigned long>(presentHr));
    std::printf("CreateRT HRESULT: 0x%08lX; CreateDepth HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(renderTargetHr),
        static_cast<unsigned long>(depthSurfaceHr));
    std::printf("SetRT HRESULT: 0x%08lX; SetDepth HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(setRenderTargetHr),
        static_cast<unsigned long>(setDepthSurfaceHr));
    std::printf("CreateVS HRESULT: 0x%08lX; CreatePS HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(vertexShaderHr),
        static_cast<unsigned long>(pixelShaderHr));
    std::printf("DrawPrimitive HRESULT: 0x%08lX; DrawIndexedPrimitive HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(drawPrimitiveHr),
        static_cast<unsigned long>(drawIndexedPrimitiveHr));
    std::printf("DrawPrimitiveUP HRESULT: 0x%08lX; DrawIndexedPrimitiveUP HRESULT: 0x%08lX\n",
        static_cast<unsigned long>(drawPrimitiveUPHr),
        static_cast<unsigned long>(drawIndexedPrimitiveUPHr));
    std::printf("Captured shader files: %u\n", captureFiles);
    std::printf("Captured constant records: %u\n", constantFiles);

    (void)asi;
    return 0;
}
