#include "voxelcraft/world.hpp"
#include <algorithm>
#include <limits>
#include <tuple>
#include <utility>
namespace voxelcraft {
ChunkManager::ChunkManager(std::size_t maxChunks,std::uint16_t sectionCount)
    :maxChunks_(std::max<std::size_t>(1,maxChunks)),sectionCount_(std::max<std::uint16_t>(1,sectionCount)){}
std::int32_t ChunkManager::chunkCoordinate(std::int32_t v) noexcept {
    const std::int32_t q=v/16;return q-((v%16)<0?1:0);
}
int ChunkManager::localCoordinate(std::int32_t v) noexcept { const int r=v%16;return r<0?r+16:r; }
Chunk* ChunkManager::createChunk(ChunkPos p) {
    if(Chunk* existing=findChunk(p))return existing;
    return insertChunk(Chunk(p,sectionCount_));
}
Chunk* ChunkManager::insertChunk(Chunk&& chunk) {
    const ChunkPos p=chunk.position();
    if(chunk.sectionCount()!=sectionCount_)return nullptr;
    if(Chunk* existing=findChunk(p))return existing;
    if(chunks_.size()>=maxChunks_)return nullptr;
    auto inserted=chunks_.emplace(std::piecewise_construct,std::forward_as_tuple(p),
                                   std::forward_as_tuple(std::move(chunk)));
    if(!inserted.second)return nullptr;
    ++revision_;
    markDirty(p);
    if(p.x>std::numeric_limits<std::int32_t>::min()&&findChunk({p.x-1,p.z}))markDirty({p.x-1,p.z});
    if(p.x<std::numeric_limits<std::int32_t>::max()&&findChunk({p.x+1,p.z}))markDirty({p.x+1,p.z});
    if(p.z>std::numeric_limits<std::int32_t>::min()&&findChunk({p.x,p.z-1}))markDirty({p.x,p.z-1});
    if(p.z<std::numeric_limits<std::int32_t>::max()&&findChunk({p.x,p.z+1}))markDirty({p.x,p.z+1});
    return &inserted.first->second;
}
bool ChunkManager::unloadChunk(ChunkPos p,bool discard) {
    auto it=chunks_.find(p);if(it==chunks_.end())return false;
    if(it->second.hasPlayerEdits()&&it->second.persistenceDirty()&&!discard)return false;
    chunks_.erase(it);++revision_;dirty_.erase(p);markDirty(p);
    if(p.x>std::numeric_limits<std::int32_t>::min()&&findChunk({p.x-1,p.z}))markDirty({p.x-1,p.z});
    if(p.x<std::numeric_limits<std::int32_t>::max()&&findChunk({p.x+1,p.z}))markDirty({p.x+1,p.z});
    if(p.z>std::numeric_limits<std::int32_t>::min()&&findChunk({p.x,p.z-1}))markDirty({p.x,p.z-1});
    if(p.z<std::numeric_limits<std::int32_t>::max()&&findChunk({p.x,p.z+1}))markDirty({p.x,p.z+1});
    return true;
}
Chunk* ChunkManager::findChunk(ChunkPos p) noexcept { auto i=chunks_.find(p);return i==chunks_.end()?nullptr:&i->second; }
const Chunk* ChunkManager::findChunk(ChunkPos p) const noexcept { auto i=chunks_.find(p);return i==chunks_.end()?nullptr:&i->second; }
BlockId ChunkManager::getBlock(std::int32_t x,int y,std::int32_t z) const noexcept {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return kAir;
    const auto* c=findChunk({chunkCoordinate(x),chunkCoordinate(z)});
    return c?c->getLocal(localCoordinate(x),y,localCoordinate(z)):kAir;
}
std::uint8_t ChunkManager::getSkyLight(std::int32_t x,int y,std::int32_t z) const noexcept {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return 0;
    const auto* c=findChunk({chunkCoordinate(x),chunkCoordinate(z)});if(!c)return 0;
    const auto* s=c->section(static_cast<std::size_t>(y/16));
    return s?s->skyLight(localCoordinate(x),y&15,localCoordinate(z)):0;
}
std::uint8_t ChunkManager::getBlockLight(std::int32_t x,int y,std::int32_t z) const noexcept {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return 0;
    const auto* c=findChunk({chunkCoordinate(x),chunkCoordinate(z)});if(!c)return 0;
    const auto* s=c->section(static_cast<std::size_t>(y/16));
    return s?s->blockLight(localCoordinate(x),y&15,localCoordinate(z)):0;
}
bool ChunkManager::setSkyLight(std::int32_t x,int y,std::int32_t z,std::uint8_t v) noexcept {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return false;
    auto* c=findChunk({chunkCoordinate(x),chunkCoordinate(z)});if(!c)return false;
    auto* s=c->section(static_cast<std::size_t>(y/16));if(!s)return false;
    const int lx=localCoordinate(x),lz=localCoordinate(z),ly=y&15;
    if(s->skyLight(lx,ly,lz)==(v&15U))return false;
    s->setSkyLight(lx,ly,lz,v);
    return true;
}
bool ChunkManager::setBlockLight(std::int32_t x,int y,std::int32_t z,std::uint8_t v) noexcept {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return false;
    auto* c=findChunk({chunkCoordinate(x),chunkCoordinate(z)});if(!c)return false;
    auto* s=c->section(static_cast<std::size_t>(y/16));if(!s)return false;
    const int lx=localCoordinate(x),lz=localCoordinate(z),ly=y&15;
    if(s->blockLight(lx,ly,lz)==(v&15U))return false;
    s->setBlockLight(lx,ly,lz,v);
    return true;
}
bool ChunkManager::setBlock(std::int32_t x,int y,std::int32_t z,BlockId id) {
    if(y<0||y>=static_cast<int>(sectionCount_)*16)return false;
    const ChunkPos p{chunkCoordinate(x),chunkCoordinate(z)};Chunk* c=createChunk(p);
    if(!c||!c->setLocal(localCoordinate(x),y,localCoordinate(z),id))return false;
    c->markPlayerModified();++revision_;markDirty(p);
    const int lx=localCoordinate(x),lz=localCoordinate(z);
    if(lx==0&&p.x>std::numeric_limits<std::int32_t>::min())markDirty({p.x-1,p.z});
    if(lx==15&&p.x<std::numeric_limits<std::int32_t>::max())markDirty({p.x+1,p.z});
    if(lz==0&&p.z>std::numeric_limits<std::int32_t>::min())markDirty({p.x,p.z-1});
    if(lz==15&&p.z<std::numeric_limits<std::int32_t>::max())markDirty({p.x,p.z+1});
    return true;
}
void ChunkManager::markDirty(ChunkPos p){dirty_.insert(p);}
void ChunkManager::markAllDirty(){for(const auto& e:chunks_)markDirty(e.first);}
std::vector<ChunkPos> ChunkManager::takeDirtyChunks(){std::vector<ChunkPos> r(dirty_.begin(),dirty_.end());dirty_.clear();return r;}
std::size_t ChunkManager::memoryBytes() const noexcept {
    std::size_t n=chunks_.size()*sizeof(Chunk);for(const auto& e:chunks_)n+=e.second.memoryBytes();return n;
}
} // namespace voxelcraft
