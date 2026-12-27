#include "voxelcraft/world.hpp"
#include <algorithm>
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
    return &inserted.first->second;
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
