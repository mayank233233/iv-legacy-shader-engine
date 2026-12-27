#pragma once
#include "voxelcraft/world.hpp"
#include <cstddef>
#include <cstdint>

namespace voxelcraft {

struct ChunkStreamUpdate {
    std::size_t loaded = 0;
    std::size_t unloaded = 0;
    std::size_t retainedEdited = 0;
    std::size_t pending = 0;
    bool capacityBlocked = false;
};

class ChunkStreamer {
public:
    explicit ChunkStreamer(int renderDistance = 2) noexcept;
    void setRenderDistance(int chunks) noexcept;
    int renderDistance() const noexcept { return renderDistance_; }

    // Streams a square of chunks around the player's world position.
    // maxNewChunks bounds generation work per call to avoid a large one-frame hitch.
    ChunkStreamUpdate update(ChunkManager& world, float playerWorldX, float playerWorldZ,
                             std::uint32_t seed, std::size_t maxNewChunks = 1) const;

private:
    int renderDistance_ = 2;
};

} // namespace voxelcraft
