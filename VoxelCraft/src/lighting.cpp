#include "voxelcraft/lighting.hpp"
#include "voxelcraft/block.hpp"
#include <algorithm>
#include <array>
#include <limits>
namespace voxelcraft {
namespace {
constexpr std::array<std::array<int,3>,6> dirs{{{{1,0,0}},{{-1,0,0}},{{0,1,0}},{{0,-1,0}},{{0,0,1}},{{0,0,-1}}}};
int attenuation(std::uint8_t opacity) noexcept{return std::max(1,static_cast<int>(opacity));}
}
bool LightingEngine::getWorldPosition(ChunkPos p,int x,int z,std::int32_t& wx,std::int32_t& wz) const noexcept {
    const std::int64_t a=static_cast<std::int64_t>(p.x)*16+x,b=static_cast<std::int64_t>(p.z)*16+z;
    if(a<std::numeric_limits<std::int32_t>::min()||a>std::numeric_limits<std::int32_t>::max()||
       b<std::numeric_limits<std::int32_t>::min()||b>std::numeric_limits<std::int32_t>::max())return false;
    wx=static_cast<std::int32_t>(a);wz=static_cast<std::int32_t>(b);return true;
}
void LightingEngine::beginRebuild(const ChunkManager& world){
    chunks_.clear();chunks_.reserve(world.chunks().size());for(const auto& e:world.chunks())chunks_.push_back(e.first);
    buildRevision_=world.revision();chunkCursor_=sectionCursor_=voxelCursor_=columnCursor_=0;
    skyY_=-1;skyLevel_=15;queue_.clear();lightWrites_=0;phase_=Phase::Clear;busy_=true;completionPending_=false;
}
void LightingEngine::propagateOne(ChunkManager& world,const LightNode& node){
    const bool sky=node.channel==0;
    const std::uint8_t level=sky?world.getSkyLight(node.x,node.y,node.z):world.getBlockLight(node.x,node.y,node.z);
    if(!level)return;
    const int h=static_cast<int>(world.sectionCount())*16;
    for(const auto& d:dirs){
        const std::int64_t x=static_cast<std::int64_t>(node.x)+d[0],z=static_cast<std::int64_t>(node.z)+d[2];
        const int y=static_cast<int>(node.y)+d[1];
        if(y<0||y>=h||x<std::numeric_limits<std::int32_t>::min()||x>std::numeric_limits<std::int32_t>::max()||
           z<std::numeric_limits<std::int32_t>::min()||z>std::numeric_limits<std::int32_t>::max())continue;
        const auto wx=static_cast<std::int32_t>(x),wz=static_cast<std::int32_t>(z);
        if(!world.findChunk({ChunkManager::chunkCoordinate(wx),ChunkManager::chunkCoordinate(wz)}))continue;
        const auto opacity=BlockRegistry::defaults().get(world.getBlock(wx,y,wz)).lightOpacity;
        if(opacity>=15)continue;
        const int candidateInt=static_cast<int>(level)-attenuation(opacity);
        if(candidateInt<=0)continue;
        const auto candidate=static_cast<std::uint8_t>(candidateInt);
        const auto old=sky?world.getSkyLight(wx,y,wz):world.getBlockLight(wx,y,wz);if(candidate<=old)continue;
        if(sky)world.setSkyLight(wx,y,wz,candidate);else world.setBlockLight(wx,y,wz,candidate);
        queue_.push_back({wx,wz,static_cast<std::uint16_t>(y),candidate,node.channel});++lightWrites_;
    }
}
std::size_t LightingEngine::step(ChunkManager& world,std::size_t budget){
    if(!budget)return 0;
    if(!busy_&&observedRevision_!=world.revision())beginRebuild(world);
    if(!busy_)return 0;
    std::size_t ops=0;const int h=static_cast<int>(world.sectionCount())*16;
    while(ops<budget&&busy_){
        if(phase_==Phase::Clear){
            if(chunkCursor_>=chunks_.size()){phase_=Phase::SeedSky;chunkCursor_=columnCursor_=0;skyY_=-1;skyLevel_=15;continue;}
            Chunk* c=world.findChunk(chunks_[chunkCursor_]);
            if(!c||sectionCursor_>=c->sectionCount()){++chunkCursor_;sectionCursor_=0;continue;}
            c->section(sectionCursor_)->setLightArrays(NibbleArray{},NibbleArray{});++sectionCursor_;++ops;continue;
        }
        if(phase_==Phase::SeedSky){
            if(chunkCursor_>=chunks_.size()){phase_=Phase::SeedBlock;chunkCursor_=voxelCursor_=0;continue;}
            Chunk* c=world.findChunk(chunks_[chunkCursor_]);if(!c){++chunkCursor_;columnCursor_=0;skyY_=-1;continue;}
            if(columnCursor_>=256){++chunkCursor_;columnCursor_=0;skyY_=-1;skyLevel_=15;continue;}
            if(skyY_<0){skyY_=c->height()-1;skyLevel_=15;}
            const int x=static_cast<int>(columnCursor_%16U),z=static_cast<int>(columnCursor_/16U);
            const auto* section=c->section(static_cast<std::size_t>(skyY_/16));
            const auto opacity=BlockRegistry::defaults().get(section->get(x,skyY_&15,z)).lightOpacity;
            if(skyLevel_){
                if(opacity>=15)skyLevel_=0;
                else{
                    if(opacity)skyLevel_=static_cast<std::uint8_t>(std::max(0,static_cast<int>(skyLevel_)-attenuation(opacity)));
                    if(skyLevel_){std::int32_t wx=0,wz=0;if(getWorldPosition(c->position(),x,z,wx,wz)){world.setSkyLight(wx,skyY_,wz,skyLevel_);++lightWrites_;}}
                }
            }
            --skyY_;++ops;if(skyY_<0){++columnCursor_;skyY_=-1;skyLevel_=15;}continue;
        }
        if(phase_==Phase::SeedBlock){
            if(chunkCursor_>=chunks_.size()){phase_=Phase::SkyFrontier;chunkCursor_=voxelCursor_=0;continue;}
            Chunk* c=world.findChunk(chunks_[chunkCursor_]);if(!c){++chunkCursor_;voxelCursor_=0;continue;}
            const std::size_t total=static_cast<std::size_t>(c->sectionCount())*kSectionVolume;
            if(voxelCursor_>=total){++chunkCursor_;voxelCursor_=0;continue;}
            const std::size_t s=voxelCursor_/kSectionVolume,i=voxelCursor_%kSectionVolume;
            // Empty sections cannot contain emissive blocks; skip 4096 air cells.
            if(c->section(s)->nonAirBlockCount()==0){voxelCursor_=(s+1)*kSectionVolume;continue;}
            const int x=static_cast<int>(i%16U),z=static_cast<int>((i/16U)%16U),y=static_cast<int>(s)*16+static_cast<int>(i/256U);
            const auto emission=BlockRegistry::defaults().get(c->section(s)->blocks()[i%kSectionVolume]).lightEmission;
            if(emission){std::int32_t wx=0,wz=0;if(getWorldPosition(c->position(),x,z,wx,wz)&&emission>world.getBlockLight(wx,y,wz)){
                world.setBlockLight(wx,y,wz,emission);queue_.push_back({wx,wz,static_cast<std::uint16_t>(y),emission,1});++lightWrites_;}}
            ++voxelCursor_;++ops;continue;
        }
        if(phase_==Phase::SkyFrontier){
            if(chunkCursor_>=chunks_.size()){phase_=Phase::Propagate;continue;}
            Chunk* c=world.findChunk(chunks_[chunkCursor_]);if(!c){++chunkCursor_;voxelCursor_=0;continue;}
            const std::size_t total=static_cast<std::size_t>(c->sectionCount())*kSectionVolume;
            if(voxelCursor_>=total){++chunkCursor_;voxelCursor_=0;continue;}
            const std::size_t s=voxelCursor_/kSectionVolume,i=voxelCursor_%kSectionVolume;
            // Fully dark sections have no sky-frontier propagation candidates.
            if(c->section(s)->skyLights().nonZeroCount()==0){voxelCursor_=(s+1)*kSectionVolume;continue;}
            const int x=static_cast<int>(i%16U),z=static_cast<int>((i/16U)%16U),y=static_cast<int>(s)*16+static_cast<int>(i/256U);
            const auto level=c->section(s)->skyLight(x,y&15,z);
            if(level>1){
                std::int32_t wx=0,wz=0;if(getWorldPosition(c->position(),x,z,wx,wz)){
                    bool frontier=false;
                    for(const auto& d:dirs){
                        const std::int64_t nx=static_cast<std::int64_t>(wx)+d[0],nz=static_cast<std::int64_t>(wz)+d[2];
                        const int ny=y+d[1];
                        if(ny<0||ny>=h||nx<std::numeric_limits<std::int32_t>::min()||nx>std::numeric_limits<std::int32_t>::max()||
                           nz<std::numeric_limits<std::int32_t>::min()||nz>std::numeric_limits<std::int32_t>::max())continue;
                        const auto ix=static_cast<std::int32_t>(nx),iz=static_cast<std::int32_t>(nz);
                        if(!world.findChunk({ChunkManager::chunkCoordinate(ix),ChunkManager::chunkCoordinate(iz)}))continue;
                        const auto opacity=BlockRegistry::defaults().get(world.getBlock(ix,ny,iz)).lightOpacity;
                        if(opacity<15&&static_cast<int>(level)-attenuation(opacity)>world.getSkyLight(ix,ny,iz)){frontier=true;break;}
                    }
                    if(frontier)queue_.push_back({wx,wz,static_cast<std::uint16_t>(y),level,0});
                }
            }
            ++voxelCursor_;++ops;continue;
        }
        if(phase_==Phase::Propagate){
            if(queue_.empty()){
                if(world.revision()!=buildRevision_){beginRebuild(world);continue;}
                observedRevision_=buildRevision_;phase_=Phase::Idle;busy_=false;completionPending_=true;++completedPasses_;continue;
            }
            const auto node=queue_.front();queue_.pop_front();propagateOne(world,node);++ops;continue;
        }
    }
    return ops;
}
bool LightingEngine::takeCompleted() noexcept{const bool r=completionPending_;completionPending_=false;return r;}
} // namespace voxelcraft
