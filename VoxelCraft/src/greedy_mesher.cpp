#include "voxelcraft/greedy_mesher.hpp"
#include <algorithm>
#include <array>
#include <cmath>
namespace voxelcraft { namespace {
struct FaceKey{BlockId block=kAir;std::uint16_t texture=0;std::uint8_t light=15;bool valid=false;
 bool operator==(const FaceKey& r)const noexcept{return valid==r.valid&&(!valid||(block==r.block&&texture==r.texture&&light==r.light));}};
int faceIndex(int a,int d)noexcept{return a*2+(d>0?1:0);}
std::size_t voxelIndex(int x,int y,int z)noexcept{return static_cast<std::size_t>((y*16+z)*16+x);}
void emitVertex(Mesh& m,const std::array<float,3>& p,const std::array<float,3>& n,const BlockDefinition& def,
                std::uint16_t tex,float u,float v,std::uint8_t light){
 const float side=n[1]>0.5f?1.0f:(n[1]<-0.5f?0.55f:0.78f);
 const float factor=side*(0.12f+0.88f*static_cast<float>(light)/15.0f);
 auto shade=[factor](std::uint8_t c){return static_cast<std::uint8_t>(std::max(0,std::min(255,static_cast<int>(std::lround(c*factor)))));};
 m.vertices.push_back({p[0],p[1],p[2],n[0],n[1],n[2],shade(def.color[0]),shade(def.color[1]),shade(def.color[2]),def.color[3],tex,u,v});
}}
Mesh GreedyMesher::build(const BlockSampler& sample,const BlockRegistry& registry,const TextureUvSampler& uv,const LightSampler& light){
 Mesh mesh;append(mesh,sample,registry,uv,light);return mesh;
}
void GreedyMesher::append(Mesh& mesh,const BlockSampler& sample,const BlockRegistry& registry,const TextureUvSampler& uv,const LightSampler& light,float yOffset){
 if(!sample)return;
 // Snapshot the section once. The six directional sweeps revisit every local
 // voxel repeatedly; caching avoids tens of thousands of std::function calls.
 std::array<BlockId,4096> blocks{};
 for(int y=0;y<16;++y)for(int z=0;z<16;++z)for(int x=0;x<16;++x)
  blocks[voxelIndex(x,y,z)]=sample(x,y,z);
 std::array<FaceKey,256> mask{};
 for(int axis=0;axis<3;++axis){const int u=(axis+1)%3,v=(axis+2)%3;
  for(int direction:{-1,1}){
   const std::array<float,3> normal=axis==0?std::array<float,3>{{float(direction),0,0}}:
    axis==1?std::array<float,3>{{0,float(direction),0}}:std::array<float,3>{{0,0,float(direction)}};
   for(int plane=0;plane<=16;++plane){
    std::fill(mask.begin(),mask.end(),FaceKey{});
    for(int j=0;j<16;++j)for(int i=0;i<16;++i){
     std::array<int,3> own{{0,0,0}};own[axis]=direction>0?plane-1:plane;own[u]=i;own[v]=j;
     const bool ownInside=own[0]>=0&&own[0]<16&&own[1]>=0&&own[1]<16&&own[2]>=0&&own[2]<16;
     const BlockId id=ownInside?blocks[voxelIndex(own[0],own[1],own[2])]:sample(own[0],own[1],own[2]);
     if(id==kAir)continue;
     auto other=own;other[axis]+=direction;
     const bool inside=other[0]>=0&&other[0]<16&&other[1]>=0&&other[1]<16&&other[2]>=0&&other[2]<16;
     const BlockId neighbor=inside?blocks[voxelIndex(other[0],other[1],other[2])]:sample(other[0],other[1],other[2]);
     if(registry.shouldRenderFace(id,neighbor)){
      const auto fi=static_cast<std::size_t>(faceIndex(axis,direction));
      mask[static_cast<std::size_t>(j*16+i)]={id,registry.get(id).faceTextures[fi],light?light(other[0],other[1],other[2]):static_cast<std::uint8_t>(15),true};
     }
    }
    for(int j=0;j<16;++j)for(int i=0;i<16;){
     const auto start=static_cast<std::size_t>(j*16+i);const FaceKey key=mask[start];if(!key.valid){++i;continue;}
     int w=1;while(i+w<16&&mask[start+static_cast<std::size_t>(w)]==key)++w;
     int h=1;bool extend=true;while(j+h<16&&extend){for(int k=0;k<w;++k)if(!(mask[static_cast<std::size_t>((j+h)*16+i+k)]==key)){extend=false;break;}if(extend)++h;}
     for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)mask[static_cast<std::size_t>((j+yy)*16+i+xx)]=FaceKey{};
     const float pf=static_cast<float>(plane),i0=static_cast<float>(i),i1=static_cast<float>(i+w),j0=static_cast<float>(j),j1=static_cast<float>(j+h);
     std::array<float,3> p0{{0,0,0}},p1{{0,0,0}},p2{{0,0,0}},p3{{0,0,0}};
     p0[axis]=pf;p1[axis]=pf;p2[axis]=pf;p3[axis]=pf;p0[u]=i0;p1[u]=i1;p2[u]=i1;p3[u]=i0;p0[v]=j0;p1[v]=j0;p2[v]=j1;p3[v]=j1;
     p0[1]+=yOffset;p1[1]+=yOffset;p2[1]+=yOffset;p3[1]+=yOffset;
     const auto& def=registry.get(key.block);const TextureUv rect=uv?uv(key.texture):TextureUv{};
     const float du=(rect.u1-rect.u0)/16.0f,dv=(rect.v1-rect.v0)/16.0f;
     const float u1=rect.u0+du*w,v1=rect.v0+dv*h;
     if(direction>0){emitVertex(mesh,p0,normal,def,key.texture,rect.u0,rect.v0,key.light);emitVertex(mesh,p1,normal,def,key.texture,u1,rect.v0,key.light);emitVertex(mesh,p2,normal,def,key.texture,u1,v1,key.light);emitVertex(mesh,p3,normal,def,key.texture,rect.u0,v1,key.light);}
     else{emitVertex(mesh,p0,normal,def,key.texture,rect.u0,rect.v0,key.light);emitVertex(mesh,p3,normal,def,key.texture,rect.u0,v1,key.light);emitVertex(mesh,p2,normal,def,key.texture,u1,v1,key.light);emitVertex(mesh,p1,normal,def,key.texture,u1,rect.v0,key.light);}
     ++mesh.quadCount;i+=w;
    }
   }
  }
 }
}
std::size_t GreedyMesher::countVisibleUnitFaces(const BlockSampler& sample,const BlockRegistry& registry){
 if(!sample)return 0;
 std::array<BlockId,4096> blocks{};
 for(int y=0;y<16;++y)for(int z=0;z<16;++z)for(int x=0;x<16;++x)
  blocks[voxelIndex(x,y,z)]=sample(x,y,z);
 std::size_t count=0;
 for(int axis=0;axis<3;++axis){const int u=(axis+1)%3,v=(axis+2)%3;
  for(int d:{-1,1})for(int p=0;p<=16;++p)for(int j=0;j<16;++j)for(int i=0;i<16;++i){
   std::array<int,3> a{{0,0,0}};a[axis]=d>0?p-1:p;a[u]=i;a[v]=j;
   const bool ownInside=a[0]>=0&&a[0]<16&&a[1]>=0&&a[1]<16&&a[2]>=0&&a[2]<16;
   const BlockId id=ownInside?blocks[voxelIndex(a[0],a[1],a[2])]:sample(a[0],a[1],a[2]);
   if(id==kAir)continue;
   auto b=a;b[axis]+=d;
   const bool inside=b[0]>=0&&b[0]<16&&b[1]>=0&&b[1]<16&&b[2]>=0&&b[2]<16;
   const BlockId neighbor=inside?blocks[voxelIndex(b[0],b[1],b[2])]:sample(b[0],b[1],b[2]);
   if(registry.shouldRenderFace(id,neighbor))++count;
  }
 }return count;
}
} // namespace voxelcraft
