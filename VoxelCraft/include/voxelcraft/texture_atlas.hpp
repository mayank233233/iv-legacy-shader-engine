#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace voxelcraft {

struct RgbaImage {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels;

    bool valid() const noexcept {
        return width > 0 && height > 0 &&
            static_cast<std::uint64_t>(width) * height * 4ULL == pixels.size();
    }
};

struct TextureUv {
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 1.0f;
    float v1 = 1.0f;
};

// Deterministic 16x16 pixel-art fallback for block materials without pack art.
RgbaImage makeBuiltinBlockTexture(std::uint16_t textureId);

class TextureAtlas {
public:
    bool build(const std::map<std::uint16_t, RgbaImage>& images,
               std::uint32_t maxDimension = 1024,
               std::uint32_t padding = 1,
               std::string* error = nullptr);
    void clear() noexcept;

    std::uint32_t width() const noexcept { return width_; }
    std::uint32_t height() const noexcept { return height_; }
    bool valid() const noexcept { return width_ > 0 && height_ > 0 && !pixels_.empty(); }
    const std::vector<std::uint8_t>& pixels() const noexcept { return pixels_; }
    TextureUv uvRect(std::uint16_t textureId) const noexcept;
    std::size_t byteSize() const noexcept { return pixels_.size(); }

private:
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    std::vector<std::uint8_t> pixels_;
    std::map<std::uint16_t, TextureUv> uv_;
};

} // namespace voxelcraft
