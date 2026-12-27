#include "voxelcraft/world.hpp"
#include <algorithm>
#include <limits>
#include <tuple>
#include <utility>

namespace voxelcraft {
ChunkManager::ChunkManager(std::size_t maxChunks, std::uint16_t sectionCount)
    : maxChunks_(std::max<std::size_t>(1, maxChunks)),
      sectionCount_(std::max<std::uint16_t>(1, sectionCount)) {}
std::int32_t ChunkManager::chunkCoordinate(std::int32_t value) noexcept {
    const std::int32_t quotient = value / 16;
    return quotient - ((value % 16) < 0 ? 1 : 0);
}
int ChunkManager::localCoordinate(std::int32_t value) noexcept {
    const int remainder = value % 16;
    return remainder < 0 ? remainder + 16 : remainder;
}
Chunk* ChunkManager::createChunk(ChunkPos position) {
    auto found = chunks_.find(position);
    if (found != chunks_.end()) return &found->second;
    if (chunks_.size() >= maxChunks_) return nullptr;
    auto inserted = chunks_.emplace(std::piecewise_construct,
        std::forward_as_tuple(position), std::forward_as_tuple(position, sectionCount_));
    if (!inserted.second) return nullptr;
    markDirty(position);
    // Loading a neighbor changes whether boundary faces are visible.
    if (position.x > std::numeric_limits<std::int32_t>::min()) {
        const ChunkPos p{position.x - 1, position.z}; if (findChunk(p)) markDirty(p);
    }
    if (position.x < std::numeric_limits<std::int32_t>::max()) {
        const ChunkPos p{position.x + 1, position.z}; if (findChunk(p)) markDirty(p);
    }
    if (position.z > std::numeric_limits<std::int32_t>::min()) {
        const ChunkPos p{position.x, position.z - 1}; if (findChunk(p)) markDirty(p);
    }
    if (position.z < std::numeric_limits<std::int32_t>::max()) {
        const ChunkPos p{position.x, position.z + 1}; if (findChunk(p)) markDirty(p);
    }
    return &inserted.first->second;
}
bool ChunkManager::unloadChunk(ChunkPos position, bool discardPlayerEdits) {
    auto found = chunks_.find(position);
    if (found == chunks_.end()) return false;
    if (found->second.hasPlayerEdits() && found->second.persistenceDirty() && !discardPlayerEdits) return false;

    chunks_.erase(found);
    dirty_.erase(position);
    markDirty(position); // renderer uses the missing chunk entry to discard its mesh

    if (position.x > std::numeric_limits<std::int32_t>::min()) {
        const ChunkPos west{position.x - 1, position.z};
        if (findChunk(west)) markDirty(west);
    }
    if (position.x < std::numeric_limits<std::int32_t>::max()) {
        const ChunkPos east{position.x + 1, position.z};
        if (findChunk(east)) markDirty(east);
    }
    if (position.z > std::numeric_limits<std::int32_t>::min()) {
        const ChunkPos north{position.x, position.z - 1};
        if (findChunk(north)) markDirty(north);
    }
    if (position.z < std::numeric_limits<std::int32_t>::max()) {
        const ChunkPos south{position.x, position.z + 1};
        if (findChunk(south)) markDirty(south);
    }
    return true;
}
Chunk* ChunkManager::findChunk(ChunkPos position) noexcept {
    auto it = chunks_.find(position);
    return it == chunks_.end() ? nullptr : &it->second;
}
const Chunk* ChunkManager::findChunk(ChunkPos position) const noexcept {
    auto it = chunks_.find(position);
    return it == chunks_.end() ? nullptr : &it->second;
}
BlockId ChunkManager::getBlock(std::int32_t worldX, int worldY, std::int32_t worldZ) const noexcept {
    const ChunkPos pos{chunkCoordinate(worldX), chunkCoordinate(worldZ)};
    const auto* chunk = findChunk(pos);
    if (!chunk) return kAir;
    return chunk->getLocal(localCoordinate(worldX), worldY, localCoordinate(worldZ));
}
bool ChunkManager::setBlock(std::int32_t worldX, int worldY, std::int32_t worldZ, BlockId id) {
    const ChunkPos pos{chunkCoordinate(worldX), chunkCoordinate(worldZ)};
    Chunk* chunk = createChunk(pos);
    if (!chunk || !chunk->setLocal(localCoordinate(worldX), worldY, localCoordinate(worldZ), id)) return false;
    chunk->markPlayerModified();
    markDirty(pos);
    const int lx = localCoordinate(worldX), lz = localCoordinate(worldZ);
    if (lx == 0) markDirty({pos.x - 1, pos.z});
    if (lx == 15) markDirty({pos.x + 1, pos.z});
    if (lz == 0) markDirty({pos.x, pos.z - 1});
    if (lz == 15) markDirty({pos.x, pos.z + 1});
    return true;
}
void ChunkManager::markDirty(ChunkPos position) { dirty_.insert(position); }
std::vector<ChunkPos> ChunkManager::takeDirtyChunks() {
    std::vector<ChunkPos> result(dirty_.begin(), dirty_.end());
    dirty_.clear();
    return result;
}
std::size_t ChunkManager::memoryBytes() const noexcept {
    std::size_t bytes = chunks_.size() * sizeof(Chunk);
    for (const auto& entry : chunks_) bytes += entry.second.memoryBytes();
    return bytes;
}
} // namespace voxelcraft
