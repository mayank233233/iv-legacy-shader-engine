#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <cstdio>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

static const char* FeatureLevelName(D3D_FEATURE_LEVEL level)
{
    switch (level)
    {
    case D3D_FEATURE_LEVEL_11_1: return "11_1";
    case D3D_FEATURE_LEVEL_11_0: return "11_0";
    case D3D_FEATURE_LEVEL_10_1: return "10_1";
    case D3D_FEATURE_LEVEL_10_0: return "10_0";
    case D3D_FEATURE_LEVEL_9_3:  return "9_3";
    case D3D_FEATURE_LEVEL_9_2:  return "9_2";
    case D3D_FEATURE_LEVEL_9_1:  return "9_1";
    default: return "UNKNOWN";
    }
}

static void PrintArchitecture()
{
    SYSTEM_INFO info;
    GetNativeSystemInfo(&info);

    std::printf("PROCESS: %s\n", sizeof(void*) == 4 ? "x86 (32-bit)" : "x64 (64-bit)");

    switch (info.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_AMD64:
        std::printf("OS_ARCH: x64 Windows\n");
        break;
    case PROCESSOR_ARCHITECTURE_INTEL:
        std::printf("OS_ARCH: x86 Windows\n");
        break;
    case PROCESSOR_ARCHITECTURE_ARM64:
        std::printf("OS_ARCH: ARM64 Windows\n");
        break;
    default:
        std::printf("OS_ARCH: unknown (%u)\n", info.wProcessorArchitecture);
        break;
    }

    if (info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL)
        std::printf("ARCH_WARNING: 64-bit game executables cannot run on this 32-bit Windows installation. A graphics wrapper cannot fix this.\n");
}

static HRESULT TryDevice(D3D_DRIVER_TYPE driverType, const char* label)
{
    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
        D3D_FEATURE_LEVEL_9_3,
        D3D_FEATURE_LEVEL_9_2,
        D3D_FEATURE_LEVEL_9_1
    };

    ID3D11Device* device = NULL;
    ID3D11DeviceContext* context = NULL;
    D3D_FEATURE_LEVEL obtained = static_cast<D3D_FEATURE_LEVEL>(0);

    HRESULT hr = D3D11CreateDevice(
        NULL,
        driverType,
        NULL,
        0,
        levels,
        ARRAYSIZE(levels),
        D3D11_SDK_VERSION,
        &device,
        &obtained,
        &context);

    std::printf("%s_HRESULT: 0x%08lX\n", label, static_cast<unsigned long>(hr));

    if (SUCCEEDED(hr))
    {
        std::printf("%s_CREATED: YES\n", label);
        std::printf("%s_FEATURE_LEVEL: %s\n", label, FeatureLevelName(obtained));
    }
    else
    {
        std::printf("%s_CREATED: NO\n", label);
    }

    if (context) context->Release();
    if (device) device->Release();
    return hr;
}

int main()
{
    std::printf("Among Us Legacy Compatibility Feasibility Probe\n");
    std::printf("===============================================\n");
    PrintArchitecture();

    std::printf("\n[D3D11 HARDWARE ADAPTER TEST]\n");
    const HRESULT hardware = TryDevice(D3D_DRIVER_TYPE_HARDWARE, "HARDWARE");

    std::printf("\n[D3D11 WARP SOFTWARE TEST]\n");
    const HRESULT warp = TryDevice(D3D_DRIVER_TYPE_WARP, "WARP");

    std::printf("\n[INTERPRETATION]\n");
    if (SUCCEEDED(hardware))
        std::printf("The installed display driver exposes a D3D11 device at the feature level shown above. This alone does not prove the game is compatible.\n");
    else
        std::printf("The installed display driver did not create a D3D11 hardware device. d3d11.dll presence is not proof of hardware support.\n");

    if (SUCCEEDED(warp))
        std::printf("WARP works as a software D3D11 device. It uses the CPU and is not evidence of GMA 3100 hardware support or playable performance.\n");
    else
        std::printf("WARP software D3D11 device creation also failed.\n");

    std::printf("\nThis probe does not launch, patch, inject into, or modify Among Us.\n");
    std::printf("Save this output and share it for the next compatibility decision.\n");
    return 0;
}
