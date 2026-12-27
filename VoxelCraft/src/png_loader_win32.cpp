#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>
#include "voxelcraft/png_loader_win32.hpp"
#include <limits>

namespace voxelcraft {
namespace {
template <typename T> void release(T*& value) noexcept {
    if (value) { value->Release(); value = nullptr; }
}
void fail(std::string* error, const char* message) { if (error) *error = message; }
}

bool loadPngRgba(const std::filesystem::path& path, RgbaImage& image, std::string* error) {
    image = {};
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninitialize = init == S_OK || init == S_FALSE;
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) {
        fail(error, "COM initialization failed."); return false;
    }

    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    bool ok = false;

    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr)) {
        hr = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnLoad, &decoder);
    }
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
    UINT width = 0, height = 0;
    if (SUCCEEDED(hr)) hr = frame->GetSize(&width, &height);
    const std::uint64_t byteCount = static_cast<std::uint64_t>(width) * height * 4ULL;
    if (SUCCEEDED(hr) && (width == 0 || height == 0 || width > 4096 || height > 4096 ||
        byteCount > 64ULL * 1024ULL * 1024ULL ||
        byteCount > std::numeric_limits<std::size_t>::max())) {
        hr = E_INVALIDARG;
    }
    if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(hr)) hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) {
        image.width = width;
        image.height = height;
        image.pixels.resize(static_cast<std::size_t>(byteCount));
        hr = converter->CopyPixels(nullptr, width * 4U,
            static_cast<UINT>(image.pixels.size()), image.pixels.data());
        ok = SUCCEEDED(hr);
    }

    release(converter);
    release(frame);
    release(decoder);
    release(factory);
    if (uninitialize) CoUninitialize();
    if (!ok) {
        image = {};
        fail(error, "PNG decode failed or the image exceeded the safety limit.");
        return false;
    }
    if (error) error->clear();
    return true;
}
} // namespace voxelcraft
