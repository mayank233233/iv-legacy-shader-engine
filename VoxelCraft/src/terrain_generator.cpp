#include "voxelcraft/terrain_generator.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
namespace voxelcraft { namespace {
std::int64_t floorDiv(std::int64_t v,std::int64_t d)noexcept{const auto q=v/d;return q-((v%d)<0?1:0);}
std::uint32_t hash2(std::int64_t x,std::int64_t z,std::uint32_t seed)noexcept{
 std::uint32_t h=seed;h^=static_cast<std::uint32_t>(x)*0x9E3779B9U;h^=static_cast<std::uint32_t>(z)*0x85EBCA6BU;
 h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;h*=0x846CA68BU;h^=h>>16U;return h;
}
std::uint32_t hash3(std::int64_t x,std::int64_t y,std::int64_t z,std::uint32_t seed)noexcept{
 std::uint32_t h=hash2(x,z,seed);h^=static_cast<std::uint32_t>(y)*0xC2B2AE35U;
 h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;h*=0x846CA68BU;h^=h>>16U;return h;
}
double smooth(double v)noexcept{return v*v*(3.0-2.0*v);}
double lerp(double a,double b,double t)noexcept{return a+(b-a)*t;}
double lv2(std::int64_t x,std::int64_t z,std::uint32_t s)noexcept{return static_cast<double>(hash2(x,z,s)&0xffffffU)/8388607.5-1.0;}
double lv3(std::int64_t x,std::int64_t y,std::int64_t z,std::uint32_t s)noexcept{return static_cast<double>(hash3(x,y,z,s)&0xffffffU)/8388607.5-1.0;}
double noise2(std::int32_t x,std::int32_t z,std::int64_t scale,std::uint32_t seed)noexcept{
 const auto gx=floorDiv(x,scale),gz=floorDiv(z,scale);
 const double fx=smooth(static_cast<double>(x-gx*scale)/scale),fz=smooth(static_cast<double>(z-gz*scale)/scale);
 return lerp(lerp(lv2(gx,gz,seed),lv2(gx+1,gz,seed),fx),
             lerp(lv2(gx,gz+1,seed),lv2(gx+1,gz+1,seed),fx),fz);
}
double noise3(std::int32_t x,int y,std::int32_t z,int scaleX,int scaleY,std::uint32_t seed)noexcept{
 const auto gx=floorDiv(x,scaleX),gy=floorDiv(y,scaleY),gz=floorDiv(z,scaleX);
 const double fx=smooth(static_cast<double>(x-gx*scaleX)/scaleX);
 const double fy=smooth(static_cast<double>(y-gy*scaleY)/scaleY);
 const double fz=smooth(static_cast<double>(z-gz*scaleX)/scaleX);
 double planes[2]{};
 for(int yy=0;yy<2;++yy){
  const double a=lerp(lv3(gx,gy+yy,gz,seed),lv3(gx+1,gy+yy,gz,seed),fx);
  const double b=lerp(lv3(gx,gy+yy,gz+1,seed),lv3(gx+1,gy+yy,gz+1,seed),fx);
  planes[yy]=lerp(a,b,fz);
 }
 return lerp(planes[0],planes[1],fy);
}
}
Biome TerrainGenerator::biomeAt(std::int32_t x,std::int32_t z,std::uint32_t seed)noexcept{
 const double temperature=noise2(x,z,256,seed^0x71A5B39DU);
 const double moisture=noise2(x,z,160,seed^0x2C9277B5U);
 if(temperature>0.30&&moisture<0.05)return Biome::Desert;
 if(temperature<-0.42)return Biome::Snowy;
 if(moisture>0.18)return Biome::Forest;
 return Biome::Plains;
}
int TerrainGenerator::surfaceHeight(std::int32_t x,std::int32_t z,std::uint32_t seed)noexcept{
 const double broad=noise2(x,z,64,seed)*6.0,medium=noise2(x,z,24,seed^0xA511E9B3U)*3.0;
 const double detail=noise2(x,z,9,seed^0x63D83595U)*1.5;
 const double temperature=noise2(x,z,256,seed^0x71A5B39DU);
 const double moisture=noise2(x,z,160,seed^0x2C9277B5U);
 const auto ramp=[](double value,double low,double high){
  const double t=std::max(0.0,std::min(1.0,(value-low)/(high-low)));
  return t*t*(3.0-2.0*t);
 };
 const double desertWeight=ramp(temperature,0.18,0.48)*ramp(0.12-moisture,0.0,0.28);
 const double snowWeight=ramp(-temperature,0.28,0.58);
 const double forestWeight=ramp(moisture,0.08,0.42)*(1.0-desertWeight)*(1.0-snowWeight);
 // Climate influence changes continuously, avoiding abrupt biome-border cliffs.
 const double height=13.0+broad+medium+detail-desertWeight*3.5+snowWeight*6.0+forestWeight*1.2;
 return std::max(4,std::min(40,static_cast<int>(std::floor(height+0.5))));
}
void TerrainGenerator::populate(Chunk& chunk,std::uint32_t seed){
 const std::int64_t ox=static_cast<std::int64_t>(chunk.position().x)*16,oz=static_cast<std::int64_t>(chunk.position().z)*16;
 const int maxY=chunk.height()-1;const std::int64_t minWorld=std::numeric_limits<std::int32_t>::min(),maxWorld=std::numeric_limits<std::int32_t>::max();
 auto inChunk=[&](std::int64_t x,std::int64_t z){return x>=ox&&x<ox+16&&z>=oz&&z<oz+16&&x>=minWorld&&x<=maxWorld&&z>=minWorld&&z<=maxWorld;};
 auto put=[&](std::int64_t x,int y,std::int64_t z,BlockId id){if(inChunk(x,z)&&y>=0&&y<=maxY)chunk.setLocal(static_cast<int>(x-ox),y,static_cast<int>(z-oz),id);};
 for(int z=0;z<16;++z)for(int x=0;x<16;++x){
  const std::int64_t wx=ox+x,wz=oz+z;if(wx<minWorld||wx>maxWorld||wz<minWorld||wz>maxWorld)continue;
  const int top=std::min(maxY,surfaceHeight(static_cast<std::int32_t>(wx),static_cast<std::int32_t>(wz),seed));
  const Biome biome=biomeAt(static_cast<std::int32_t>(wx),static_cast<std::int32_t>(wz),seed);
  const bool beach=top<=11||biome==Biome::Desert;
  for(int y=0;y<=top;++y){
   bool cave=false;
   if(y>=5&&y<top-4){
    const double c=noise3(static_cast<std::int32_t>(wx),y,static_cast<std::int32_t>(wz),17,9,seed^0xC0A7E123U);
    const double detail=noise3(static_cast<std::int32_t>(wx),y,static_cast<std::int32_t>(wz),9,6,seed^0xE17A4C31U);
    cave=(c+detail*0.25)>0.62;
   }
   if(cave)continue;
   BlockId id=kStone;
   if(y==top)id=biome==Biome::Snowy?kSnow:(beach?kSand:kGrass);
   else if(y>=top-3)id=beach?kSand:kDirt;
   else if(y<top-5&&y>4&&(hash3(wx,y,wz,seed^0x0A11CE55U)%127U)==0U)id=kCoalOre;
   chunk.setLocal(x,y,z,id);
  }
  if(beach&&biome!=Biome::Desert&&top<=10)
   for(int y=top+1;y<=std::min(10,maxY);++y)chunk.setLocal(x,y,z,kWater);
 }
 // Vegetation candidates use world-anchored grids and a three-block margin.
 // A tree whose trunk or canopy crosses a chunk edge is therefore generated
 // identically whichever neighboring chunk is populated first.
 const auto minGX=floorDiv(ox-3,9),maxGX=floorDiv(ox+18,9);
 const auto minGZ=floorDiv(oz-3,9),maxGZ=floorDiv(oz+18,9);
 for(std::int64_t gz=minGZ;gz<=maxGZ;++gz)for(std::int64_t gx=minGX;gx<=maxGX;++gx){
  const auto h=hash2(gx,gz,seed^0x7AEE5EEDU);
  const std::int64_t tx=gx*9+static_cast<int>((h>>8U)%9U);
  const std::int64_t tz=gz*9+static_cast<int>((h>>16U)%9U);
  if(tx<minWorld||tx>maxWorld||tz<minWorld||tz>maxWorld)continue;
  const Biome treeBiome=biomeAt(static_cast<std::int32_t>(tx),static_cast<std::int32_t>(tz),seed);
  const int ground=surfaceHeight(static_cast<std::int32_t>(tx),static_cast<std::int32_t>(tz),seed);
  if(ground<=11||ground+11>maxY)continue;
  if(treeBiome==Biome::Desert)continue;
  const bool spruce=treeBiome==Biome::Snowy;
  if(treeBiome==Biome::Plains&&(h&7U)!=0U)continue;
  if(treeBiome==Biome::Forest&&(h&3U)!=0U)continue;
  if(spruce&&(h%3U)!=0U)continue;
  const int trunk=spruce?5+static_cast<int>((h>>24U)%2U):4+static_cast<int>((h>>24U)%2U);
  const BlockId log=spruce?kSpruceLog:kOakLog;
  const BlockId leaves=spruce?kSpruceLeaves:kOakLeaves;
  for(int y=1;y<=trunk;++y)put(tx,ground+y,tz,log);
  if(spruce){
   // Four compact conifer tiers keep the silhouette while limiting cutout faces.
   for(int layer=0;layer<4;++layer){
    const int dy=trunk-2+layer;
    const int radius=2-layer/2;
    for(int dz=-radius;dz<=radius;++dz)for(int dx=-radius;dx<=radius;++dx){
     if(std::abs(dx)+std::abs(dz)>radius*2)continue;
     if(dx==0&&dz==0)continue;
     put(tx+dx,ground+dy,tz+dz,leaves);
    }
   }
  }else{
   const int crown=ground+trunk;
   for(int dy=-2;dy<=2;++dy)for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    if(std::abs(dx)+std::abs(dz)+(std::abs(dy)>1?1:0)>4)continue;
    if(dx==0&&dz==0&&dy<=0)continue;
    put(tx+dx,crown+dy,tz+dz,leaves);
   }
  }
 }
 // Desert cactus patches use their own global grid. Sand checks are sampled
 // in world coordinates, so candidates on chunk borders remain deterministic.
 const auto minCX=floorDiv(ox-2,11),maxCX=floorDiv(ox+17,11);
 const auto minCZ=floorDiv(oz-2,11),maxCZ=floorDiv(oz+17,11);
 for(std::int64_t gz=minCZ;gz<=maxCZ;++gz)for(std::int64_t gx=minCX;gx<=maxCX;++gx){
  const auto h=hash2(gx,gz,seed^0xCAC70511U);
  if((h%3U)!=0U)continue;
  const std::int64_t x=gx*11+static_cast<int>((h>>8U)%11U);
  const std::int64_t z=gz*11+static_cast<int>((h>>16U)%11U);
  if(x<minWorld||x>maxWorld||z<minWorld||z>maxWorld)continue;
  if(biomeAt(static_cast<std::int32_t>(x),static_cast<std::int32_t>(z),seed)!=Biome::Desert)continue;
  const int ground=surfaceHeight(static_cast<std::int32_t>(x),static_cast<std::int32_t>(z),seed);
  if(ground<1||ground+4>maxY)continue;
  bool sandy=true;
  for(const auto& offset:std::array<std::pair<int,int>,4>{{{1,0},{-1,0},{0,1},{0,-1}}}){
   const auto nx=x+offset.first,nz=z+offset.second;
   if(nx<minWorld||nx>maxWorld||nz<minWorld||nz>maxWorld||
      biomeAt(static_cast<std::int32_t>(nx),static_cast<std::int32_t>(nz),seed)!=Biome::Desert){sandy=false;break;}
  }
  if(!sandy)continue;
  const int height=2+static_cast<int>((h>>24U)%3U);
  for(int y=1;y<=height;++y)put(x,ground+y,z,kCactus);
 }
 // Desert wells are placed on a world-anchored 96-block grid. Each chunk
 // evaluates nearby anchors so structures crossing chunk edges are stable
 // regardless of chunk generation order.
 const auto minWellGX=floorDiv(ox-2,96),maxWellGX=floorDiv(ox+17,96);
 const auto minWellGZ=floorDiv(oz-2,96),maxWellGZ=floorDiv(oz+17,96);
 for(std::int64_t gz=minWellGZ;gz<=maxWellGZ;++gz){
  for(std::int64_t gx=minWellGX;gx<=maxWellGX;++gx){
   const std::uint32_t h=hash2(gx,gz,seed^0xD35E2711U);
   const std::int64_t wx=gx*96+static_cast<int>((h>>8U)%96U);
   const std::int64_t wz=gz*96+static_cast<int>((h>>16U)%96U);
   if(wx<minWorld+2||wx>maxWorld-2||wz<minWorld+2||wz>maxWorld-2)continue;
   const auto centerX=static_cast<std::int32_t>(wx),centerZ=static_cast<std::int32_t>(wz);
   if(biomeAt(centerX,centerZ,seed)!=Biome::Desert)continue;
   int minGround=maxY,maxGround=0;
   bool allDesert=true;
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const auto sx=static_cast<std::int32_t>(wx+dx),sz=static_cast<std::int32_t>(wz+dz);
    if(biomeAt(sx,sz,seed)!=Biome::Desert){allDesert=false;continue;}
    const int ground=surfaceHeight(sx,sz,seed);
    minGround=std::min(minGround,ground);maxGround=std::max(maxGround,ground);
   }
   if(!allDesert||maxGround-minGround>1||maxGround+6>maxY)continue;
   const int baseY=maxGround;
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const int ground=surfaceHeight(static_cast<std::int32_t>(wx+dx),static_cast<std::int32_t>(wz+dz),seed);
    for(int y=ground+1;y<=baseY+1;++y)put(wx+dx,y,wz+dz,kSand);
   }
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    if(std::abs(dx)==2||std::abs(dz)==2)put(wx+dx,baseY+2,wz+dz,kSand);
    else put(wx+dx,baseY+2,wz+dz,kWater);
   }
   for(int dz:{-2,2})for(int dx:{-2,2})
    for(int y=baseY+2;y<=baseY+4;++y)put(wx+dx,y,wz+dz,kSand);
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx)
    if(std::abs(dx)==2||std::abs(dz)==2)put(wx+dx,baseY+5,wz+dz,kSand);
  }
 }
}
} // namespace voxelcraft
