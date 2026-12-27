#pragma once
#include "voxelcraft/world.hpp"
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>
namespace voxelcraft {
class LightingEngine {
public:
    std::size_t step(ChunkManager& world,std::size_t operationBudget=8192);
    bool busy() const noexcept{return busy_;}
    bool takeCompleted() noexcept;
    std::uint64_t completedPasses() const noexcept{return completedPasses_;}
    std::size_t lightWrites() const noexcept{return lightWrites_;}
    std::size_t pendingNodes() const noexcept{return queue_.size();}
private:
    enum class Phase:std::uint8_t{Idle,Clear,SeedSky,SeedBlock,SkyFrontier,Propagate};
    struct LightNode{std::int32_t x=0,z=0;std::uint16_t y=0;std::uint8_t level=0,channel=0;};
    void beginRebuild(const ChunkManager& world);
    bool getWorldPosition(ChunkPos p,int x,int z,std::int32_t& wx,std::int32_t& wz) const noexcept;
    void propagateOne(ChunkManager& world,const LightNode& node);
    Phase phase_=Phase::Idle;
    bool busy_=false,completionPending_=false;
    std::uint64_t observedRevision_=~std::uint64_t{0},buildRevision_=0,completedPasses_=0;
    std::size_t lightWrites_=0;
    std::vector<ChunkPos> chunks_;
    std::size_t chunkCursor_=0,sectionCursor_=0,voxelCursor_=0,columnCursor_=0;
    int skyY_=-1;std::uint8_t skyLevel_=15;
    std::deque<LightNode> queue_;
};
} // namespace voxelcraft
