#include "voxelcraft/chunk.hpp"
#include <algorithm>

namespace voxelcraft {
std::uint8_t NibbleArray::get(std::size_t index) const noexcept {
    if (index >= kSectionVolume) return 0;
    const std::uint8_t value = data_[index >> 1];
    return static_cast<std::uint8_t>((index & 1U) ? (value >> 4U) : (value & 0x0FU));
}
void NibbleArray::set(std::size_t index, std::uint8_t value) noexcept {
    if (index >= kSectionVolume) return;
    value &= 0x0FU;
    const std::uint8_t previous = get(index);
    if (previous == value) return;
    if (previous == 0 && value != 0) ++nonZeroCount_;
    else if (previous != 0 && value == 0) --nonZeroCount_;
    std::uint8_t& target = data_[index >> 1];
    if (index & 1U) target = static_cast<std::uint8_t>((target & 0x0FU) | (value << 4U));
    else target = static_cast<std::uint8_t>((target & 0xF0U) | value);
}
void NibbleArray::setBytes(const std::array<std::uint8_t, kSectionVolume / 2>& bytes) noexcept {
    data_ = bytes;
    nonZeroCount_ = 0;
    for (const std::uint8_t value : data_) {
        if ((value & 0x0FU) != 0) ++nonZeroCount_;
        if ((value & 0xF0U) != 0) ++nonZeroCount_;
    }
}
std::size_t ChunkSection::index(int x, int y, int z) noexcept {
    return static_cast<std::size_t>(y * 256 + z * 16 + x);
}
BlockId ChunkSection::get(int x, int y, int z) const noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return kAir;
    return blocks_[index(x,y,z)];
}
bool ChunkSection::set(int x, int y, int z, BlockId id) noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return false;
    BlockId& current = blocks_[index(x,y,z)];
    if (current == id) return false;
    if (current == kAir && id != kAir) ++nonAirBlockCount_;
    else if (current != kAir && id == kAir) --nonAirBlockCount_;
    current = id;
    ++revision_;
    return true;
}
std::uint8_t ChunkSection::skyLight(int x, int y, int z) const noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return 0;
    return skyLight_.get(index(x,y,z));
}
std::uint8_t ChunkSection::blockLight(int x, int y, int z) const noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return 0;
    return blockLight_.get(index(x,y,z));
}
void ChunkSection::setSkyLight(int x, int y, int z, std::uint8_t level) noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return;
    skyLight_.set(index(x,y,z),level);
}
void ChunkSection::setBlockLight(int x, int y, int z, std::uint8_t level) noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) return;
    blockLight_.set(index(x,y,z),level);
}
void ChunkSection::setBlocks(const std::array<BlockId, kSectionVolume>& blocks) noexcept {
    blocks_ = blocks;
    nonAirBlockCount_ = static_cast<std::size_t>(std::count_if(
        blocks_.begin(), blocks_.end(), [](BlockId id) { return id != kAir; }));
    ++revision_;
}
void ChunkSection::setLightArrays(const NibbleArray& sky, const NibbleArray& block) noexcept {
    skyLight_ = sky;
    blockLight_ = block;
}
Chunk::Chunk(ChunkPos position, std::uint16_t sectionCount)
    : position_(position), sections_(std::max<std::uint16_t>(1, sectionCount)) {}
ChunkSection* Chunk::section(std::size_t index) noexcept {
    return index < sections_.size() ? &sections_[index] : nullptr;
}
const ChunkSection* Chunk::section(std::size_t index) const noexcept {
    return index < sections_.size() ? &sections_[index] : nullptr;
}
BlockId Chunk::getLocal(int x, int y, int z) const noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= height() || z < 0 || z >= 16) return kAir;
    const auto* sec = section(static_cast<std::size_t>(y / 16));
    return sec ? sec->get(x, y & 15, z) : kAir;
}
bool Chunk::setLocal(int x, int y, int z, BlockId id) noexcept {
    if (x < 0 || x >= 16 || y < 0 || y >= height() || z < 0 || z >= 16) return false;
    auto* sec = section(static_cast<std::size_t>(y / 16));
    return sec && sec->set(x, y & 15, z, id);
}
std::size_t Chunk::memoryBytes() const noexcept {
    return sections_.size() * sizeof(ChunkSection);
}
} // namespace voxelcraft
