#include "voxelcraft/terrain_generator.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace voxelcraft {
namespace {

std::int64_t floorDiv(std::int64_t value, std::int64_t divisor) noexcept {
    const std::int64_t q = value / divisor;
    return q - ((value % divisor) < 0 ? 1 : 0);
}

std::uint32_t latticeHash(std::int64_t x, std::int64_t z, std::uint32_t seed) noexcept {
    std::uint32_t h = seed;
    h ^= static_cast<std::uint32_t>(x) * 0x9E3779B9U;
    h ^= static_cast<std::uint32_t>(z) * 0x85EBCA6BU;
    h ^= h >> 16U;
    h *= 0x7FEB352DU;
    h ^= h >> 15U;
    h *= 0x846CA68BU;
    h ^= h >> 16U;
    return h;
}

double smooth(double value) noexcept {
    return value * value * (3.0 - 2.0 * value);
}

double lerp(double a, double b, double t) noexcept {
    return a + (b - a) * t;
}

double latticeValue(std::int64_t x, std::int64_t z, std::uint32_t seed) noexcept {
    const std::uint32_t value = latticeHash(x, z, seed);
    return (static_cast<double>(value & 0x00FFFFFFU) / 8388607.5) - 1.0;
}

double valueNoise(std::int32_t x, std::int32_t z, std::int64_t scale,
                  std::uint32_t seed) noexcept {
    const std::int64_t gx = floorDiv(x, scale);
    const std::int64_t gz = floorDiv(z, scale);
    const double fx = smooth(static_cast<double>(static_cast<std::int64_t>(x) - gx * scale) /
                             static_cast<double>(scale));
    const double fz = smooth(static_cast<double>(static_cast<std::int64_t>(z) - gz * scale) /
                             static_cast<double>(scale));
    const double a = latticeValue(gx, gz, seed);
    const double b = latticeValue(gx + 1, gz, seed);
    const double c = latticeValue(gx, gz + 1, seed);
    const double d = latticeValue(gx + 1, gz + 1, seed);
    return lerp(lerp(a, b, fx), lerp(c, d, fx), fz);
}

} // namespace

int TerrainGenerator::surfaceHeight(std::int32_t worldX, std::int32_t worldZ,
                                    std::uint32_t seed) noexcept {
    const double broad = valueNoise(worldX, worldZ, 64, seed) * 6.0;
    const double medium = valueNoise(worldX, worldZ, 24, seed ^ 0xA511E9B3U) * 3.0;
    const double detail = valueNoise(worldX, worldZ, 9, seed ^ 0x63D83595U) * 1.5;
    const int height = 13 + static_cast<int>(std::floor(broad + medium + detail + 0.5));
    return std::max(4, std::min(40, height));
}

void TerrainGenerator::populate(Chunk& chunk, std::uint32_t seed) {
    const std::int64_t originX = static_cast<std::int64_t>(chunk.position().x) * kChunkWidth;
    const std::int64_t originZ = static_cast<std::int64_t>(chunk.position().z) * kChunkWidth;
    const int maxY = chunk.height() - 1;

    for (int z = 0; z < kChunkWidth; ++z) {
        for (int x = 0; x < kChunkWidth; ++x) {
            const std::int64_t wx = originX + x;
            const std::int64_t wz = originZ + z;
            if (wx < std::numeric_limits<std::int32_t>::min() ||
                wx > std::numeric_limits<std::int32_t>::max() ||
                wz < std::numeric_limits<std::int32_t>::min() ||
                wz > std::numeric_limits<std::int32_t>::max()) {
                continue;
            }
            const int top = std::min(maxY, surfaceHeight(static_cast<std::int32_t>(wx),
                                                         static_cast<std::int32_t>(wz), seed));
            for (int y = 0; y <= top; ++y) {
                const BlockId id = y == top ? kGrass : (y >= top - 3 ? kDirt : kStone);
                chunk.setLocal(x, y, z, id);
            }
        }
    }
}

} // namespace voxelcraft
