#include "voxelcraft/chunk_streamer.hpp"
#include "voxelcraft/chunk_store.hpp"
#include "voxelcraft/terrain_generator.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace voxelcraft {
namespace {
std::int64_t abs64(std::int64_t value) noexcept { return value < 0 ? -value : value; }
struct Candidate { ChunkPos position; std::int64_t distanceSquared; };
}

ChunkStreamer::ChunkStreamer(int renderDistance, std::filesystem::path storageDirectory)
    : storageDirectory_(std::move(storageDirectory)) {
    setRenderDistance(renderDistance);
}
void ChunkStreamer::setRenderDistance(int chunks) noexcept {
    renderDistance_ = std::max(1, std::min(4, chunks));
}

ChunkStreamUpdate ChunkStreamer::update(ChunkManager& world, float playerWorldX,
                                        float playerWorldZ, std::uint32_t seed,
                                        std::size_t maxNewChunks, std::size_t maxSaves) const {
    ChunkStreamUpdate result;
    if (!std::isfinite(playerWorldX) || !std::isfinite(playerWorldZ)) return result;
    const double floorX = std::floor(static_cast<double>(playerWorldX));
    const double floorZ = std::floor(static_cast<double>(playerWorldZ));
    if (floorX < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
        floorX > static_cast<double>(std::numeric_limits<std::int32_t>::max()) ||
        floorZ < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
        floorZ > static_cast<double>(std::numeric_limits<std::int32_t>::max())) return result;

    const ChunkPos center{
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(floorX)),
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(floorZ))
    };
    const std::int64_t radius = renderDistance_;

    // Autosave at most maxSaves edited resident chunks on this update.
    if (!storageDirectory_.empty()) {
        for (const auto& entry : world.chunks()) {
            if (result.saved >= maxSaves) break;
            const Chunk& chunk = entry.second;
            if (!chunk.hasPlayerEdits() || !chunk.persistenceDirty()) continue;
            std::string error;
            if (ChunkStore::save(chunk, ChunkStore::pathFor(storageDirectory_, entry.first), &error)) {
                world.findChunk(entry.first)->markPersisted();
                ++result.saved;
            } else {
                result.persistenceFailed = true;
            }
        }
    }

    std::vector<ChunkPos> toUnload;
    for (const auto& entry : world.chunks()) {
        const std::int64_t dx = abs64(static_cast<std::int64_t>(entry.first.x) - center.x);
        const std::int64_t dz = abs64(static_cast<std::int64_t>(entry.first.z) - center.z);
        if (dx > radius || dz > radius) toUnload.push_back(entry.first);
    }
    for (const ChunkPos& position : toUnload) {
        const Chunk* chunk = world.findChunk(position);
        if (!chunk) continue;
        if (chunk->hasPlayerEdits()) {
            if (storageDirectory_.empty()) { ++result.retainedEdited; continue; }
            if (chunk->persistenceDirty()) {
                if (result.saved >= maxSaves) { ++result.retainedEdited; continue; }
                std::string error;
                if (!ChunkStore::save(*chunk, ChunkStore::pathFor(storageDirectory_, position), &error)) {
                    result.persistenceFailed = true;
                    ++result.retainedEdited;
                    continue;
                }
                world.findChunk(position)->markPersisted();
                ++result.saved;
            }
        }
        if (world.unloadChunk(position)) ++result.unloaded;
    }

    std::vector<Candidate> desired;
    const std::int64_t minX = static_cast<std::int64_t>(center.x) - radius;
    const std::int64_t maxX = static_cast<std::int64_t>(center.x) + radius;
    const std::int64_t minZ = static_cast<std::int64_t>(center.z) - radius;
    const std::int64_t maxZ = static_cast<std::int64_t>(center.z) + radius;
    for (std::int64_t z = minZ; z <= maxZ; ++z) for (std::int64_t x = minX; x <= maxX; ++x) {
        if (x < std::numeric_limits<std::int32_t>::min() || x > std::numeric_limits<std::int32_t>::max() ||
            z < std::numeric_limits<std::int32_t>::min() || z > std::numeric_limits<std::int32_t>::max()) continue;
        const std::int64_t dx = x - center.x, dz = z - center.z;
        desired.push_back({{static_cast<std::int32_t>(x), static_cast<std::int32_t>(z)}, dx*dx + dz*dz});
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
        if (!chunk) { result.capacityBlocked = true; break; }
        const std::filesystem::path file = storageDirectory_.empty()
            ? std::filesystem::path{} : ChunkStore::pathFor(storageDirectory_, candidate.position);
        if (!storageDirectory_.empty() && ChunkStore::exists(storageDirectory_, candidate.position)) {
            std::string error;
            if (!ChunkStore::load(*chunk, file, &error)) {
                world.unloadChunk(candidate.position, true);
                result.persistenceFailed = true;
                continue; // Corrupt saved chunks are not silently regenerated over.
            }
            ++result.loadedFromDisk;
        } else {
            TerrainGenerator::populate(*chunk, seed);
        }
        ++result.loaded;
    }
    for (const Candidate& candidate : desired) if (!world.findChunk(candidate.position)) ++result.pending;
    if (result.pending > 0 && world.loadedChunkCount() >= world.maxChunks()) result.capacityBlocked = true;
    return result;
}

} // namespace voxelcraft
