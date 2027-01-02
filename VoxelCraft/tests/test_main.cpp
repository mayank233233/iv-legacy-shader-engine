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
#include "voxelcraft/entity_store.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <limits>
#include <vector>
#include <cstring>
#include <chrono>
#include <thread>

namespace {
int failures=0;
void check(bool condition,const char* expression,int line){
    if(!condition){++failures;std::cerr<<"FAIL line "<<line<<": "<<expression<<"\n";}
}
#define CHECK(x) check((x),#x,__LINE__)
voxelcraft::ChunkStreamUpdate pumpUntilSettled(
    voxelcraft::ChunkStreamer& streamer, voxelcraft::ChunkManager& world,
    float x, float z, std::uint32_t seed,
    std::size_t maxNewChunks=16, std::size_t maxSaves=16) {
    voxelcraft::ChunkStreamUpdate update{};
    for (int attempt=0; attempt<10000; ++attempt) {
        update=streamer.update(world,x,z,seed,maxNewChunks,maxSaves);
        if (update.pending==0) return update;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(update.pending==0);
    return update;
}
void put16(std::vector<std::uint8_t>& b,std::uint16_t v){b.push_back(static_cast<std::uint8_t>(v));b.push_back(static_cast<std::uint8_t>(v>>8U));}
void put32(std::vector<std::uint8_t>& b,std::uint32_t v){for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(v>>(8U*i)));}
void putFloat(std::vector<std::uint8_t>& b,float v){std::uint32_t bits=0;std::memcpy(&bits,&v,sizeof(bits));put32(b,bits);}
std::uint32_t testCrc32(const std::uint8_t* p,std::size_t n){std::uint32_t c=0xffffffffU;for(std::size_t i=0;i<n;++i){c^=p[i];for(int j=0;j<8;++j)c=(c&1U)?((c>>1U)^0xedb88320U):(c>>1U);}return ~c;}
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
    CHECK(items.get(bow).hasFlag(ItemWeapon));
    const ItemId crossbow=items.find("minecraft:crossbow");
    CHECK(crossbow!=kInvalidItem&&items.get(crossbow).hasFlag(ItemWeapon));
    const ItemId fishingRod=items.find("minecraft:fishing_rod");
    CHECK(fishingRod!=kInvalidItem&&items.get(fishingRod).hasFlag(ItemTool));
    CHECK(items.get(fishingRod).maxDamage==64);
 CHECK(items.attackDamage(items.find("minecraft:wooden_sword"))==4);
 CHECK(items.attackDamage(items.find("minecraft:stone_sword"))==5);
 CHECK(items.attackDamage(items.find("minecraft:iron_sword"))==6);
 CHECK(items.attackDamage(items.find("minecraft:diamond_sword"))==7);
 CHECK(items.attackDamage(items.find("minecraft:netherite_sword"))==8);
 CHECK(items.attackDamage(items.find("minecraft:diamond_axe"))==9);
 CHECK(items.attackDamage(items.find("minecraft:trident"))==9);
 CHECK(items.attackDamage(items.find("minecraft:apple"))==1);
 const auto swordProfile=items.combatProfile(items.find("minecraft:wooden_sword"));
 CHECK(swordProfile.damage==4&&swordProfile.attackInterval==0.625f);
 CHECK(swordProfile.reach==3.0f&&swordProfile.knockback==3.0f);
 const auto axeProfile=items.combatProfile(items.find("minecraft:diamond_axe"));
 CHECK(axeProfile.damage==9&&axeProfile.attackInterval==1.0f&&axeProfile.knockback==3.6f);
 const auto tridentProfile=items.combatProfile(items.find("minecraft:trident"));
 CHECK(tridentProfile.damage==9&&tridentProfile.reach==3.5f);
 const auto maceProfile=items.combatProfile(items.find("minecraft:mace"));
 CHECK(maceProfile.damage==6&&maceProfile.knockback==4.0f);
 const auto appleProfile=items.combatProfile(apple);
 CHECK(appleProfile.damage==1&&appleProfile.attackInterval==0.5f);
 CHECK(items.miningSpeed(items.find("minecraft:wooden_pickaxe"))==2.0f);
 CHECK(items.miningSpeed(items.find("minecraft:stone_pickaxe"))==4.0f);
 CHECK(items.miningSpeed(items.find("minecraft:iron_pickaxe"))==6.0f);
 CHECK(items.miningSpeed(items.find("minecraft:diamond_pickaxe"))==8.0f);
 CHECK(items.miningSpeed(items.find("minecraft:netherite_pickaxe"))==9.0f);
 CHECK(items.miningSpeed(items.find("minecraft:golden_pickaxe"))==12.0f);
 CHECK(items.miningSpeed(items.find("minecraft:shears"))==15.0f);
 CHECK(items.miningSpeed(items.find("minecraft:apple"))==1.0f);
 CHECK(!items.get(items.find("minecraft:cod_bucket")).hasFlag(ItemFood));
 CHECK(!items.get(items.find("minecraft:pufferfish_bucket")).hasFlag(ItemFood));
 CHECK(!items.get(items.find("minecraft:salmon_bucket")).hasFlag(ItemFood));
 CHECK(!items.get(items.find("minecraft:tropical_fish_bucket")).hasFlag(ItemFood));
    CHECK(items.find("minecraft:not_a_real_item")==kInvalidItem);
    CHECK(items.get(kInvalidItem).id==kInvalidItem);
}
void testBlockItemMappingsAndDrops(){
 using namespace voxelcraft;
 CHECK(blockForItem(itemId("minecraft:stone"))==kStone);
 CHECK(blockForItem(itemId("minecraft:coal_ore"))==kCoalOre);
 CHECK(blockForItem(itemId("minecraft:water_bucket"))==kAir);
 CHECK(itemForBlock(kOakLog)==itemId("minecraft:oak_log"));
 CHECK(dropForBlock(kStone)==itemId("minecraft:cobblestone"));
 CHECK(dropForBlock(kGrass)==itemId("minecraft:dirt"));
 CHECK(dropForBlock(kCoalOre)==itemId("minecraft:coal"));
 CHECK(dropForBlock(kGlowstone)==itemId("minecraft:glowstone_dust"));
 CHECK(dropForBlock(kGlass)==kInvalidItem);
 CHECK(dropForBlock(kOakLeaves)==kInvalidItem);
 CHECK(dropForBlock(kWater)==kInvalidItem);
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
    MiningSystem woodTier,diamondTier;
    const MiningResult wood=woodTier.update(stone,0.1f,false,ToolType::Pickaxe,2.0f);
    const MiningResult diamond=diamondTier.update(stone,0.1f,false,ToolType::Pickaxe,8.0f);
    CHECK(diamond.progress>wood.progress*3.9f&&diamond.progress<wood.progress*4.1f);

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

    const ChunkStreamUpdate first=streamer.update(world,0.5f,0.5f,seed,1);
    CHECK(first.pending==9);
    CHECK(first.generationInFlight<=8);
    CHECK(first.generationQueued<=8);
    const ChunkStreamUpdate update=pumpUntilSettled(streamer,world,0.5f,0.5f,seed,3,3);
    CHECK(world.loadedChunkCount()==9);
    CHECK(update.pending==0);
    CHECK(!update.capacityBlocked);
    CHECK(update.generationInFlight==0);
    const int height=TerrainGenerator::surfaceHeight(0,0,seed);
    CHECK(height>=5&&height<=56);
    CHECK(TerrainGenerator::surfaceHeight(0,0,seed)==height);
    const BiomeKind biome=TerrainGenerator::biomeAt(0,0,seed);
    const BlockId expectedSurface=height<=10?kGravel:
        (biome==BiomeKind::Desert?kSand:
        (biome==BiomeKind::Snowy?kSnowBlock:
        (biome==BiomeKind::Mountains&&height>34?kStone:kGrass)));
    const BlockId expectedSubsurface=height<=10?kGravel:
        (biome==BiomeKind::Desert?kSand:
        ((biome==BiomeKind::Mountains&&height>34)?kStone:kDirt));
    CHECK(world.getBlock(0,height,0)==expectedSurface);
    CHECK(world.getBlock(0,height-1,0)==expectedSubsurface);
    CHECK(!world.findChunk({0,0})->hasPlayerEdits());

    Chunk repeatA({-1,-1},4),repeatB({-1,-1},4);
    TerrainGenerator::populate(repeatA,seed);
    TerrainGenerator::populate(repeatB,seed);
    for(int z=0;z<16;++z)for(int x=0;x<16;++x)
        for(int y=0;y<64;++y)CHECK(repeatA.getLocal(x,y,z)==repeatB.getLocal(x,y,z));

    CHECK(world.setBlock(1,50,1,kGlowstone));
    const ChunkStreamUpdate movedStart=streamer.update(world,160.5f,0.5f,seed,16);
    CHECK(movedStart.retainedEdited>=1);
    CHECK(world.findChunk({0,0})!=nullptr);
    CHECK(world.findChunk({0,0})->hasPlayerEdits());
    CHECK(world.getBlock(1,50,1)==kGlowstone);
    CHECK(world.findChunk({0,1})==nullptr);
    const ChunkStreamUpdate moved=pumpUntilSettled(streamer,world,160.5f,0.5f,seed,16,16);
    CHECK(moved.pending==0);
    CHECK(world.loadedChunkCount()<=world.maxChunks());
}void testAsyncChunkGenerationCancellationAndDeterminism(){
    using namespace voxelcraft;
    constexpr std::uint32_t seed=0x51A7E123U;
    ChunkManager world(32,4);
    ChunkStreamer streamer(1);
    const ChunkStreamUpdate initial=streamer.update(world,0.5f,0.5f,seed,1);
    CHECK(initial.pending==9);
    CHECK(initial.generationInFlight<=8);

    streamer.update(world,160.5f,0.5f,seed,1);
    const ChunkStreamUpdate settled=pumpUntilSettled(streamer,world,160.5f,0.5f,seed,16,16);
    CHECK(settled.pending==0);
    CHECK(world.loadedChunkCount()==9);
    CHECK(world.findChunk({0,0})==nullptr);

    Chunk reference({10,0},4);
    TerrainGenerator::populate(reference,seed);
    const Chunk* generated=world.findChunk({10,0});
    CHECK(generated!=nullptr);
    if(generated){
        for(int y=0;y<64;++y)for(int z=0;z<16;++z)for(int x=0;x<16;++x)
            CHECK(generated->getLocal(x,y,z)==reference.getLocal(x,y,z));
    }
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
    pumpUntilSettled(streamer,world,0.5f,0.5f,0x13572468U,16,16);
    CHECK(world.loadedChunkCount()==9);
    CHECK(world.setBlock(2,60,2,kGlowstone));
    CHECK(world.findChunk({0,0})->persistenceDirty());

    const ChunkStreamUpdate moved=streamer.update(world,160.5f,0.5f,0x13572468U,16,16);
    CHECK(moved.unloaded>=9);
    CHECK(ChunkStore::exists(root,{0,0}));
    CHECK(world.findChunk({0,0})==nullptr);
    CHECK(!moved.persistenceFailed);
    pumpUntilSettled(streamer,world,160.5f,0.5f,0x13572468U,16,16);

    pumpUntilSettled(streamer,world,0.5f,0.5f,0x13572468U,16,16);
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
 Inventory durable;const ItemId sword=itemId("minecraft:diamond_sword");
 CHECK(durable.restoreSlot(0,sword,1,100));CHECK(durable.selectHotbar(0));
 CHECK(durable.damageSelected(1460));CHECK(durable.slot(0).damage==1560);
 CHECK(durable.damageSelected(1));CHECK(durable.slot(0).empty());
 CHECK(!durable.damageSelected(1));CHECK(!durable.restoreSlot(1,sword,1,1562));
 CHECK(!durable.restoreSlot(1,sword,2,1));
 Inventory stacks;const ItemId apple=itemId("minecraft:apple");
 CHECK(stacks.restoreSlot(0,apple,10));CHECK(stacks.restoreSlot(1,apple,60));
 CHECK(stacks.moveOrMergeSlots(0,1));CHECK(stacks.slot(0).count==6&&stacks.slot(1).count==64);
 CHECK(stacks.splitStack(0,2));CHECK(stacks.slot(0).count==3&&stacks.slot(2).count==3);
 CHECK(stacks.moveOrMergeSlots(2,3));CHECK(stacks.slot(2).empty()&&stacks.slot(3).count==3);
 CHECK(stacks.restoreSlot(4,apple,1));CHECK(stacks.restoreSlot(5,stone,1));
 CHECK(stacks.moveOrMergeSlots(4,5));CHECK(stacks.slot(4).item==stone&&stacks.slot(5).item==apple);
 CHECK(!stacks.splitStack(4,6));
 CHECK(!stacks.moveOrMergeSlots(5,1)); // full destination stack cannot merge
 Inventory damaged;CHECK(damaged.restoreSlot(0,sword,1,10));CHECK(damaged.restoreSlot(1,sword,1,20));
 CHECK(damaged.moveOrMergeSlots(0,1));CHECK(damaged.slot(0).damage==20&&damaged.slot(1).damage==10);
}
void testInventoryCursorInteractions(){
 using namespace voxelcraft;
 const ItemId stone=itemId("minecraft:stone"),dirt=itemId("minecraft:dirt"),apple=itemId("minecraft:apple");
 Inventory inv;InventoryCursor cursor;
 CHECK(inv.restoreSlot(0,stone,64));
 CHECK(cursor.leftClick(inv,0));CHECK(inv.slot(0).empty());
 CHECK(cursor.held().item==stone&&cursor.held().count==64);
 CHECK(cursor.rightClick(inv,1));CHECK(inv.slot(1).count==1&&cursor.held().count==63);
 CHECK(cursor.rightClick(inv,1));CHECK(inv.slot(1).count==2&&cursor.held().count==62);
 CHECK(cursor.leftClick(inv,1));CHECK(inv.slot(1).count==64&&cursor.empty());
 CHECK(cursor.rightClick(inv,1));CHECK(cursor.held().count==32&&inv.slot(1).count==32);
 CHECK(cursor.leftClick(inv,2));CHECK(inv.slot(2).item==stone&&inv.slot(2).count==32&&cursor.empty());
 CHECK(cursor.leftClick(inv,2));CHECK(cursor.held().count==32&&inv.slot(2).empty());
 CHECK(inv.restoreSlot(3,dirt,7));CHECK(cursor.leftClick(inv,3));
 CHECK(cursor.held().item==dirt&&inv.slot(3).item==stone);
 CHECK(cursor.leftClick(inv,2));CHECK(inv.slot(2).item==dirt&&cursor.empty());
 CHECK(cursor.leftClick(inv,3));CHECK(cursor.held().item==stone);
 CHECK(cursor.leftClick(inv,2));CHECK(inv.slot(2).item==stone&&cursor.held().item==dirt);
 CHECK(cursor.returnToInventory(inv));CHECK(cursor.empty());
 CHECK(inv.countOf(stone)==64&&inv.countOf(dirt)==7);
 CHECK(inv.restoreSlot(4,apple,9));CHECK(cursor.rightClick(inv,4));
 CHECK(cursor.held().item==apple&&cursor.held().count==5&&inv.slot(4).count==4);
 Inventory full;for(std::size_t i=0;i<kInventorySlots;++i)CHECK(full.restoreSlot(i,stone,64));
 InventoryCursor blocked;CHECK(blocked.leftClick(full,0));
 CHECK(full.restoreSlot(0,apple,64));
 CHECK(!blocked.returnToInventory(full));CHECK(blocked.held().count==64);
 CHECK(!blocked.leftClick(full,kInventorySlots));
 const ItemId helmet=itemId("minecraft:iron_helmet");
 Inventory armor;InventoryCursor armorCursor;
 CHECK(armor.restoreSlot(0,helmet,1,17));CHECK(armorCursor.leftClick(armor,0));
 CHECK(armorCursor.clickEquipment(armor,EquipmentSlot::Head));
 CHECK(armorCursor.empty()&&armor.equipment(EquipmentSlot::Head).item==helmet);
 CHECK(armorCursor.clickEquipment(armor,EquipmentSlot::Head));
 CHECK(armorCursor.held().item==helmet&&armor.equipment(EquipmentSlot::Head).empty());
 CHECK(armorCursor.returnToInventory(armor)&&armor.countOf(helmet)==1);
 const ItemId sword=itemId("minecraft:iron_sword");
 Inventory tools;InventoryCursor toolCursor;
 CHECK(tools.restoreSlot(0,sword,1,37));CHECK(toolCursor.leftClick(tools,0));
 CHECK(toolCursor.returnToInventory(tools));
 CHECK(tools.slot(0).item==sword&&tools.slot(0).damage==37);
}
void testEquipmentSlotsAndArmor(){
 using namespace voxelcraft;
 const auto& items=ItemRegistry::defaults();
 const ItemId helmet=items.find("minecraft:diamond_helmet");
 const ItemId chest=items.find("minecraft:diamond_chestplate");
 const ItemId legs=items.find("minecraft:diamond_leggings");
 const ItemId boots=items.find("minecraft:diamond_boots");
 const ItemId shield=items.find("minecraft:shield");
 CHECK(items.equipmentSlotFor(helmet)==EquipmentSlot::Head);
 CHECK(items.equipmentSlotFor(chest)==EquipmentSlot::Chest);
 CHECK(items.equipmentSlotFor(legs)==EquipmentSlot::Legs);
 CHECK(items.equipmentSlotFor(boots)==EquipmentSlot::Feet);
 CHECK(items.equipmentSlotFor(items.find("minecraft:elytra"))==EquipmentSlot::Chest);
 CHECK(items.equipmentSlotFor(shield)==EquipmentSlot::Offhand);
 CHECK(items.equipmentSlotFor(items.find("minecraft:apple"))==EquipmentSlot::Invalid);
 Inventory inv;
 CHECK(inv.add(chest,1));CHECK(inv.equipFromSlot(0,EquipmentSlot::Chest));
 CHECK(inv.slot(0).empty()&&inv.equipment(EquipmentSlot::Chest).item==chest);
 CHECK(inv.armorPoints()==8);
 CHECK(!inv.equipFromSlot(0,EquipmentSlot::Chest));
 CHECK(inv.unequipToSlot(EquipmentSlot::Chest,5));
 CHECK(inv.slot(5).item==chest&&inv.armorPoints()==0);
 CHECK(!inv.unequipToSlot(EquipmentSlot::Chest,6));
 CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Head,helmet,1,12));
 CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Chest,chest,1,20));
 CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Legs,legs,1,30));
 CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Feet,boots,1,40));
 CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Offhand,shield,1,10));
 CHECK(inv.armorPoints()==20);
 CHECK(inv.armorToughness()==8.0f);
 CHECK(!inv.restoreEquipmentSlot(EquipmentSlot::Head,chest,1));
 CHECK(!inv.restoreEquipmentSlot(EquipmentSlot::Offhand,shield,2));
 CHECK(inv.damageEquipment(EquipmentSlot::Head,1));
 CHECK(inv.equipment(EquipmentSlot::Head).damage==13);
 CHECK(!inv.restoreEquipmentSlot(EquipmentSlot::Head,helmet,1,items.get(helmet).maxDamage));
 Inventory copper;
 CHECK(copper.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:copper_helmet"),1));
 CHECK(copper.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:copper_chestplate"),1));
 CHECK(copper.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:copper_leggings"),1));
 CHECK(copper.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:copper_boots"),1));
 CHECK(copper.armorPoints()==10&&copper.armorToughness()==0.0f);
 Inventory iron;
 CHECK(iron.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:iron_helmet"),1));
 CHECK(iron.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:iron_chestplate"),1));
 CHECK(iron.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:iron_leggings"),1));
 CHECK(iron.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:iron_boots"),1));
 CHECK(iron.armorPoints()==15&&iron.armorToughness()==0.0f);
 Inventory netherite;
 CHECK(netherite.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:netherite_helmet"),1));
 CHECK(netherite.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:netherite_chestplate"),1));
 CHECK(netherite.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:netherite_leggings"),1));
 CHECK(netherite.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:netherite_boots"),1));
 CHECK(netherite.armorPoints()==20&&netherite.armorToughness()==12.0f);
 Inventory leather;
 CHECK(leather.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:leather_helmet"),1));
 CHECK(leather.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:leather_chestplate"),1));
 CHECK(leather.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:leather_leggings"),1));
 CHECK(leather.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:leather_boots"),1));
 CHECK(leather.armorPoints()==7);
 Inventory gold;
 CHECK(gold.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:golden_helmet"),1));
 CHECK(gold.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:golden_chestplate"),1));
 CHECK(gold.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:golden_leggings"),1));
 CHECK(gold.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:golden_boots"),1));
 CHECK(gold.armorPoints()==11);
 Inventory chainmail;
 CHECK(chainmail.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:chainmail_helmet"),1));
 CHECK(chainmail.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:chainmail_chestplate"),1));
 CHECK(chainmail.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:chainmail_leggings"),1));
 CHECK(chainmail.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:chainmail_boots"),1));
 CHECK(chainmail.armorPoints()==12);
 CHECK(items.equipmentSlotFor(itemId("minecraft:turtle_helmet"))==EquipmentSlot::Head);
}
void testWorldGenerationFeaturesAndDeterminism(){
 using namespace voxelcraft;
 constexpr std::uint32_t seed=0xC0FFEEU;
 std::array<std::size_t,5> biomeCounts{};
 for(int z=-512;z<=512;z+=16)for(int x=-512;x<=512;x+=16)
  ++biomeCounts[static_cast<std::size_t>(TerrainGenerator::biomeAt(x,z,seed))];
 for(const auto count:biomeCounts)CHECK(count>0);
 CHECK(BlockRegistry::defaults().get(kGravel).id==kGravel);
 CHECK(BlockRegistry::defaults().get(kSnowBlock).id==kSnowBlock);
 CHECK(BlockRegistry::defaults().get(kIce).layer==RenderLayer::Translucent);
 CHECK(BlockRegistry::defaults().get(kSpruceLeaves).layer==RenderLayer::Cutout);
 CHECK(blockForItem(itemId("minecraft:iron_ore"))==kIronOre);
 CHECK(blockForItem(itemId("minecraft:copper_ore"))==kCopperOre);
 CHECK(dropForBlock(kIronOre)==itemId("minecraft:raw_iron"));
 CHECK(dropForBlock(kCopperOre)==itemId("minecraft:raw_copper"));
 std::size_t logs=0,spruceLogs=0,snow=0,ice=0,coalOre=0,ironOre=0,copperOre=0,caveAir=0;
 for(int cz=-2;cz<=2;++cz)for(int cx=-2;cx<=2;++cx){
  Chunk a({cx,cz},4),b({cx,cz},4);TerrainGenerator::populate(a,seed);TerrainGenerator::populate(b,seed);
  for(int z=0;z<16;++z)for(int x=0;x<16;++x)for(int y=0;y<64;++y){
   const BlockId id=a.getLocal(x,y,z);CHECK(id==b.getLocal(x,y,z));
   if(id==kOakLog)++logs;
   if(id==kSpruceLog)++spruceLogs;
   if(id==kSnowBlock)++snow;
   if(id==kIce)++ice;
   if(id==kCoalOre)++coalOre;
   if(id==kIronOre)++ironOre;
   if(id==kCopperOre)++copperOre;
   const int wx=cx*16+x,wz=cz*16+z;
   const int top=TerrainGenerator::surfaceHeight(wx,wz,seed);
   if(y>=5&&y<top-4&&id==kAir)++caveAir;
  }
 }
 CHECK(logs+spruceLogs>0);CHECK(snow>0);
 CHECK(coalOre>0);CHECK(ironOre>0);CHECK(copperOre>0);CHECK(caveAir>0);

 // Find a real deterministic desert-well anchor and verify the generated
 // basin, supports and roof in the chunk data (not just the biome metadata).
 const auto floorDivTest=[](std::int64_t v,std::int64_t d){
  const auto q=v/d;return q-((v%d)<0?1:0);
 };
 bool foundDesertWell=false;
 for(std::int64_t gz=-8;gz<=8&&!foundDesertWell;++gz){
  for(std::int64_t gx=-8;gx<=8&&!foundDesertWell;++gx){
   std::uint32_t h=seed^0xD35E2711U;
   h^=static_cast<std::uint32_t>(gx)*0x9E3779B9U;
   h^=static_cast<std::uint32_t>(gz)*0x85EBCA6BU;
   h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;h*=0x846CA68BU;h^=h>>16U;
   const std::int64_t wx=gx*96+static_cast<int>((h>>8U)%96U);
   const std::int64_t wz=gz*96+static_cast<int>((h>>16U)%96U);
   if(TerrainGenerator::biomeAt(static_cast<std::int32_t>(wx),static_cast<std::int32_t>(wz),seed)!=BiomeKind::Desert)continue;
   int low=64,high=0;bool desertFootprint=true;
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const auto sx=static_cast<std::int32_t>(wx+dx),sz=static_cast<std::int32_t>(wz+dz);
    if(TerrainGenerator::biomeAt(sx,sz,seed)!=BiomeKind::Desert){desertFootprint=false;continue;}
    const int ground=TerrainGenerator::surfaceHeight(sx,sz,seed);
    low=std::min(low,ground);high=std::max(high,ground);
   }
   if(!desertFootprint||high-low>1||high+6>=64)continue;
   const int baseY=high;
   const auto chunkX=floorDivTest(wx,16),chunkZ=floorDivTest(wz,16);
   Chunk wellChunk({static_cast<std::int32_t>(chunkX),static_cast<std::int32_t>(chunkZ)},4);
   TerrainGenerator::populate(wellChunk,seed);
   const int lx=static_cast<int>(wx-chunkX*16),lz=static_cast<int>(wz-chunkZ*16);
   CHECK(wellChunk.getLocal(lx,baseY+1,lz)==kSand);
   CHECK(wellChunk.getLocal(lx,baseY+2,lz)==kWater);
   CHECK(wellChunk.getLocal(lx,baseY+5,lz)==kAir);
   for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx){
    const auto sx=wx+dx,sz=wz+dz;
    const auto cx=floorDivTest(sx,16),cz=floorDivTest(sz,16);
    Chunk part({static_cast<std::int32_t>(cx),static_cast<std::int32_t>(cz)},4);
    TerrainGenerator::populate(part,seed);
    const int px=static_cast<int>(sx-cx*16),pz=static_cast<int>(sz-cz*16);
    if(std::abs(dx)==2||std::abs(dz)==2)CHECK(part.getLocal(px,baseY+5,pz)==kSand);else CHECK(part.getLocal(px,baseY+5,pz)==kAir);
    if(std::abs(dx)==2||std::abs(dz)==2)CHECK(part.getLocal(px,baseY+2,pz)==kSand);
    else CHECK(part.getLocal(px,baseY+2,pz)==kWater);
   }
   foundDesertWell=true;
  }
 }
 CHECK(foundDesertWell);
}
void testDesertCactusGeneration(){
 using namespace voxelcraft;
 constexpr std::uint32_t seed=0xC0FFEEU;
 const auto floorDivTest=[](std::int64_t v,std::int64_t d){
  const auto q=v/d;return q-((v%d)<0?1:0);
 };
 const auto hash2Test=[](std::int64_t x,std::int64_t z,std::uint32_t s){
  std::uint32_t h=s;
  h^=static_cast<std::uint32_t>(x)*0x9E3779B9U;
  h^=static_cast<std::uint32_t>(z)*0x85EBCA6BU;
  h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;h*=0x846CA68BU;h^=h>>16U;
  return h;
 };
 CHECK(BlockRegistry::defaults().get(kCactus).id==kCactus);
 CHECK(BlockRegistry::defaults().get(kCactus).solid);
 CHECK(blockForItem(itemId("minecraft:cactus"))==kCactus);
 CHECK(itemForBlock(kCactus)==itemId("minecraft:cactus"));
 CHECK(dropForBlock(kCactus)==itemId("minecraft:cactus"));
 bool found=false;
 for(std::int64_t gz=-256;gz<=256&&!found;++gz){
  for(std::int64_t gx=-256;gx<=256&&!found;++gx){
   const std::uint32_t h=hash2Test(gx,gz,seed^0xCAC70511U);
   if((h%3U)!=0U)continue;
   const std::int64_t x=gx*11+static_cast<int>((h>>8U)%11U);
   const std::int64_t z=gz*11+static_cast<int>((h>>16U)%11U);
   if(x<std::numeric_limits<std::int32_t>::min()||x>std::numeric_limits<std::int32_t>::max()||
      z<std::numeric_limits<std::int32_t>::min()||z>std::numeric_limits<std::int32_t>::max())continue;
   const auto cx=static_cast<std::int32_t>(x),cz=static_cast<std::int32_t>(z);
   if(TerrainGenerator::biomeAt(cx,cz,seed)!=BiomeKind::Desert)continue;
   bool sandy=true;
   for(int direction=0;direction<4;++direction){
    const std::int64_t nx=x+(direction==0?1:(direction==1?-1:0));
    const std::int64_t nz=z+(direction==2?1:(direction==3?-1:0));
    if(TerrainGenerator::biomeAt(static_cast<std::int32_t>(nx),static_cast<std::int32_t>(nz),seed)!=BiomeKind::Desert){sandy=false;break;}
   }
   if(!sandy)continue;
   const int ground=TerrainGenerator::surfaceHeight(cx,cz,seed);
   if(ground<1||ground+4>63)continue;
   const int height=2+static_cast<int>((h>>24U)%3U);
   const auto chunkX=floorDivTest(x,16),chunkZ=floorDivTest(z,16);
   Chunk chunk({static_cast<std::int32_t>(chunkX),static_cast<std::int32_t>(chunkZ)},4);
   TerrainGenerator::populate(chunk,seed);
   const int localX=static_cast<int>(x-chunkX*16),localZ=static_cast<int>(z-chunkZ*16);
   CHECK(chunk.getLocal(localX,ground+1,localZ)==kCactus);
   CHECK(chunk.getLocal(localX,ground+height,localZ)==kCactus);
   found=true;
  }
 }
 CHECK(found);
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
 CHECK(CraftingSystem::recipeCount()==7);
 CHECK(CraftingSystem::recipeAt(2).output==itemId("minecraft:crafting_table"));
 CHECK(CraftingSystem::recipeAt(6).output==itemId("minecraft:bread"));
 Inventory materials;
 CHECK(materials.add(itemId("minecraft:oak_planks"),12));
 CHECK(materials.add(itemId("minecraft:coal"),1));
 CHECK(materials.add(itemId("minecraft:stick"),1));
 CHECK(CraftingSystem::canCraft(materials,CraftRecipe::CraftingTable));
 CHECK(CraftingSystem::craft(materials,CraftRecipe::CraftingTable));
 CHECK(materials.countOf(itemId("minecraft:crafting_table"))==1);
 CHECK(materials.countOf(itemId("minecraft:oak_planks"))==8);
 CHECK(CraftingSystem::craft(materials,CraftRecipe::Chest));
 CHECK(materials.countOf(itemId("minecraft:chest"))==1);
 CHECK(materials.countOf(itemId("minecraft:oak_planks"))==0);
 CHECK(CraftingSystem::craft(materials,CraftRecipe::Torch));
 CHECK(materials.countOf(itemId("minecraft:torch"))==4);
 CHECK(materials.countOf(itemId("minecraft:coal"))==0);
 CHECK(materials.countOf(itemId("minecraft:stick"))==0);
 Inventory foodMaterials;
 CHECK(foodMaterials.add(itemId("minecraft:wheat"),3));
 CHECK(CraftingSystem::canCraft(foodMaterials,CraftRecipe::Bread));
 CHECK(CraftingSystem::craft(foodMaterials,CraftRecipe::Bread));
 CHECK(foodMaterials.countOf(itemId("minecraft:bread"))==1);
 CHECK(foodMaterials.countOf(itemId("minecraft:wheat"))==0);
 Inventory paperMaterials;
 CHECK(paperMaterials.add(itemId("minecraft:sugar_cane"),3));
 CHECK(CraftingSystem::craft(paperMaterials,CraftRecipe::Paper));
 CHECK(paperMaterials.countOf(itemId("minecraft:paper"))==3);
 CHECK(!CraftingSystem::craft(paperMaterials,CraftRecipe::Paper));
 CHECK(!CraftingSystem::canCraft(materials,static_cast<CraftRecipe>(255)));
}
void testSurvivalHealthHungerAndFood(){
 using namespace voxelcraft;
 Inventory inv;SurvivalState state;
 CHECK(inv.add(itemId("minecraft:apple"),2));state.hunger=15;
 CHECK(SurvivalSystem::eatApple(state,inv));CHECK(state.hunger==19);CHECK(state.saturation==7.4f);CHECK(inv.countOf(itemId("minecraft:apple"))==1);
 state.hungerTimer=27.0f;SurvivalSystem::update(state,1.0f,true);CHECK(state.hunger==19&&state.saturation==6.4f);
 state.saturation=0.0f;state.hungerTimer=27.0f;SurvivalSystem::update(state,1.0f,true);CHECK(state.hunger==18);
 state.health=18;state.healthTimer=7.0f;SurvivalSystem::update(state,1.0f,false);CHECK(state.health==19);
 SurvivalSystem::damage(state,7);CHECK(state.health==12);
 Inventory armor;
 CHECK(armor.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:diamond_helmet"),1));
 CHECK(armor.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:diamond_chestplate"),1));
 CHECK(armor.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:diamond_leggings"),1));
 CHECK(armor.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:diamond_boots"),1));
 SurvivalState armored;SurvivalSystem::damage(armored,10,&armor);
 CHECK(armored.health==17&&armor.armorPoints()==20&&armor.armorToughness()==8.0f);
 CHECK(armor.equipment(EquipmentSlot::Head).damage==1);
 CHECK(armor.equipment(EquipmentSlot::Chest).damage==1);
 CHECK(armor.equipment(EquipmentSlot::Legs).damage==1);
 CHECK(armor.equipment(EquipmentSlot::Feet).damage==1);
 SurvivalState unarmored;SurvivalSystem::damage(unarmored,10);
 CHECK(unarmored.health==10);
 Inventory ironArmor;
 CHECK(ironArmor.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:iron_helmet"),1));
 CHECK(ironArmor.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:iron_chestplate"),1));
 CHECK(ironArmor.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:iron_leggings"),1));
 CHECK(ironArmor.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:iron_boots"),1));
 SurvivalState ironHit;SurvivalSystem::damage(ironHit,10,&ironArmor);
 CHECK(ironHit.health==14);
 Inventory copperArmor;
 CHECK(copperArmor.restoreEquipmentSlot(EquipmentSlot::Head,itemId("minecraft:copper_helmet"),1));
 CHECK(copperArmor.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:copper_chestplate"),1));
 CHECK(copperArmor.restoreEquipmentSlot(EquipmentSlot::Legs,itemId("minecraft:copper_leggings"),1));
 CHECK(copperArmor.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:copper_boots"),1));
 SurvivalState copperHit;SurvivalSystem::damage(copperHit,10,&copperArmor);
 CHECK(copperHit.health==12);
 Inventory shieldInventory;CHECK(shieldInventory.restoreEquipmentSlot(EquipmentSlot::Offhand,itemId("minecraft:shield"),1));
 SurvivalState shielded;SurvivalSystem::damage(shielded,10,&shieldInventory,true,true);
 CHECK(shielded.health==20&&shieldInventory.equipment(EquipmentSlot::Offhand).damage==10);
 SurvivalSystem::damage(shielded,10,&shieldInventory,true,false);
 CHECK(shielded.health==10&&shieldInventory.equipment(EquipmentSlot::Offhand).damage==10);
 SurvivalState unraised;SurvivalSystem::damage(unraised,5,&shieldInventory,false,true);
 CHECK(unraised.health==15);
 state.hunger=0;state.healthTimer=3.0f;SurvivalSystem::update(state,1.0f,false);CHECK(state.health==11);
 state.health=1;SurvivalSystem::damage(state,5);CHECK(!state.alive());
 SurvivalSystem::respawn(state);CHECK(state.alive()&&state.health==20&&state.hunger==20&&state.saturation==5.0f);
 state.creative=true;SurvivalSystem::damage(state,100);CHECK(state.health==20);
}
void testBurningStatusEffect(){
 using namespace voxelcraft;
 SurvivalState state;state.health=20;
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Burning,2.0f));
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Burning));
 SurvivalSystem::update(state,1.0f,false);
 CHECK(state.health==18);
 SurvivalSystem::update(state,1.0f,false);
 CHECK(state.health==16);
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Burning));
 state.health=2;CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Burning,1.0f));
 SurvivalSystem::update(state,1.0f,false);CHECK(state.health==0);
}
void testWitherEffectTickAndPlayerSaveV7Migration(){
 using namespace voxelcraft;
 SurvivalState wither;wither.health=10;
 CHECK(SurvivalSystem::applyEffect(wither,StatusEffectKind::Wither,2.0f,0));
 CHECK(SurvivalSystem::hasEffect(wither,StatusEffectKind::Wither));
 SurvivalSystem::update(wither,1.0f,false);
 CHECK(wither.health==9);
 SurvivalSystem::update(wither,1.0f,false);
 CHECK(wither.health==8);
 CHECK(!SurvivalSystem::hasEffect(wither,StatusEffectKind::Wither));

 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v7.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,7);putFloat(bytes,1.0f);putFloat(bytes,2.0f);putFloat(bytes,3.0f);
 put16(bytes,17);put16(bytes,11);putFloat(bytes,4.0f);put16(bytes,0);put16(bytes,0);
 bytes.push_back(static_cast<std::uint8_t>(StatusEffectKind::Burning));bytes.push_back(0);putFloat(bytes,3.0f);putFloat(bytes,0.5f);
 for(std::size_t i=1;i<5;++i){bytes.push_back(0xffU);bytes.push_back(0);putFloat(bytes,0.0f);putFloat(bytes,0.0f);}
 for(std::size_t i=0;i<kInventorySlots+5U;++i){bytes.push_back(0);put16(bytes,0);put16(bytes,0);}
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState loaded;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,loaded,&error));CHECK(error.empty());
 CHECK(SurvivalSystem::hasEffect(loaded,StatusEffectKind::Burning));
 CHECK(!SurvivalSystem::hasEffect(loaded,StatusEffectKind::Wither));
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testStatusEffects(){
 using namespace voxelcraft;
 SurvivalState state;state.health=10;
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Poison,2.0f));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Slowness,3.0f,1));
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(SurvivalSystem::movementMultiplier(state)==0.65f);
 SurvivalSystem::update(state,1.0f,false);CHECK(state.health==9);
 SurvivalSystem::update(state,1.0f,false);CHECK(state.health==8);
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Slowness));
 SurvivalSystem::update(state,1.0f,false);
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Slowness));
 CHECK(SurvivalSystem::movementMultiplier(state)==1.0f);
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Weakness,4.0f,0));
 CHECK(SurvivalSystem::modifyAttackDamage(state,7)==3);
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Weakness,4.0f,1));
 CHECK(SurvivalSystem::modifyAttackDamage(state,7)==0);
 CHECK(SurvivalSystem::modifyAttackDamage(state,0)==0);
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Regeneration,2.0f,0));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Burning,2.5f,0));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Burning,3.0f,0));
 const int healthBefore=state.health;SurvivalSystem::update(state,0.5f,false);
 CHECK(state.health==healthBefore+1);
 state.effects={};state.health=1;CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Poison,2.0f));
 SurvivalSystem::update(state,2.0f,false);CHECK(state.health==1);
 state.creative=true;CHECK(!SurvivalSystem::applyEffect(state,StatusEffectKind::Poison,1.0f));
 SurvivalSystem::respawn(state);CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Regeneration));
}
void testSelectedFoodConsumption(){
 using namespace voxelcraft;
 Inventory inv;SurvivalState state;state.hunger=10;
 CHECK(inv.add(itemId("minecraft:bread"),2));CHECK(inv.add(itemId("minecraft:stone"),1));
 CHECK(inv.selectHotbar(0));CHECK(SurvivalSystem::eatSelectedFood(state,inv));
 CHECK(state.hunger==15&&inv.slot(0).count==1&&state.saturation==11.0f);
 CHECK(inv.selectHotbar(1));CHECK(!SurvivalSystem::eatSelectedFood(state,inv));
 CHECK(state.hunger==15&&inv.slot(1).count==1);
 state.hunger=19;CHECK(inv.selectHotbar(0));
 CHECK(SurvivalSystem::eatSelectedFood(state,inv));CHECK(state.hunger==20&&inv.slot(0).empty());
 CHECK(inv.add(itemId("minecraft:cod_bucket"),1));CHECK(inv.selectHotbar(0));
 CHECK(!SurvivalSystem::eatSelectedFood(state,inv));
 CHECK(inv.slot(0).count==1&&state.hunger==20);
 CHECK(!SurvivalSystem::eatSelectedFood(state,inv));
 Inventory stew;SurvivalState stewState;stewState.hunger=5;
 CHECK(stew.add(itemId("minecraft:mushroom_stew"),1));CHECK(stew.selectHotbar(0));
 CHECK(SurvivalSystem::eatSelectedFood(stewState,stew));
 CHECK(stew.countOf(itemId("minecraft:mushroom_stew"))==0);
 CHECK(stew.countOf(itemId("minecraft:bowl"))==1&&stewState.hunger==11&&stewState.saturation==11.0f);
 Inventory honey;SurvivalState honeyState;honeyState.hunger=5;
 CHECK(honey.add(itemId("minecraft:honey_bottle"),1));CHECK(honey.selectHotbar(0));
 CHECK(SurvivalSystem::eatSelectedFood(honeyState,honey));
 CHECK(honey.countOf(itemId("minecraft:glass_bottle"))==1&&honeyState.hunger==11);
 Inventory golden;SurvivalState goldenState;goldenState.hunger=10;goldenState.saturation=0.0f;
 CHECK(golden.add(itemId("minecraft:golden_carrot"),1));CHECK(golden.selectHotbar(0));
 CHECK(SurvivalSystem::eatSelectedFood(goldenState,golden));
 CHECK(goldenState.hunger==16&&goldenState.saturation==14.4f);
 Inventory steak;SurvivalState steakState;steakState.hunger=5;steakState.saturation=0.0f;
 CHECK(steak.add(itemId("minecraft:cooked_beef"),1));CHECK(steak.selectHotbar(0));
 CHECK(SurvivalSystem::eatSelectedFood(steakState,steak));
 CHECK(steakState.hunger==13&&steakState.saturation==12.8f);
 Inventory full;SurvivalState fullState;fullState.hunger=5;
 CHECK(full.restoreSlot(0,itemId("minecraft:mushroom_stew"),1));
 for(std::size_t i=1;i<kInventorySlots;++i)CHECK(full.restoreSlot(i,itemId("minecraft:stone"),64));
 CHECK(full.selectHotbar(0));CHECK(!SurvivalSystem::eatSelectedFood(fullState,full));
 CHECK(full.countOf(itemId("minecraft:mushroom_stew"))==1);
 CHECK(full.countOf(itemId("minecraft:bowl"))==0&&fullState.hunger==5);
}
void testPlayerStoreV1Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v1.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,1);putFloat(bytes,-2.0f);putFloat(bytes,8.0f);putFloat(bytes,17.5f);
 put16(bytes,20);put16(bytes,20);put16(bytes,0);put16(bytes,0);
 for(std::size_t i=0;i<kInventorySlots;++i){
  std::uint16_t oldId=0,count=0;
  if(i==0){oldId=1;count=4;}
  if(i==1){oldId=100;count=3;}
  if(i==2){oldId=101;count=2;}
  put16(bytes,oldId);put16(bytes,count);
 }
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));
 CHECK(inventory.countOf(itemId("minecraft:stone"))==4);
 CHECK(inventory.countOf(itemId("minecraft:apple"))==3);
 CHECK(inventory.countOf(itemId("minecraft:stick"))==2);
 CHECK(player.x==-2.0f&&player.y==8.0f&&player.z==17.5f);
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreV4Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v4.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,4);putFloat(bytes,2.0f);putFloat(bytes,11.0f);putFloat(bytes,-4.0f);
 put16(bytes,19);put16(bytes,12);put16(bytes,1);put16(bytes,0);
 for(std::size_t i=0;i<kInventorySlots;++i){
  const char* id=i==0?"minecraft:diamond_sword":"";
  const std::size_t n=std::strlen(id);bytes.push_back(static_cast<std::uint8_t>(n));
  bytes.insert(bytes.end(),id,id+n);put16(bytes,i==0?1:0);put16(bytes,0);
 }
 for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand}){
  const char* id=slot==EquipmentSlot::Chest?"minecraft:diamond_chestplate":
                 slot==EquipmentSlot::Offhand?"minecraft:shield":"";
  const std::size_t n=std::strlen(id);bytes.push_back(static_cast<std::uint8_t>(n));
  bytes.insert(bytes.end(),id,id+n);put16(bytes,n?1:0);put16(bytes,0);
 }
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));
 CHECK(player.x==2.0f&&player.y==11.0f&&player.z==-4.0f);
 CHECK(inventory.slot(0).item==itemId("minecraft:diamond_sword"));
 CHECK(inventory.equipment(EquipmentSlot::Chest).item==itemId("minecraft:diamond_chestplate"));
 CHECK(inventory.equipment(EquipmentSlot::Offhand).item==itemId("minecraft:shield"));
 CHECK(state.health==19&&state.hunger==12&&state.saturation==5.0f);
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreV3Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v3.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,3);putFloat(bytes,4.0f);putFloat(bytes,9.0f);putFloat(bytes,-6.0f);
 put16(bytes,16);put16(bytes,14);put16(bytes,0);put16(bytes,0);
 for(std::size_t i=0;i<kInventorySlots;++i){
  const char* id=i==0?"minecraft:diamond_sword":"";
  const std::size_t n=std::strlen(id);bytes.push_back(static_cast<std::uint8_t>(n));
  bytes.insert(bytes.end(),id,id+n);put16(bytes,i==0?1:0);put16(bytes,i==0?123:0);
 }
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));
 CHECK(inventory.slot(0).item==itemId("minecraft:diamond_sword"));
 CHECK(inventory.slot(0).damage==123);
 CHECK(inventory.equipment(EquipmentSlot::Chest).empty());
 CHECK(state.saturation==5.0f);
 CHECK(player.x==4.0f&&player.y==9.0f&&player.z==-6.0f);
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreV2Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v2.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,2);putFloat(bytes,1.25f);putFloat(bytes,12.0f);putFloat(bytes,-3.5f);
 put16(bytes,18);put16(bytes,9);put16(bytes,2);put16(bytes,0);
 for(std::size_t i=0;i<kInventorySlots;++i){
  const char* id="";std::uint16_t count=0;
  if(i==0){id="minecraft:diamond_sword";count=1;}
  if(i==1){id="minecraft:apple";count=2;}
  const std::size_t n=std::strlen(id);bytes.push_back(static_cast<std::uint8_t>(n));
  bytes.insert(bytes.end(),id,id+n);put16(bytes,count);
 }
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));
 CHECK(player.x==1.25f&&player.y==12.0f&&player.z==-3.5f);
 CHECK(inventory.countOf(itemId("minecraft:diamond_sword"))==1);
 CHECK(inventory.countOf(itemId("minecraft:apple"))==2);
 CHECK(inventory.slot(0).damage==0&&inventory.selectedSlot()==2);
 CHECK(state.health==18&&state.hunger==9&&state.saturation==5.0f);
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreRoundTripAndCorruption(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store.vxp";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 PlayerState player;player.x=-12.5f;player.y=19.25f;player.z=44.75f;
 Inventory inv;CHECK(inv.add(itemId("minecraft:oak_planks"),37));CHECK(inv.add(itemId("minecraft:apple"),3));CHECK(inv.add(itemId("minecraft:diamond_sword"),1));CHECK(inv.restoreSlot(10,itemId("minecraft:diamond_sword"),1,321));CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Chest,itemId("minecraft:diamond_chestplate"),1,123));CHECK(inv.restoreEquipmentSlot(EquipmentSlot::Offhand,itemId("minecraft:shield"),1,17));CHECK(inv.selectHotbar(4));
 SurvivalState state;state.health=13;state.hunger=7;state.saturation=3.5f;state.creative=true;
 std::string error;CHECK(PlayerStore::save(path,player,inv,state,&error));CHECK(error.empty());
 PlayerState loaded;Inventory loadedInv;SurvivalState loadedState;
 CHECK(PlayerStore::load(path,loaded,loadedInv,loadedState,&error));
 CHECK(loaded.x==player.x&&loaded.y==player.y&&loaded.z==player.z);
 CHECK(loadedInv.countOf(itemId("minecraft:oak_planks"))==37&&loadedInv.countOf(itemId("minecraft:apple"))==3);
 CHECK(loadedInv.countOf(itemId("minecraft:diamond_sword"))==2);CHECK(loadedInv.slot(10).damage==321);
 CHECK(loadedInv.equipment(EquipmentSlot::Chest).item==itemId("minecraft:diamond_chestplate"));
 CHECK(loadedInv.equipment(EquipmentSlot::Chest).damage==123);
 CHECK(loadedInv.equipment(EquipmentSlot::Offhand).item==itemId("minecraft:shield"));
 CHECK(loadedInv.equipment(EquipmentSlot::Offhand).damage==17);
 CHECK(loadedInv.selectedSlot()==4);CHECK(loadedState.health==13&&loadedState.hunger==7&&loadedState.saturation==3.5f&&loadedState.creative);
 {std::fstream f(path,std::ios::binary|std::ios::in|std::ios::out);f.seekp(22);char v=0;f.write(&v,1);}
 CHECK(!PlayerStore::load(path,loaded,loadedInv,loadedState,&error));
 CHECK(loadedInv.countOf(itemId("minecraft:oak_planks"))==37);
 std::filesystem::remove(path,ignored);
}


void testPlayerStoreV5Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v5.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,5);putFloat(bytes,1.0f);putFloat(bytes,2.0f);putFloat(bytes,3.0f);
 put16(bytes,17);put16(bytes,11);putFloat(bytes,4.0f);put16(bytes,0);put16(bytes,0);
 for(std::size_t i=0;i<kInventorySlots+5U;++i){bytes.push_back(0);put16(bytes,0);put16(bytes,0);}
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));CHECK(error.empty());
 CHECK(player.x==1.0f&&player.y==2.0f&&player.z==3.0f);
 CHECK(state.health==17&&state.hunger==11&&state.saturation==4.0f);
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(inventory.countOf(itemId("minecraft:stone"))==0);
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreV6Migration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v6.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,6);putFloat(bytes,1.0f);putFloat(bytes,2.0f);putFloat(bytes,3.0f);
 put16(bytes,17);put16(bytes,11);putFloat(bytes,4.0f);put16(bytes,0);put16(bytes,0);
 bytes.push_back(static_cast<std::uint8_t>(StatusEffectKind::Poison));bytes.push_back(0);putFloat(bytes,3.0f);putFloat(bytes,0.5f);
 for(std::size_t i=1;i<4;++i){bytes.push_back(0xffU);bytes.push_back(0);putFloat(bytes,0.0f);putFloat(bytes,0.0f);}
 for(std::size_t i=0;i<kInventorySlots+5U;++i){bytes.push_back(0);put16(bytes,0);put16(bytes,0);}
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));CHECK(error.empty());
 CHECK(state.health==17&&state.hunger==11&&state.saturation==4.0f);
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Burning));
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreV8WitherMigration(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-v8.vxp";
 std::vector<std::uint8_t> bytes={'V','X','P','L','A','Y','R',0};
 put32(bytes,8);putFloat(bytes,4.0f);putFloat(bytes,5.0f);putFloat(bytes,6.0f);
 put16(bytes,16);put16(bytes,12);putFloat(bytes,3.0f);put16(bytes,0);put16(bytes,0);
 bytes.push_back(static_cast<std::uint8_t>(StatusEffectKind::Poison));bytes.push_back(0);putFloat(bytes,5.0f);putFloat(bytes,0.25f);
 bytes.push_back(static_cast<std::uint8_t>(StatusEffectKind::Wither));bytes.push_back(1);putFloat(bytes,4.0f);putFloat(bytes,0.5f);
 for(std::size_t i=2;i<6;++i){bytes.push_back(0xffU);bytes.push_back(0);putFloat(bytes,0.0f);putFloat(bytes,0.0f);}
 for(std::size_t i=0;i<kInventorySlots+5U;++i){bytes.push_back(0);put16(bytes,0);put16(bytes,0);}
 put32(bytes,testCrc32(bytes.data(),bytes.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
 PlayerState player;Inventory inventory;SurvivalState state;std::string error;
 CHECK(PlayerStore::load(path,player,inventory,state,&error));CHECK(error.empty());
 CHECK(state.health==16&&state.hunger==12);
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Poison));
 CHECK(SurvivalSystem::hasEffect(state,StatusEffectKind::Wither));
 CHECK(!SurvivalSystem::hasEffect(state,StatusEffectKind::Levitation));
 std::error_code ignored;std::filesystem::remove(path,ignored);
}
void testPlayerStoreStatusEffectsRoundTrip(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-player-store-effects.vxp";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 PlayerState player;Inventory inventory;SurvivalState state;state.health=14;
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Poison,5.25f,1));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Slowness,3.5f,2));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Regeneration,2.0f,0));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Burning,2.5f,0));
 CHECK(SurvivalSystem::applyEffect(state,StatusEffectKind::Levitation,5.0f,0));
 SurvivalSystem::update(state,0.4f,false);
 std::string error;CHECK(PlayerStore::save(path,player,inventory,state,&error));CHECK(error.empty());
 PlayerState loadedPlayer;Inventory loadedInventory;SurvivalState loadedState;
 CHECK(PlayerStore::load(path,loadedPlayer,loadedInventory,loadedState,&error));CHECK(error.empty());
 CHECK(loadedState.health==14);
 CHECK(SurvivalSystem::hasEffect(loadedState,StatusEffectKind::Poison));
 CHECK(SurvivalSystem::hasEffect(loadedState,StatusEffectKind::Slowness));
 CHECK(SurvivalSystem::hasEffect(loadedState,StatusEffectKind::Regeneration));
 CHECK(SurvivalSystem::hasEffect(loadedState,StatusEffectKind::Burning));
 CHECK(SurvivalSystem::hasEffect(loadedState,StatusEffectKind::Levitation));
 CHECK(SurvivalSystem::movementMultiplier(loadedState)==0.45f);
 bool poisonTimer=false,regenTimer=false,burningTimer=false;
 for(const auto& effect:loadedState.effects){
  if(effect.kind==StatusEffectKind::Poison&&effect.active())poisonTimer=std::fabs(effect.tickTimer-0.4f)<0.0001f;
  if(effect.kind==StatusEffectKind::Regeneration&&effect.active())regenTimer=std::fabs(effect.tickTimer-0.4f)<0.0001f;
  if(effect.kind==StatusEffectKind::Burning&&effect.active())burningTimer=std::fabs(effect.tickTimer-0.4f)<0.0001f;
 }
 CHECK(poisonTimer&&regenTimer&&burningTimer);
 std::filesystem::remove(path,ignored);
}
void testDroppedItemPersistence(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-entity-store.vxe";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 EntityManager source;
 CHECK(source.spawnDrop(itemId("minecraft:apple"),4,1.25f,8.5f,-2.0f,2.5f));
 CHECK(source.spawnDrop(itemId("minecraft:oak_planks"),64,-3.0f,12.0f,7.25f,-1.2f));
 CHECK(!source.spawnDrop(itemId("minecraft:apple"),65,0.0f,0.0f,0.0f));
 std::string error;
 CHECK(EntityStore::save(source,path,&error));CHECK(error.empty());
 EntityManager restored;
 CHECK(EntityStore::load(restored,path,&error));CHECK(error.empty());
 CHECK(restored.drops().size()==2);
 if(restored.drops().size()==2){
  const auto& apple=restored.drops()[0];
  CHECK(apple.item==itemId("minecraft:apple")&&apple.count==4);
  CHECK(apple.x==1.25f&&apple.y==8.5f&&apple.z==-2.0f);
  CHECK(apple.pickupDelay==0.5f&&apple.velocityY==2.5f&&apple.rotation==0.0f);
  const auto& planks=restored.drops()[1];
  CHECK(planks.item==itemId("minecraft:oak_planks")&&planks.count==64);
  CHECK(planks.x==-3.0f&&planks.y==12.0f&&planks.z==7.25f&&planks.velocityY==-1.2f);
 }
 restored.clear();CHECK(restored.spawnDrop(itemId("minecraft:apple"),2,10.0f,20.0f,30.0f));
 {
  std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);
  file.seekg(20);char value=0;file.read(&value,1);value=static_cast<char>(value^0x40);
  file.seekp(20);file.write(&value,1);
 }
 CHECK(!EntityStore::load(restored,path,&error));CHECK(!error.empty());
 CHECK(restored.drops().size()==1&&restored.drops()[0].count==2);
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
  CHECK(animal.walkTimer>=0.0f);
 }
 const auto autosavePath=std::filesystem::temp_directory_path()/"voxelcraft-animal-autosave-regression.vxe";
 std::error_code autosaveIgnored;std::filesystem::remove(autosavePath,autosaveIgnored);
 std::string autosaveError;
 CHECK(EntityStore::save(entities,autosavePath,&autosaveError));
 CHECK(autosaveError.empty());
 std::filesystem::remove(autosavePath,autosaveIgnored);
 if(!entities.animals().empty()){
  const AnimalEntity target=entities.animals().front();
  const float ox=target.x-2.0f,oy=target.y+0.55f,oz=target.z;
  CHECK(entities.hasTarget(ox,oy,oz,1.0f,0.0f,0.0f,3.0f));
  const auto totalHealth=[&](){int total=0;for(const auto& a:entities.animals())total+=a.health;return total;};
  const std::size_t before=entities.size();const int healthBefore=totalHealth();
  CHECK(entities.attackTarget(ox,oy,oz,1.0f,0.0f,0.0f,3.0f,3));
  CHECK(totalHealth()==healthBefore-3);
  auto knocked=std::find_if(entities.animals().begin(),entities.animals().end(),[](const AnimalEntity& animal){return animal.health==7;});
  CHECK(knocked!=entities.animals().end());
  float knockedX=0.0f,knockedZ=0.0f,impulseX=0.0f,impulseZ=0.0f;
  if(knocked!=entities.animals().end()){
   knockedX=knocked->x;knockedZ=knocked->z;
   impulseX=knocked->knockbackX;impulseZ=knocked->knockbackZ;
   CHECK(std::fabs(impulseX)+std::fabs(impulseZ)>0.1f);
  }
  for(int i=0;i<3;++i)entities.update(world,0.05f);
  auto displaced=std::find_if(entities.animals().begin(),entities.animals().end(),[](const AnimalEntity& animal){return animal.health==7;});
  CHECK(displaced!=entities.animals().end());
  if(displaced!=entities.animals().end()){
   const float moveX=displaced->x-knockedX,moveZ=displaced->z-knockedZ;
   CHECK(moveX*impulseX+moveZ*impulseZ>0.001f);
   CHECK(std::fabs(displaced->knockbackX)+std::fabs(displaced->knockbackZ)<std::fabs(impulseX)+std::fabs(impulseZ));
  }
  CHECK(entities.attackTarget(ox,oy,oz,1.0f,0.0f,0.0f,3.0f,7));
  CHECK(entities.size()==before-1);
  CHECK(totalHealth()==healthBefore-10);
  CHECK(!entities.hasTarget(ox,oy,oz,1.0f,0.0f,0.0f,3.0f));
  CHECK(entities.drops().size()==1);
  const ItemDrop drop=entities.drops().front();
  CHECK(drop.item==itemId("minecraft:mutton")||drop.item==itemId("minecraft:porkchop")||drop.item==itemId("minecraft:beef"));
  CHECK(drop.count>=1&&drop.count<=2&&drop.pickupDelay>0.0f);
  Inventory loot;
  CHECK(!entities.collectNearbyDrops(loot,drop.x,drop.y,drop.z));
  CHECK(loot.countOf(drop.item)==0);
  for(int i=0;i<5;++i)entities.update(world,0.1f);
  CHECK(entities.drops().front().velocityY==0.0f);
  CHECK(entities.drops().front().y>=drop.y-0.05f);
  CHECK(entities.collectNearbyDrops(loot,drop.x,drop.y,drop.z));
  CHECK(loot.countOf(drop.item)==drop.count);
  CHECK(entities.drops().empty());
  CHECK(!entities.collectNearbyDrops(loot,drop.x,drop.y,drop.z));
  CHECK(!entities.spawnDrop(kInvalidItem,1,drop.x,drop.y,drop.z));
  CHECK(!entities.spawnDrop(itemId("minecraft:apple"),0,drop.x,drop.y,drop.z));
  CHECK(entities.spawnDrop(itemId("minecraft:apple"),4,drop.x,drop.y+1.0f,drop.z));
  CHECK(entities.drops().back().count==4&&entities.drops().back().velocityY>0.0f);
  for(int i=0;i<5;++i)entities.update(world,0.1f);
  CHECK(entities.collectNearbyDrops(loot,drop.x,drop.y,drop.z));
  CHECK(loot.countOf(itemId("minecraft:apple"))==4);
  Inventory partial;
  CHECK(partial.restoreSlot(0,itemId("minecraft:apple"),63));
  for(std::size_t slot=1;slot<kInventorySlots;++slot)
   CHECK(partial.restoreSlot(slot,itemId("minecraft:stone"),64));
  CHECK(entities.spawnDrop(itemId("minecraft:apple"),4,drop.x,drop.y+1.0f,drop.z));
  for(int i=0;i<5;++i)entities.update(world,0.1f);
  CHECK(entities.collectNearbyDrops(partial,drop.x,drop.y,drop.z));
  CHECK(partial.countOf(itemId("minecraft:apple"))==64);
  CHECK(entities.drops().size()==1&&entities.drops().front().count==3);
  CHECK(partial.remove(itemId("minecraft:stone"),64));
  CHECK(entities.collectNearbyDrops(partial,drop.x,drop.y,drop.z));
  CHECK(partial.countOf(itemId("minecraft:apple"))==67&&entities.drops().empty());

  CHECK(!entities.attackTarget(ox,oy,oz,1.0f,0.0f,0.0f,3.0f,4));
 }
 CHECK(!entities.hasTarget(0,0,0,0,0,0,3));
 CHECK(!entities.attackTarget(0,0,0,1,0,0,3,0));
 CHECK(world.unloadChunk({0,0},true));
 entities.update(world,0.016f);
 for(const auto& animal:entities.animals()){
  const int x=static_cast<int>(std::floor(animal.x)),z=static_cast<int>(std::floor(animal.z));
  CHECK(world.findChunk({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)})!=nullptr);
 }
}

void testAnimalEntityPersistence(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-animal-store.vxe";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 ChunkManager world(64,4);
 for(int z=0;z<8;++z)for(int x=0;x<8;++x){
  Chunk* chunk=world.createChunk({x,z});CHECK(chunk!=nullptr);
  TerrainGenerator::populate(*chunk,0xC0FFEEU);
 }
 EntityManager source;source.update(world,0.016f);
 CHECK(source.size()>0&&source.size()<=24);
 const std::vector<AnimalEntity> spawned=source.animals();
 CHECK(!spawned.empty());
 AnimalEntity persisted=spawned.empty()?AnimalEntity{}:spawned.front();
 source.clear();
 CHECK(source.restoreAnimals({persisted}));
 CHECK(source.attackTarget(persisted.x-2.0f,persisted.y+0.55f,persisted.z,1.0f,0.0f,0.0f,3.0f,1));
 const std::vector<AnimalEntity> before=source.animals();
 CHECK(before.size()==1);
 if(!before.empty())CHECK(before[0].knockbackX>0.0f||before[0].knockbackZ!=0.0f);
 std::string error;
 CHECK(EntityStore::save(source,path,&error));CHECK(error.empty());
 EntityManager restored;
 CHECK(EntityStore::load(restored,path,&error));CHECK(error.empty());
 CHECK(restored.animals().size()==before.size());
 if(restored.animals().size()==before.size()){
  for(std::size_t i=0;i<before.size();++i){
   const auto& a=before[i];const auto& b=restored.animals()[i];
   CHECK(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.yaw==b.yaw);
   CHECK(a.health==b.health&&a.thinkTimer==b.thinkTimer&&a.walkTimer==b.walkTimer);
   CHECK(a.knockbackX==b.knockbackX&&a.knockbackZ==b.knockbackZ);
   CHECK(a.randomState==b.randomState&&a.kind==b.kind);
  }
 }
 restored.update(world,0.016f);
 for(const auto& animal:restored.animals()){
  CHECK(std::isfinite(animal.x)&&std::isfinite(animal.y)&&std::isfinite(animal.z));
  CHECK(animal.health>=1&&animal.health<=10);
 }
 std::vector<AnimalEntity> invalid=before;
 if(!invalid.empty())invalid[0].yaw=360.0f;
 const std::size_t retained=restored.animals().size();
 if(!invalid.empty())CHECK(!restored.restoreAnimals(invalid));
 CHECK(restored.animals().size()==retained);
 std::filesystem::remove(path,ignored);
}
void testPiglinHoglinAndSmallHostileVariants(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);

 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory goldInventory;
 CHECK(goldInventory.restoreEquipmentSlot(EquipmentSlot::Feet,itemId("minecraft:golden_boots"),1));
 EntityManager piglin;
 CHECK(piglin.spawnHostile(HostileKind::Piglin,9.5f,1.0f,8.5f,0x91611U));
 HostileMob readyPiglin=piglin.hostiles()[0];readyPiglin.attackCooldown=0.0f;
 CHECK(piglin.restoreHostiles({readyPiglin}));
 piglin.updateHostiles(world,0.1f,player,survival,goldInventory);
 CHECK(survival.health==20);
 CHECK(piglin.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,1));
 CHECK(piglin.hostiles()[0].primed);
 piglin.updateHostiles(world,0.1f,player,survival,goldInventory);
 CHECK(survival.health==17);

 PlayerState brutePlayer;brutePlayer.x=8.5f;brutePlayer.y=1.0f;brutePlayer.z=8.5f;
 SurvivalState bruteSurvival;Inventory bruteInventory;EntityManager brute;
 CHECK(brute.spawnHostile(HostileKind::PiglinBrute,9.5f,1.0f,8.5f,0x91612U));
 HostileMob readyBrute=brute.hostiles()[0];readyBrute.attackCooldown=0.0f;
 CHECK(brute.restoreHostiles({readyBrute}));
 brute.updateHostiles(world,0.1f,brutePlayer,bruteSurvival,bruteInventory);
 CHECK(bruteSurvival.health==13);

 PlayerState hoglinPlayer;hoglinPlayer.x=8.5f;hoglinPlayer.y=1.0f;hoglinPlayer.z=8.5f;
 SurvivalState hoglinSurvival;Inventory hoglinInventory;EntityManager hoglin;
 CHECK(hoglin.spawnHostile(HostileKind::Hoglin,9.5f,1.0f,8.5f,0x91613U));
 HostileMob readyHoglin=hoglin.hostiles()[0];readyHoglin.attackCooldown=0.0f;
 CHECK(hoglin.restoreHostiles({readyHoglin}));
 hoglin.updateHostiles(world,0.1f,hoglinPlayer,hoglinSurvival,hoglinInventory);
 CHECK(hoglinSurvival.health==14);
 CHECK(hoglinPlayer.velocityY>=0.25f);

 for(HostileKind kind:{HostileKind::Zoglin,HostileKind::ZombieVillager,HostileKind::Silverfish,HostileKind::Endermite}){
  EntityManager entity;
  CHECK(entity.spawnHostile(kind,9.5f,1.0f,8.5f,0x91614U+static_cast<std::uint32_t>(kind)));
  CHECK(entity.hostiles().size()==1);
  CHECK(entity.hostiles()[0].health==(kind==HostileKind::Silverfish||kind==HostileKind::Endermite?8:(kind==HostileKind::Zoglin?40:20)));
 }
}
void testBoggedAndWitherSkeletonCombat(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager bogged;
 CHECK(bogged.spawnHostile(HostileKind::Bogged,13.0f,1.0f,8.5f,0xB066EDU));
 HostileMob readyBogged=bogged.hostiles()[0];readyBogged.attackCooldown=0.0f;
 CHECK(bogged.restoreHostiles({readyBogged}));
 for(int i=0;i<15;++i)bogged.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(SurvivalSystem::hasEffect(survival,StatusEffectKind::Poison));
 CHECK(bogged.projectiles().empty());

 PlayerState witherPlayer;witherPlayer.x=8.5f;witherPlayer.y=1.0f;witherPlayer.z=8.5f;
 SurvivalState witherSurvival;Inventory witherInventory;EntityManager witherSkeleton;
 CHECK(witherSkeleton.spawnHostile(HostileKind::WitherSkeleton,9.5f,1.0f,8.5f,0x715E2U));
 HostileMob readyWither=witherSkeleton.hostiles()[0];readyWither.attackCooldown=0.0f;
 CHECK(witherSkeleton.restoreHostiles({readyWither}));
 witherSkeleton.updateHostiles(world,0.1f,witherPlayer,witherSurvival,witherInventory);
 CHECK(witherSurvival.health==15);
 CHECK(SurvivalSystem::hasEffect(witherSurvival,StatusEffectKind::Wither));
}
void testItemSpecificCombatProfiles(){
 using namespace voxelcraft;
 const auto& items=ItemRegistry::defaults();
 const auto sword=items.combatProfile(itemId("minecraft:wooden_sword"));
 const auto axe=items.combatProfile(itemId("minecraft:diamond_axe"));
 const auto trident=items.combatProfile(itemId("minecraft:trident"));
 const auto mace=items.combatProfile(itemId("minecraft:mace"));
 CHECK(sword.damage==4&&std::fabs(sword.attackInterval-0.625f)<0.0001f&&sword.reach==3.0f);
 CHECK(axe.damage==9&&std::fabs(axe.attackInterval-1.0f)<0.0001f&&axe.knockback>3.0f);
 CHECK(trident.damage==9&&trident.reach==3.5f);
 CHECK(mace.damage==6&&mace.knockback==4.0f);
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 EntityManager mobs;CHECK(mobs.spawnHostile(HostileKind::Zombie,10.5f,1.0f,8.5f,0xC0B47U));
 CHECK(mobs.attackHostileTargetWithItem(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,itemId("minecraft:wooden_sword")));
 CHECK(mobs.hostiles()[0].health==16);
 CHECK(!mobs.attackHostileTargetWithItem(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,itemId("minecraft:apple")));
}
void testHostileMobCombatAndAI(){
 using namespace voxelcraft;
 ChunkManager world(4,4);
 Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 Inventory inventory;SurvivalState survival;EntityManager entities;
 CHECK(entities.spawnHostile(HostileKind::Zombie,11.0f,1.0f,8.5f,123U));
 CHECK(entities.hostiles().size()==1);
 const int healthBefore=survival.health;
 for(int i=0;i<30;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health<healthBefore);
 CHECK(std::fabs(player.velocityX)+std::fabs(player.velocityZ)>0.1f);
 CHECK(!entities.spawnHostile(static_cast<HostileKind>(255),8.0f,1.0f,8.0f));
 CHECK(!entities.spawnHostile(HostileKind::Zombie,std::numeric_limits<float>::infinity(),1.0f,8.0f));

 EntityManager targetTest;
 CHECK(targetTest.spawnHostile(HostileKind::Spider,10.5f,1.0f,8.5f,9U));
 EntityManager knockbackProfileTest;
 CHECK(knockbackProfileTest.spawnHostile(HostileKind::Zombie,10.5f,1.0f,8.5f,10U));
 CHECK(knockbackProfileTest.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,1,4.4f));
 CHECK(std::fabs(knockbackProfileTest.hostiles()[0].knockbackX)+
       std::fabs(knockbackProfileTest.hostiles()[0].knockbackZ)>4.3f);
 CHECK(targetTest.hasHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f));
 CHECK(targetTest.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,16));
 CHECK(targetTest.hostiles().empty());
 CHECK(!targetTest.drops().empty());
 CHECK(targetTest.drops()[0].item==itemId("minecraft:string")||
       targetTest.drops()[0].item==itemId("minecraft:spider_eye"));
 CHECK(!targetTest.hasHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f));
 CHECK(!targetTest.attackHostileTarget(8.5f,1.9f,8.5f,0.0f,0.0f,0.0f,3.0f,4));

 PlayerState creeperPlayer;creeperPlayer.x=8.5f;creeperPlayer.y=1.0f;creeperPlayer.z=8.5f;
 SurvivalState creeperSurvival;Inventory creeperInventory;EntityManager creeper;
 for(int z=0;z<16;++z)for(int x=0;x<16;++x)world.setSkyLight(x,2,z,15);
 CHECK(world.setBlock(10,1,8,kDirt));
 CHECK(creeper.spawnHostile(HostileKind::Creeper,10.8f,1.0f,8.5f,77U));
 const int creeperHealth=creeperSurvival.health;
 for(int i=0;i<18;++i)creeper.updateHostiles(world,0.1f,creeperPlayer,creeperSurvival,creeperInventory);
 CHECK(creeper.hostiles().empty());
 CHECK(creeperSurvival.health<creeperHealth);
 CHECK(std::fabs(creeperPlayer.velocityX)+std::fabs(creeperPlayer.velocityZ)>0.1f);
 CHECK(world.getBlock(10,1,8)==kAir);
 bool hasPowder=false;
 for(const auto& drop:creeper.drops())if(drop.item==itemId("minecraft:gunpowder"))hasPowder=true;
 CHECK(hasPowder);

 for(int z=0;z<16;++z)for(int x=0;x<16;++x){world.setSkyLight(x,2,z,0);world.setBlockLight(x,2,z,15);}
 PlayerState skeletonPlayer;skeletonPlayer.x=8.5f;skeletonPlayer.y=1.0f;skeletonPlayer.z=8.5f;
 SurvivalState skeletonSurvival;Inventory skeletonInventory;EntityManager skeleton;
 const int arrowHealth=skeletonSurvival.health;
 CHECK(skeleton.spawnHostile(HostileKind::Skeleton,13.0f,1.0f,8.5f,91U));
 for(int i=0;i<15;++i)skeleton.updateHostiles(world,0.1f,skeletonPlayer,skeletonSurvival,skeletonInventory);
 CHECK(skeleton.projectiles().size()<=128);
 CHECK(skeletonSurvival.health==arrowHealth-2);
 CHECK(skeleton.projectiles().empty());

 EntityManager caveSpider;
 PlayerState cavePlayer;cavePlayer.x=8.5f;cavePlayer.y=1.0f;cavePlayer.z=8.5f;
 SurvivalState caveSurvival;Inventory caveInventory;
 CHECK(caveSpider.spawnHostile(HostileKind::CaveSpider,9.8f,1.0f,8.5f,9U));
 for(int i=0;i<20;++i)caveSpider.updateHostiles(world,0.1f,cavePlayer,caveSurvival,caveInventory);
 CHECK(SurvivalSystem::hasEffect(caveSurvival,StatusEffectKind::Poison));

 EntityManager witch;
 PlayerState witchPlayer;witchPlayer.x=8.5f;witchPlayer.y=1.0f;witchPlayer.z=8.5f;
 SurvivalState witchSurvival;Inventory witchInventory;
 CHECK(witch.spawnHostile(HostileKind::Witch,13.0f,1.0f,8.5f,91U));
 for(int i=0;i<15;++i)witch.updateHostiles(world,0.1f,witchPlayer,witchSurvival,witchInventory);
 bool witchPotionSpawned=!witch.projectiles().empty();
 CHECK(witchPotionSpawned||SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Poison)||
       SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Slowness)||
       SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Weakness));
 for(int i=0;i<5;++i)witch.updateHostiles(world,0.1f,witchPlayer,witchSurvival,witchInventory);
 CHECK(SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Poison)||
       SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Slowness)||
       SurvivalSystem::hasEffect(witchSurvival,StatusEffectKind::Weakness));
 CHECK(witch.projectiles().empty());

 EntityManager stray;
 PlayerState strayPlayer;strayPlayer.x=8.5f;strayPlayer.y=1.0f;strayPlayer.z=8.5f;
 SurvivalState straySurvival;Inventory strayInventory;
 CHECK(stray.spawnHostile(HostileKind::Stray,13.0f,1.0f,8.5f,91U));
 for(int i=0;i<15;++i)stray.updateHostiles(world,0.1f,strayPlayer,straySurvival,strayInventory);
 CHECK(SurvivalSystem::hasEffect(straySurvival,StatusEffectKind::Slowness));

 EntityManager husk;
 PlayerState huskPlayer;huskPlayer.x=8.5f;huskPlayer.y=1.0f;huskPlayer.z=8.5f;
 SurvivalState huskSurvival;Inventory huskInventory;
 CHECK(husk.spawnHostile(HostileKind::Husk,9.5f,1.0f,8.5f,123U));
 HostileMob readyHusk=husk.hostiles().front();readyHusk.attackCooldown=0.0f;
 CHECK(husk.restoreHostiles({readyHusk}));
 husk.updateHostiles(world,0.1f,huskPlayer,huskSurvival,huskInventory);
 CHECK(huskSurvival.hunger<20);

 ChunkManager waterWorld(2,4);Chunk* waterFloor=waterWorld.createChunk({0,0});CHECK(waterFloor!=nullptr);
 if(waterFloor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)waterFloor->setLocal(x,0,z,kStone);
 for(int x=7;x<=15;++x)for(int y=1;y<=3;++y)CHECK(waterWorld.setBlock(x,y,8,kWater));
 PlayerState drownedPlayer;drownedPlayer.x=8.5f;drownedPlayer.y=1.0f;drownedPlayer.z=8.5f;
 SurvivalState drownedSurvival;Inventory drownedInventory;EntityManager drowned;
 CHECK(drowned.spawnHostile(HostileKind::Drowned,14.0f,1.0f,8.5f,91U));
 for(int i=0;i<15;++i)drowned.updateHostiles(waterWorld,0.1f,drownedPlayer,drownedSurvival,drownedInventory);
 CHECK(drownedSurvival.health==16);
 CHECK(drowned.projectiles().empty());
}
void testVexFlyingMeleeAndWallPhasing(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int y=1;y<=6;++y)CHECK(world.setBlock(10,y,8,kStone));
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager vex;
 CHECK(vex.spawnHostile(HostileKind::Vex,12.5f,5.0f,8.5f,0x7E7U));
 HostileMob readyVex=vex.hostiles()[0];readyVex.attackCooldown=0.0f;
 CHECK(vex.restoreHostiles({readyVex}));
 for(int i=0;i<25;++i)vex.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health<20);
 CHECK(vex.hostiles().size()==1);
 if(!vex.hostiles().empty())CHECK(vex.hostiles()[0].x<10.0f);
 CHECK(world.getBlock(10,3,8)==kStone);
 EntityManager defeat;
 CHECK(defeat.spawnHostile(HostileKind::Vex,10.5f,1.0f,8.5f,0x7E8U));
 CHECK(defeat.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,14));
 CHECK(defeat.hostiles().empty());
 CHECK(defeat.drops().empty());
}
void testBreezeWindChargeCombat(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 CHECK(world.setBlock(10,2,8,kStone));
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager breeze;
 CHECK(breeze.spawnHostile(HostileKind::Breeze,14.5f,1.0f,8.5f,0xB2EE2U));
 CHECK(breeze.hostiles()[0].health==30);
 HostileMob ready=breeze.hostiles()[0];ready.attackCooldown=0.0f;
 CHECK(breeze.restoreHostiles({ready}));
 for(int i=0;i<12;++i)breeze.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(breeze.projectiles().empty());
 CHECK(std::fabs(player.velocityX)+std::fabs(player.velocityZ)>0.1f);
 CHECK(world.getBlock(10,2,8)==kStone);
 EntityManager defeated;
 CHECK(defeated.spawnHostile(HostileKind::Breeze,10.5f,1.0f,8.5f,0xB2EE3U));
 CHECK(defeated.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,30));
 CHECK(defeated.hostiles().empty());
 bool rod=false;
 for(const auto& drop:defeated.drops())rod=rod||drop.item==itemId("minecraft:breeze_rod");
 CHECK(rod);
}
void testMagmaCubeSplittingAndLoot(){
 using namespace voxelcraft;
 EntityManager large;
 CHECK(large.spawnHostile(HostileKind::MagmaCube,10.5f,1.0f,8.5f,0xA6A6U));
 CHECK(large.hostiles()[0].size==2&&large.hostiles()[0].health==4);
 CHECK(large.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,4));
 CHECK(large.hostiles().size()>=2&&large.hostiles().size()<=3);
 for(const auto& child:large.hostiles())CHECK(child.kind==HostileKind::MagmaCube&&child.size==1&&child.health==1);
 EntityManager small;
 CHECK(small.spawnHostile(HostileKind::MagmaCube,10.5f,1.0f,8.5f,0xA6A7U));
 HostileMob child=small.hostiles()[0];child.size=1;child.health=1;
 CHECK(small.restoreHostiles({child}));
 CHECK(small.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,1));
 CHECK(small.hostiles().empty());
 bool cream=false;
 for(const auto& drop:small.drops())cream=cream||drop.item==itemId("minecraft:magma_cream");
 CHECK(cream);
}
void testWitherBossAndShulkerCombat(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager wither;
 CHECK(wither.spawnHostile(HostileKind::Wither,14.5f,1.0f,8.5f,0xA117E2U));
 CHECK(wither.hostiles()[0].health==300);
 HostileMob readyWither=wither.hostiles()[0];readyWither.attackCooldown=0.0f;
 CHECK(wither.restoreHostiles({readyWither}));
 wither.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(!wither.projectiles().empty());
 if(!wither.projectiles().empty())CHECK(wither.projectiles()[0].kind==ProjectileKind::WitherSkull);
 for(int i=0;i<15;++i)wither.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(SurvivalSystem::hasEffect(survival,StatusEffectKind::Wither));
 CHECK(wither.hostiles().size()==1);
 CHECK(wither.hostiles()[0].health==300);

 PlayerState shulkerPlayer;shulkerPlayer.x=8.5f;shulkerPlayer.y=1.0f;shulkerPlayer.z=8.5f;
 SurvivalState shulkerSurvival;Inventory shulkerInventory;EntityManager shulker;
 CHECK(shulker.spawnHostile(HostileKind::Shulker,14.5f,1.0f,8.5f,0x5A017U));
 CHECK(shulker.hostiles()[0].health==30);
 HostileMob readyShulker=shulker.hostiles()[0];readyShulker.attackCooldown=0.0f;
 CHECK(shulker.restoreHostiles({readyShulker}));
 for(int i=0;i<25;++i)shulker.updateHostiles(world,0.1f,shulkerPlayer,shulkerSurvival,shulkerInventory);
 CHECK(SurvivalSystem::hasEffect(shulkerSurvival,StatusEffectKind::Levitation));
 CHECK(shulkerPlayer.velocityY>0.0f);
 CHECK(shulker.hostiles().size()==1);
}
void testWardenSonicBoomAndKnockbackResistance(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 CHECK(world.setBlock(12,2,8,kStone));
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager warden;
 CHECK(warden.spawnHostile(HostileKind::Warden,15.5f,1.0f,8.5f,0xA4D3U));
 CHECK(warden.hostiles()[0].health==500);
 HostileMob ready=warden.hostiles()[0];ready.attackCooldown=0.0f;
 CHECK(warden.restoreHostiles({ready}));
 for(int i=0;i<15;++i)warden.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health==8);
 CHECK(warden.projectiles().empty());
 CHECK(world.getBlock(12,2,8)==kStone);
 EntityManager melee;
 CHECK(melee.spawnHostile(HostileKind::Warden,10.5f,1.0f,8.5f,0xA4D4U));
 CHECK(melee.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,4.0f,10));
 CHECK(melee.hostiles()[0].health==490);
 CHECK(melee.hostiles()[0].knockbackX==0.0f&&melee.hostiles()[0].knockbackZ==0.0f);
 CHECK(melee.drops().empty());
 PlayerState closePlayer;closePlayer.x=8.5f;closePlayer.y=1.0f;closePlayer.z=8.5f;
 SurvivalState closeSurvival;Inventory closeInventory;EntityManager closeWarden;
 CHECK(closeWarden.spawnHostile(HostileKind::Warden,9.5f,1.0f,8.5f,0xA4D5U));
 HostileMob readyClose=closeWarden.hostiles()[0];readyClose.attackCooldown=0.0f;
 CHECK(closeWarden.restoreHostiles({readyClose}));
 closeWarden.updateHostiles(world,0.1f,closePlayer,closeSurvival,closeInventory);
 CHECK(closeSurvival.health==5);
 CHECK(std::fabs(closePlayer.velocityX)+std::fabs(closePlayer.velocityZ)>0.1f);
}
void testBlazeAndGhastFireballs(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager blaze;
 CHECK(blaze.spawnHostile(HostileKind::Blaze,13.5f,1.0f,8.5f,0xB1A2EU));
 HostileMob readyBlaze=blaze.hostiles()[0];readyBlaze.attackCooldown=0.0f;
 CHECK(blaze.restoreHostiles({readyBlaze}));
 for(int i=0;i<14;++i)blaze.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health<20);
 CHECK(SurvivalSystem::hasEffect(survival,StatusEffectKind::Burning));
 CHECK(blaze.projectiles().empty());

 ChunkManager ghastWorld(4,4);Chunk* ghastFloor=ghastWorld.createChunk({0,0});CHECK(ghastFloor!=nullptr);
 if(ghastFloor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)ghastFloor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)ghastWorld.setSkyLight(x,2,z,15);
 CHECK(ghastWorld.setBlock(10,2,8,kStone));
 PlayerState ghastPlayer;ghastPlayer.x=8.5f;ghastPlayer.y=1.0f;ghastPlayer.z=8.5f;
 SurvivalState ghastSurvival;Inventory ghastInventory;EntityManager ghast;
 CHECK(ghast.spawnHostile(HostileKind::Ghast,14.5f,1.0f,8.5f,0x6A457U));
 HostileMob readyGhast=ghast.hostiles()[0];readyGhast.attackCooldown=0.0f;
 CHECK(ghast.restoreHostiles({readyGhast}));
 for(int i=0;i<14;++i)ghast.updateHostiles(ghastWorld,0.1f,ghastPlayer,ghastSurvival,ghastInventory);
 CHECK(ghastSurvival.health<20);
 CHECK(SurvivalSystem::hasEffect(ghastSurvival,StatusEffectKind::Burning));
 CHECK(ghastWorld.getBlock(10,2,8)==kAir);
}
void testGuardianAndRavagerCombat(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<16;++z)for(int x=0;x<16;++x){
  world.setSkyLight(x,2,z,15);
  for(int y=1;y<=3;++y)world.setBlock(x,y,z,kWater);
 }
 PlayerState player;player.x=7.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager guardian;
 CHECK(guardian.spawnHostile(HostileKind::Guardian,13.5f,1.0f,8.5f,0x6A4D1U));
 CHECK(guardian.hostiles()[0].health==30);
 HostileMob readyGuardian=guardian.hostiles()[0];readyGuardian.attackCooldown=0.0f;
 CHECK(guardian.restoreHostiles({readyGuardian}));
 const int playerHealth=survival.health;
 for(int i=0;i<5;++i)guardian.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health==playerHealth-4);
 CHECK(guardian.projectiles().empty());

 PlayerState elderPlayer;elderPlayer.x=7.5f;elderPlayer.y=1.0f;elderPlayer.z=8.5f;
 SurvivalState elderSurvival;Inventory elderInventory;EntityManager elder;
 CHECK(elder.spawnHostile(HostileKind::ElderGuardian,13.5f,1.0f,8.5f,0x6A4D2U));
 CHECK(elder.hostiles()[0].health==80);
 HostileMob readyElder=elder.hostiles()[0];readyElder.attackCooldown=0.0f;
 CHECK(elder.restoreHostiles({readyElder}));
 for(int i=0;i<5;++i)elder.updateHostiles(world,0.1f,elderPlayer,elderSurvival,elderInventory);
 CHECK(elderSurvival.health==12);
 CHECK(elder.projectiles().empty());

 ChunkManager land(4,4);Chunk* landFloor=land.createChunk({0,0});CHECK(landFloor!=nullptr);
 if(landFloor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)landFloor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)land.setSkyLight(x,2,z,15);
 PlayerState ravagerPlayer;ravagerPlayer.x=8.5f;ravagerPlayer.y=1.0f;ravagerPlayer.z=8.5f;
 SurvivalState ravagerSurvival;Inventory ravagerInventory;EntityManager ravager;
 CHECK(ravager.spawnHostile(HostileKind::Ravager,12.5f,1.0f,8.5f,0x6A4D3U));
 CHECK(ravager.hostiles()[0].health==60);
 HostileMob readyRavager=ravager.hostiles()[0];readyRavager.attackCooldown=0.0f;
 CHECK(ravager.restoreHostiles({readyRavager}));
 for(int i=0;i<8;++i)ravager.updateHostiles(land,0.1f,ravagerPlayer,ravagerSurvival,ravagerInventory);
 CHECK(ravagerSurvival.health==12);
 CHECK(ravager.hostiles().size()==1);
}
void testIllagerCombatVariants(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager pillager;
 CHECK(pillager.spawnHostile(HostileKind::Pillager,14.5f,1.0f,8.5f,0xB111U));
 HostileMob readyPillager=pillager.hostiles()[0];readyPillager.attackCooldown=0.0f;
 CHECK(pillager.restoreHostiles({readyPillager}));
 const int startHealth=survival.health;
 for(int i=0;i<14;++i)pillager.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(survival.health==startHealth-4);
 CHECK(pillager.projectiles().empty());

 PlayerState vindicatorPlayer;vindicatorPlayer.x=8.5f;vindicatorPlayer.y=1.0f;vindicatorPlayer.z=8.5f;
 SurvivalState vindicatorSurvival;Inventory vindicatorInventory;EntityManager vindicator;
 CHECK(vindicator.spawnHostile(HostileKind::Vindicator,9.6f,1.0f,8.5f,0xB112U));
 HostileMob readyVindicator=vindicator.hostiles()[0];readyVindicator.attackCooldown=0.0f;
 CHECK(vindicator.restoreHostiles({readyVindicator}));
 vindicator.updateHostiles(world,0.1f,vindicatorPlayer,vindicatorSurvival,vindicatorInventory);
 CHECK(vindicatorSurvival.health==13);

 PlayerState evokerPlayer;evokerPlayer.x=8.5f;evokerPlayer.y=1.0f;evokerPlayer.z=8.5f;
 SurvivalState evokerSurvival;Inventory evokerInventory;EntityManager evoker;
 CHECK(evoker.spawnHostile(HostileKind::Evoker,13.5f,1.0f,8.5f,0xB113U));
 HostileMob readyEvoker=evoker.hostiles()[0];readyEvoker.attackCooldown=0.0f;
 CHECK(evoker.restoreHostiles({readyEvoker}));
 for(int i=0;i<14;++i)evoker.updateHostiles(world,0.1f,evokerPlayer,evokerSurvival,evokerInventory);
 CHECK(evokerSurvival.health==14);
 CHECK(SurvivalSystem::hasEffect(evokerSurvival,StatusEffectKind::Weakness));
 CHECK(evoker.projectiles().empty());
}
void testPhantomFlightDivingAndLoot(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager flyer;
 CHECK(flyer.spawnHostile(HostileKind::Phantom,13.5f,8.0f,8.5f,0xFA17U));
 const float initialX=flyer.hostiles()[0].x,initialY=flyer.hostiles()[0].y,initialZ=flyer.hostiles()[0].z;
 for(int i=0;i<20;++i)flyer.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(flyer.hostiles().size()==1);
 if(!flyer.hostiles().empty()){
  const auto& phantom=flyer.hostiles()[0];
  CHECK(std::fabs(phantom.x-initialX)+std::fabs(phantom.y-initialY)+std::fabs(phantom.z-initialZ)>1.0f);
  CHECK(phantom.y>1.0f);
  CHECK(phantom.fuseTimer>0.0f);
 }
 EntityManager attacker;
 CHECK(attacker.spawnHostile(HostileKind::Phantom,10.5f,1.0f,8.5f,0xFA18U));
 CHECK(attacker.hasHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f));
 CHECK(attacker.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,20));
 CHECK(attacker.hostiles().empty());
 bool membrane=false;
 for(const auto& drop:attacker.drops())if(drop.item==itemId("minecraft:phantom_membrane"))membrane=true;
 CHECK(membrane);
}
void testEndermanTeleportAndDrops(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 CHECK(entities.spawnHostile(HostileKind::Enderman,11.5f,1.0f,8.5f,0xE11D3U));
 CHECK(entities.hostiles()[0].health==40);
 const float startX=entities.hostiles()[0].x,startZ=entities.hostiles()[0].z;
 CHECK(entities.hasHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,4.0f));
 CHECK(entities.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,4.0f,2));
 CHECK(entities.hostiles()[0].primed);
 entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(!entities.hostiles()[0].primed);
 CHECK(std::fabs(entities.hostiles()[0].x-startX)+std::fabs(entities.hostiles()[0].z-startZ)>2.0f);
 CHECK(entities.hostiles()[0].health==38);
 HostileMob waterMob=entities.hostiles()[0];
 const float waterStartX=waterMob.x,waterStartZ=waterMob.z;
 const int wx=static_cast<int>(std::floor(waterMob.x)),wz=static_cast<int>(std::floor(waterMob.z));
 CHECK(world.setBlock(wx,1,wz,kWater));
 CHECK(world.setBlock(wx,2,wz,kWater));
 CHECK(world.setBlock(wx,3,wz,kWater));
 entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(world.getBlock(static_cast<int>(std::floor(entities.hostiles()[0].x)),
                      static_cast<int>(std::floor(entities.hostiles()[0].y+0.5f)),
                      static_cast<int>(std::floor(entities.hostiles()[0].z)))!=kWater);
 CHECK(std::fabs(entities.hostiles()[0].x-waterStartX)+std::fabs(entities.hostiles()[0].z-waterStartZ)>1.0f);
 EntityManager lethal;
 CHECK(lethal.spawnHostile(HostileKind::Enderman,11.5f,1.0f,8.5f,0xE11D4U));
 CHECK(lethal.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,4.0f,40));
 CHECK(lethal.hostiles().empty());
 CHECK(!lethal.drops().empty());
 CHECK(lethal.drops()[0].item==itemId("minecraft:ender_pearl"));
 HostileMob invalidEnderman;invalidEnderman.health=41;invalidEnderman.kind=HostileKind::Enderman;
 CHECK(!lethal.restoreHostiles({invalidEnderman}));
 CHECK(lethal.hostiles().empty());
}
void testMagmaCubeSplittingAndDamage(){
 using namespace voxelcraft;
 EntityManager large;
 CHECK(large.spawnHostile(HostileKind::MagmaCube,10.5f,1.0f,8.5f,0x6A6A1U));
 CHECK(large.hostiles()[0].size==2&&large.hostiles()[0].health==4);
 CHECK(large.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,4));
 CHECK(large.hostiles().size()>=2&&large.hostiles().size()<=3);
 for(const auto& child:large.hostiles()){
  CHECK(child.kind==HostileKind::MagmaCube);
  CHECK(child.size==1&&child.health==1);
 }
 EntityManager small;
 CHECK(small.spawnHostile(HostileKind::MagmaCube,10.5f,1.0f,8.5f,0x6A6A2U));
 HostileMob tiny=small.hostiles()[0];tiny.size=1;tiny.health=1;
 CHECK(small.restoreHostiles({tiny}));
 CHECK(small.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,1));
 CHECK(small.hostiles().empty());
 bool cream=false;
 for(const auto& drop:small.drops())cream=cream||drop.item==itemId("minecraft:magma_cream");
 CHECK(cream);
}
void testSlimeSplittingAndSmallLoot(){
 using namespace voxelcraft;
 EntityManager large;
 CHECK(large.spawnHostile(HostileKind::Slime,10.5f,1.0f,8.5f,22U));
 CHECK(large.hostiles().size()==1);
 CHECK(large.hostiles()[0].size==2&&large.hostiles()[0].health==4);
 CHECK(large.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,4));
 CHECK(large.hostiles().size()>=2&&large.hostiles().size()<=3);
 for(const auto& child:large.hostiles()){
  CHECK(child.kind==HostileKind::Slime);
  CHECK(child.size==1&&child.health==1);
 }
 EntityManager small;
 CHECK(small.spawnHostile(HostileKind::Slime,10.5f,1.0f,8.5f,23U));
 HostileMob tiny=small.hostiles()[0];tiny.size=1;tiny.health=1;
 CHECK(small.restoreHostiles({tiny}));
 CHECK(small.attackHostileTarget(8.5f,1.9f,8.5f,1.0f,0.0f,0.0f,3.0f,1));
 CHECK(small.hostiles().empty());
 bool slimeBall=false;
 for(const auto& drop:small.drops())if(drop.item==itemId("minecraft:slime_ball"))slimeBall=true;
 CHECK(slimeBall);
}
void testSpiderWallClimbing(){
 using namespace voxelcraft;
 ChunkManager world(4,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int y=1;y<=6;++y)CHECK(world.setBlock(10,y,8,kStone));
 for(int z=0;z<64;++z)for(int x=0;x<64;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=13.0f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager spider;
 CHECK(spider.spawnHostile(HostileKind::Spider,8.5f,1.0f,8.5f,0x5A1D3U));
 for(int i=0;i<35;++i)spider.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(spider.hostiles().size()==1);
 if(!spider.hostiles().empty()){
  CHECK(spider.hostiles()[0].y>2.0f);
  CHECK(spider.hostiles()[0].x>9.0f);
  CHECK(spider.hostiles()[0].y<8.0f);
 }
 CHECK(world.getBlock(10,3,8)==kStone);
}
void testHostileNavigationAroundObstacles(){
 using namespace voxelcraft;
 ChunkManager world(2,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=6;z<=10;++z){CHECK(world.setBlock(10,1,z,kStone));CHECK(world.setBlock(10,2,z,kStone));}
 PlayerState player;player.x=12.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 CHECK(entities.spawnHostile(HostileKind::Zombie,8.5f,1.0f,8.5f,0x515151U));
 const float initialZ=entities.hostiles().empty()?0.0f:entities.hostiles()[0].z;
 for(int i=0;i<80;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(entities.hostiles().size()==1);
 if(!entities.hostiles().empty()){
  const auto& mob=entities.hostiles()[0];
  CHECK(mob.x>10.5f);
  CHECK(std::fabs(mob.z-initialZ)>0.1f);
  CHECK(world.getBlock(static_cast<int>(std::floor(mob.x)),static_cast<int>(std::floor(mob.y)),static_cast<int>(std::floor(mob.z)))==kAir);
 }
}
void testNaturalHostileSpawnLightConditions(){
 using namespace voxelcraft;
 ChunkManager world(96,2);
 for(int cz=0;cz<8;++cz)for(int cx=0;cx<8;++cx){
  Chunk* chunk=world.createChunk({cx,cz});CHECK(chunk!=nullptr);
  if(chunk)for(int z=0;z<16;++z)for(int x=0;x<16;++x)chunk->setLocal(x,0,z,kStone);
 }
 for(int z=0;z<128;++z)for(int x=0;x<128;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=64.5f;player.y=1.0f;player.z=64.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 for(int i=0;i<90;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(entities.hostiles().empty());
 for(int z=0;z<128;++z)for(int x=0;x<128;++x)world.setSkyLight(x,2,z,0);
 for(int i=0;i<90;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(!entities.hostiles().empty());
 CHECK(entities.hostiles().size()<=32);
 for(const auto& mob:entities.hostiles()){
  CHECK(mob.x>=0.0f&&mob.x<128.0f&&mob.z>=0.0f&&mob.z<128.0f);
  CHECK(mob.y>=1.0f);
 }
}
void testNaturalDrownedSpawnUnderwater(){
 using namespace voxelcraft;
 ChunkManager world(96,2);
 for(int cz=0;cz<8;++cz)for(int cx=0;cx<8;++cx){
  Chunk* chunk=world.createChunk({cx,cz});CHECK(chunk!=nullptr);
  if(chunk){
   for(int z=0;z<16;++z)for(int x=0;x<16;++x){
    chunk->setLocal(x,0,z,kStone);
    chunk->setLocal(x,1,z,kWater);
    chunk->setLocal(x,2,z,kWater);
   }
  }
 }
 for(int z=0;z<128;++z)for(int x=0;x<128;++x){world.setSkyLight(x,2,z,0);world.setBlockLight(x,2,z,0);}
 PlayerState player;player.x=64.5f;player.y=1.0f;player.z=64.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 for(int i=0;i<10;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 bool drownedSpawned=false;
 for(const auto& mob:entities.hostiles())drownedSpawned=drownedSpawned||mob.kind==HostileKind::Drowned;
 CHECK(drownedSpawned);
}
void testPotionSplashOnBlockImpact(){
 using namespace voxelcraft;
 ChunkManager world(2,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<16;++z)for(int x=0;x<16;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 CHECK(entities.restoreProjectiles({{8.5f,1.02f,8.5f,0.0f,-1.0f,0.0f,1.0f,ProjectileKind::PoisonPotion}}));
 entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(entities.projectiles().empty());
 CHECK(SurvivalSystem::hasEffect(survival,StatusEffectKind::Poison));
}
void testHostileSunlightBurn(){
 using namespace voxelcraft;
 ChunkManager world(2,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 for(int z=0;z<16;++z)for(int x=0;x<16;++x)world.setSkyLight(x,2,z,15);
 PlayerState player;player.x=1.5f;player.y=1.0f;player.z=1.5f;
 SurvivalState survival;Inventory inventory;EntityManager entities;
 CHECK(entities.spawnHostile(HostileKind::Zombie,12.5f,1.0f,1.5f,321U));
 for(int i=0;i<11;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(entities.hostiles().size()==1);
 if(!entities.hostiles().empty()){
  CHECK(entities.hostiles()[0].health==18);
  CHECK(entities.hostiles()[0].burningTimer>=0.0f&&entities.hostiles()[0].burningTimer<1.0f);
 }
 for(int z=0;z<16;++z)for(int x=0;x<16;++x)world.setSkyLight(x,2,z,0);
 const int healthAfterSun=entities.hostiles().empty()?0:entities.hostiles()[0].health;
 for(int i=0;i<5;++i)entities.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(entities.hostiles().size()==1);
 if(!entities.hostiles().empty()){
  CHECK(entities.hostiles()[0].health==healthAfterSun);
  CHECK(entities.hostiles()[0].burningTimer==0.0f);
 }
}
void testHostileEntityPersistence(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-hostile-store.vxe";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 ChunkManager world(2,4);Chunk* floor=world.createChunk({0,0});CHECK(floor!=nullptr);
 if(floor)for(int z=0;z<16;++z)for(int x=0;x<16;++x)floor->setLocal(x,0,z,kStone);
 EntityManager source;
 CHECK(source.spawnHostile(HostileKind::Creeper,9.5f,1.0f,8.5f,0x12345U));
 PlayerState player;player.x=8.5f;player.y=1.0f;player.z=8.5f;
 SurvivalState survival;Inventory inventory;
 for(int i=0;i<5;++i)source.updateHostiles(world,0.1f,player,survival,inventory);
 CHECK(source.hostiles().size()==1);
 if(!source.hostiles().empty())CHECK(source.hostiles()[0].primed&&source.hostiles()[0].fuseTimer>0.0f);
 EntityManager ranged;
 CHECK(ranged.spawnHostile(HostileKind::Skeleton,14.0f,1.0f,8.5f,91U));
 PlayerState rangedPlayer;rangedPlayer.x=5.0f;rangedPlayer.y=1.0f;rangedPlayer.z=8.5f;
 SurvivalState rangedSurvival;Inventory rangedInventory;
 for(int i=0;i<15;++i)ranged.updateHostiles(world,0.1f,rangedPlayer,rangedSurvival,rangedInventory);
 CHECK(!ranged.projectiles().empty());
 auto persistedProjectiles=ranged.projectiles();
 persistedProjectiles.push_back({6.0f,2.2f,8.5f,0.0f,0.5f,0.0f,1.5f,ProjectileKind::PoisonPotion});
 persistedProjectiles.push_back({6.2f,2.3f,8.5f,0.1f,0.5f,0.0f,1.5f,ProjectileKind::SlownessArrow});
 persistedProjectiles.push_back({6.4f,2.4f,8.5f,0.2f,0.5f,0.0f,1.5f,ProjectileKind::Trident});
 persistedProjectiles.push_back({6.6f,2.5f,8.5f,0.3f,0.5f,0.0f,1.5f,ProjectileKind::SlownessPotion});
 persistedProjectiles.push_back({6.8f,2.6f,8.5f,0.4f,0.5f,0.0f,1.5f,ProjectileKind::WeaknessPotion});
 persistedProjectiles.push_back({7.0f,2.7f,8.5f,0.5f,0.5f,0.0f,1.5f,ProjectileKind::CrossbowBolt});
 persistedProjectiles.push_back({7.2f,2.8f,8.5f,0.6f,0.5f,0.0f,1.5f,ProjectileKind::EvokerBolt});
 persistedProjectiles.push_back({7.4f,2.9f,8.5f,20.0f,0.0f,0.0f,1.5f,ProjectileKind::GuardianBeam});
 persistedProjectiles.push_back({7.6f,3.0f,8.5f,22.0f,0.0f,0.0f,1.5f,ProjectileKind::ElderGuardianBeam});
 persistedProjectiles.push_back({7.8f,3.1f,8.5f,8.0f,0.0f,0.0f,2.5f,ProjectileKind::Fireball});
 persistedProjectiles.push_back({8.0f,3.2f,8.5f,8.0f,0.0f,0.0f,2.5f,ProjectileKind::LargeFireball});
 persistedProjectiles.push_back({8.2f,3.3f,8.5f,24.0f,0.0f,0.0f,1.5f,ProjectileKind::SonicBoom});
 persistedProjectiles.push_back({8.4f,3.4f,8.5f,10.0f,0.0f,0.0f,2.0f,ProjectileKind::WindCharge});
 persistedProjectiles.push_back({8.6f,3.5f,8.5f,9.0f,0.0f,0.0f,1.5f,ProjectileKind::PoisonArrow});
 persistedProjectiles.push_back({8.8f,3.6f,8.5f,6.0f,0.0f,0.0f,1.5f,ProjectileKind::ShulkerBullet});
 persistedProjectiles.push_back({9.0f,3.7f,8.5f,20.0f,0.0f,0.0f,1.5f,ProjectileKind::WitherSkull});
 CHECK(ranged.restoreProjectiles(persistedProjectiles));
 for(const auto& mob:ranged.hostiles())CHECK(source.spawnHostile(mob.kind,mob.x,mob.y,mob.z,mob.randomState));
 if(!ranged.projectiles().empty())CHECK(source.restoreProjectiles(ranged.projectiles()));
 HostileMob burningMob;burningMob.kind=HostileKind::Zombie;burningMob.x=12.5f;burningMob.y=1.0f;burningMob.z=12.5f;burningMob.burningTimer=0.55f;
 auto mobsWithBurningState=source.hostiles();mobsWithBurningState.push_back(burningMob);
 HostileMob drownedMob;drownedMob.kind=HostileKind::Drowned;drownedMob.x=11.5f;drownedMob.y=2.0f;drownedMob.z=12.5f;
 HostileMob strayMob;strayMob.kind=HostileKind::Stray;strayMob.x=13.5f;strayMob.y=1.0f;strayMob.z=12.5f;
 HostileMob largeSlime;largeSlime.kind=HostileKind::Slime;largeSlime.size=4;largeSlime.health=16;largeSlime.x=10.5f;largeSlime.y=1.0f;largeSlime.z=12.5f;
 HostileMob largeMagma;largeMagma.kind=HostileKind::MagmaCube;largeMagma.size=4;largeMagma.health=16;largeMagma.x=10.5f;largeMagma.y=1.0f;largeMagma.z=13.5f;
 HostileMob savedEnderman;savedEnderman.kind=HostileKind::Enderman;savedEnderman.health=40;savedEnderman.x=14.5f;savedEnderman.y=1.0f;savedEnderman.z=12.5f;savedEnderman.primed=true;
 HostileMob savedPhantom;savedPhantom.kind=HostileKind::Phantom;savedPhantom.health=20;savedPhantom.x=14.0f;savedPhantom.y=8.0f;savedPhantom.z=10.5f;savedPhantom.fuseTimer=4.2f;
 HostileMob savedPillager;savedPillager.kind=HostileKind::Pillager;savedPillager.health=24;savedPillager.x=13.5f;savedPillager.y=1.0f;savedPillager.z=12.5f;
 HostileMob savedVindicator;savedVindicator.kind=HostileKind::Vindicator;savedVindicator.health=24;savedVindicator.x=12.5f;savedVindicator.y=1.0f;savedVindicator.z=11.5f;
 HostileMob savedEvoker;savedEvoker.kind=HostileKind::Evoker;savedEvoker.health=24;savedEvoker.x=11.5f;savedEvoker.y=1.0f;savedEvoker.z=10.5f;
 HostileMob savedGuardian;savedGuardian.kind=HostileKind::Guardian;savedGuardian.health=30;savedGuardian.x=10.5f;savedGuardian.y=1.0f;savedGuardian.z=9.5f;
 HostileMob savedElderGuardian;savedElderGuardian.kind=HostileKind::ElderGuardian;savedElderGuardian.health=80;savedElderGuardian.x=9.5f;savedElderGuardian.y=1.0f;savedElderGuardian.z=9.5f;
 HostileMob savedRavager;savedRavager.kind=HostileKind::Ravager;savedRavager.health=60;savedRavager.x=8.5f;savedRavager.y=1.0f;savedRavager.z=9.5f;
 HostileMob savedVex;savedVex.kind=HostileKind::Vex;savedVex.health=14;savedVex.x=8.5f;savedVex.y=4.0f;savedVex.z=9.5f;savedVex.fuseTimer=4.2f;
 HostileMob savedBlaze;savedBlaze.kind=HostileKind::Blaze;savedBlaze.health=20;savedBlaze.x=7.5f;savedBlaze.y=4.0f;savedBlaze.z=9.5f;savedBlaze.fuseTimer=4.5f;
 HostileMob savedGhast;savedGhast.kind=HostileKind::Ghast;savedGhast.health=10;savedGhast.x=6.5f;savedGhast.y=8.0f;savedGhast.z=9.5f;savedGhast.fuseTimer=3.5f;
 HostileMob savedWarden;savedWarden.kind=HostileKind::Warden;savedWarden.health=500;savedWarden.x=7.5f;savedWarden.y=1.0f;savedWarden.z=9.5f;
 HostileMob savedBreeze;savedBreeze.kind=HostileKind::Breeze;savedBreeze.health=30;savedBreeze.x=7.0f;savedBreeze.y=1.0f;savedBreeze.z=9.5f;
 HostileMob savedBogged;savedBogged.kind=HostileKind::Bogged;savedBogged.health=16;savedBogged.x=6.5f;savedBogged.y=1.0f;savedBogged.z=9.5f;
 HostileMob savedWitherSkeleton;savedWitherSkeleton.kind=HostileKind::WitherSkeleton;savedWitherSkeleton.health=20;savedWitherSkeleton.x=5.5f;savedWitherSkeleton.y=1.0f;savedWitherSkeleton.z=9.5f;
 HostileMob savedPiglin;savedPiglin.kind=HostileKind::Piglin;savedPiglin.health=16;savedPiglin.x=5.0f;savedPiglin.y=1.0f;savedPiglin.z=10.5f;savedPiglin.primed=true;
 HostileMob savedBrute;savedBrute.kind=HostileKind::PiglinBrute;savedBrute.health=50;savedBrute.x=4.0f;savedBrute.y=1.0f;savedBrute.z=10.5f;
 HostileMob savedHoglin;savedHoglin.kind=HostileKind::Hoglin;savedHoglin.health=40;savedHoglin.x=3.0f;savedHoglin.y=1.0f;savedHoglin.z=10.5f;
 HostileMob savedZoglin;savedZoglin.kind=HostileKind::Zoglin;savedZoglin.health=40;savedZoglin.x=2.0f;savedZoglin.y=1.0f;savedZoglin.z=10.5f;
 HostileMob savedZombieVillager;savedZombieVillager.kind=HostileKind::ZombieVillager;savedZombieVillager.health=20;savedZombieVillager.x=1.0f;savedZombieVillager.y=1.0f;savedZombieVillager.z=10.5f;
 HostileMob savedSilverfish;savedSilverfish.kind=HostileKind::Silverfish;savedSilverfish.health=8;savedSilverfish.x=5.0f;savedSilverfish.y=1.0f;savedSilverfish.z=11.5f;
 HostileMob savedEndermite;savedEndermite.kind=HostileKind::Endermite;savedEndermite.health=8;savedEndermite.x=4.0f;savedEndermite.y=1.0f;savedEndermite.z=11.5f;
 HostileMob savedShulker;savedShulker.kind=HostileKind::Shulker;savedShulker.health=30;savedShulker.x=3.0f;savedShulker.y=1.0f;savedShulker.z=11.5f;
 HostileMob savedWither;savedWither.kind=HostileKind::Wither;savedWither.health=300;savedWither.x=2.0f;savedWither.y=5.0f;savedWither.z=11.5f;
 mobsWithBurningState.push_back(savedShulker);mobsWithBurningState.push_back(savedWither);mobsWithBurningState.push_back(savedBogged);mobsWithBurningState.push_back(savedWitherSkeleton);mobsWithBurningState.push_back(savedPiglin);mobsWithBurningState.push_back(savedBrute);mobsWithBurningState.push_back(savedHoglin);mobsWithBurningState.push_back(savedZoglin);mobsWithBurningState.push_back(savedZombieVillager);mobsWithBurningState.push_back(savedSilverfish);mobsWithBurningState.push_back(savedEndermite);mobsWithBurningState.push_back(savedVex);mobsWithBurningState.push_back(savedBlaze);mobsWithBurningState.push_back(savedGhast);mobsWithBurningState.push_back(savedWarden);mobsWithBurningState.push_back(savedBreeze);mobsWithBurningState.push_back(drownedMob);mobsWithBurningState.push_back(strayMob);mobsWithBurningState.push_back(largeSlime);mobsWithBurningState.push_back(largeMagma);mobsWithBurningState.push_back(savedEnderman);mobsWithBurningState.push_back(savedPhantom);mobsWithBurningState.push_back(savedPillager);mobsWithBurningState.push_back(savedVindicator);mobsWithBurningState.push_back(savedEvoker);mobsWithBurningState.push_back(savedGuardian);mobsWithBurningState.push_back(savedElderGuardian);mobsWithBurningState.push_back(savedRavager);
 CHECK(source.restoreHostiles(mobsWithBurningState));
 const auto beforeMobs=source.hostiles();const auto beforeProjectiles=source.projectiles();
 std::string error;CHECK(EntityStore::save(source,path,&error));CHECK(error.empty());
 EntityManager restored;CHECK(EntityStore::load(restored,path,&error));CHECK(error.empty());
 CHECK(restored.hostiles().size()==beforeMobs.size());
 CHECK(restored.projectiles().size()==beforeProjectiles.size());
 if(restored.hostiles().size()==beforeMobs.size())for(std::size_t i=0;i<beforeMobs.size();++i){
  const auto& a=beforeMobs[i];const auto& b=restored.hostiles()[i];
  CHECK(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.health==b.health);
  CHECK(a.attackCooldown==b.attackCooldown&&a.fuseTimer==b.fuseTimer&&a.burningTimer==b.burningTimer&&a.primed==b.primed);
  CHECK(a.knockbackX==b.knockbackX&&a.knockbackZ==b.knockbackZ&&a.randomState==b.randomState&&a.kind==b.kind&&a.size==b.size);
 }
 if(restored.projectiles().size()==beforeProjectiles.size())for(std::size_t i=0;i<beforeProjectiles.size();++i){
  const auto& a=beforeProjectiles[i];const auto& b=restored.projectiles()[i];
  CHECK(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.velocityX==b.velocityX&&a.velocityY==b.velocityY&&a.velocityZ==b.velocityZ);
  CHECK(a.lifetime==b.lifetime&&a.kind==b.kind);
 }
 std::filesystem::remove(path,ignored);
}
void testEntityStoreLegacyVersionCompatibility(){
 using namespace voxelcraft;
 const auto path=std::filesystem::temp_directory_path()/"voxelcraft-entity-legacy.vxe";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 for(std::uint32_t version:{1U,2U,3U}){
  std::vector<std::uint8_t> bytes={'V','X','E','N','T','I','T','Y'};
  put32(bytes,version);put32(bytes,0);
  if(version>=2U){
   put32(bytes,1);
   putFloat(bytes,2.0f);putFloat(bytes,3.0f);putFloat(bytes,4.0f);putFloat(bytes,90.0f);
   put32(bytes,7);putFloat(bytes,1.25f);putFloat(bytes,0.5f);
   if(version>=3U){putFloat(bytes,1.25f);putFloat(bytes,-0.5f);}
   put32(bytes,0x12345678U);bytes.push_back(static_cast<std::uint8_t>(AnimalKind::Sheep));
  }
  put32(bytes,testCrc32(bytes.data(),bytes.size()));
  {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));}
  EntityManager loaded;std::string error;
  CHECK(EntityStore::load(loaded,path,&error));CHECK(error.empty());
  CHECK(loaded.animals().size()==(version>=2U?1U:0U));
  CHECK(loaded.hostiles().empty()&&loaded.projectiles().empty());
  if(version>=2U&&!loaded.animals().empty()){
   const auto& animal=loaded.animals()[0];
   CHECK(animal.x==2.0f&&animal.y==3.0f&&animal.z==4.0f&&animal.yaw==90.0f);
   CHECK(animal.health==7&&animal.randomState==0x12345678U);
   if(version==2U)CHECK(animal.knockbackX==0.0f&&animal.knockbackZ==0.0f);
   else CHECK(animal.knockbackX==1.25f&&animal.knockbackZ==-0.5f);
  }
 }
 std::vector<std::uint8_t> versionFour={'V','X','E','N','T','I','T','Y'};
 put32(versionFour,4);put32(versionFour,0);put32(versionFour,0);put32(versionFour,1);put32(versionFour,0);
 putFloat(versionFour,5.0f);putFloat(versionFour,1.0f);putFloat(versionFour,6.0f);putFloat(versionFour,180.0f);
 put32(versionFour,20);putFloat(versionFour,0.75f);putFloat(versionFour,0.0f);
 putFloat(versionFour,0.5f);putFloat(versionFour,-0.25f);put32(versionFour,0xABCDEF01U);
 versionFour.push_back(static_cast<std::uint8_t>(HostileKind::Zombie));versionFour.push_back(0U);
 put32(versionFour,testCrc32(versionFour.data(),versionFour.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(versionFour.data()),static_cast<std::streamsize>(versionFour.size()));}
 EntityManager v4Loaded;std::string v4Error;CHECK(EntityStore::load(v4Loaded,path,&v4Error));CHECK(v4Error.empty());
 CHECK(v4Loaded.hostiles().size()==1&&v4Loaded.hostiles()[0].burningTimer==0.0f);
 CHECK(v4Loaded.hostiles()[0].x==5.0f&&v4Loaded.hostiles()[0].health==20);
 std::vector<std::uint8_t> versionFive={'V','X','E','N','T','I','T','Y'};
 put32(versionFive,5);put32(versionFive,0);put32(versionFive,0);put32(versionFive,1);put32(versionFive,0);
 putFloat(versionFive,5.0f);putFloat(versionFive,1.0f);putFloat(versionFive,6.0f);putFloat(versionFive,180.0f);
 put32(versionFive,20);putFloat(versionFive,0.75f);putFloat(versionFive,0.0f);
 putFloat(versionFive,0.0f);putFloat(versionFive,0.0f);putFloat(versionFive,0.0f);
 put32(versionFive,0xABCDEF01U);
 versionFive.push_back(static_cast<std::uint8_t>(HostileKind::Zombie));versionFive.push_back(0U);
 put32(versionFive,testCrc32(versionFive.data(),versionFive.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(versionFive.data()),static_cast<std::streamsize>(versionFive.size()));}
 EntityManager v5Loaded;std::string v5Error;CHECK(EntityStore::load(v5Loaded,path,&v5Error));CHECK(v5Error.empty());
 CHECK(v5Loaded.hostiles().size()==1&&v5Loaded.hostiles()[0].size==1);
 std::vector<std::uint8_t> truncated={'V','X','E','N','T','I','T','Y'};
 put32(truncated,5);put32(truncated,0);put32(truncated,0);put32(truncated,1);put32(truncated,0);
 put32(truncated,testCrc32(truncated.data(),truncated.size()));
 {std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(truncated.data()),static_cast<std::streamsize>(truncated.size()));}
 EntityManager retained;CHECK(retained.spawnHostile(HostileKind::Zombie,1.0f,2.0f,3.0f,77U));
 std::string error;CHECK(!EntityStore::load(retained,path,&error));CHECK(!error.empty());
 CHECK(retained.hostiles().size()==1);
 std::filesystem::remove(path,ignored);
}
void testTextureAtlasPackingAndUvMapping(){
    using namespace voxelcraft;
    std::map<std::uint16_t,RgbaImage> builtInTiles;
    for(std::uint16_t id=1;id<=21;++id){
        const RgbaImage tile=makeBuiltinBlockTexture(id);
        const RgbaImage repeated=makeBuiltinBlockTexture(id);
        CHECK(tile.valid()&&tile.width==16&&tile.height==16);
        CHECK(tile.pixels==repeated.pixels);
        bool varied=false;
        for(std::size_t i=4;i<tile.pixels.size();i+=4)
            if(tile.pixels[i]!=tile.pixels[0]||tile.pixels[i+1]!=tile.pixels[1]||tile.pixels[i+2]!=tile.pixels[2]){varied=true;break;}
        CHECK(varied);
        builtInTiles.emplace(id,tile);
    }
    TextureAtlas materialAtlas;
    std::string materialError;
    CHECK(materialAtlas.build(builtInTiles,2048,1,&materialError));
    CHECK(materialError.empty()&&materialAtlas.valid());
    CHECK(materialAtlas.width()==2048);
    for(std::uint16_t id=1;id<=21;++id){
        const TextureUv uv=materialAtlas.uvRect(id);
        CHECK(uv.u0<uv.u1&&uv.v0<uv.v1);
    }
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

void testRuntimeAutosaveAfterWorldSimulation(){
 using namespace voxelcraft;
 ChunkManager world(64,4);
 for(int z=0;z<4;++z)for(int x=0;x<4;++x){
  Chunk* chunk=world.createChunk({x,z});CHECK(chunk!=nullptr);
  if(chunk)TerrainGenerator::populate(*chunk,0xC0FFEEU);
 }
 EntityManager entities;PlayerState player;player.x=8.5f;player.z=8.5f;
 player.y=static_cast<float>(TerrainGenerator::surfaceHeight(8,8,0xC0FFEEU))+1.0f;
 SurvivalState survival;Inventory inventory;
 for(int frame=0;frame<120;++frame){
  entities.update(world,0.1f);
  entities.updateHostiles(world,0.1f,player,survival,inventory);
  SurvivalSystem::update(survival,0.1f,false);
 }
 const auto root=std::filesystem::temp_directory_path()/"voxelcraft-runtime-autosave";
 const auto playerPath=root/"player.vxp",entityPath=root/"entities.vxe";
 std::string error;
 if(!PlayerStore::save(playerPath,player,inventory,survival,&error))std::cerr<<"Runtime player autosave failed: "<<error<<"\n";
 CHECK(error.empty());
 error.clear();
 for(const auto& animal:entities.animals()){
  if(!std::isfinite(animal.x)||!std::isfinite(animal.y)||!std::isfinite(animal.z)||!std::isfinite(animal.yaw)||
     !std::isfinite(animal.thinkTimer)||!std::isfinite(animal.walkTimer)||!std::isfinite(animal.knockbackX)||!std::isfinite(animal.knockbackZ)||
     std::fabs(animal.knockbackX)>5.0f||std::fabs(animal.knockbackZ)>5.0f||animal.yaw<0.0f||animal.yaw>=360.0f||
     animal.health<1||animal.health>10||animal.thinkTimer<0.0f||animal.thinkTimer>60.0f||animal.walkTimer<0.0f||animal.walkTimer>60.0f||animal.randomState==0U||
     static_cast<std::uint8_t>(animal.kind)>static_cast<std::uint8_t>(AnimalKind::Cow))
   std::cerr<<"Invalid runtime animal x="<<animal.x<<" y="<<animal.y<<" z="<<animal.z<<" yaw="<<animal.yaw<<" health="<<animal.health<<" think="<<animal.thinkTimer<<" walk="<<animal.walkTimer<<" kb="<<animal.knockbackX<<","<<animal.knockbackZ<<" rng="<<animal.randomState<<" kind="<<static_cast<int>(animal.kind)<<"\n";
 }
 if(!EntityStore::save(entities,entityPath,&error))std::cerr<<"Runtime entity autosave failed: "<<error<<"\n";
 CHECK(error.empty());
 EntityManager restored;error.clear();
 CHECK(EntityStore::load(restored,entityPath,&error));CHECK(error.empty());
 CHECK(restored.animals().size()==entities.animals().size());
 CHECK(restored.hostiles().size()==entities.hostiles().size());
 std::error_code ignored;std::filesystem::remove_all(root,ignored);
}

void testWorldMetadataRoundTripAndCorruption(){
    using namespace voxelcraft;
    const auto path=std::filesystem::temp_directory_path()/"voxelcraft-world-metadata-test.vxmeta";
    std::error_code ignored;std::filesystem::remove(path,ignored);
    WorldMetadata source;source.seed=0xDEADBEEFU;source.generatorVersion=7;
    std::string error;
    CHECK(WorldStore::saveMetadata(source,path,&error));CHECK(error.empty());
    WorldMetadata loaded;loaded.seed=1;loaded.generatorVersion=1;
    CHECK(WorldStore::loadMetadata(loaded,path,&error));CHECK(error.empty());
    CHECK(loaded.seed==source.seed&&loaded.generatorVersion==source.generatorVersion);
    {
        std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);
        file.seekg(12);char value=0;file.read(&value,1);
        value=static_cast<char>(value^0x20);
        file.seekp(12);file.write(&value,1);
    }
    const WorldMetadata before=loaded;
    CHECK(!WorldStore::loadMetadata(loaded,path,&error));CHECK(!error.empty());
    CHECK(loaded.seed==before.seed&&loaded.generatorVersion==before.generatorVersion);
    WorldMetadata invalid;invalid.generatorVersion=0;
    CHECK(!WorldStore::saveMetadata(invalid,path,&error));
    std::filesystem::remove(path,ignored);
}
}
int main(){
    testVanillaItemRegistry();testBlockItemMappingsAndDrops();
    testBlockInteractionDefinitions();testMiningProgressAndToolRules();testNibbleStorage();testItemInventoryStackRules();testChunkSections();testNegativeCoordinates();testWorldAndDirtyBoundaries();
    testChunkLimit();testEmptyAndSingleBlockMeshes();testGreedyMesherSkipsNeighbourSamplesForAir();testGreedyMesherAppendMatchesBuild();testGreedySolidSection();testGreedyAdjacentBlocks();
    testSectionBoundarySampling();testTransparentBlockFaces();testPlayerGravityAndFloorCollision();
    testPlayerWallCollision();testBlockRaycast();testChunkMesherNeighbourAndSectionBoundaries();testChunkMesherCachedBordersMatchWorldSampling();testChunkMeshBatcherWorldCoordinates();testChunkUnloadPreservesPlayerEdits();testTerrainGenerationAndStreaming();testAsyncChunkGenerationCancellationAndDeterminism();testChunkStoreRoundTripAndCorruption();testStreamingPersistsEditsAcrossEviction();testIncrementalLightingAndEditInvalidation();testLightingAcrossChunkBoundary();testInventoryAndHotbar();testWorldGenerationFeaturesAndDeterminism();testCraftingRecipes();testSurvivalHealthHungerAndFood();testPlayerStoreRoundTripAndCorruption();testPassiveAnimalSpawningAndWander();testTextureAtlasPackingAndUvMapping();testWorldSaveLoadAndCorruption();testInventoryCursorInteractions();testEquipmentSlotsAndArmor();testBurningStatusEffect();testWitherEffectTickAndPlayerSaveV7Migration();testStatusEffects();testSelectedFoodConsumption();testPlayerStoreV1Migration();testPlayerStoreV4Migration();testPlayerStoreV3Migration();testPlayerStoreV2Migration();testPlayerStoreV5Migration();testPlayerStoreV6Migration();testPlayerStoreV8WitherMigration();testPlayerStoreStatusEffectsRoundTrip();testDroppedItemPersistence();testAnimalEntityPersistence();testHostileMobCombatAndAI();testPiglinHoglinAndSmallHostileVariants();testBoggedAndWitherSkeletonCombat();testBreezeWindChargeCombat();testWardenSonicBoomAndKnockbackResistance();testBlazeAndGhastFireballs();testVexFlyingMeleeAndWallPhasing();testGuardianAndRavagerCombat();testIllagerCombatVariants();testPhantomFlightDivingAndLoot();testEndermanTeleportAndDrops();testSlimeSplittingAndSmallLoot();testHostileNavigationAroundObstacles();testNaturalHostileSpawnLightConditions();testNaturalDrownedSpawnUnderwater();testPotionSplashOnBlockImpact();testHostileSunlightBurn();testHostileEntityPersistence();testEntityStoreLegacyVersionCompatibility();testRuntimeAutosaveAfterWorldSimulation();testWorldMetadataRoundTripAndCorruption();testDesertCactusGeneration();
    if(failures){std::cerr<<failures<<" assertion(s) failed\n";return EXIT_FAILURE;}
    std::cout<<"All VoxelCraft core test groups passed\n";return EXIT_SUCCESS;
}
