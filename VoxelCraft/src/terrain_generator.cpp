#include "voxelcraft/terrain_generator.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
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
BiomeKind TerrainGenerator::biomeAt(std::int32_t x,std::int32_t z,std::uint32_t seed)noexcept{
 const double temperature=noise2(x,z,320,seed^0x71A4B39DU);
 const double humidity=noise2(x,z,192,seed^0x2C9277B5U);
 const double continental=noise2(x,z,144,seed^0x9E3779B9U);
 if(temperature>0.24&&humidity<-0.12)return BiomeKind::Desert;
 if(temperature<-0.32)return BiomeKind::Snowy;
 if(continental>0.54&&humidity<0.35)return BiomeKind::Mountains;
 if(humidity>0.18)return BiomeKind::Forest;
 return BiomeKind::Plains;
}
int TerrainGenerator::surfaceHeight(std::int32_t x,std::int32_t z,std::uint32_t seed)noexcept{
 const BiomeKind biome=biomeAt(x,z,seed);
 const double broad=noise2(x,z,80,seed)*6.0;
 const double medium=noise2(x,z,28,seed^0xA511E9B3U)*3.5;
 const double detail=noise2(x,z,9,seed^0x63D83595U)*1.5;
 double height=14.0+broad+medium+detail;
 if(biome==BiomeKind::Mountains){
  const double ridge=1.0-std::fabs(noise2(x,z,112,seed^0xD1B54A35U));
  height+=std::max(0.0,ridge-0.28)*27.0;
 }else if(biome==BiomeKind::Desert){
  height+=noise2(x,z,48,seed^0x4F1BBCDCU)*2.0;
 }else if(biome==BiomeKind::Snowy){
  height+=2.0;
 }
 const double riverSignal=std::fabs(noise2(x,z,96,seed^0x6D2B79F5U));
 if(riverSignal<0.045)height=std::min(height,8.0+riverSignal*28.0);
 return std::max(5,std::min(56,static_cast<int>(std::floor(height+0.5))));
}
void TerrainGenerator::populate(Chunk& chunk,std::uint32_t seed){
 const std::int64_t ox=static_cast<std::int64_t>(chunk.position().x)*16,oz=static_cast<std::int64_t>(chunk.position().z)*16;
 const int maxY=chunk.height()-1;const std::int64_t minWorld=std::numeric_limits<std::int32_t>::min(),maxWorld=std::numeric_limits<std::int32_t>::max();
 auto inChunk=[&](std::int64_t x,std::int64_t z){return x>=ox&&x<ox+16&&z>=oz&&z<oz+16&&x>=minWorld&&x<=maxWorld&&z>=minWorld&&z<=maxWorld;};
 auto put=[&](std::int64_t x,int y,std::int64_t z,BlockId id){if(inChunk(x,z)&&y>=0&&y<=maxY)chunk.setLocal(static_cast<int>(x-ox),y,static_cast<int>(z-oz),id);};
 for(int z=0;z<16;++z)for(int x=0;x<16;++x){
  const std::int64_t wx=ox+x,wz=oz+z;if(wx<minWorld||wx>maxWorld||wz<minWorld||wz>maxWorld)continue;
  const auto worldX=static_cast<std::int32_t>(wx),worldZ=static_cast<std::int32_t>(wz);
  const BiomeKind biome=biomeAt(worldX,worldZ,seed);
  const int top=std::min(maxY,surfaceHeight(worldX,worldZ,seed));
  const bool desert=biome==BiomeKind::Desert;
  const bool snowy=biome==BiomeKind::Snowy;
  const bool mountain=biome==BiomeKind::Mountains;
  const bool river=top<=10;
  const bool beach=top<=11&&!desert&&!snowy&&!river;
  for(int y=0;y<=top;++y){
   bool cave=false;
   if(y>=5&&y<top-4){
    const double c=noise3(worldX,y,worldZ,17,9,seed^0xC0A7E123U);
    const double detail=noise3(worldX,y,worldZ,9,6,seed^0xE17A4C31U);
    cave=(c+detail*0.25)>0.62;
   }
   if(cave)continue;
   BlockId id=kStone;
   if(y==0)id=kStone;
   else if(y==top){
    if(river)id=kGravel;
    else if(desert||beach)id=kSand;
    else if(snowy)id=kSnowBlock;
    else if(mountain&&top>34)id=kStone;
    else id=kGrass;
   }else if(y>=top-3){
    if(river)id=kGravel;
    else if(desert||beach)id=kSand;
    else if(snowy)id=kDirt;
    else if(mountain&&top>34&&y>=top-1)id=kStone;
    else id=kDirt;
   }else if(y<top-5&&y>4){
    const std::int64_t veinX=floorDiv(wx,8),veinZ=floorDiv(wz,8);
    const int localX=static_cast<int>((wx%8+8)%8),localZ=static_cast<int>((wz%8+8)%8);
    const std::uint32_t ironVein=hash3(veinX,y/6,veinZ,seed^0x1A0F1E55U);
    const std::uint32_t copperVein=hash3(veinX,y/7,veinZ,seed^0xC022E2U);
    const int ironX=static_cast<int>((ironVein>>5U)&7U),ironY=static_cast<int>((ironVein>>9U)%6U),ironZ=static_cast<int>((ironVein>>13U)&7U);
    const int copperX=static_cast<int>((copperVein>>4U)&7U),copperY=static_cast<int>((copperVein>>8U)%7U),copperZ=static_cast<int>((copperVein>>12U)&7U);
    const int ironDX=localX-ironX,ironDY=(y%6)-ironY,ironDZ=localZ-ironZ;
    const int copperDX=localX-copperX,copperDY=(y%7)-copperY,copperDZ=localZ-copperZ;
    const bool ironPocket=(ironVein%11U)==0U&&ironDX*ironDX+ironDY*ironDY+ironDZ*ironDZ<=5;
    const bool copperPocket=(copperVein%9U)==0U&&copperDX*copperDX+copperDY*copperDY+copperDZ*copperDZ<=7;
    const std::uint32_t ore=hash3(wx,y,wz,seed^0x0A11CE55U);
    if(y<24&&ironPocket)id=kIronOre;
    else if(y>=8&&y<40&&copperPocket)id=kCopperOre;
    else if((ore%127U)==0U)id=kCoalOre;
   }
   chunk.setLocal(x,y,z,id);
  }
  if(top<=10)for(int y=top+1;y<=std::min(10,maxY);++y)chunk.setLocal(x,y,z,snowy?kIce:kWater);
  if(!desert&&!snowy&&biome!=BiomeKind::Mountains&&top<=13){
   const std::uint32_t shore=hash2(wx,wz,seed^0x51A7E123U);
   if((shore&7U)==0U&&top>2)chunk.setLocal(x,top-1,z,kGravel);
  }
 }
 // Tree candidates are anchored to a world-space grid, so canopy blocks are
 // identical regardless of which neighbouring chunk is generated first.
 const auto minGX=floorDiv(ox-4,9),maxGX=floorDiv(ox+19,9);
 const auto minGZ=floorDiv(oz-4,9),maxGZ=floorDiv(oz+19,9);
 for(std::int64_t gz=minGZ;gz<=maxGZ;++gz)for(std::int64_t gx=minGX;gx<=maxGX;++gx){
  const auto h=hash2(gx,gz,seed^0x7AEE5EEDU);
  const std::int64_t tx=gx*9+static_cast<int>((h>>8U)%9U),tz=gz*9+static_cast<int>((h>>16U)%9U);
  if(tx<minWorld||tx>maxWorld||tz<minWorld||tz>maxWorld)continue;
  const auto treeX=static_cast<std::int32_t>(tx),treeZ=static_cast<std::int32_t>(tz);
  const BiomeKind biome=biomeAt(treeX,treeZ,seed);
  const unsigned chance=biome==BiomeKind::Forest?78U:
                        biome==BiomeKind::Snowy?66U:
                        biome==BiomeKind::Mountains?18U:
                        biome==BiomeKind::Plains?12U:0U;
  if(((h>>24U)%100U)>=chance)continue;
  const int ground=surfaceHeight(treeX,treeZ,seed);
  if(ground<=11||ground+9>maxY)continue;
  const bool spruce=biome==BiomeKind::Snowy||biome==BiomeKind::Mountains;
  if(!spruce){
   const int trunk=4+static_cast<int>((h>>20U)%2U);
   for(int y=1;y<=trunk;++y)put(tx,ground+y,tz,kOakLog);
   const int crown=ground+trunk;
   for(int dy=-2;dy<=2;++dy)for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    if(std::abs(dx)+std::abs(dz)+(std::abs(dy)>1?1:0)>4)continue;
    if(dx==0&&dz==0&&dy<=0)continue;
    put(tx+dx,crown+dy,tz+dz,kOakLeaves);
   }
  }else{
   const int trunk=5+static_cast<int>((h>>20U)%3U);
   for(int y=1;y<=trunk;++y)put(tx,ground+y,tz,kSpruceLog);
   const int crown=ground+trunk;
   for(int layer=0;layer<5;++layer){
    const int y=crown-4+layer;
    const int radius=layer==4?0:(layer<2?1:2);
    for(int dz=-radius;dz<=radius;++dz)for(int dx=-radius;dx<=radius;++dx){
     if(std::abs(dx)+std::abs(dz)>radius+1)continue;
     if(dx==0&&dz==0&&layer<3)continue;
     put(tx+dx,y,tz+dz,kSpruceLeaves);
    }
   }
   put(tx,crown+1,tz,kSpruceLeaves);
  }
 }
 // Desert cactus patches use a world-anchored grid. Neighbouring chunks
 // evaluate the same candidate sites, keeping patches deterministic at seams.
 const auto minCX=floorDiv(ox-2,11),maxCX=floorDiv(ox+17,11);
 const auto minCZ=floorDiv(oz-2,11),maxCZ=floorDiv(oz+17,11);
 for(std::int64_t gz=minCZ;gz<=maxCZ;++gz)for(std::int64_t gx=minCX;gx<=maxCX;++gx){
  const std::uint32_t h=hash2(gx,gz,seed^0xCAC70511U);
  if((h%3U)!=0U)continue;
  const std::int64_t x=gx*11+static_cast<int>((h>>8U)%11U);
  const std::int64_t z=gz*11+static_cast<int>((h>>16U)%11U);
  if(x<minWorld||x>maxWorld||z<minWorld||z>maxWorld)continue;
  const auto cactusX=static_cast<std::int32_t>(x),cactusZ=static_cast<std::int32_t>(z);
  if(biomeAt(cactusX,cactusZ,seed)!=BiomeKind::Desert)continue;
  const int ground=surfaceHeight(cactusX,cactusZ,seed);
  if(ground<1||ground+4>maxY)continue;
  bool sandy=true;
  for(int direction=0;direction<4;++direction){
   const std::int64_t nx=x+(direction==0?1:(direction==1?-1:0));
   const std::int64_t nz=z+(direction==2?1:(direction==3?-1:0));
   if(nx<minWorld||nx>maxWorld||nz<minWorld||nz>maxWorld||
      biomeAt(static_cast<std::int32_t>(nx),static_cast<std::int32_t>(nz),seed)!=BiomeKind::Desert){
    sandy=false;break;
   }
  }
  if(!sandy)continue;
  const int height=2+static_cast<int>((h>>24U)%3U);
  for(int y=1;y<=height;++y)put(x,ground+y,z,kCactus);
 }
 // Desert wells are anchored to a world-space 96-block grid. Every chunk
 // considers neighbouring anchors, so a well crossing a chunk edge is
 // generated identically regardless of chunk load order.
 const auto minWellGX=floorDiv(ox-2,96),maxWellGX=floorDiv(ox+17,96);
 const auto minWellGZ=floorDiv(oz-2,96),maxWellGZ=floorDiv(oz+17,96);
 for(std::int64_t gz=minWellGZ;gz<=maxWellGZ;++gz){
  for(std::int64_t gx=minWellGX;gx<=maxWellGX;++gx){
   const std::uint32_t h=hash2(gx,gz,seed^0xD35E2711U);
   const std::int64_t wx=gx*96+static_cast<int>((h>>8U)%96U);
   const std::int64_t wz=gz*96+static_cast<int>((h>>16U)%96U);
   if(wx<std::numeric_limits<std::int32_t>::min()||wx>std::numeric_limits<std::int32_t>::max()||
      wz<std::numeric_limits<std::int32_t>::min()||wz>std::numeric_limits<std::int32_t>::max())continue;
   // A well samples a two-block footprint around its anchor. Keep every
   // neighbour coordinate inside the signed world range before narrowing.
   constexpr std::int64_t worldMin=std::numeric_limits<std::int32_t>::min();
   constexpr std::int64_t worldMax=std::numeric_limits<std::int32_t>::max();
   if(wx<worldMin+2||wx>worldMax-2||wz<worldMin+2||wz>worldMax-2)continue;
   const auto centerX=static_cast<std::int32_t>(wx),centerZ=static_cast<std::int32_t>(wz);
   if(biomeAt(centerX,centerZ,seed)!=BiomeKind::Desert)continue;
   int minGround=maxY,maxGround=0;
   bool allDesert=true;
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const auto sx=static_cast<std::int32_t>(wx+dx),sz=static_cast<std::int32_t>(wz+dz);
    if(biomeAt(sx,sz,seed)!=BiomeKind::Desert){allDesert=false;continue;}
    const int ground=surfaceHeight(sx,sz,seed);
    minGround=std::min(minGround,ground);maxGround=std::max(maxGround,ground);
   }
   if(!allDesert||maxGround-minGround>1||maxGround+6>maxY)continue;
   const int baseY=maxGround;
   // Fill small one-block terrain steps under the foundation. The complete
   // 5x5 footprint is therefore solid and level without changing the terrain
   // outside the structure.
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const int ground=surfaceHeight(static_cast<std::int32_t>(wx+dx),static_cast<std::int32_t>(wz+dz),seed);
    for(int y=ground+1;y<=baseY+1;++y)put(wx+dx,y,wz+dz,kSand);
   }
   // A shallow 3x3 water basin, sandstone-coloured perimeter and four
   // supports make the generated desert well recognizable from a distance.
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    if(std::abs(dx)==2||std::abs(dz)==2)put(wx+dx,baseY+2,wz+dz,kSand);
    else put(wx+dx,baseY+2,wz+dz,kWater);
   }
   for(int dz:{-2,2})for(int dx:{-2,2})
    for(int y=baseY+2;y<=baseY+4;++y)put(wx+dx,y,wz+dz,kSand);
   // A sandstone roof ring leaves the 3x3 center open, like a real
   // desert well canopy; the water remains visible from above.
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx)
    if(std::abs(dx)==2||std::abs(dz)==2)
     put(wx+dx,baseY+5,wz+dz,kSand);
  }
 }

}
} // namespace voxelcraft
