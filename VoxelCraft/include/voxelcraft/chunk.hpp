#pragma once
#include "voxelcraft/block.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace voxelcraft {
constexpr int kChunkWidth = 16;
constexpr int kSectionHeight = 16;
constexpr int kSectionVolume = kChunkWidth * kChunkWidth * kSectionHeight;

class NibbleArray {
public:
    NibbleArray() = default;
    std::uint8_t get(std::size_t index) const noexcept;
    void set(std::size_t index, std::uint8_t value) noexcept;
    std::size_t nonZeroCount() const noexcept { return nonZeroCount_; }
    const std::array<std::uint8_t, kSectionVolume / 2>& bytes() const noexcept { return data_; }
    void setBytes(const std::array<std::uint8_t, kSectionVolume / 2>& bytes) noexcept;
private:
    std::array<std::uint8_t, kSectionVolume / 2> data_{};
    std::size_t nonZeroCount_ = 0;
};

class ChunkSection {
public:
    BlockId get(int x, int y, int z) const noexcept;
    bool set(int x, int y, int z, BlockId id) noexcept;
    std::uint8_t skyLight(int x, int y, int z) const noexcept;
    std::uint8_t blockLight(int x, int y, int z) const noexcept;
    void setSkyLight(int x, int y, int z, std::uint8_t level) noexcept;
    void setBlockLight(int x, int y, int z, std::uint8_t level) noexcept;
    std::uint64_t revision() const noexcept { return revision_; }
    std::size_t nonAirBlockCount() const noexcept { return nonAirBlockCount_; }
    const std::array<BlockId, kSectionVolume>& blocks() const noexcept { return blocks_; }
    void setBlocks(const std::array<BlockId, kSectionVolume>& blocks) noexcept;
    const NibbleArray& skyLights() const noexcept { return skyLight_; }
    const NibbleArray& blockLights() const noexcept { return blockLight_; }
    void setLightArrays(const NibbleArray& sky, const NibbleArray& block) noexcept;
    static std::size_t index(int x, int y, int z) noexcept;
private:
    std::array<BlockId, kSectionVolume> blocks_{};
    NibbleArray skyLight_{};
    NibbleArray blockLight_{};
    std::uint64_t revision_ = 0;
    std::size_t nonAirBlockCount_ = 0;
};

struct ChunkPos {
    std::int32_t x = 0;
    std::int32_t z = 0;
    bool operator<(const ChunkPos& rhs) const noexcept {
        return x < rhs.x || (x == rhs.x && z < rhs.z);
    }
    bool operator==(const ChunkPos& rhs) const noexcept { return x == rhs.x && z == rhs.z; }
};

class Chunk {
public:
    Chunk(ChunkPos position, std::uint16_t sectionCount);
    ChunkPos position() const noexcept { return position_; }
    std::uint16_t sectionCount() const noexcept { return static_cast<std::uint16_t>(sections_.size()); }
    int height() const noexcept { return static_cast<int>(sections_.size()) * kSectionHeight; }
    ChunkSection* section(std::size_t index) noexcept;
    const ChunkSection* section(std::size_t index) const noexcept;
    BlockId getLocal(int x, int y, int z) const noexcept;
    bool setLocal(int x, int y, int z, BlockId id) noexcept;
    std::size_t memoryBytes() const noexcept;
    bool hasPlayerEdits() const noexcept { return playerEdited_; }
    bool persistenceDirty() const noexcept { return persistenceDirty_; }
    void markPlayerModified() noexcept { playerEdited_ = true; persistenceDirty_ = true; }
    void markPersisted() noexcept { persistenceDirty_ = false; }
    void restoreEditState(bool edited) noexcept { playerEdited_ = edited; persistenceDirty_ = false; }
private:
    ChunkPos position_;
    std::vector<ChunkSection> sections_;
    bool playerEdited_ = false;
    bool persistenceDirty_ = false;
};
} // namespace voxelcraft
