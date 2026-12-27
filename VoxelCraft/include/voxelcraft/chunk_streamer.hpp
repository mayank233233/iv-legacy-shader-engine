#pragma once
#include "voxelcraft/world.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace voxelcraft {

struct ChunkStreamUpdate {
    std::size_t loaded = 0;
    std::size_t unloaded = 0;
    std::size_t saved = 0;
    std::size_t loadedFromDisk = 0;
    std::size_t retainedEdited = 0;
    std::size_t pending = 0;
    bool capacityBlocked = false;
    bool persistenceFailed = false;
};

class ChunkStreamer {
public:
    explicit ChunkStreamer(int renderDistance = 2,
                            std::filesystem::path storageDirectory = {});
    void setRenderDistance(int chunks) noexcept;
    int renderDistance() const noexcept { return renderDistance_; }

    ChunkStreamUpdate update(ChunkManager& world, float playerWorldX, float playerWorldZ,
                             std::uint32_t seed, std::size_t maxNewChunks = 1,
                             std::size_t maxSaves = 1) const;

private:
    int renderDistance_ = 2;
    std::filesystem::path storageDirectory_;
};

} // namespace voxelcraft
