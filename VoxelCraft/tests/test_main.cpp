#include "voxelcraft/chunk.hpp"
#include "voxelcraft/chunk_mesher.hpp"
#include "voxelcraft/chunk_streamer.hpp"
#include "voxelcraft/chunk_store.hpp"
#include "voxelcraft/terrain_generator.hpp"
#include "voxelcraft/greedy_mesher.hpp"
#include "voxelcraft/player.hpp"
#include "voxelcraft/mining.hpp"
#include "voxelcraft/world.hpp"
#include "voxelcraft/world_store.hpp"
#include "voxelcraft/texture_atlas.hpp"
#include "voxelcraft/lighting.hpp"
#include "voxelcraft/inventory.hpp"
#include "voxelcraft/crafting.hpp"
#include "voxelcraft/survival.hpp"
#include "voxelcraft/player_store.hpp"
#include "voxelcraft/entities.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <limits>

namespace {
int failures=0;
void check(bool condition,const char* expression,int line){
    if(!condition){++failures;std::cerr<<"FAIL line "<<line<<": "<<expression<<"\n";}
}
#define CHECK(x) check((x),#x,__LINE__)
voxelcraft::ItemId itemId(const char* name){return voxelcraft::ItemRegistry::defaults().find(name);}
void testVanillaItemRegistry(){
    using namespace voxelcraft;
    const auto& items=ItemRegistry::defaults();
    CHECK(items.size()==kVanillaItemCount);
    for(std::size_t i=0;i<items.size();++i){
        CHECK(items.at(i).id==i);
        CHECK(items.at(i).identifier&&items.at(i).identifier[0]!=0);
        CHECK(items.at(i).displayName&&items.at(i).displayName[0]!=0);
        CHECK(items.at(i).maxStackSize>=1&&items.at(i).maxStackSize<=99);
    }
    const ItemId diamondSword=items.find("minecraft:diamond_sword");
    CHECK(diamondSword!=kInvalidItem);
    CHECK(std::string(items.get(diamondSword).displayName)=="Diamond Sword");
    CHECK(items.get(diamondSword).maxStackSize==1);
    CHECK(items.get(diamondSword).maxDamage==1561);
    CHECK(items.get(diamondSword).hasFlag(ItemWeapon));
    const ItemId apple=items.find("minecraft:apple");
    CHECK(apple!=kInvalidItem);
    CHECK(std::string(items.get(apple).displayName)=="Apple");
    CHECK(items.get(apple).maxStackSize==64);
    CHECK(items.get(apple).hasFlag(ItemFood));
    const ItemId oak=items.find("minecraft:oak_planks");
    CHECK(oak!=kInvalidItem&&items.get(oak).hasFlag(ItemBlock));
    const ItemId bow=items.find("minecraft:bow");
    CHECK(bow!=kInvalidItem&&items.get(bow).maxDamage==384);
    CHECK(items.find("minecraft:not_a_real_item")==kInvalidItem);
    CHECK(items.get(kInvalidItem).id==kInvalidItem);
}
void testBlockInteractionDefinitions(){
    using namespace voxelcraft;
    const auto& registry=BlockRegistry::defaults();
    const auto& stone=registry.get(kStone);
    CHECK(stone.hardness>0.0f);
    CHECK(stone.blastResistance>0.0f);
    CHECK(stone.preferredTool==ToolType::Pickaxe);
    CHECK(stone.requiresCorrectTool);
    const auto& dirt=registry.get(kDirt);
    CHECK(dirt.preferredTool==ToolType::Shovel);
    CHECK(!dirt.requiresCorrectTool);
    const auto& water=registry.get(kWater);
    CHECK(!water.solid&&!water.occludes);
    const auto& unknown=registry.get(65535);
    CHECK(unknown.id==kAir);
    CHECK(unknown.hardness==0.0f);
    CHECK(!unknown.hasCollisionShape&&!unknown.hasSelectionShape);
    CHECK(!registry.get(kAir).hasCollisionShape);
    CHECK(!registry.get(kWater).hasCollisionShape);
    CHECK(registry.get(kWater).hasSelectionShape);
    CHECK(registry.get(kStone).hasCollisionShape);
    CHECK(registry.get(kStone).collisionShape.minX==0.0f);
    CHECK(registry.get(kStone).collisionShape.maxY==1.0f);
}
void testMiningProgressAndToolRules(){
    using namespace voxelcraft;
    RaycastHit stone{};stone.hit=true;stone.block=kStone;stone.x=2;stone.y=3;stone.z=4;
    MiningSystem bare;
    const MiningResult slow=bare.update(stone,0.1f,false,ToolType::None);
    CHECK(slow.active&&!slow.completed);
    CHECK(slow.progress>0.04f&&slow.progress<0.05f);

    MiningSystem pickaxe;
    const MiningResult fast=pickaxe.update(stone,0.1f,false,ToolType::Pickaxe);
    CHECK(fast.active&&!fast.completed);
    CHECK(fast.progress>slow.progress*3.9f&&fast.progress<slow.progress*4.1f);

    MiningSystem wrongTool;
    MiningResult result{};
    for(int i=0;i<30&&!result.completed;++i)
        result=wrongTool.update(stone,0.1f,false,ToolType::None);
    CHECK(result.completed);
    CHECK(!result.shouldDrop); // stone requires its preferred tool for drops

    MiningSystem correctTool;
    result={};
    for(int i=0;i<20&&!result.completed;++i)
        result=correctTool.update(stone,0.1f,false,ToolType::Pickaxe);
    CHECK(result.completed&&result.shouldDrop);
    CHECK(result.block==kStone&&result.x==2&&result.y==3&&result.z==4);

    RaycastHit dirt=stone;dirt.block=kDirt;
    MiningSystem dirtMining;
    result=dirtMining.update(dirt,0.1f,false,ToolType::None);
    CHECK(result.active&&!result.completed&&result.shouldDrop==false);
    CHECK(result.progress>slow.progress*2.9f);

    MiningSystem creative;
    result=creative.update(stone,0.01f,true,ToolType::None);
    CHECK(result.completed&&!result.shouldDrop&&result.progress==1.0f);

    MiningSystem targetSwitch;
    targetSwitch.update(stone,0.1f,false,ToolType::None);
    dirt.x=9;
    result=targetSwitch.update(dirt,0.1f,false,ToolType::None);
    CHECK(result.progress>0.12f&&result.progress<0.14f);
}
void testNibbleStorage(){
    voxelcraft::NibbleArray n;n.set(0,3);n.set(1,12);n.set(4095,15);
    CHECK(n.get(0)==3);CHECK(n.get(1)==12);CHECK(n.get(4095)==15);CHECK(n.get(4096)==0);
    CHECK(n.nonZeroCount()==3);n.set(1,0);CHECK(n.nonZeroCount()==2);
    n.set(0,0);CHECK(n.nonZeroCount()==1);n.set(0,3);CHECK(n.nonZeroCount()==2);
    std::array<std::uint8_t,voxelcraft::kSectionVolume/2> packed{};packed[4]=0xA0;packed[5]=0x01;
    n.setBytes(packed);CHECK(n.nonZeroCount()==2);CHECK(n.get(9)==10&&n.get(10)==1);
}
void testInventorySlotSwap(){
    using namespace voxelcraft;Inventory inventory;
    const ItemId stone=itemId("minecraft:stone"),dirt=itemId("minecraft:dirt");
    CHECK(inventory.add(stone,12));CHECK(inventory.add(dirt,7));
    CHECK(inventory.slot(0).item==stone&&inventory.slot(1).item==dirt);
    CHECK(inventory.swapSlots(0,1));CHECK(inventory.slot(0).item==dirt&&inventory.slot(1).item==stone);
    CHECK(inventory.swapSlots(1,1));CHECK(!inventory.swapSlots(0,kInventorySlots));
    CHECK(inventory.countOf(stone)==12&&inventory.countOf(dirt)==7);
}
void testItemInventoryStackRules(){
    using namespace voxelcraft;
    Inventory inventory;
    const ItemId sword=itemId("minecraft:diamond_sword");
    const ItemId apple=itemId("minecraft:apple");
    CHECK(sword!=kInvalidItem&&apple!=kInvalidItem);
    CHECK(inventory.add(sword,2));
    CHECK(inventory.countOf(sword)==2);
    CHECK(inventory.slot(0).count==1&&inventory.slot(1).count==1);
    CHECK(inventory.add(apple,65));
    CHECK(inventory.countOf(apple)==65);
    CHECK(inventory.slot(2).count==64&&inventory.slot(3).count==1);
    CHECK(!inventory.restoreSlot(4,sword,2));
    CHECK(!inventory.restoreSlot(4,apple,65));
    CHECK(inventory.restoreSlot(4,apple,64));
}
void testChunkSections(){
    using namespace voxelcraft;Chunk chunk({-1,2},3);
    CHECK(chunk.height()==48);CHECK(chunk.section(1)->nonAirBlockCount()==0);
    CHECK(chunk.setLocal(15,17,0,kStone));
    CHECK(chunk.section(1)->nonAirBlockCount()==1);
    CHECK(chunk.getLocal(15,17,0)==kStone);CHECK(!chunk.setLocal(16,17,0,kDirt));
    CHECK(!chunk.setLocal(15,17,0,kStone));CHECK(chunk.section(1)->nonAirBlockCount()==1);
    CHECK(chunk.setLocal(15,17,0,kAir));CHECK(chunk.section(1)->nonAirBlockCount()==0);
    CHECK(chunk.setLocal(15,17,0,kDirt));CHECK(chunk.section(1)->nonAirBlockCount()==1);
    CHECK(chunk.section(1)->revision()==3);chunk.section(1)->setSkyLight(2,3,4,13);
    CHECK(chunk.section(1)->skyLight(2,3,4)==13);
    std::array<BlockId,kSectionVolume> bulk{};bulk[7]=kStone;bulk[9]=kDirt;
    chunk.section(2)->setBlocks(bulk);
    CHECK(chunk.section(2)->nonAirBlockCount()==2);
    bulk.fill(kAir);chunk.section(2)->setBlocks(bulk);
    CHECK(chunk.section(2)->nonAirBlockCount()==0);
}
void testNegativeCoordinates(){
    using namespace voxelcraft;
    CHECK(ChunkManager::chunkCoordinate(-1)==-1);CHECK(ChunkManager::chunkCoordinate(-16)==-1);
    CHECK(ChunkManager::chunkCoordinate(-17)==-2);CHECK(ChunkManager::localCoordinate(-1)==15);
    CHECK(ChunkManager::localCoordinate(-16)==0);CHECK(ChunkManager::localCoordinate(-17)==15);
    CHECK(ChunkManager::chunkCoordinate(std::numeric_limits<std::int32_t>::min())==-134217728);
}
void testWorldAndDirtyBoundaries(){
    using namespace voxelcraft;ChunkManager world(8,2);
    CHECK(world.setBlock(-1,2,0,kStone));CHECK(world.getBlock(-1,2,0)==kStone);
    CHECK(world.getBlock(0,2,0)==kAir);const auto dirty=world.takeDirtyChunks();
    bool own=false,east=false;for(const auto& p:dirty){if((p==ChunkPos{-1,0}))own=true;if((p==ChunkPos{0,0}))east=true;}
    CHECK(own&&east);CHECK(world.takeDirtyChunks().empty());
}
void testChunkLimit(){
    using namespace voxelcraft;ChunkManager world(1,1);
    CHECK(world.createChunk({0,0})!=nullptr);CHECK(world.createChunk({1,0})==nullptr);
    CHECK(world.loadedChunkCount()==1);CHECK(!world.setBlock(16,0,0,kStone));
}
void testEmptyAndSingleBlockMeshes(){
    using namespace voxelcraft;const auto empty=[](int,int,int){return kAir;};
    CHECK(GreedyMesher::build(empty).quadCount==0);
    const auto single=[](int x,int y,int z){return x==0&&y==0&&z==0?kStone:kAir;};
    const Mesh mesh=GreedyMesher::build(single);CHECK(mesh.quadCount==6);CHECK(mesh.vertices.size()==24);
    CHECK(mesh.byteSize()==mesh.vertices.size()*sizeof(MeshVertex));
}
void testGreedyMesherSkipsNeighbourSamplesForAir(){
    using namespace voxelcraft;
    std::size_t samples=0;
    const auto empty=[&samples](int,int,int){++samples;return kAir;};
    const Mesh mesh=GreedyMesher::build(empty);
    CHECK(mesh.quadCount==0);
    // The 4096 local voxels are sampled once, plus one 16x16 outside
    // boundary plane for each of the six sweep directions.
    CHECK(samples==static_cast<std::size_t>(16*16*16+6*16*16));
    samples=0;
    CHECK(GreedyMesher::countVisibleUnitFaces(empty)==0);
    CHECK(samples==static_cast<std::size_t>(16*16*16+6*16*16));
}
void testGreedyMesherAppendMatchesBuild(){
    using namespace voxelcraft;
    const auto single=[](int x,int y,int z){return x==0&&y==0&&z==0?kStone:kAir;};
    const Mesh built=GreedyMesher::build(single);
    Mesh appended;
    GreedyMesher::append(appended,single);
    GreedyMesher::append(appended,single,BlockRegistry::defaults(),{}, {},12.0f);
    CHECK(appended.quadCount==built.quadCount*2);
    CHECK(appended.vertices.size()==built.vertices.size()*2);
    for(std::size_t i=0;i<built.vertices.size()&&i<appended.vertices.size()/2;++i){
        const auto& a=built.vertices[i];const auto& b=appended.vertices[i];
        const auto& shifted=appended.vertices[i+built.vertices.size()];
        CHECK(a.x==b.x&&a.y==b.y&&a.z==b.z);
        CHECK(a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz);
        CHECK(a.r==b.r&&a.g==b.g&&a.b==b.b&&a.a==b.a);
        CHECK(a.texture==b.texture&&a.u==b.u&&a.v==b.v);
        CHECK(shifted.x==a.x&&shifted.y==a.y+12.0f&&shifted.z==a.z);
        CHECK(shifted.nx==a.nx&&shifted.ny==a.ny&&shifted.nz==a.nz);
        CHECK(shifted.texture==a.texture&&shifted.u==a.u&&shifted.v==a.v);
    }
}
void testGreedySolidSection(){
    using namespace voxelcraft;const auto solid=[](int x,int y,int z){return x>=0&&x<16&&y>=0&&y<16&&z>=0&&z<16?kStone:kAir;};
    const Mesh mesh=GreedyMesher::build(solid);const std::size_t naive=GreedyMesher::countVisibleUnitFaces(solid);
    CHECK(mesh.quadCount==6);CHECK(naive==1536);CHECK(mesh.quadCount*100<naive);
}
void testGreedyAdjacentBlocks(){
    using namespace voxelcraft;const auto two=[](int x,int y,int z){return x>=0&&x<2&&y==0&&z==0?kStone:kAir;};
    const Mesh mesh=GreedyMesher::build(two);CHECK(mesh.quadCount==6);
    CHECK(GreedyMesher::countVisibleUnitFaces(two)==10);
}
void testSectionBoundarySampling(){
    using namespace voxelcraft;const auto adjacent=[](int x,int y,int z){return x>=0&&x<32&&y>=0&&y<16&&z>=0&&z<16?kStone:kAir;};
    CHECK(GreedyMesher::build(adjacent).quadCount==5);
}
void testTransparentBlockFaces(){
    using namespace voxelcraft;const auto pair=[](int x,int y,int z){
        if(y!=0||z!=0)return kAir;return (x==0||x==1)?kGlass:kAir;};
    CHECK(GreedyMesher::build(pair).quadCount==6);
}
void testPlayerGravityAndFloorCollision(){
    using namespace voxelcraft;ChunkManager world(8,2);
    for(int z=-2;z<=3;++z)for(int x=-2;x<=3;++x)world.setBlock(x,0,z,kStone);
    PlayerState player;player.x=0.5f;player.y=5.0f;player.z=0.5f;
    for(int i=0;i<180;++i)PlayerPhysics::step(player,world,1.0f/60.0f);
    CHECK(player.onGround);CHECK(player.y>0.99f&&player.y<1.02f);
    CHECK(!PlayerPhysics::intersectsSolid(player,world));
    PlayerPhysics::step(player,world,1.0f/60.0f,true);
    CHECK(player.velocityY>0.0f);CHECK(player.y>1.0f);
}
void testPlayerWallCollision(){
    using namespace voxelcraft;ChunkManager world(4,3);
    world.setBlock(2,1,0,kStone);world.setBlock(2,2,0,kStone);
    PlayerState player;player.x=1.4f;player.y=1.0f;player.z=0.5f;player.velocityX=12.0f;
    PlayerPhysics::step(player,world,0.05f);
    CHECK(player.x<=1.701f);CHECK(player.x>1.69f);
    CHECK(!PlayerPhysics::intersectsSolid(player,world));
}
void testBlockRaycast(){
    using namespace voxelcraft;ChunkManager world(4,2);world.setBlock(3,1,0,kStone);
    const RaycastHit hit=PlayerPhysics::raycast(world,0.5f,1.5f,0.5f,1.0f,0.0f,0.0f,8.0f);
    CHECK(hit.hit);CHECK(hit.block==kStone);CHECK(hit.x==3&&hit.y==1&&hit.z==0);
    CHECK(hit.previousX==2&&hit.normalX==-1);CHECK(hit.distance>2.49f&&hit.distance<2.51f);
    ChunkManager fluidWorld(4,2);CHECK(fluidWorld.setBlock(2,1,0,kWater));
    const RaycastHit fluidHit=PlayerPhysics::raycast(fluidWorld,0.5f,1.5f,0.5f,1.0f,0.0f,0.0f,5.0f);
    CHECK(fluidHit.hit&&fluidHit.block==kWater);
    CHECK(fluidHit.x==2&&fluidHit.normalX==-1);
    const RaycastHit tooNear=PlayerPhysics::raycast(fluidWorld,0.5f,1.5f,0.5f,1.0f,0.0f,0.0f,1.0f);
    CHECK(!tooNear.hit);
}
void testChunkMesherNeighbourAndSectionBoundaries(){
    using namespace voxelcraft;
    ChunkManager world(4,2);
    CHECK(world.createChunk({0,0})!=nullptr);
    CHECK(world.createChunk({1,0})!=nullptr);
    for(int x=0;x<32;++x) CHECK(world.setBlock(x,0,0,kStone));
    const Mesh left=ChunkMesher::build(world,{0,0});
    const Mesh right=ChunkMesher::build(world,{1,0});
    CHECK(left.quadCount==5);
    CHECK(right.quadCount==5);
    CHECK(left.vertices.size()==left.quadCount*4);
    CHECK(right.vertices.size()==right.quadCount*4);
    for(const auto& vertex:left.vertices) CHECK(vertex.x>=0.0f&&vertex.x<=16.0f);
    for(const auto& vertex:right.vertices) CHECK(vertex.x>=0.0f&&vertex.x<=16.0f);

    ChunkManager zAdjacent(4,2);
    CHECK(zAdjacent.createChunk({0,0})!=nullptr);
    CHECK(zAdjacent.createChunk({0,1})!=nullptr);
    for(int z=0;z<32;++z) CHECK(zAdjacent.setBlock(0,0,z,kStone));
    const Mesh north=ChunkMesher::build(zAdjacent,{0,0});
    const Mesh south=ChunkMesher::build(zAdjacent,{0,1});
    CHECK(north.quadCount==5);
    CHECK(south.quadCount==5);

    ChunkManager vertical(2,2);
    CHECK(vertical.createChunk({0,0})!=nullptr);
    CHECK(vertical.setBlock(0,15,0,kStone));
    CHECK(vertical.setBlock(0,16,0,kStone));
    const Mesh acrossSections=ChunkMesher::build(vertical,{0,0});
    CHECK(acrossSections.quadCount==10); // shared section boundary is not emitted
    bool upperVertex=false;
    for(const auto& vertex:acrossSections.vertices) if(vertex.y>=16.0f) upperVertex=true;
    CHECK(upperVertex);
}
void testChunkMesherCachedBordersMatchWorldSampling(){
    using namespace voxelcraft;
    ChunkManager world(16,2);
    for(int cz=-1;cz<=1;++cz)for(int cx=-1;cx<=1;++cx)
        CHECK(world.createChunk({cx,cz})!=nullptr);
    for(int y=0;y<32;++y)for(int z=-16;z<32;++z)for(int x=-16;x<32;++x){
        const int pattern=(x*7+y*11+z*13);
        if(pattern%19==0) CHECK(world.setBlock(x,y,z,(pattern%3==0)?kGlass:kStone));
        else if(pattern%23==0) CHECK(world.setBlock(x,y,z,kOakLeaves));
    }
    for(int y=0;y<32;y+=3)for(int z=-16;z<32;z+=5)for(int x=-16;x<32;x+=7)
        world.setSkyLight(x,y,z,static_cast<std::uint8_t>((x-y+z)&15));

    const auto& registry=BlockRegistry::defaults();
    for(int cz=-1;cz<=1;++cz)for(int cx=-1;cx<=1;++cx){
        const ChunkPos position{cx,cz};
        Mesh reference;
        for(int sectionIndex=0;sectionIndex<2;++sectionIndex){
            const int baseY=sectionIndex*16;
            const std::int64_t originX=static_cast<std::int64_t>(cx)*16;
            const std::int64_t originZ=static_cast<std::int64_t>(cz)*16;
            const BlockSampler block=[&world,originX,originZ,baseY](int x,int y,int z){
                return world.getBlock(static_cast<std::int32_t>(originX+x),baseY+y,
                                      static_cast<std::int32_t>(originZ+z));
            };
            const LightSampler light=[&world,originX,originZ,baseY](int x,int y,int z){
                const auto wx=static_cast<std::int32_t>(originX+x);
                const auto wz=static_cast<std::int32_t>(originZ+z);
                return std::max(world.getSkyLight(wx,baseY+y,wz),
                                world.getBlockLight(wx,baseY+y,wz));
            };
            GreedyMesher::append(reference,block,registry,{},light,static_cast<float>(baseY));
        }
        const Mesh optimized=ChunkMesher::build(world,position);
        CHECK(optimized.quadCount==reference.quadCount);
        CHECK(optimized.vertices.size()==reference.vertices.size());
        const std::size_t count=std::min(optimized.vertices.size(),reference.vertices.size());
        for(std::size_t i=0;i<count;++i){
            const auto& a=optimized.vertices[i];const auto& b=reference.vertices[i];
            CHECK(a.x==b.x&&a.y==b.y&&a.z==b.z);
            CHECK(a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz);
            CHECK(a.r==b.r&&a.g==b.g&&a.b==b.b&&a.a==b.a);
            CHECK(a.texture==b.texture&&a.u==b.u&&a.v==b.v);
        }
    }
}
void testChunkMeshBatcherWorldCoordinates(){
    using namespace voxelcraft;
    Mesh negative;
    MeshVertex a{};a.x=1.0f;a.y=2.0f;a.z=3.0f;a.r=17;a.g=23;a.b=31;a.a=255;a.u=0.25f;a.v=0.75f;
    MeshVertex b=a;b.x=3.0f;b.z=4.0f;
    negative.vertices={a,b};negative.quadCount=0;
    Mesh positive;
    MeshVertex c{};c.x=1.5f;c.y=5.0f;c.z=2.5f;c.r=91;c.u=0.5f;c.v=0.125f;
    positive.vertices={c};
    Mesh empty;
    std::map<ChunkPos,Mesh> chunks;
    chunks.emplace(ChunkPos{-1,3},negative);
    chunks.emplace(ChunkPos{2,-1},positive);
    chunks.emplace(ChunkPos{0,0},empty);

    const CombinedChunkMesh combined=ChunkMeshBatcher::build(chunks);
    CHECK(combined.vertices.size()==3);
    CHECK(combined.ranges.size()==2);
    const auto left=combined.ranges.find({-1,3});
    const auto right=combined.ranges.find({2,-1});
    CHECK(left!=combined.ranges.end()&&left->second.firstVertex==0&&left->second.vertexCount==2);
    CHECK(right!=combined.ranges.end()&&right->second.firstVertex==2&&right->second.vertexCount==1);
    CHECK(combined.vertices[0].x==-15.0f&&combined.vertices[0].z==51.0f);
    CHECK(combined.vertices[1].x==-13.0f&&combined.vertices[1].z==52.0f);
    CHECK(combined.vertices[2].x==33.5f&&combined.vertices[2].z==-13.5f);
    CHECK(combined.vertices[0].r==17&&combined.vertices[0].u==0.25f&&combined.vertices[0].v==0.75f);
    CHECK(combined.vertices[2].r==91&&combined.vertices[2].u==0.5f&&combined.vertices[2].v==0.125f);
}
void testChunkUnloadPreservesPlayerEdits(){
    using namespace voxelcraft;
    ChunkManager world(4,2);
    CHECK(world.createChunk({0,0})!=nullptr);
    CHECK(world.createChunk({1,0})!=nullptr);
    world.takeDirtyChunks();
    CHECK(world.setBlock(15,2,0,kStone));
    CHECK(world.findChunk({0,0})->hasPlayerEdits());
    CHECK(!world.unloadChunk({0,0}));
    CHECK(world.unloadChunk({1,0}));
    CHECK(world.findChunk({1,0})==nullptr);
    CHECK(world.findChunk({0,0})!=nullptr);
    const auto dirty=world.takeDirtyChunks();
    bool own=false,removed=false;
    for(const auto& p:dirty){if(p==ChunkPos{0,0})own=true;if(p==ChunkPos{1,0})removed=true;}
    CHECK(own&&removed);
}
void testTerrainGenerationAndStreaming(){
    using namespace voxelcraft;
    constexpr std::uint32_t seed=0xC0FFEEU;
    ChunkManager world(16,4);
    ChunkStreamer streamer(1);
    CHECK(streamer.renderDistance()==1);
    streamer.setRenderDistance(0);CHECK(streamer.renderDistance()==1);
    streamer.setRenderDistance(9);CHECK(streamer.renderDistance()==4);
    streamer.setRenderDistance(1);

    ChunkStreamUpdate update{};
    for(int i=0;i<4;++i) update=streamer.update(world,0.5f,0.5f,seed,3);
    CHECK(world.loadedChunkCount()==9);
    CHECK(update.pending==0);
    CHECK(!update.capacityBlocked);
    const int height=TerrainGenerator::surfaceHeight(0,0,seed);
    CHECK(height>=4&&height<=40);
    CHECK(TerrainGenerator::surfaceHeight(0,0,seed)==height);
    CHECK(world.getBlock(0,height,0)==kGrass);
    CHECK(world.getBlock(0,height-1,0)==kDirt);
    CHECK(!world.findChunk({0,0})->hasPlayerEdits());

    ChunkManager repeatA(2,4),repeatB(2,4);
    Chunk* chunkA=repeatA.createChunk({-1,-1});
    Chunk* chunkB=repeatB.createChunk({-1,-1});
    CHECK(chunkA!=nullptr&&chunkB!=nullptr);
    TerrainGenerator::populate(*chunkA,seed);
    TerrainGenerator::populate(*chunkB,seed);
    for(int z=0;z<16;++z)for(int x=0;x<16;++x)
        for(int y=0;y<32;++y)CHECK(chunkA->getLocal(x,y,z)==chunkB->getLocal(x,y,z));

    CHECK(world.setBlock(1,50,1,kGlowstone));
    const auto moved=streamer.update(world,160.5f,0.5f,seed,16);
    CHECK(moved.loaded==9);
    CHECK(moved.pending==0);
    CHECK(moved.retainedEdited>=1);
    CHECK(world.findChunk({0,0})!=nullptr);
    CHECK(world.findChunk({0,0})->hasPlayerEdits());
    CHECK(world.getBlock(1,50,1)==kGlowstone);
    CHECK(world.findChunk({0,1})==nullptr); // old unedited generated chunk was evicted
    CHECK(world.loadedChunkCount()<=world.maxChunks());

    ChunkManager limited(2,4);
    ChunkStreamer limitedStreamer(1);
    const auto limitedUpdate=limitedStreamer.update(limited,0.5f,0.5f,seed,16);
    CHECK(limitedUpdate.loaded==2);
    CHECK(limitedUpdate.pending==7);
    CHECK(limitedUpdate.capacityBlocked);
    CHECK(limited.loadedChunkCount()==2);
}
void testDesertWellGeneration(){
 using namespace voxelcraft;
 constexpr std::uint32_t seed=0xC0FFEEU;
 constexpr int worldX=51,worldZ=119,baseY=5;
 CHECK(TerrainGenerator::biomeAt(worldX,worldZ,seed)==Biome::Desert);
 Chunk well({3,7},4);
 TerrainGenerator::populate(well,seed);
 const int centerX=worldX-48,centerZ=worldZ-112;
 CHECK(well.getLocal(centerX,baseY+2,centerZ)==kWater);
 for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
  const BlockId expected=(std::abs(dx)==2||std::abs(dz)==2)?kSand:kWater;
  CHECK(well.getLocal(centerX+dx,baseY+2,centerZ+dz)==expected);
 }
 for(int dz:{-2,2})for(int dx:{-2,2})
  for(int y=baseY+2;y<=baseY+4;++y)
   CHECK(well.getLocal(centerX+dx,y,centerZ+dz)==kSand);
 for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx)
  if(std::abs(dx)==2||std::abs(dz)==2)
   CHECK(well.getLocal(centerX+dx,baseY+5,centerZ+dz)==kSand);
}
void testChunkStoreRoundTripAndCorruption(){
    using namespace voxelcraft;
    const auto root=std::filesystem::temp_directory_path()/"voxelcraft-chunkstore-test";
    const auto path=ChunkStore::pathFor(root,{-2,3});
    std::error_code ignored;
    std::filesystem::remove_all(root,ignored);

    Chunk source({-2,3},4);
    source.setLocal(1,7,2,kGlowstone);
    source.section(0)->setSkyLight(1,7,2,11);
    source.section(0)->setBlockLight(1,7,2,13);
    source.markPlayerModified();
    std::string error;
    CHECK(ChunkStore::save(source,path,&error));
    CHECK(error.empty());
    CHECK(ChunkStore::exists(root,{-2,3}));

    Chunk loaded({-2,3},4);
    CHECK(ChunkStore::load(loaded,path,&error));
    CHECK(loaded.getLocal(1,7,2)==kGlowstone);
    CHECK(loaded.section(0)->skyLight(1,7,2)==11);
    CHECK(loaded.section(0)->blockLight(1,7,2)==13);
    CHECK(loaded.hasPlayerEdits());
    CHECK(!loaded.persistenceDirty());

    {
        std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);
        file.seekg(28);char value=0;file.read(&value,1);
        value=static_cast<char>(value^0x40);
        file.seekp(28);file.write(&value,1);
    }
    loaded.setLocal(1,7,2,kDirt);
    CHECK(!ChunkStore::load(loaded,path,&error));
    CHECK(loaded.getLocal(1,7,2)==kDirt); // failed load must be transactional
    CHECK(!error.empty());
    std::filesystem::remove_all(root,ignored);
}
void testStreamingPersistsEditsAcrossEviction(){
    using namespace voxelcraft;
    const auto root=std::filesystem::temp_directory_path()/"voxelcraft-stream-persistence";
    std::error_code ignored;
    std::filesystem::remove_all(root,ignored);

    ChunkManager world(32,4);
    ChunkStreamer streamer(1,root);
    for(int i=0;i<4;++i) streamer.update(world,0.5f,0.5f,0x13572468U,3,3);
    CHECK(world.loadedChunkCount()==9);
    CHECK(world.setBlock(2,60,2,kGlowstone));
    CHECK(world.findChunk({0,0})->persistenceDirty());

    const ChunkStreamUpdate moved=streamer.update(world,160.5f,0.5f,0x13572468U,16,16);
    CHECK(moved.unloaded>=9);
    CHECK(ChunkStore::exists(root,{0,0}));
    CHECK(world.findChunk({0,0})==nullptr);
    CHECK(!moved.persistenceFailed);

    for(int i=0;i<4;++i) streamer.update(world,0.5f,0.5f,0x13572468U,16,16);
    CHECK(world.findChunk({0,0})!=nullptr);
    CHECK(world.getBlock(2,60,2)==kGlowstone);
    CHECK(world.findChunk({0,0})->hasPlayerEdits());
    CHECK(!world.findChunk({0,0})->persistenceDirty());
    std::filesystem::remove_all(root,ignored);
}

void settleLighting(voxelcraft::ChunkManager& world,voxelcraft::LightingEngine& lighting){
 for(int i=0;i<20000;++i){lighting.step(world,8192);if(!lighting.busy())return;}CHECK(false);
}
void testIncrementalLightingAndEditInvalidation(){
 using namespace voxelcraft;ChunkManager world(4,2);CHECK(world.createChunk({0,0})!=nullptr);
 CHECK(world.setBlock(0,31,0,kStone));LightingEngine lighting;CHECK(lighting.step(world,1)<=1);CHECK(lighting.busy());
 settleLighting(world,lighting);CHECK(lighting.takeCompleted());
 CHECK(world.getSkyLight(1,31,1)==15);CHECK(world.getSkyLight(0,31,0)==0);CHECK(world.getSkyLight(0,30,0)<15);
 CHECK(world.findChunk({0,0})->section(1)->skyLights().nonZeroCount()>0);
 CHECK(world.setBlock(0,31,0,kAir));settleLighting(world,lighting);
 CHECK(world.getSkyLight(0,30,0)==15);CHECK(world.getSkyLight(0,31,0)==15);
 CHECK(world.setBlock(8,8,8,kGlowstone));settleLighting(world,lighting);
 CHECK(world.getBlockLight(8,8,8)==15);CHECK(world.getBlockLight(9,8,8)==14);
 CHECK(world.findChunk({0,0})->section(0)->blockLights().nonZeroCount()>0);
 CHECK(world.setBlock(8,8,8,kAir));settleLighting(world,lighting);
 CHECK(world.getBlockLight(8,8,8)==0);CHECK(world.getBlockLight(9,8,8)==0);
 CHECK(world.findChunk({0,0})->section(0)->blockLights().nonZeroCount()==0);
}
void testLightingAcrossChunkBoundary(){
 using namespace voxelcraft;ChunkManager world(4,2);CHECK(world.createChunk({0,0})!=nullptr);CHECK(world.createChunk({1,0})!=nullptr);
 CHECK(world.setBlock(15,8,8,kGlowstone));LightingEngine lighting;settleLighting(world,lighting);
 CHECK(world.getBlockLight(15,8,8)==15);CHECK(world.getBlockLight(16,8,8)==14);CHECK(world.getBlockLight(17,8,8)==13);
 CHECK(world.setBlock(15,8,8,kAir));settleLighting(world,lighting);CHECK(world.getBlockLight(16,8,8)==0);
}
void testInventoryAndHotbar(){
 using namespace voxelcraft;Inventory inv;inv.seedSandboxKit();
 const ItemId stone=itemId("minecraft:stone"),grass=itemId("minecraft:grass_block"),glass=itemId("minecraft:glass");
 CHECK(inv.selected().item==stone&&inv.selected().count==64);CHECK(inv.consumeSelected());CHECK(inv.selected().count==63);
 CHECK(inv.add(stone,1));CHECK(inv.selected().count==64);CHECK(inv.selectHotbar(2));
 CHECK(inv.selected().item==grass&&inv.selected().count==64);CHECK(inv.add(glass,65));
 CHECK(inv.slot(5).item==glass&&inv.slot(5).count==64);CHECK(inv.slot(6).item==glass&&inv.slot(6).count==1);
 CHECK(!inv.selectHotbar(9));inv.cycleHotbar(1);CHECK(inv.selectedSlot()==3);
 CHECK(inv.add(itemId("minecraft:diamond_sword"),1));
 CHECK(inv.countOf(itemId("minecraft:diamond_sword"))==1);
 CHECK(!inv.add(itemId("minecraft:diamond_sword"),64)); // max stack size is one
 Inventory full;
 for(std::size_t i=0;i<kInventorySlots;++i)CHECK(full.restoreSlot(i,stone,64));
 CHECK(!full.add(itemId("minecraft:apple"),1));
 CHECK(full.slot(35).count==64);
}
void testWorldGenerationFeaturesAndDeterminism(){
 using namespace voxelcraft;
 constexpr std::uint32_t seed=0xC0FFEEU;
 std::size_t logs=0,water=0,ore=0,caveAir=0;
 for(int cz=-2;cz<=2;++cz)for(int cx=-2;cx<=2;++cx){
  Chunk a({cx,cz},4),b({cx,cz},4);TerrainGenerator::populate(a,seed);TerrainGenerator::populate(b,seed);
  for(int z=0;z<16;++z)for(int x=0;x<16;++x)for(int y=0;y<64;++y){
   const BlockId id=a.getLocal(x,y,z);CHECK(id==b.getLocal(x,y,z));
   if(id==kOakLog)++logs;
   if(id==kWater)++water;
   if(id==kCoalOre)++ore;
   const int wx=cx*16+x,wz=cz*16+z;
   const int top=TerrainGenerator::surfaceHeight(wx,wz,seed);
   if(y>=5&&y<top-4&&id==kAir)++caveAir;
  }
 }
 CHECK(logs>0);CHECK(water>0);CHECK(ore>0);CHECK(caveAir>0);
 CHECK(TerrainGenerator::biomeAt(0,0,seed)==Biome::Plains);
 CHECK(TerrainGenerator::biomeAt(64,64,seed)==Biome::Desert);
 CHECK(TerrainGenerator::biomeAt(-80,-80,seed)==Biome::Forest);
 CHECK(TerrainGenerator::biomeAt(-176,0,seed)==Biome::Snowy);
 CHECK(BlockRegistry::defaults().get(kSnow).solid);
 CHECK(BlockRegistry::defaults().get(kCactus).solid);
 CHECK(BlockRegistry::defaults().get(kSpruceLeaves).layer==RenderLayer::Cutout);
 CHECK(blockForItem(itemId("minecraft:snow_block"))==kSnow);
 CHECK(blockForItem(itemId("minecraft:cactus"))==kCactus);
 CHECK(itemForBlock(kSpruceLog)==itemId("minecraft:spruce_log"));
 std::size_t cactusBlocks=0,spruceTrunks=0,spruceFoliage=0;
 auto countBiomeBlocks=[&](int centerX,int centerZ,int radius){
  std::size_t cactus=0,logs=0,leaves=0;
  for(int cz=centerZ-radius;cz<=centerZ+radius;++cz)for(int cx=centerX-radius;cx<=centerX+radius;++cx){
   Chunk chunk({cx,cz},4);TerrainGenerator::populate(chunk,seed);
   for(int z=0;z<16;++z)for(int x=0;x<16;++x)for(int y=0;y<64;++y){
    const BlockId id=chunk.getLocal(x,y,z);
    if(id==kCactus)++cactus;
    if(id==kSpruceLog)++logs;
    if(id==kSpruceLeaves)++leaves;
   }
  }
  return std::array<std::size_t,3>{{cactus,logs,leaves}};
 };
 const auto desertBlocks=countBiomeBlocks(4,4,2);
 cactusBlocks=desertBlocks[0];
 const auto snowyBlocks=countBiomeBlocks(-11,0,2);
 spruceTrunks=snowyBlocks[1];spruceFoliage=snowyBlocks[2];
 CHECK(cactusBlocks>=6);
 CHECK(spruceTrunks>=5);
 CHECK(spruceFoliage>=20);
 // The oak at world X=-161 has leaves crossing the -160 chunk seam.
 CHECK(TerrainGenerator::biomeAt(-161,-21,seed)==Biome::Forest);
 CHECK(TerrainGenerator::surfaceHeight(-161,-21,seed)==17);
 Chunk west({-11,-2},4),east({-10,-2},4);
 TerrainGenerator::populate(west,seed);TerrainGenerator::populate(east,seed);
 CHECK(west.getLocal(15,18,11)==kOakLog);
 CHECK(west.getLocal(15,21,11)==kOakLog);
 CHECK(east.getLocal(0,21,11)==kOakLeaves);
}
void testCraftingRecipes(){
 using namespace voxelcraft;
 Inventory inv;CHECK(inv.add(itemId("minecraft:oak_log"),3));
 CHECK(CraftingSystem::craft(inv,CraftRecipe::OakPlanks));
 CHECK(inv.countOf(itemId("minecraft:oak_log"))==2);CHECK(inv.countOf(itemId("minecraft:oak_planks"))==4);
 CHECK(CraftingSystem::craft(inv,CraftRecipe::Sticks));
 CHECK(inv.countOf(itemId("minecraft:oak_planks"))==2);CHECK(inv.countOf(itemId("minecraft:stick"))==4);
 CHECK(CraftingSystem::craft(inv,CraftRecipe::Sticks));CHECK(inv.countOf(itemId("minecraft:stick"))==8);
 CHECK(!CraftingSystem::craft(inv,CraftRecipe::Sticks));
}
void testSurvivalHealthHungerAndFood(){
 using namespace voxelcraft;
 Inventory inv;SurvivalState state;
 CHECK(inv.add(itemId("minecraft:apple"),2));state.hunger=15;
 CHECK(SurvivalSystem::eatApple(state,inv));CHECK(state.hunger==19);CHECK(inv.countOf(itemId("minecraft:apple"))==1);
 state.hungerTimer=27.0f;SurvivalSystem::update(state,1.0f,true);CHECK(state.hunger==18);
 state.health=18;state.healthTimer=7.0f;SurvivalSystem::update(state,1.0f,false);CHECK(state.health==19);
 SurvivalSystem::damage(state,7);CHECK(state.health==12);
 state.hunger=0;state.healthTimer=3.0f;SurvivalSystem::update(state,1.0f,false);CHECK(state.health==11);
 state.health=1;SurvivalSystem::damage(state,5);CHECK(!state.alive());
 SurvivalSystem::respawn(state);CHECK(state.alive()&&state.health==20&&state.hunger==20);
 state.creative=true;SurvivalSystem::damage(state,100);CHECK(state.health==20);
}
void testPlayerStoreRoundTripAndCorruption(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store.vxp";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 PlayerState player;player.x=-12.5f;player.y=19.25f;player.z=44.75f;
 Inventory inv;CHECK(inv.add(itemId("minecraft:oak_planks"),37));CHECK(inv.add(itemId("minecraft:apple"),3));CHECK(inv.add(itemId("minecraft:diamond_sword"),1));CHECK(inv.selectHotbar(4));
 SurvivalState state;state.health=13;state.hunger=7;state.creative=true;
 std::string error;CHECK(PlayerStore::save(path,player,inv,state,&error));CHECK(error.empty());
 PlayerState loaded;Inventory loadedInv;SurvivalState loadedState;
 CHECK(PlayerStore::load(path,loaded,loadedInv,loadedState,&error));
 CHECK(loaded.x==player.x&&loaded.y==player.y&&loaded.z==player.z);
 CHECK(loadedInv.countOf(itemId("minecraft:oak_planks"))==37&&loadedInv.countOf(itemId("minecraft:apple"))==3);
 CHECK(loadedInv.countOf(itemId("minecraft:diamond_sword"))==1);
 CHECK(loadedInv.selectedSlot()==4);CHECK(loadedState.health==13&&loadedState.hunger==7&&loadedState.creative);
 {std::fstream f(path,std::ios::binary|std::ios::in|std::ios::out);f.seekp(22);char v=0;f.write(&v,1);}
 CHECK(!PlayerStore::load(path,loaded,loadedInv,loadedState,&error));
 CHECK(loadedInv.countOf(itemId("minecraft:oak_planks"))==37);
 std::filesystem::remove(path,ignored);
}


void testPassiveAnimalSpawningAndWander(){
 using namespace voxelcraft;
 ChunkManager world(64,4);
 for(int z=0;z<8;++z)for(int x=0;x<8;++x){
  Chunk* c=world.createChunk({x,z});CHECK(c!=nullptr);TerrainGenerator::populate(*c,0xC0FFEEU);
 }
 EntityManager entities;
 entities.update(world,0.016f);
 CHECK(entities.size()>0);CHECK(entities.size()<=24);
 for(int i=0;i<600;++i)entities.update(world,0.05f);
 for(const auto& animal:entities.animals()){
  CHECK(std::isfinite(animal.x)&&std::isfinite(animal.y)&&std::isfinite(animal.z));
  CHECK(animal.y>=1.0f);
 }
 CHECK(world.unloadChunk({0,0},true));
 entities.update(world,0.016f);
 for(const auto& animal:entities.animals()){
  const int x=static_cast<int>(std::floor(animal.x)),z=static_cast<int>(std::floor(animal.z));
  CHECK(world.findChunk({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)})!=nullptr);
 }
}

void testTextureAtlasPackingAndUvMapping(){
    using namespace voxelcraft;
    RgbaImage red;red.width=red.height=16;red.pixels.resize(16U*16U*4U);
    RgbaImage blue=red;
    for(std::size_t i=0;i<red.pixels.size();i+=4){
        red.pixels[i]=255;red.pixels[i+1]=0;red.pixels[i+2]=0;red.pixels[i+3]=255;
        blue.pixels[i]=0;blue.pixels[i+1]=0;blue.pixels[i+2]=255;blue.pixels[i+3]=255;
    }
    TextureAtlas atlas;
    std::string error;
    CHECK(atlas.build({{1,red},{2,blue}},1024,1,&error));
    CHECK(error.empty());
    CHECK(atlas.valid());
    CHECK(atlas.width()==atlas.height());
    CHECK(atlas.width()<=1024);
    CHECK(atlas.byteSize()==static_cast<std::size_t>(atlas.width())*atlas.height()*4U);
    const TextureUv a=atlas.uvRect(1),b=atlas.uvRect(2);
    CHECK(a.u0<a.u1&&a.v0<a.v1);
    CHECK(b.u0<b.u1&&b.v0<b.v1);
    CHECK(a.u0!=b.u0||a.v0!=b.v0);
    CHECK(a.u0>=0.0f&&a.u1<=1.0f&&b.u0>=0.0f&&b.u1<=1.0f);
    const auto single=[](int x,int y,int z){return x==0&&y==0&&z==0?kStone:kAir;};
    const TextureUvSampler sampler=[&atlas](std::uint16_t id){return atlas.uvRect(id);};
    const Mesh mesh=GreedyMesher::build(single,BlockRegistry::defaults(),sampler);
    CHECK(mesh.quadCount==6);
    for(const auto& vertex:mesh.vertices)
        CHECK(vertex.u>=a.u0&&vertex.u<=a.u1&&vertex.v>=a.v0&&vertex.v<=a.v1);

    const auto pair=[](int x,int y,int z){return (x==0||x==1)&&y==0&&z==0?kStone:kAir;};
    const Mesh merged=GreedyMesher::build(pair,BlockRegistry::defaults(),sampler);
    float minU=1.0f,maxU=0.0f;
    for(const auto& vertex:merged.vertices){minU=std::min(minU,vertex.u);maxU=std::max(maxU,vertex.u);}
    const float oneBlockSpan=(a.u1-a.u0)/16.0f;
    CHECK(maxU-minU>oneBlockSpan*1.5f); // a two-block greedy face repeats the tile twice
}
void testBiomeBlocksRemainMineablePlaceableAndPersistent(){
 using namespace voxelcraft;
 const auto root=std::filesystem::temp_directory_path()/"voxelcraft-biome-blocks.vxw";
 std::error_code ignored;std::filesystem::remove(root,ignored);
 CHECK(blockForItem(itemId("minecraft:snow_block"))==kSnow);
 CHECK(blockForItem(itemId("minecraft:cactus"))==kCactus);
 CHECK(blockForItem(itemId("minecraft:spruce_log"))==kSpruceLog);
 CHECK(blockForItem(itemId("minecraft:spruce_leaves"))==kSpruceLeaves);
 CHECK(itemForBlock(kSnow)==itemId("minecraft:snow_block"));
 CHECK(itemForBlock(kCactus)==itemId("minecraft:cactus"));
 ChunkManager world(8,4);
 CHECK(world.setBlock(0,0,0,kStone));
 CHECK(world.setBlock(1,1,0,kCactus));
 CHECK(world.setBlock(2,1,0,kSnow));
 CHECK(world.setBlock(3,1,0,kSpruceLog));
 CHECK(world.setBlock(4,1,0,kSpruceLeaves));
 CHECK(world.getBlock(1,1,0)==kCactus);
 CHECK(world.getBlock(2,1,0)==kSnow);
 MiningSystem mining;RaycastHit cactus{};cactus.hit=true;cactus.block=kCactus;cactus.x=1;cactus.y=1;cactus.z=0;
 MiningResult result{};
 for(int i=0;i<10&&!result.completed;++i)result=mining.update(cactus,0.1f,false,ToolType::None);
 CHECK(result.completed&&result.shouldDrop);
 Inventory inventory;CHECK(inventory.add(itemForBlock(kCactus),1));
 const BlockId placed=blockForItem(inventory.selected().item);
 CHECK(placed==kCactus);
 CHECK(world.setBlock(5,1,0,placed));
 std::string error;CHECK(WorldStore::save(world,root,&error));CHECK(error.empty());
 ChunkManager loaded(8,1);CHECK(WorldStore::load(loaded,root,&error));CHECK(error.empty());
 CHECK(loaded.getBlock(1,1,0)==kCactus);
 CHECK(loaded.getBlock(2,1,0)==kSnow);
 CHECK(loaded.getBlock(3,1,0)==kSpruceLog);
 CHECK(loaded.getBlock(4,1,0)==kSpruceLeaves);
 CHECK(loaded.getBlock(5,1,0)==kCactus);
 std::filesystem::remove(root,ignored);
}
void testWorldSaveLoadAndCorruption(){
    using namespace voxelcraft;
    const auto path=std::filesystem::temp_directory_path()/"voxelcraft-worldstore-test.vxw";
    std::error_code ignored;std::filesystem::remove(path,ignored);
    ChunkManager source(8,2);source.setBlock(-1,4,2,kGlowstone);
    source.findChunk({-1,0})->section(0)->setSkyLight(15,4,2,9);
    source.findChunk({-1,0})->section(0)->setBlockLight(15,4,2,12);
    std::string error;CHECK(WorldStore::save(source,path,&error));CHECK(error.empty());
    ChunkManager loaded(8,1);loaded.setBlock(100,1,100,kDirt);
    CHECK(WorldStore::load(loaded,path,&error));CHECK(loaded.sectionCount()==2);
    CHECK(loaded.loadedChunkCount()==1);CHECK(loaded.getBlock(-1,4,2)==kGlowstone);
    CHECK(loaded.getBlock(100,1,100)==kAir);
    const auto* sec=loaded.findChunk({-1,0})->section(0);
    CHECK(sec->skyLight(15,4,2)==9);CHECK(sec->blockLight(15,4,2)==12);
    loaded.setBlock(-1,4,2,kDirt);
    {
        std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);
        file.seekg(24);char value=0;file.read(&value,1);value=static_cast<char>(value^0x01);
        file.seekp(24);file.write(&value,1);
    }
    CHECK(!WorldStore::load(loaded,path,&error));CHECK(!error.empty());
    CHECK(loaded.getBlock(-1,4,2)==kDirt);
    std::filesystem::remove(path,ignored);
}
}
int main(){
    testVanillaItemRegistry();
    testBlockInteractionDefinitions();testMiningProgressAndToolRules();testNibbleStorage();testItemInventoryStackRules();testChunkSections();testNegativeCoordinates();testWorldAndDirtyBoundaries();
    testChunkLimit();testEmptyAndSingleBlockMeshes();testGreedyMesherSkipsNeighbourSamplesForAir();testGreedyMesherAppendMatchesBuild();testGreedySolidSection();testGreedyAdjacentBlocks();
    testSectionBoundarySampling();testTransparentBlockFaces();testPlayerGravityAndFloorCollision();
    testPlayerWallCollision();testBlockRaycast();testChunkMesherNeighbourAndSectionBoundaries();testChunkMesherCachedBordersMatchWorldSampling();testChunkMeshBatcherWorldCoordinates();testChunkUnloadPreservesPlayerEdits();testTerrainGenerationAndStreaming();testDesertWellGeneration();testChunkStoreRoundTripAndCorruption();testStreamingPersistsEditsAcrossEviction();testIncrementalLightingAndEditInvalidation();testLightingAcrossChunkBoundary();testInventoryAndHotbar();testWorldGenerationFeaturesAndDeterminism();testCraftingRecipes();testSurvivalHealthHungerAndFood();testPlayerStoreRoundTripAndCorruption();testPassiveAnimalSpawningAndWander();testTextureAtlasPackingAndUvMapping();testBiomeBlocksRemainMineablePlaceableAndPersistent();testWorldSaveLoadAndCorruption();
    if(failures){std::cerr<<failures<<" assertion(s) failed\n";return EXIT_FAILURE;}
    std::cout<<"All VoxelCraft core test groups passed\n";return EXIT_SUCCESS;
}
