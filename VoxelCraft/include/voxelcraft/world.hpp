#pragma once
#include "voxelcraft/chunk.hpp"
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>
namespace voxelcraft {
class ChunkManager {
public:
    explicit ChunkManager(std::size_t maxChunks=128,std::uint16_t sectionCount=24);
    Chunk* createChunk(ChunkPos position);
    Chunk* insertChunk(Chunk&& chunk);
    bool unloadChunk(ChunkPos position,bool discardPlayerEdits=false);
    Chunk* findChunk(ChunkPos position) noexcept;
    const Chunk* findChunk(ChunkPos position) const noexcept;
    BlockId getBlock(std::int32_t x,int y,std::int32_t z) const noexcept;
    bool setBlock(std::int32_t x,int y,std::int32_t z,BlockId id);
    std::uint8_t getSkyLight(std::int32_t x,int y,std::int32_t z) const noexcept;
    std::uint8_t getBlockLight(std::int32_t x,int y,std::int32_t z) const noexcept;
    bool setSkyLight(std::int32_t x,int y,std::int32_t z,std::uint8_t level) noexcept;
    bool setBlockLight(std::int32_t x,int y,std::int32_t z,std::uint8_t level) noexcept;
    std::vector<ChunkPos> takeDirtyChunks();
    void markAllDirty();
    std::size_t loadedChunkCount() const noexcept { return chunks_.size(); }
    std::size_t memoryBytes() const noexcept;
    std::size_t maxChunks() const noexcept { return maxChunks_; }
    std::uint16_t sectionCount() const noexcept { return sectionCount_; }
    std::uint64_t revision() const noexcept { return revision_; }
    const std::map<ChunkPos,Chunk>& chunks() const noexcept { return chunks_; }
    static std::int32_t chunkCoordinate(std::int32_t value) noexcept;
    static int localCoordinate(std::int32_t value) noexcept;
private:
    void markDirty(ChunkPos position);
    std::size_t maxChunks_;
    std::uint16_t sectionCount_;
    std::map<ChunkPos,Chunk> chunks_;
    std::set<ChunkPos> dirty_;
    std::uint64_t revision_=0;
};
} // namespace voxelcraft
