#include "voxelcraft/player.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace voxelcraft {
namespace {
bool collidesAt(const PlayerState& player,const ChunkManager& world) noexcept {
    constexpr float epsilon=0.0001f;
    const int minX=static_cast<int>(std::floor(player.x-player.radius+epsilon));
    const int maxX=static_cast<int>(std::floor(player.x+player.radius-epsilon));
    const int minY=static_cast<int>(std::floor(player.y+epsilon));
    const int maxY=static_cast<int>(std::floor(player.y+player.height-epsilon));
    const int minZ=static_cast<int>(std::floor(player.z-player.radius+epsilon));
    const int maxZ=static_cast<int>(std::floor(player.z+player.radius-epsilon));
    const auto& registry=BlockRegistry::defaults();
    const float playerMinX=player.x-player.radius,playerMaxX=player.x+player.radius;
    const float playerMinY=player.y,playerMaxY=player.y+player.height;
    const float playerMinZ=player.z-player.radius,playerMaxZ=player.z+player.radius;
    for(int y=minY;y<=maxY;++y) for(int z=minZ;z<=maxZ;++z) for(int x=minX;x<=maxX;++x){
        const auto& block=registry.get(world.getBlock(x,y,z));
        if(!block.hasCollisionShape) continue;
        const auto& shape=block.collisionShape;
        if(playerMaxX>x+shape.minX&&playerMinX<x+shape.maxX&&
           playerMaxY>y+shape.minY&&playerMinY<y+shape.maxY&&
           playerMaxZ>z+shape.minZ&&playerMinZ<z+shape.maxZ) return true;
    }
    return false;
}
bool moveAxis(PlayerState& p,const ChunkManager& world,int axis,float delta) noexcept {
    if(delta==0.0f) return false;
    float* coordinate=axis==0?&p.x:(axis==1?&p.y:&p.z);
    const float start=*coordinate;
    *coordinate=start+delta;
    if(!collidesAt(p,world)) return false;
    float low=0.0f,high=1.0f;
    for(int i=0;i<12;++i){
        const float mid=(low+high)*0.5f;
        *coordinate=start+delta*mid;
        if(collidesAt(p,world)) high=mid; else low=mid;
    }
    *coordinate=start+delta*low;
    return true;
}
}
bool PlayerPhysics::intersectsSolid(const PlayerState& player,const ChunkManager& world) noexcept {
    return collidesAt(player,world);
}
void PlayerPhysics::step(PlayerState& player,const ChunkManager& world,float deltaSeconds,bool jump) {
    const float dt=std::max(0.0f,std::min(deltaSeconds,0.05f));
    if(dt<=0.0f) return;
    if(jump&&player.onGround){player.velocityY=8.0f;player.onGround=false;}
    player.velocityY=std::max(-64.0f,std::min(64.0f,player.velocityY-28.0f*dt));
    player.velocityX=std::max(-12.0f,std::min(12.0f,player.velocityX));
    player.velocityZ=std::max(-12.0f,std::min(12.0f,player.velocityZ));
    const float largest=std::max(std::fabs(player.velocityX*dt),
        std::max(std::fabs(player.velocityY*dt),std::fabs(player.velocityZ*dt)));
    const int steps=std::max(1,std::min(64,static_cast<int>(std::ceil(largest/0.20f))));
    float sx=player.velocityX*dt/steps,sy=player.velocityY*dt/steps,sz=player.velocityZ*dt/steps;
    bool landed=false,verticalCollision=false;
    for(int i=0;i<steps;++i){
        if(moveAxis(player,world,0,sx)){sx=0.0f;player.velocityX=0.0f;}
        if(moveAxis(player,world,2,sz)){sz=0.0f;player.velocityZ=0.0f;}
        if(moveAxis(player,world,1,sy)){
            verticalCollision=true;
            if(sy<0.0f)landed=true;
            sy=0.0f;
        }
    }
    if(verticalCollision)player.velocityY=0.0f;
    player.onGround=landed;
}
RaycastHit PlayerPhysics::raycast(const ChunkManager& world,
    float ox,float oy,float oz,float dx,float dy,float dz,float maxDistance){
    RaycastHit result{};
    if(!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(oz)||
       !std::isfinite(maxDistance)||maxDistance<0.0f) return result;
    const float length=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(!std::isfinite(length)||length<1.0e-6f) return result;
    dx/=length;dy/=length;dz/=length;
    int x=static_cast<int>(std::floor(ox)),y=static_cast<int>(std::floor(oy)),z=static_cast<int>(std::floor(oz));
    const int stepX=dx>0.0f?1:(dx<0.0f?-1:0);
    const int stepY=dy>0.0f?1:(dy<0.0f?-1:0);
    const int stepZ=dz>0.0f?1:(dz<0.0f?-1:0);
    const float inf=std::numeric_limits<float>::infinity();
    const float deltaX=stepX==0?inf:std::fabs(1.0f/dx);
    const float deltaY=stepY==0?inf:std::fabs(1.0f/dy);
    const float deltaZ=stepZ==0?inf:std::fabs(1.0f/dz);
    float maxX=stepX>0?(static_cast<float>(x+1)-ox)/dx:(stepX<0?(ox-static_cast<float>(x))/(-dx):inf);
    float maxY=stepY>0?(static_cast<float>(y+1)-oy)/dy:(stepY<0?(oy-static_cast<float>(y))/(-dy):inf);
    float maxZ=stepZ>0?(static_cast<float>(z+1)-oz)/dz:(stepZ<0?(oz-static_cast<float>(z))/(-dz):inf);
    const auto& registry=BlockRegistry::defaults();
    auto testCell=[&](int bx,int by,int bz,float entry,int px,int py,int pz,
                      int faceX,int faceY,int faceZ)->bool{
        const BlockId id=world.getBlock(bx,by,bz);
        const auto& block=registry.get(id);
        if(!block.hasSelectionShape) return false;
        const auto& s=block.selectionShape;
        const float boundsMin[3]={bx+s.minX,by+s.minY,bz+s.minZ};
        const float boundsMax[3]={bx+s.maxX,by+s.maxY,bz+s.maxZ};
        const float origin[3]={ox,oy,oz},direction[3]={dx,dy,dz};
        float nearT=-inf,farT=inf;
        int nearAxis=-1,nearSign=0,farAxis=-1,farSign=0;
        for(int axis=0;axis<3;++axis){
            if(std::fabs(direction[axis])<1.0e-8f){
                if(origin[axis]<boundsMin[axis]||origin[axis]>boundsMax[axis]) return false;
                continue;
            }
            float a=(boundsMin[axis]-origin[axis])/direction[axis];
            float b=(boundsMax[axis]-origin[axis])/direction[axis];
            int sign=-1;
            if(a>b){const float swap=a;a=b;b=swap;sign=1;}
            if(a>nearT){nearT=a;nearAxis=axis;nearSign=sign;}
            if(b<farT){farT=b;farAxis=axis;farSign=-sign;}
            if(nearT>farT) return false;
        }
        const float hitT=nearT>=0.0f?nearT:farT;
        if(hitT<entry-1.0e-4f||hitT>maxDistance||hitT<0.0f) return false;
        result.hit=true;result.block=id;result.x=bx;result.y=by;result.z=bz;
        result.previousX=px;result.previousY=py;result.previousZ=pz;
        result.normalX=0;result.normalY=0;result.normalZ=0;
        const int hitAxis=nearT>=0.0f?nearAxis:farAxis;
        const int hitSign=nearT>=0.0f?nearSign:farSign;
        if(hitAxis==0)result.normalX=hitSign;
        else if(hitAxis==1)result.normalY=hitSign;
        else if(hitAxis==2)result.normalZ=hitSign;
        if(hitAxis<0){result.normalX=faceX;result.normalY=faceY;result.normalZ=faceZ;}
        result.distance=hitT;
        return true;
    };
    if(testCell(x,y,z,0.0f,x,y,z,0,0,0)) return result;
    for(;;){
        const int px=x,py=y,pz=z;
        int nx=0,ny=0,nz=0;float entry=0.0f;
        if(maxX<=maxY&&maxX<=maxZ){entry=maxX;maxX+=deltaX;x+=stepX;nx=-stepX;}
        else if(maxY<=maxZ){entry=maxY;maxY+=deltaY;y+=stepY;ny=-stepY;}
        else{entry=maxZ;maxZ+=deltaZ;z+=stepZ;nz=-stepZ;}
        if(entry>maxDistance||!std::isfinite(entry)) break;
        if(testCell(x,y,z,entry,px,py,pz,nx,ny,nz)) return result;
    }
    return result;
}
} // namespace voxelcraft
