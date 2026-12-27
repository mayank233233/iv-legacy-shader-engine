#pragma once
#include "voxelcraft/chunk.hpp"
#include <cstddef>
#include <map>
#include <set>
#include <vector>

namespace voxelcraft {
class ChunkManager {
public:
    explicit ChunkManager(std::size_t maxChunks = 128, std::uint16_t sectionCount = 24);
    Chunk* createChunk(ChunkPos position);
    bool unloadChunk(ChunkPos position, bool discardPlayerEdits = false);
    Chunk* findChunk(ChunkPos position) noexcept;
    const Chunk* findChunk(ChunkPos position) const noexcept;
    BlockId getBlock(std::int32_t worldX, int worldY, std::int32_t worldZ) const noexcept;
    bool setBlock(std::int32_t worldX, int worldY, std::int32_t worldZ, BlockId id);
    std::vector<ChunkPos> takeDirtyChunks();
    std::size_t loadedChunkCount() const noexcept { return chunks_.size(); }
    std::size_t memoryBytes() const noexcept;
    std::size_t maxChunks() const noexcept { return maxChunks_; }
    std::uint16_t sectionCount() const noexcept { return sectionCount_; }
    const std::map<ChunkPos, Chunk>& chunks() const noexcept { return chunks_; }
    static std::int32_t chunkCoordinate(std::int32_t worldCoordinate) noexcept;
    static int localCoordinate(std::int32_t worldCoordinate) noexcept;
private:
    void markDirty(ChunkPos position);
    std::size_t maxChunks_;
    std::uint16_t sectionCount_;
    std::map<ChunkPos, Chunk> chunks_;
    std::set<ChunkPos> dirty_;
};
} // namespace voxelcraft
