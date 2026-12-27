#include "voxelcraft/chunk_streamer.hpp"
#include "voxelcraft/terrain_generator.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace voxelcraft {
namespace {

std::int64_t abs64(std::int64_t value) noexcept { return value < 0 ? -value : value; }

struct Candidate {
    ChunkPos position;
    std::int64_t distanceSquared;
};

} // namespace

ChunkStreamer::ChunkStreamer(int renderDistance) noexcept {
    setRenderDistance(renderDistance);
}

void ChunkStreamer::setRenderDistance(int chunks) noexcept {
    renderDistance_ = std::max(1, std::min(4, chunks));
}

ChunkStreamUpdate ChunkStreamer::update(ChunkManager& world, float playerWorldX,
                                        float playerWorldZ, std::uint32_t seed,
                                        std::size_t maxNewChunks) const {
    ChunkStreamUpdate result;
    if (!std::isfinite(playerWorldX) || !std::isfinite(playerWorldZ)) return result;

    const double floorX = std::floor(static_cast<double>(playerWorldX));
    const double floorZ = std::floor(static_cast<double>(playerWorldZ));
    if (floorX < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
        floorX > static_cast<double>(std::numeric_limits<std::int32_t>::max()) ||
        floorZ < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
        floorZ > static_cast<double>(std::numeric_limits<std::int32_t>::max())) {
        return result;
    }

    const ChunkPos center{
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(floorX)),
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(floorZ))
    };
    const std::int64_t radius = renderDistance_;

    std::vector<ChunkPos> toUnload;
    for (const auto& entry : world.chunks()) {
        const std::int64_t dx = abs64(static_cast<std::int64_t>(entry.first.x) - center.x);
        const std::int64_t dz = abs64(static_cast<std::int64_t>(entry.first.z) - center.z);
        if (dx > radius || dz > radius) toUnload.push_back(entry.first);
    }
    for (const ChunkPos& position : toUnload) {
        if (world.unloadChunk(position)) ++result.unloaded;
        else ++result.retainedEdited;
    }

    std::vector<Candidate> desired;
    const std::int64_t minX = static_cast<std::int64_t>(center.x) - radius;
    const std::int64_t maxX = static_cast<std::int64_t>(center.x) + radius;
    const std::int64_t minZ = static_cast<std::int64_t>(center.z) - radius;
    const std::int64_t maxZ = static_cast<std::int64_t>(center.z) + radius;
    for (std::int64_t z = minZ; z <= maxZ; ++z) {
        for (std::int64_t x = minX; x <= maxX; ++x) {
            if (x < std::numeric_limits<std::int32_t>::min() ||
                x > std::numeric_limits<std::int32_t>::max() ||
                z < std::numeric_limits<std::int32_t>::min() ||
                z > std::numeric_limits<std::int32_t>::max()) continue;
            const std::int64_t dx = x - center.x;
            const std::int64_t dz = z - center.z;
            desired.push_back({{static_cast<std::int32_t>(x), static_cast<std::int32_t>(z)},
                               dx * dx + dz * dz});
        }
    }
    std::sort(desired.begin(), desired.end(), [](const Candidate& a, const Candidate& b) {
        if (a.distanceSquared != b.distanceSquared) return a.distanceSquared < b.distanceSquared;
        if (a.position.z != b.position.z) return a.position.z < b.position.z;
        return a.position.x < b.position.x;
    });

    for (const Candidate& candidate : desired) {
        if (world.findChunk(candidate.position)) continue;
        if (result.loaded >= maxNewChunks) break;
        Chunk* chunk = world.createChunk(candidate.position);
        if (!chunk) {
            result.capacityBlocked = true;
            break;
        }
        TerrainGenerator::populate(*chunk, seed);
        ++result.loaded;
    }

    for (const Candidate& candidate : desired) {
        if (!world.findChunk(candidate.position)) ++result.pending;
    }
    if (result.pending > 0 && world.loadedChunkCount() >= world.maxChunks()) {
        result.capacityBlocked = true;
    }
    return result;
}

} // namespace voxelcraft
