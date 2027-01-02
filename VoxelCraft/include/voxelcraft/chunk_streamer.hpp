#pragma once
#include "voxelcraft/world.hpp"
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <set>
#include <thread>

namespace voxelcraft {
struct ChunkStreamUpdate {
    std::size_t loaded = 0;
    std::size_t unloaded = 0;
    std::size_t saved = 0;
    std::size_t loadedFromDisk = 0;
    std::size_t retainedEdited = 0;
    std::size_t pending = 0;
    std::size_t generationQueued = 0;
    std::size_t generationInFlight = 0;
    std::size_t generationReady = 0;
    std::size_t generationDiscarded = 0;
    std::size_t generationFailures = 0;
    bool capacityBlocked = false;
    bool persistenceFailed = false;
};

class ChunkStreamer {
public:
    explicit ChunkStreamer(int renderDistance = 2,
                           std::filesystem::path storageDirectory = {});
    ~ChunkStreamer();
    ChunkStreamer(const ChunkStreamer&) = delete;
    ChunkStreamer& operator=(const ChunkStreamer&) = delete;
    ChunkStreamer(ChunkStreamer&&) = delete;
    ChunkStreamer& operator=(ChunkStreamer&&) = delete;

    void setRenderDistance(int chunks) noexcept;
    int renderDistance() const noexcept { return renderDistance_; }
    ChunkStreamUpdate update(ChunkManager& world, float playerWorldX, float playerWorldZ,
                             std::uint32_t seed, std::size_t maxNewChunks = 1,
                             std::size_t maxSaves = 1);

private:
    struct GenerationJob {
        ChunkPos position{};
        std::uint32_t seed = 0;
        std::uint16_t sectionCount = 1;
    };
    void workerLoop() noexcept;

    static constexpr std::size_t kMaxAsyncGenerations = 8;
    int renderDistance_ = 2;
    std::filesystem::path storageDirectory_;
    std::mutex workerMutex_;
    std::condition_variable workerWake_;
    std::deque<GenerationJob> generationJobs_;
    std::deque<Chunk> completedGenerations_;
    std::set<ChunkPos> scheduledGenerations_;
    std::set<ChunkPos> desiredGenerations_;
    std::thread worker_;
    bool stopping_ = false;
    bool workerBusy_ = false;
    ChunkPos workerPosition_{};
    std::size_t workerFailures_ = 0;
};
} // namespace voxelcraft
