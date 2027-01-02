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
    worker_ = std::thread(&ChunkStreamer::workerLoop, this);
}

ChunkStreamer::~ChunkStreamer() {
    {
        std::lock_guard<std::mutex> lock(workerMutex_);
        stopping_ = true;
        generationJobs_.clear();
        completedGenerations_.clear();
        scheduledGenerations_.clear();
        desiredGenerations_.clear();
    }
    workerWake_.notify_one();
    if (worker_.joinable()) worker_.join();
}

void ChunkStreamer::setRenderDistance(int chunks) noexcept {
    renderDistance_ = std::max(1, std::min(4, chunks));
}

void ChunkStreamer::workerLoop() noexcept {
    for (;;) {
        GenerationJob job;
        {
            std::unique_lock<std::mutex> lock(workerMutex_);
            workerWake_.wait(lock, [this] { return stopping_ || !generationJobs_.empty(); });
            if (stopping_) return;
            job = generationJobs_.front();
            generationJobs_.pop_front();
            if (desiredGenerations_.find(job.position) == desiredGenerations_.end()) {
                scheduledGenerations_.erase(job.position);
                continue;
            }
            workerBusy_ = true;
            workerPosition_ = job.position;
        }

        try {
            // This private Chunk is owned exclusively by the worker. It never
            // reads or writes the live world, renderer, player, or save files.
            Chunk generated(job.position, job.sectionCount);
            TerrainGenerator::populate(generated, job.seed);

            std::lock_guard<std::mutex> lock(workerMutex_);
            workerBusy_ = false;
            if (!stopping_ &&
                desiredGenerations_.find(job.position) != desiredGenerations_.end() &&
                scheduledGenerations_.find(job.position) != scheduledGenerations_.end()) {
                completedGenerations_.push_back(std::move(generated));
            } else {
                scheduledGenerations_.erase(job.position);
            }
        } catch (...) {
            std::lock_guard<std::mutex> lock(workerMutex_);
            workerBusy_ = false;
            scheduledGenerations_.erase(job.position);
            ++workerFailures_;
        }
    }
}

ChunkStreamUpdate ChunkStreamer::update(ChunkManager& world, float playerWorldX,
                                        float playerWorldZ, std::uint32_t seed,
                                        std::size_t maxNewChunks, std::size_t maxSaves) {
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

    // File persistence stays on the thread that owns the live world.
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

    std::set<ChunkPos> desiredPositions;
    for (const Candidate& candidate : desired) {
        if (!world.findChunk(candidate.position)) desiredPositions.insert(candidate.position);
    }

    // Replace the worker's target window. Queued work and completed results
    // outside it are discarded; an already-running obsolete job is rejected
    // when it completes.
    {
        std::lock_guard<std::mutex> lock(workerMutex_);
        desiredGenerations_ = desiredPositions;

        for (auto it = generationJobs_.begin(); it != generationJobs_.end();) {
            if (desiredPositions.find(it->position) == desiredPositions.end()) {
                scheduledGenerations_.erase(it->position);
                it = generationJobs_.erase(it);
                ++result.generationDiscarded;
            } else {
                ++it;
            }
        }
        for (auto it = completedGenerations_.begin(); it != completedGenerations_.end();) {
            if (desiredPositions.find(it->position()) == desiredPositions.end()) {
                scheduledGenerations_.erase(it->position());
                it = completedGenerations_.erase(it);
                ++result.generationDiscarded;
            } else {
                ++it;
            }
        }
        for (auto it = scheduledGenerations_.begin(); it != scheduledGenerations_.end();) {
            const bool isActive = workerBusy_ && *it == workerPosition_;
            if (!isActive && desiredPositions.find(*it) == desiredPositions.end()) {
                it = scheduledGenerations_.erase(it);
            } else {
                ++it;
            }
        }

        while (result.loaded < maxNewChunks && !completedGenerations_.empty()) {
            Chunk generated = std::move(completedGenerations_.front());
            completedGenerations_.pop_front();
            const ChunkPos position = generated.position();
            scheduledGenerations_.erase(position);
            if (desiredPositions.find(position) == desiredPositions.end() || world.findChunk(position)) {
                ++result.generationDiscarded;
                continue;
            }
            if (world.insertChunk(std::move(generated))) {
                ++result.loaded;
            } else {
                result.capacityBlocked = true;
                break;
            }
        }
    }

    // Load persisted chunks and queue fresh terrain in nearest-first order.
    // Both operations are bounded; only terrain population occurs on worker.
    bool wakeWorker = false;
    for (const Candidate& candidate : desired) {
        if (world.findChunk(candidate.position)) continue;

        const std::filesystem::path file = storageDirectory_.empty()
            ? std::filesystem::path{}
            : ChunkStore::pathFor(storageDirectory_, candidate.position);
        if (!storageDirectory_.empty() && ChunkStore::exists(storageDirectory_, candidate.position)) {
            if (result.loaded >= maxNewChunks || world.loadedChunkCount() >= world.maxChunks()) continue;
            Chunk loaded(candidate.position, world.sectionCount());
            std::string error;
            if (!ChunkStore::load(loaded, file, &error)) {
                result.persistenceFailed = true;
                continue; // Never replace corrupt saved chunks with fresh terrain.
            }
            if (world.insertChunk(std::move(loaded))) {
                ++result.loaded;
                ++result.loadedFromDisk;
            } else {
                result.capacityBlocked = true;
            }
            continue;
        }

        std::lock_guard<std::mutex> lock(workerMutex_);
        if (scheduledGenerations_.find(candidate.position) != scheduledGenerations_.end()) continue;
        if (scheduledGenerations_.size() >= kMaxAsyncGenerations) continue;
        if (world.loadedChunkCount() + scheduledGenerations_.size() >= world.maxChunks()) continue;
        scheduledGenerations_.insert(candidate.position);
        generationJobs_.push_back({candidate.position, seed, world.sectionCount()});
        ++result.generationQueued;
        wakeWorker = true;
    }
    if (wakeWorker) workerWake_.notify_one();

    for (const Candidate& candidate : desired) {
        if (!world.findChunk(candidate.position)) ++result.pending;
    }

    {
        std::lock_guard<std::mutex> lock(workerMutex_);
        result.generationInFlight = scheduledGenerations_.size();
        result.generationReady = completedGenerations_.size();
        result.generationFailures = workerFailures_;
        if (result.pending > result.generationInFlight &&
            world.loadedChunkCount() + result.generationInFlight >= world.maxChunks()) {
            result.capacityBlocked = true;
        }
    }
    return result;
}
} // namespace voxelcraft
