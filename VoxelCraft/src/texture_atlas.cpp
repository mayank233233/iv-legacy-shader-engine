#include "voxelcraft/texture_atlas.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace voxelcraft {
namespace {
void fail(std::string* error, const char* message) { if (error) *error = message; }
std::uint32_t nextPowerOfTwo(std::uint32_t value) noexcept {
    if (value <= 1) return 1;
    --value;
    for (std::uint32_t shift = 1; shift < 32; shift <<= 1U) value |= value >> shift;
    return value + 1;
}
}

void TextureAtlas::clear() noexcept {
    width_ = height_ = 0;
    pixels_.clear();
    uv_.clear();
}

bool TextureAtlas::build(const std::map<std::uint16_t, RgbaImage>& images,
                         std::uint32_t maxDimension, std::uint32_t padding,
                         std::string* error) {
    clear();
    if (images.empty() || maxDimension < 16 || maxDimension > 4096 || padding > 8) {
        fail(error, "Invalid atlas inputs or limits."); return false;
    }
    const RgbaImage& first = images.begin()->second;
    if (!first.valid() || first.width != first.height || first.width > 1024) {
        fail(error, "Atlas images must be valid square RGBA images."); return false;
    }
    const std::uint32_t tile = first.width;
    for (const auto& entry : images) {
        if (!entry.second.valid() || entry.second.width != tile || entry.second.height != tile) {
            fail(error, "All atlas tiles must use the same square dimensions."); return false;
        }
    }

    constexpr std::uint32_t kRepeat = 16;
    const std::uint64_t patch64 = static_cast<std::uint64_t>(tile) * kRepeat;
    const std::uint64_t pitch64 = patch64 + 2ULL * padding;
    const std::uint32_t patch = static_cast<std::uint32_t>(patch64);
    const std::uint32_t pitch = static_cast<std::uint32_t>(pitch64);
    const std::uint32_t columns = static_cast<std::uint32_t>(
        std::ceil(std::sqrt(static_cast<double>(images.size()))));
    const std::uint32_t rows = static_cast<std::uint32_t>(
        (images.size() + columns - 1U) / columns);
    const std::uint64_t requiredW = static_cast<std::uint64_t>(columns) * pitch;
    const std::uint64_t requiredH = static_cast<std::uint64_t>(rows) * pitch;
    if (requiredW > maxDimension || requiredH > maxDimension) {
        fail(error, "Texture atlas exceeds the configured maximum size."); return false;
    }
    const std::uint32_t dimension = nextPowerOfTwo(static_cast<std::uint32_t>(
        std::max(requiredW, requiredH)));
    if (dimension > maxDimension) {
        fail(error, "Power-of-two atlas exceeds the configured maximum size."); return false;
    }
    const std::uint64_t byteCount = static_cast<std::uint64_t>(dimension) * dimension * 4ULL;
    if (byteCount > 64ULL * 1024ULL * 1024ULL ||
        byteCount > std::numeric_limits<std::size_t>::max()) {
        fail(error, "Texture atlas allocation exceeds the safety limit."); return false;
    }

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(byteCount), 0);
    std::map<std::uint16_t, TextureUv> uv;
    std::size_t index = 0;
    for (const auto& entry : images) {
        const std::uint32_t column = static_cast<std::uint32_t>(index % columns);
        const std::uint32_t row = static_cast<std::uint32_t>(index / columns);
        const std::uint32_t originX = column * pitch + padding;
        const std::uint32_t originY = row * pitch + padding;

        // Duplicate border texels into padding to reduce atlas edge bleeding.
        for (std::int64_t y = -static_cast<std::int64_t>(padding);
             y < static_cast<std::int64_t>(patch + padding); ++y) {
            for (std::int64_t x = -static_cast<std::int64_t>(padding);
                 x < static_cast<std::int64_t>(patch + padding); ++x) {
                const std::int64_t cx = std::max<std::int64_t>(0, std::min<std::int64_t>(patch - 1, x));
                const std::int64_t cy = std::max<std::int64_t>(0, std::min<std::int64_t>(patch - 1, y));
                const std::uint32_t sx = static_cast<std::uint32_t>(cx % tile);
                const std::uint32_t sy = static_cast<std::uint32_t>(cy % tile);
                const std::uint32_t dx = static_cast<std::uint32_t>(
                    static_cast<std::int64_t>(originX) + x);
                const std::uint32_t dy = static_cast<std::uint32_t>(
                    static_cast<std::int64_t>(originY) + y);
                const std::size_t src = (static_cast<std::size_t>(sy) * tile + sx) * 4U;
                const std::size_t dst = (static_cast<std::size_t>(dy) * dimension + dx) * 4U;
                std::copy_n(entry.second.pixels.begin() + static_cast<std::ptrdiff_t>(src),
                            4, pixels.begin() + static_cast<std::ptrdiff_t>(dst));
            }
        }
        const float inv = 1.0f / static_cast<float>(dimension);
        TextureUv rect;
        rect.u0 = static_cast<float>(originX) * inv;
        rect.v0 = static_cast<float>(originY) * inv;
        rect.u1 = static_cast<float>(originX + patch) * inv;
        rect.v1 = static_cast<float>(originY + patch) * inv;
        uv.emplace(entry.first, rect);
        ++index;
    }
    width_ = height_ = dimension;
    pixels_.swap(pixels);
    uv_.swap(uv);
    if (error) error->clear();
    return true;
}

TextureUv TextureAtlas::uvRect(std::uint16_t textureId) const noexcept {
    const auto found = uv_.find(textureId);
    return found == uv_.end() ? TextureUv{} : found->second;
}

} // namespace voxelcraft
