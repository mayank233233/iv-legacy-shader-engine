#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <gl/GL.h>
#include <psapi.h>
#include "voxelcraft/greedy_mesher.hpp"
#include "voxelcraft/chunk_mesher.hpp"
#include "voxelcraft/chunk_streamer.hpp"
#include "voxelcraft/terrain_generator.hpp"
#include "voxelcraft/texture_atlas.hpp"
#include "voxelcraft/png_loader_win32.hpp"
#include "voxelcraft/player.hpp"
#include "voxelcraft/mining.hpp"
#include "voxelcraft/world.hpp"
#include "voxelcraft/lighting.hpp"
#include "voxelcraft/inventory.hpp"
#include "voxelcraft/crafting.hpp"
#include "voxelcraft/survival.hpp"
#include "voxelcraft/player_store.hpp"
#include "voxelcraft/entities.hpp"
#include "voxelcraft/entity_store.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <limits>
#include <utility>
#include <cstdlib>
#include <sstream>
#include <string>
#include <cstdint>
#include <vector>
#include <filesystem>
#include <array>
#include <map>

namespace {
using namespace voxelcraft;
constexpr char kWindowClass[]="VoxelCraftLegacyGLWindow";
constexpr float kPi=3.14159265358979323846f;
HDC gDevice=nullptr; HGLRC gContext=nullptr; HWND gWindow=nullptr;
float gYaw=0.0f,gPitch=0.0f;
bool gKeys[256]{};
bool gJumpPending=false,gMouseKnown=false,gInventoryOpen=false,gCraftingOpen=false,gMiningHeld=false,gShieldBlocking=false;
std::size_t gCraftingSelection=0;
float gAttackCooldown=0.0f;
int gInventorySwapSource=-1;
int gMouseX=0,gMouseY=0;
PlayerState gPlayer;
struct MeshRange { GLint first=0; GLsizei count=0; std::size_t quadCount=0; };
using MultiDrawArraysProc = void (APIENTRY *)(GLenum,const GLint*,const GLsizei*,GLsizei);
std::map<ChunkPos, MeshRange> gMeshRanges;
std::vector<MeshVertex> gMeshVertices;
std::vector<GLint> gVisibleMeshFirsts;
std::vector<GLsizei> gVisibleMeshCounts;
MultiDrawArraysProc gMultiDrawArrays=nullptr;
bool gOpenGL14BatchAvailable=false;
bool gUseOpenGL14Batch=false;
struct RendererPerf {
    std::uint64_t frames=0;
    double frameSeconds=0.0;
    double renderSeconds=0.0;
};
RendererPerf gOpenGL11Perf{},gOpenGL14Perf{};
ChunkManager gWorld(81,4);
LightingEngine gLighting;
Inventory gInventory;
InventoryCursor gInventoryCursor;
MiningSystem gMining;
SurvivalState gSurvival;
const std::filesystem::path gPlayerSavePath=std::filesystem::path("worlds")/"default"/"player.vxp";
const std::filesystem::path gEntitySavePath=std::filesystem::path("worlds")/"default"/"entities.vxe";
float gPlayerSaveClock=0.0f;
bool gPlayerSaveFailed=false,gEntitySaveFailed=false;
EntityManager gEntities;
ChunkStreamer gStreamer(2, std::filesystem::path("worlds") / "default" / "chunks");
constexpr std::uint32_t kWorldSeed = 0xC0FFEEU;
ChunkStreamUpdate gStreamStatus{};
TextureAtlas gTextureAtlas;
GLuint gAtlasTexture = 0;
bool gPackTexturesLoaded = false;
bool gTextureAtlasReady = false;

void rebuildDirtyMeshes() {
    const std::vector<ChunkPos> dirty = gWorld.takeDirtyChunks();
    if (dirty.empty()) return;
    const TextureUvSampler uvSampler = [](std::uint16_t id) { return gTextureAtlas.uvRect(id); };
    for (const ChunkPos& position : dirty) {
        std::size_t insertionIndex=gMeshVertices.size();
        const auto existing=gMeshRanges.find(position);
        if(existing!=gMeshRanges.end()){
            insertionIndex=static_cast<std::size_t>(existing->second.first);
            const std::size_t oldCount=static_cast<std::size_t>(existing->second.count);
            if(insertionIndex<=gMeshVertices.size()&&oldCount<=gMeshVertices.size()-insertionIndex)
                gMeshVertices.erase(gMeshVertices.begin()+static_cast<std::ptrdiff_t>(insertionIndex),
                                    gMeshVertices.begin()+static_cast<std::ptrdiff_t>(insertionIndex+oldCount));
            else insertionIndex=gMeshVertices.size();
            gMeshRanges.erase(existing);
            for(auto& range:gMeshRanges)
                if(static_cast<std::size_t>(range.second.first)>insertionIndex)
                    range.second.first-=static_cast<GLint>(oldCount);
        }
        if(!gWorld.findChunk(position)) continue;
        Mesh mesh=ChunkMesher::build(gWorld,position,uvSampler);
        const std::size_t newCount=mesh.vertices.size();
        if(newCount==0||mesh.quadCount==0) continue;
        if(newCount>static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())||
           gMeshVertices.size()>static_cast<std::size_t>(std::numeric_limits<GLint>::max())-newCount)
            continue;
        const float offsetX=static_cast<float>(static_cast<double>(position.x)*16.0);
        const float offsetZ=static_cast<float>(static_cast<double>(position.z)*16.0);
        for(MeshVertex& vertex:mesh.vertices){vertex.x+=offsetX;vertex.z+=offsetZ;}
        gMeshVertices.insert(gMeshVertices.begin()+static_cast<std::ptrdiff_t>(insertionIndex),
                             mesh.vertices.begin(),mesh.vertices.end());
        for(auto& range:gMeshRanges)
            if(static_cast<std::size_t>(range.second.first)>=insertionIndex)
                range.second.first+=static_cast<GLint>(newCount);
        gMeshRanges[position]={static_cast<GLint>(insertionIndex),static_cast<GLsizei>(newCount),mesh.quadCount};
    }
}

std::size_t totalMeshQuads() {
    std::size_t total=0;
    for(const auto& entry:gMeshRanges) total+=entry.second.quadCount;
    return total;
}
RgbaImage makeWhiteFallbackTile() {
    RgbaImage image;
    image.width = image.height = 16;
    image.pixels.resize(16U * 16U * 4U, 255);
    return image;
}

RgbaImage normalizeTile(const RgbaImage& source) {
    if (source.width == 16 && source.height == 16) return source;
    RgbaImage output;
    output.width = output.height = 16;
    output.pixels.resize(16U * 16U * 4U);
    for (std::uint32_t y = 0; y < 16; ++y) {
        for (std::uint32_t x = 0; x < 16; ++x) {
            const std::uint32_t sx = std::min(source.width - 1U, x * source.width / 16U);
            const std::uint32_t sy = std::min(source.height - 1U, y * source.height / 16U);
            const std::size_t from = (static_cast<std::size_t>(sy) * source.width + sx) * 4U;
            const std::size_t to = (static_cast<std::size_t>(y) * 16U + x) * 4U;
            std::copy_n(source.pixels.begin() + static_cast<std::ptrdiff_t>(from), 4,
                        output.pixels.begin() + static_cast<std::ptrdiff_t>(to));
        }
    }
    return output;
}

bool setWorkingDirectoryToExecutable() {
    wchar_t executablePath[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    return SetCurrentDirectoryW(std::filesystem::path(executablePath).parent_path().c_str()) != FALSE;
}
void loadTextureAtlas() {
    // The Windows GDI Generic OpenGL 1.1 implementation is a CPU software
    // renderer. Keep it on the fast colour path unless a visual CI capture
    // explicitly opts into textured rendering. Real hardware GL drivers,
    // including the target Intel GMA driver, keep the material atlas enabled.
    char forceTextures[8]{};
    const DWORD forceLength=GetEnvironmentVariableA("VOXELCRAFT_FORCE_TEXTURES",forceTextures,static_cast<DWORD>(sizeof(forceTextures)));
    const bool forceSoftwareTextures=forceLength==1&&forceTextures[0]=='1';
    const char* rendererName=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const bool isGdiSoftware=rendererName&&std::string(rendererName).find("GDI Generic")!=std::string::npos;
    const bool usePackTextures=!isGdiSoftware||forceSoftwareTextures;
    if(isGdiSoftware&&!forceSoftwareTextures){
        gPackTexturesLoaded=false;
        gTextureAtlasReady=false;
        return;
    }
    const std::filesystem::path textureRoot =
        std::filesystem::current_path() / "resourcepacks" / "default-26.4.1" /
        "assets" / "minecraft" / "textures" / "block";
    const std::array<std::pair<std::uint16_t, const char*>, 6> textureFiles{{
        {std::uint16_t{1}, "stone.png"}, {std::uint16_t{2}, "dirt.png"},
        {std::uint16_t{3}, "grass_block_top.png"}, {std::uint16_t{4}, "grass_block_side.png"},
        {std::uint16_t{5}, "glass.png"}, {std::uint16_t{6}, "glowstone.png"}
    }};
    std::map<std::uint16_t, RgbaImage> images;
    std::size_t loadedCount = 0;
    for (const auto& entry : textureFiles) {
        RgbaImage image;
        if (usePackTextures && loadPngRgba(textureRoot / entry.second, image)) {
            images.emplace(entry.first, normalizeTile(image));
            ++loadedCount;
        } else {
            images.emplace(entry.first, makeBuiltinBlockTexture(entry.first));
        }
    }
    for(std::uint16_t id=7;id<=21;++id)images.emplace(id,makeBuiltinBlockTexture(id));
    std::string error;
    // Each 16-block chunk face needs a full 16-repeat tile span.
    // Query the fixed-function driver and cap the atlas at 2048 for old GPUs.
    GLint maxTextureSize=0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTextureSize);
    const std::uint32_t atlasLimit=static_cast<std::uint32_t>(std::max(0,std::min(maxTextureSize,2048)));
    if (!gTextureAtlas.build(images, atlasLimit, 1, &error)) return;

    glGenTextures(1, &gAtlasTexture);
    if (gAtlasTexture == 0) return;
    glBindTexture(GL_TEXTURE_2D, gAtlasTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
        static_cast<GLsizei>(gTextureAtlas.width()),
        static_cast<GLsizei>(gTextureAtlas.height()), 0,
        GL_RGBA, GL_UNSIGNED_BYTE, gTextureAtlas.pixels().data());
    glBindTexture(GL_TEXTURE_2D, 0);
    gPackTexturesLoaded = loadedCount == textureFiles.size();
    gTextureAtlasReady = true;
}
void savePlayerState() {
    std::string error;
    gPlayerSaveFailed=!PlayerStore::save(gPlayerSavePath,gPlayer,gInventory,gSurvival,&error);
    gEntitySaveFailed=!EntityStore::save(gEntities,gEntitySavePath,&error);
}
void initializeWorld() {
    gInventory.seedSandboxKit();
    gPlayer.x=8.5f;
    gPlayer.z=8.5f;
    gPlayer.y=static_cast<float>(TerrainGenerator::surfaceHeight(8,8,kWorldSeed))+1.05f;
    std::string loadError;
    PlayerStore::load(gPlayerSavePath,gPlayer,gInventory,gSurvival,&loadError);
    // CI can request a deterministic inspection location without changing
    // normal spawn behaviour or persisted player positions.
    char playtestX[32]{},playtestZ[32]{};
    const DWORD playtestXLength=GetEnvironmentVariableA("VOXELCRAFT_PLAYTEST_X",playtestX,static_cast<DWORD>(sizeof(playtestX)));
    const DWORD playtestZLength=GetEnvironmentVariableA("VOXELCRAFT_PLAYTEST_Z",playtestZ,static_cast<DWORD>(sizeof(playtestZ)));
    if(playtestXLength>0&&playtestXLength<sizeof(playtestX)&&
       playtestZLength>0&&playtestZLength<sizeof(playtestZ)){
        char* endX=nullptr;char* endZ=nullptr;
        const long x=std::strtol(playtestX,&endX,10),z=std::strtol(playtestZ,&endZ,10);
        if(endX&&*endX=='\0'&&endZ&&*endZ=='\0'&&
           x>=std::numeric_limits<std::int32_t>::min()+16L&&x<=std::numeric_limits<std::int32_t>::max()-16L&&
           z>=std::numeric_limits<std::int32_t>::min()+16L&&z<=std::numeric_limits<std::int32_t>::max()-16L){
            gPlayer.x=static_cast<float>(x)+0.5f;
            gPlayer.z=static_cast<float>(z)+0.5f;
            gPlayer.y=static_cast<float>(TerrainGenerator::surfaceHeight(static_cast<std::int32_t>(x),static_cast<std::int32_t>(z),kWorldSeed))+1.05f;
            gYaw=0.0f;gPitch=0.0f;
            char playtestYaw[32]{};
            const DWORD yawLength=GetEnvironmentVariableA("VOXELCRAFT_PLAYTEST_YAW",playtestYaw,static_cast<DWORD>(sizeof(playtestYaw)));
            if(yawLength>0&&yawLength<sizeof(playtestYaw)){
                char* yawEnd=nullptr;const float yaw=std::strtof(playtestYaw,&yawEnd);
                if(yawEnd&&*yawEnd=='\0'&&std::isfinite(yaw)&&std::fabs(yaw)<=360.0f)gYaw=yaw;
            }
        }
    }
    gEntities.clear();
    std::error_code entityPathError;
    const bool hasEntitySave=std::filesystem::exists(gEntitySavePath,entityPathError);
    gEntitySaveFailed=static_cast<bool>(entityPathError);
    if(hasEntitySave&&!entityPathError)
        gEntitySaveFailed=!EntityStore::load(gEntities,gEntitySavePath,&loadError);
    gStreamer.update(gWorld,gPlayer.x,gPlayer.z,kWorldSeed,1);
    rebuildDirtyMeshes();
    gEntities.update(gWorld,0.0f);
    gPlayerSaveClock=0.0f;
}
bool createContext(HWND window) {
    gDevice=GetDC(window); if(!gDevice) return false;
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize=sizeof(pfd);pfd.nVersion=1;
    pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=24;pfd.cDepthBits=16;pfd.iLayerType=PFD_MAIN_PLANE;
    const int format=ChoosePixelFormat(gDevice,&pfd);
    if(!format||!SetPixelFormat(gDevice,format,&pfd)) return false;
    gContext=wglCreateContext(gDevice);
    return gContext&&wglMakeCurrent(gDevice,gContext);
}
std::string gGlVersion;
std::string gGlVendor;
std::string gGlRenderer;
bool gOpenGL14Available=false;

bool parseOpenGLVersion(const char* version,long& major,long& minor) {
    if(!version) return false;
    char* endMajor=nullptr;
    major=std::strtol(version,&endMajor,10);
    if(endMajor==version||*endMajor!='.') return false;
    char* endMinor=nullptr;
    minor=std::strtol(endMajor+1,&endMinor,10);
    return endMinor!=endMajor+1&&major>=0&&minor>=0;
}

bool supportsOpenGL11() {
    const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    long major=0,minor=0;
    if(!parseOpenGLVersion(version,major,minor)) return false;
    gGlVersion=version;
    const char* vendor=reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    gGlVendor=vendor?vendor:"unknown";
    gGlRenderer=renderer?renderer:"unknown";
    gOpenGL14Available=major>1||(major==1&&minor>=4);
    // OpenGL 1.1 remains the minimum. OpenGL 1.4 enables the optional
    // multi-draw chunk submission path, provided WGL exposes its entry point.
    return major>1||(major==1&&minor>=1);
}

void initializeRendererCapabilities() {
    gMultiDrawArrays=nullptr;
    gOpenGL14BatchAvailable=false;
    gUseOpenGL14Batch=false;
    if(!gOpenGL14Available) return;
    const PROC address=wglGetProcAddress("glMultiDrawArrays");
    if(!address||address==reinterpret_cast<PROC>(static_cast<std::intptr_t>(1))||
       address==reinterpret_cast<PROC>(static_cast<std::intptr_t>(2))||
       address==reinterpret_cast<PROC>(static_cast<std::intptr_t>(3))||
       address==reinterpret_cast<PROC>(static_cast<std::intptr_t>(-1))) return;
    gMultiDrawArrays=reinterpret_cast<MultiDrawArraysProc>(address);
    gOpenGL14BatchAvailable=gMultiDrawArrays!=nullptr;
    gUseOpenGL14Batch=gOpenGL14BatchAvailable;
}
void interactWithBlock(bool place) {
    if(!place)return;
    const float yaw=gYaw*kPi/180.0f,pitch=gPitch*kPi/180.0f;
    const float cp=std::cos(pitch),dx=-std::sin(yaw)*cp,dy=std::sin(pitch),dz=-std::cos(yaw)*cp;
    const RaycastHit hit=PlayerPhysics::raycast(gWorld,gPlayer.x,gPlayer.y+1.62f,gPlayer.z,dx,dy,dz,6.0f);
    if(!hit.hit)return;
    const InventorySlot& selected=gInventory.selected();
    const BlockId placement=blockForItem(selected.item);
    if(selected.empty()||placement==kAir)return;
    const int x=hit.previousX,y=hit.previousY,z=hit.previousZ;
    if(gWorld.getBlock(x,y,z)!=kAir)return;
    if(gWorld.setBlock(x,y,z,placement)){
        if(PlayerPhysics::intersectsSolid(gPlayer,gWorld))gWorld.setBlock(x,y,z,kAir);
        else if(!gSurvival.creative)gInventory.consumeSelected();
        rebuildDirtyMeshes();
    }
}
void updateMining(float dt) {
    if(!gMiningHeld||gInventoryOpen||gCraftingOpen||!gSurvival.alive()) {
        gMining.reset();
        return;
    }
    const float yaw=gYaw*kPi/180.0f,pitch=gPitch*kPi/180.0f;
    const float cp=std::cos(pitch),dx=-std::sin(yaw)*cp,dy=std::sin(pitch),dz=-std::cos(yaw)*cp;
    const float eyeY=gPlayer.y+1.62f;
    if(gEntities.hasTarget(gPlayer.x,eyeY,gPlayer.z,dx,dy,dz,3.2f)){
        if(gAttackCooldown<=0.0f){
            const int damage=ItemRegistry::defaults().attackDamage(gInventory.selected().item);
            if(gEntities.attackTarget(gPlayer.x,eyeY,gPlayer.z,dx,dy,dz,3.2f,damage)){
                gAttackCooldown=0.5f;
                if(!gSurvival.creative&&damage>1&&ItemRegistry::defaults().get(gInventory.selected().item).maxDamage>0)gInventory.damageSelected(1);
            }
        }
        gMining.reset();
        return;
    }
    const RaycastHit hit=PlayerPhysics::raycast(gWorld,gPlayer.x,eyeY,gPlayer.z,dx,dy,dz,6.0f);
    const ToolType heldTool=ItemRegistry::defaults().toolFor(gInventory.selected().item);
    const float heldSpeed=ItemRegistry::defaults().miningSpeed(gInventory.selected().item);
    const MiningResult result=gMining.update(hit,dt,gSurvival.creative,heldTool,heldSpeed);
    if(!result.completed)return;
    const ItemId drop=result.shouldDrop?dropForBlock(result.block):kInvalidItem;
    if(drop!=kInvalidItem&&!gInventory.add(drop,1))return;
    if(gWorld.setBlock(result.x,result.y,result.z,kAir)){
        if(!gSurvival.creative&&heldTool!=ToolType::None)gInventory.damageSelected(1);
        rebuildDirtyMeshes();
    }
}
bool dropSelectedItem(bool wholeStack){
    const InventorySlot selected=gInventory.selected();
    if(selected.empty())return false;
    const std::uint16_t count=wholeStack?selected.count:1;
    const float yaw=gYaw*kPi/180.0f;
    const float x=gPlayer.x-std::sin(yaw)*0.75f;
    const float z=gPlayer.z-std::cos(yaw)*0.75f;
    if(!gEntities.spawnDrop(selected.item,count,x,gPlayer.y+1.0f,z,2.5f))return false;
    return gInventory.consumeSelected(count);
}
void equipSelectedItem(){
    const auto& selected=gInventory.selected();
    if(selected.empty())return;
    const EquipmentSlot slot=ItemRegistry::defaults().equipmentSlotFor(selected.item);
    if(slot!=EquipmentSlot::Invalid)gInventory.equipFromSlot(gInventory.selectedSlot(),slot);
}
void unequipAllEquipment(){
    for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand}){
        for(std::size_t i=0;i<kInventorySlots;++i){
            if(gInventory.slot(i).empty()&&gInventory.unequipToSlot(slot,i))break;
        }
    }
}
void updatePlayer(float dt) {
    float forward=(gKeys['W']?1.0f:0.0f)-(gKeys['S']?1.0f:0.0f);
    float strafe=(gKeys['D']?1.0f:0.0f)-(gKeys['A']?1.0f:0.0f);
    const float magnitude=std::sqrt(forward*forward+strafe*strafe);
    if(magnitude>1.0f){forward/=magnitude;strafe/=magnitude;}
    const float yaw=gYaw*kPi/180.0f;
    const float forwardX=-std::sin(yaw),forwardZ=-std::cos(yaw);
    const float rightX=std::cos(yaw),rightZ=-std::sin(yaw);
    const float speed=gKeys[VK_SHIFT]?7.0f:4.5f;
    if(gInventoryOpen||gCraftingOpen){forward=0.0f;strafe=0.0f;}
    gPlayer.velocityX=(forwardX*forward+rightX*strafe)*speed;
    gPlayer.velocityZ=(forwardZ*forward+rightZ*strafe)*speed;
    const bool jump=gJumpPending&&gPlayer.onGround&&gSurvival.alive();
    if(gSurvival.alive())PlayerPhysics::step(gPlayer,gWorld,dt,jump);
    else {gPlayer.velocityX=0.0f;gPlayer.velocityZ=0.0f;gPlayer.velocityY=0.0f;}
    if(jump)gJumpPending=false;
    SurvivalSystem::update(gSurvival,dt,magnitude>0.05f);
    gAttackCooldown=std::max(0.0f,gAttackCooldown-std::max(0.0f,dt));
    updateMining(dt);
    gEntities.update(gWorld,dt);
    gEntities.collectNearbyDrops(gInventory,gPlayer.x,gPlayer.y+0.5f,gPlayer.z);
    gPlayerSaveClock+=std::max(0.0f,dt);
    if(gPlayerSaveClock>=10.0f){savePlayerState();gPlayerSaveClock=0.0f;}
}
const char* itemName(ItemId id) {
    return ItemRegistry::defaults().get(id).displayName;
}
void setTitle(double fps,SIZE_T memoryBytes) {
    const InventorySlot& hand=gInventory.selected();
    const RendererPerf& perf11=gOpenGL11Perf;
    const RendererPerf& perf14=gOpenGL14Perf;
    const double frame11=perf11.frames?perf11.frameSeconds*1000.0/static_cast<double>(perf11.frames):0.0;
    const double render11=perf11.frames?perf11.renderSeconds*1000.0/static_cast<double>(perf11.frames):0.0;
    const double frame14=perf14.frames?perf14.frameSeconds*1000.0/static_cast<double>(perf14.frames):0.0;
    const double render14=perf14.frames?perf14.renderSeconds*1000.0/static_cast<double>(perf14.frames):0.0;
    std::ostringstream s;
    s<<"VoxelCraft 0.5.2 | FPS "<<static_cast<int>(fps)
     <<" | A/B 1.1 "<<static_cast<int>(frame11*10.0+0.5)/10.0<<"ms frame "
     <<static_cast<int>(render11*10.0+0.5)/10.0<<"ms render ("<<perf11.frames<<")"
     <<" | 1.4 "<<static_cast<int>(frame14*10.0+0.5)/10.0<<"ms frame "
     <<static_cast<int>(render14*10.0+0.5)/10.0<<"ms render ("<<perf14.frames<<")"
     <<" | GL "<<(gGlVersion.empty()?"unknown":gGlVersion)
     <<" | "<<gGlVendor<<" / "<<gGlRenderer
     <<(gUseOpenGL14Batch?" [1.4 multi-draw]":" [1.1 draw path]")
     <<" | "<<(gSurvival.creative?"CREATIVE":"SURVIVAL")
     <<" HP "<<gSurvival.health<<" Armor "<<static_cast<int>(gInventory.armorPoints())
     <<(gShieldBlocking?" SHIELD-UP":"")<<" Hunger "<<gSurvival.hunger
     <<" | Light "<<(gLighting.busy()?"BUILD":"READY")
     <<" | TX "<<(gPackTexturesLoaded?"PACK":(gTextureAtlasReady?"BUILTIN":"FALLBACK"))
     <<" | RD "<<gStreamer.renderDistance()<<" | Chunks "<<gWorld.loadedChunkCount()
     <<" | Mobs "<<gEntities.size()<<" | Pending "<<gStreamStatus.pending
     <<" | Save "<<(gPlayerSaveFailed||gEntitySaveFailed||gStreamStatus.persistenceFailed?"ERROR":"OK")
     <<" | Mine "<<static_cast<int>(gMining.progress()*100.0f)<<"%"
     <<" | Slot "<<(gInventory.selectedSlot()+1)<<" "<<itemName(hand.item)<<" x"<<hand.count
     <<" | Quads "<<totalMeshQuads()<<" | RAM "<<(memoryBytes/(1024U*1024U))<<" MB";
    if(gCraftingOpen&&gCraftingSelection<CraftingSystem::recipeCount()){
        const auto& recipe=CraftingSystem::recipeAt(gCraftingSelection);
        s<<" | Craft "<<recipe.name<<" ["<<(CraftingSystem::canCraft(gInventory,recipe.id)?"READY":"MISSING")<<"]";
    }
    const std::string title=s.str();SetWindowTextA(gWindow,title.c_str());
}
void renderInventory(int width,int height) {
    constexpr float cell=38.0f,gap=5.0f;
    const float gridW=9.0f*cell+8.0f*gap,gridH=4.0f*cell+3.0f*gap;
    const float left=(static_cast<float>(width)-gridW)*0.5f;
    const float top=(static_cast<float>(height)-gridH)*0.5f;
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0.0,width,height,0.0,-1.0,1.0);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(12,15,20,225);glBegin(GL_QUADS);
    glVertex2f(left-18,top-18);glVertex2f(left+gridW+18,top-18);
    glVertex2f(left+gridW+18,top+gridH+gap+cell+18);glVertex2f(left-18,top+gridH+gap+cell+18);glEnd();
    for(std::size_t i=0;i<kInventorySlots;++i){
        const float x=left+static_cast<float>(i%9)*(cell+gap);
        const float y=top+static_cast<float>(i/9)*(cell+gap);
        const bool selected=i<kHotbarSlots&&i==gInventory.selectedSlot();
        const bool pending=static_cast<int>(i)==gInventorySwapSource;
        glColor4ub(32,37,44,245);glBegin(GL_QUADS);
        glVertex2f(x,y);glVertex2f(x+cell,y);glVertex2f(x+cell,y+cell);glVertex2f(x,y+cell);glEnd();
        if(selected)glColor4ub(255,224,105,255);
        else if(pending)glColor4ub(105,220,255,255);
        else glColor4ub(i<kHotbarSlots?155:105,i<kHotbarSlots?165:115,i<kHotbarSlots?180:130,255);
        glLineWidth(selected||pending?3.0f:1.0f);glBegin(GL_LINE_LOOP);
        glVertex2f(x+1,y+1);glVertex2f(x+cell-1,y+1);
        glVertex2f(x+cell-1,y+cell-1);glVertex2f(x+1,y+cell-1);glEnd();
        const InventorySlot& slot=gInventory.slot(i);
        if(!slot.empty()){
            const BlockId block=blockForItem(slot.item);
            if(block!=kAir){const auto& color=BlockRegistry::defaults().get(block).color;glColor4ub(color[0],color[1],color[2],255);}
            else glColor4ub(185,190,205,255);glBegin(GL_QUADS);
            glVertex2f(x+8,y+8);glVertex2f(x+cell-8,y+8);
            glVertex2f(x+cell-8,y+cell-8);glVertex2f(x+8,y+cell-8);glEnd();
            const float fill=static_cast<float>(slot.count)/static_cast<float>(ItemRegistry::defaults().get(slot.item).maxStackSize)*(cell-10.0f);
            glColor4ub(235,235,235,230);glBegin(GL_QUADS);
            glVertex2f(x+5,y+cell-5);glVertex2f(x+5+fill,y+cell-5);
            glVertex2f(x+5+fill,y+cell-3);glVertex2f(x+5,y+cell-3);glEnd();
        }
    }
    const std::array<EquipmentSlot,5> equipmentSlots{{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand}};
    const float equipmentY=top+gridH+gap;
    for(std::size_t i=0;i<equipmentSlots.size();++i){
        const float x=left+static_cast<float>(i)*(cell+gap);
        glColor4ub(39,48,59,245);glBegin(GL_QUADS);
        glVertex2f(x,equipmentY);glVertex2f(x+cell,equipmentY);
        glVertex2f(x+cell,equipmentY+cell);glVertex2f(x,equipmentY+cell);glEnd();
        glColor4ub(115,174,205,255);glLineWidth(1.0f);glBegin(GL_LINE_LOOP);
        glVertex2f(x+1,equipmentY+1);glVertex2f(x+cell-1,equipmentY+1);
        glVertex2f(x+cell-1,equipmentY+cell-1);glVertex2f(x+1,equipmentY+cell-1);glEnd();
        const InventorySlot& equipped=gInventory.equipment(equipmentSlots[i]);
        if(!equipped.empty()){
            glColor4ub(equipmentSlots[i]==EquipmentSlot::Offhand?190:175,
                       equipmentSlots[i]==EquipmentSlot::Offhand?175:185,205,255);
            glBegin(GL_QUADS);glVertex2f(x+8,equipmentY+8);glVertex2f(x+cell-8,equipmentY+8);
            glVertex2f(x+cell-8,equipmentY+cell-8);glVertex2f(x+8,equipmentY+cell-8);glEnd();
        }
    }
    if(!gInventoryCursor.empty()){
        const float x=static_cast<float>(gMouseX)-13.0f,y=static_cast<float>(gMouseY)-13.0f;
        const BlockId heldBlock=blockForItem(gInventoryCursor.held().item);
        if(heldBlock!=kAir){const auto& c=BlockRegistry::defaults().get(heldBlock).color;glColor4ub(c[0],c[1],c[2],255);}
        else glColor4ub(190,200,215,255);
        glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+26,y);glVertex2f(x+26,y+26);glVertex2f(x,y+26);glEnd();
        glColor4ub(255,235,140,255);glBegin(GL_LINE_LOOP);
        glVertex2f(x,y);glVertex2f(x+26,y);glVertex2f(x+26,y+26);glVertex2f(x,y+26);glEnd();
    }
    glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void clickInventory(int x,int y,int width,int height){
    constexpr float cell=38.0f,gap=5.0f;
    const float gridW=9.0f*cell+8.0f*gap,gridH=4.0f*cell+3.0f*gap;
    const float left=(static_cast<float>(width)-gridW)*0.5f;
    const float top=(static_cast<float>(height)-gridH)*0.5f;
    const float rx=static_cast<float>(x)-left,ry=static_cast<float>(y)-top;
    if(rx<0||ry<0)return;
    const float equipmentY=gridH+gap;
    if(ry>=equipmentY&&ry<=equipmentY+cell){
        const int equipmentIndex=static_cast<int>(rx/(cell+gap));
        if(equipmentIndex<0||equipmentIndex>=5||rx-static_cast<float>(equipmentIndex)*(cell+gap)>cell)return;
        const std::array<EquipmentSlot,5> equipmentSlots{{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand}};
        const EquipmentSlot equipment=equipmentSlots[static_cast<std::size_t>(equipmentIndex)];
        gInventoryCursor.clickEquipment(gInventory,equipment);
        return;
    }
    const int column=static_cast<int>(rx/(cell+gap)),row=static_cast<int>(ry/(cell+gap));
    if(column<0||column>=9||row<0||row>=4)return;
    const float inCellX=rx-static_cast<float>(column)*(cell+gap);
    const float inCellY=ry-static_cast<float>(row)*(cell+gap);
    if(inCellX>cell||inCellY>cell)return;
    const int slot=row*9+column;
    gInventoryCursor.leftClick(gInventory,static_cast<std::size_t>(slot));
}
void splitInventoryAt(int x,int y,int width,int height){
    constexpr float cell=38.0f,gap=5.0f;
    const float gridW=9.0f*cell+8.0f*gap,gridH=4.0f*cell+3.0f*gap;
    const float left=(static_cast<float>(width)-gridW)*0.5f,top=(static_cast<float>(height)-gridH)*0.5f;
    const float rx=static_cast<float>(x)-left,ry=static_cast<float>(y)-top;
    if(rx<0||ry<0)return;
    const int column=static_cast<int>(rx/(cell+gap)),row=static_cast<int>(ry/(cell+gap));
    if(column<0||column>=9||row<0||row>=4)return;
    if(rx-static_cast<float>(column)*(cell+gap)>cell||ry-static_cast<float>(row)*(cell+gap)>cell)return;
    const std::size_t source=static_cast<std::size_t>(row*9+column);
    gInventoryCursor.rightClick(gInventory,source);
}
void drawItemSwatch(ItemId item,float x,float y,float size,bool available){
    const BlockId block=blockForItem(item);
    if(block!=kAir){
        const auto& color=BlockRegistry::defaults().get(block).color;
        glColor4ub(available?color[0]:static_cast<GLubyte>(color[0]/3),
                   available?color[1]:static_cast<GLubyte>(color[1]/3),
                   available?color[2]:static_cast<GLubyte>(color[2]/3),255);
    }else if(available)glColor4ub(185,195,210,255);
    else glColor4ub(65,70,80,255);
    glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+size,y);
    glVertex2f(x+size,y+size);glVertex2f(x,y+size);glEnd();
    glColor4ub(225,230,235,220);glBegin(GL_LINE_LOOP);
    glVertex2f(x+0.5f,y+0.5f);glVertex2f(x+size-0.5f,y+0.5f);
    glVertex2f(x+size-0.5f,y+size-0.5f);glVertex2f(x+0.5f,y+size-0.5f);glEnd();
}
void renderCrafting(int width,int height){
    if(!gCraftingOpen)return;
    constexpr float rowH=43.0f,panelW=420.0f;
    const float panelH=CraftingSystem::recipeCount()*rowH+24.0f;
    const float left=(static_cast<float>(width)-panelW)*0.5f;
    const float top=(static_cast<float>(height)-panelH)*0.5f;
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0.0,width,height,0.0,-1.0,1.0);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(12,15,20,238);glBegin(GL_QUADS);
    glVertex2f(left-10,top-10);glVertex2f(left+panelW+10,top-10);
    glVertex2f(left+panelW+10,top+panelH+10);glVertex2f(left-10,top+panelH+10);glEnd();
    for(std::size_t index=0;index<CraftingSystem::recipeCount();++index){
        const auto& recipe=CraftingSystem::recipeAt(index);
        const float y=top+12.0f+static_cast<float>(index)*rowH;
        const bool selected=index==gCraftingSelection;
        const bool canCraft=CraftingSystem::canCraft(gInventory,recipe.id);
        glColor4ub(selected?58:30,selected?74:36,selected?92:45,245);glBegin(GL_QUADS);
        glVertex2f(left,y);glVertex2f(left+panelW,y);
        glVertex2f(left+panelW,y+rowH-3);glVertex2f(left,y+rowH-3);glEnd();
        glColor4ub(selected?255:95,selected?220:110,selected?125:125,255);
        glLineWidth(selected?2.5f:1.0f);glBegin(GL_LINE_LOOP);
        glVertex2f(left+1,y+1);glVertex2f(left+panelW-1,y+1);
        glVertex2f(left+panelW-1,y+rowH-4);glVertex2f(left+1,y+rowH-4);glEnd();
        float x=left+12.0f;
        for(std::size_t ingredient=0;ingredient<recipe.ingredientCount;++ingredient){
            const auto& part=recipe.ingredients[ingredient];
            const bool available=gInventory.countOf(part.item)>=part.count;
            drawItemSwatch(part.item,x,y+7.0f,27.0f,available);
            x+=34.0f;
        }
        glColor4ub(170,180,190,255);glBegin(GL_LINES);
        glVertex2f(left+145,y+21);glVertex2f(left+177,y+21);glEnd();
        drawItemSwatch(recipe.output,left+190.0f,y+7.0f,27.0f,canCraft);
        const float countWidth=std::min(90.0f,static_cast<float>(recipe.outputCount)*12.0f);
        glColor4ub(canCraft?90:65,canCraft?205:75,canCraft?125:85,255);glBegin(GL_QUADS);
        glVertex2f(left+230,y+14);glVertex2f(left+230+countWidth,y+14);
        glVertex2f(left+230+countWidth,y+19);glVertex2f(left+230,y+19);glEnd();
        const float ingredientFill=static_cast<float>(recipe.ingredientCount)/3.0f*80.0f;
        glColor4ub(125,145,165,210);glBegin(GL_QUADS);
        glVertex2f(left+320,y+14);glVertex2f(left+320+ingredientFill,y+14);
        glVertex2f(left+320+ingredientFill,y+19);glVertex2f(left+320,y+19);glEnd();
    }
    glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void clickCrafting(int x,int y,int width,int height){
    constexpr float rowH=43.0f,panelW=420.0f;
    const float panelH=CraftingSystem::recipeCount()*rowH+24.0f;
    const float left=(static_cast<float>(width)-panelW)*0.5f;
    const float top=(static_cast<float>(height)-panelH)*0.5f;
    const float rx=static_cast<float>(x)-left,ry=static_cast<float>(y)-top-12.0f;
    if(rx<0||rx>panelW||ry<0)return;
    const std::size_t index=static_cast<std::size_t>(ry/rowH);
    if(index>=CraftingSystem::recipeCount())return;
    gCraftingSelection=index;
    CraftingSystem::craft(gInventory,CraftingSystem::recipeAt(index).id);
}
void renderHotbar(int width,int height) {
    const float cell=36.0f,gap=4.0f,total=kHotbarSlots*cell+(kHotbarSlots-1)*gap;
    const float left=(static_cast<float>(width)-total)*0.5f,top=static_cast<float>(height)-50.0f;
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0.0,width,height,0.0,-1.0,1.0);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_TEXTURE_2D);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(std::size_t i=0;i<kHotbarSlots;++i){
        const float x=left+static_cast<float>(i)*(cell+gap);
        glColor4ub(20,22,26,210);glBegin(GL_QUADS);
        glVertex2f(x,top);glVertex2f(x+cell,top);glVertex2f(x+cell,top+cell);glVertex2f(x,top+cell);glEnd();
        if(i==gInventory.selectedSlot())glColor4ub(255,232,120,255);else glColor4ub(130,140,150,230);
        glLineWidth(i==gInventory.selectedSlot()?3.0f:1.0f);glBegin(GL_LINE_LOOP);
        glVertex2f(x+1,top+1);glVertex2f(x+cell-1,top+1);glVertex2f(x+cell-1,top+cell-1);glVertex2f(x+1,top+cell-1);glEnd();
        const InventorySlot& slot=gInventory.slot(i);
        if(!slot.empty()){
            const BlockId block=blockForItem(slot.item);
            if(block!=kAir){const auto& c=BlockRegistry::defaults().get(block).color;glColor4ub(c[0],c[1],c[2],255);}
            else glColor4ub(185,190,205,255);
            glBegin(GL_QUADS);glVertex2f(x+9,top+8);glVertex2f(x+cell-9,top+8);
            glVertex2f(x+cell-9,top+cell-8);glVertex2f(x+9,top+cell-8);glEnd();
        }
    }
    // Compact health and hunger meters; no font dependency on the legacy GL target.
    for(int i=0;i<10;++i){
        const float x=left+static_cast<float>(i)*19.0f;
        glColor4ub(35,35,35,210);glBegin(GL_QUADS);
        glVertex2f(x,top-20);glVertex2f(x+15,top-20);glVertex2f(x+15,top-14);glVertex2f(x,top-14);glEnd();
        const float hpFill=15.0f*static_cast<float>(std::max(0,std::min(2,gSurvival.health-i*2)))/2.0f;
        glColor4ub(210,45,45,255);glBegin(GL_QUADS);
        glVertex2f(x,top-20);glVertex2f(x+hpFill,top-20);glVertex2f(x+hpFill,top-14);glVertex2f(x,top-14);glEnd();
        glColor4ub(35,35,35,210);glBegin(GL_QUADS);
        glVertex2f(x,top-10);glVertex2f(x+15,top-10);glVertex2f(x+15,top-4);glVertex2f(x,top-4);glEnd();
        const float foodFill=15.0f*static_cast<float>(std::max(0,std::min(2,gSurvival.hunger-i*2)))/2.0f;
        glColor4ub(208,158,50,255);glBegin(GL_QUADS);
        glVertex2f(x,top-10);glVertex2f(x+foodFill,top-10);glVertex2f(x+foodFill,top-4);glVertex2f(x,top-4);glEnd();
    }
    glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void drawEntityBox(float x,float y,float z,float sx,float sy,float sz){
    const float x0=x-sx*0.5f,x1=x+sx*0.5f,y0=y-sy*0.5f,y1=y+sy*0.5f,z0=z-sz*0.5f,z1=z+sz*0.5f;
    glBegin(GL_QUADS);
    glVertex3f(x0,y1,z0);glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
    glVertex3f(x0,y0,z1);glVertex3f(x1,y0,z1);glVertex3f(x1,y0,z0);glVertex3f(x0,y0,z0);
    glVertex3f(x0,y0,z1);glVertex3f(x0,y0,z0);glVertex3f(x0,y1,z0);glVertex3f(x0,y1,z1);
    glVertex3f(x1,y0,z0);glVertex3f(x1,y0,z1);glVertex3f(x1,y1,z1);glVertex3f(x1,y1,z0);
    glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);glVertex3f(x0,y1,z0);
    glVertex3f(x0,y0,z1);glVertex3f(x0,y1,z1);glVertex3f(x1,y1,z1);glVertex3f(x1,y0,z1);
    glEnd();
}
void renderItemDrops(){
    glDisable(GL_TEXTURE_2D);
    for(const auto& drop:gEntities.drops()){
        glPushMatrix();
        glTranslatef(drop.x,drop.y+0.08f,drop.z);
        glRotatef(drop.rotation,0.0f,1.0f,0.0f);
        const char* id=ItemRegistry::defaults().get(drop.item).identifier;
        if(std::strstr(id,"_beef")||std::strstr(id,"_porkchop")||std::strstr(id,"_mutton")||
           std::strstr(id,"_chicken")||std::strstr(id,"_rabbit")||std::strstr(id,"_cod")||std::strstr(id,"_salmon"))
            glColor3ub(176,92,66);
        else glColor3ub(218,190,92);
        drawEntityBox(0.0f,0.0f,0.0f,0.22f,0.16f,0.22f);
        glPopMatrix();
    }
}
void renderAnimals(){
    glDisable(GL_TEXTURE_2D);
    for(const auto& animal:gEntities.animals()){
        glPushMatrix();
        glTranslatef(animal.x,animal.y,animal.z);
        glRotatef(animal.yaw,0.0f,1.0f,0.0f);
        if(animal.kind==AnimalKind::Sheep)glColor3ub(205,202,190);
        else if(animal.kind==AnimalKind::Pig)glColor3ub(218,142,150);
        else glColor3ub(145,104,70);
        drawEntityBox(0.0f,0.62f,0.0f,0.78f,0.62f,0.48f);
        glColor3ub(188,150,118);
        drawEntityBox(0.0f,0.78f,-0.34f,0.32f,0.34f,0.32f);
        glColor3ub(70,60,52);
        drawEntityBox(-0.23f,0.20f,-0.13f,0.14f,0.40f,0.14f);
        drawEntityBox(0.23f,0.20f,-0.13f,0.14f,0.40f,0.14f);
        drawEntityBox(-0.23f,0.20f,0.16f,0.14f,0.40f,0.14f);
        drawEntityBox(0.23f,0.20f,0.16f,0.14f,0.40f,0.14f);
        glPopMatrix();
    }
}

void renderFrame(int width,int height) {
    if(height<1)height=1;
    glViewport(0,0,width,height);
    glClearColor(0.48f,0.68f,0.88f,1.0f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    const double nearPlane=0.08,farPlane=180.0,top=nearPlane*0.41421356237;
    const double aspect=static_cast<double>(width)/static_cast<double>(height);
    glFrustum(-top*aspect,top*aspect,-top,top,nearPlane,farPlane);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glRotatef(-gPitch,1.0f,0.0f,0.0f);glRotatef(-gYaw,0.0f,1.0f,0.0f);
    glTranslatef(-gPlayer.x,-(gPlayer.y+1.62f),-gPlayer.z);
    const ChunkPos playerChunk{
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(std::floor(gPlayer.x))),
        ChunkManager::chunkCoordinate(static_cast<std::int32_t>(std::floor(gPlayer.z)))
    };
    const std::int64_t renderRadius = gStreamer.renderDistance();
    if(!gMeshVertices.empty()){
        glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(3,GL_FLOAT,sizeof(MeshVertex),&gMeshVertices[0].x);
        glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(MeshVertex),&gMeshVertices[0].r);
        if(gAtlasTexture!=0){
            glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,gAtlasTexture);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2,GL_FLOAT,sizeof(MeshVertex),&gMeshVertices[0].u);
            glTexEnvf(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
        }
        gVisibleMeshFirsts.clear();gVisibleMeshCounts.clear();
        if(gUseOpenGL14Batch){
            gVisibleMeshFirsts.reserve(gMeshRanges.size());
            gVisibleMeshCounts.reserve(gMeshRanges.size());
        }
        for(const auto& entry:gMeshRanges){
            const std::int64_t dx=static_cast<std::int64_t>(entry.first.x)-playerChunk.x;
            const std::int64_t dz=static_cast<std::int64_t>(entry.first.z)-playerChunk.z;
            if(std::llabs(dx)>renderRadius||std::llabs(dz)>renderRadius) continue;
            if(gUseOpenGL14Batch){
                gVisibleMeshFirsts.push_back(entry.second.first);
                gVisibleMeshCounts.push_back(entry.second.count);
            }else{
                glDrawArrays(GL_QUADS,entry.second.first,entry.second.count);
            }
        }
        if(gUseOpenGL14Batch&&!gVisibleMeshFirsts.empty())
            gMultiDrawArrays(GL_QUADS,gVisibleMeshFirsts.data(),gVisibleMeshCounts.data(),
                             static_cast<GLsizei>(gVisibleMeshFirsts.size()));
        if(gAtlasTexture!=0){
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);glBindTexture(GL_TEXTURE_2D,0);glDisable(GL_TEXTURE_2D);
        }
        glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    }
    renderAnimals();
    renderItemDrops();
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(-1,1,-1,1,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glColor3f(1.0f,1.0f,1.0f);glBegin(GL_LINES);
    glVertex2f(-0.012f,0.0f);glVertex2f(0.012f,0.0f);
    glVertex2f(0.0f,-0.020f);glVertex2f(0.0f,0.020f);
    glEnd();glEnable(GL_DEPTH_TEST);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
    if(gInventoryOpen)renderInventory(width,height);else renderHotbar(width,height);
    renderCrafting(width,height);
    SwapBuffers(gDevice);
}
LRESULT CALLBACK windowProc(HWND window,UINT message,WPARAM wParam,LPARAM lParam) {
    switch(message) {
    case WM_KEYDOWN:
        if(wParam<256)gKeys[wParam]=true;
        if(wParam==VK_SPACE&&!gInventoryOpen)gJumpPending=true;
        if(!(lParam&(1L<<30))) {
            if(wParam=='E'&&!gCraftingOpen){if(!gInventoryOpen||gInventoryCursor.returnToInventory(gInventory)){gInventoryOpen=!gInventoryOpen;gInventorySwapSource=-1;gMouseKnown=false;}}
            if(wParam=='C'&&gInventoryCursor.returnToInventory(gInventory)){gCraftingOpen=!gCraftingOpen;gInventoryOpen=false;gInventorySwapSource=-1;gMiningHeld=false;gMouseKnown=false;}
            if(gCraftingOpen&&wParam==VK_UP)gCraftingSelection=(gCraftingSelection+CraftingSystem::recipeCount()-1)%CraftingSystem::recipeCount();
            if(gCraftingOpen&&wParam==VK_DOWN)gCraftingSelection=(gCraftingSelection+1)%CraftingSystem::recipeCount();
            if(gCraftingOpen&&wParam==VK_RETURN&&gCraftingSelection<CraftingSystem::recipeCount())CraftingSystem::craft(gInventory,CraftingSystem::recipeAt(gCraftingSelection).id);
            if(wParam==VK_F3&&gOpenGL14BatchAvailable)gUseOpenGL14Batch=!gUseOpenGL14Batch;
            if(wParam==VK_F5){if(gUseOpenGL14Batch)gOpenGL14Perf=RendererPerf{};else gOpenGL11Perf=RendererPerf{};}
            if(wParam=='F')SurvivalSystem::eatSelectedFood(gSurvival,gInventory);
            if(wParam=='Z')equipSelectedItem();
            if(wParam=='X')unequipAllEquipment();
            if(wParam=='Q'&&!gInventoryOpen)dropSelectedItem((GetKeyState(VK_SHIFT)&0x8000)!=0);
            if(wParam=='G')gSurvival.creative=!gSurvival.creative;
            if(wParam=='R'&&!gSurvival.alive())SurvivalSystem::respawn(gSurvival);
        }
        if(!gInventoryOpen&&wParam>='1'&&wParam<='9')gInventory.selectHotbar(static_cast<std::size_t>(wParam-'1'));
        if(wParam==VK_OEM_4)gStreamer.setRenderDistance(gStreamer.renderDistance()-1); // [
        if(wParam==VK_OEM_6)gStreamer.setRenderDistance(gStreamer.renderDistance()+1); // ]
        if(wParam==VK_ESCAPE){if(gCraftingOpen){gCraftingOpen=false;gMouseKnown=false;}else if(gInventoryOpen&&gInventoryCursor.returnToInventory(gInventory)){gInventoryOpen=false;gInventorySwapSource=-1;gMouseKnown=false;}else DestroyWindow(window);}
        return 0;
    case WM_KEYUP:
        if(wParam<256)gKeys[wParam]=false;
        return 0;
    case WM_MOUSEMOVE: {
        const int x=GET_X_LPARAM(lParam),y=GET_Y_LPARAM(lParam);
        if(gMouseKnown&&!gInventoryOpen) {
            const int dx=x-gMouseX,dy=y-gMouseY;
            gYaw+=static_cast<float>(dx)*0.18f;
            gPitch=std::max(-89.0f,std::min(89.0f,gPitch-static_cast<float>(dy)*0.18f));
        }
        gMouseX=x;gMouseY=y;gMouseKnown=true;
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(window);
        if(gCraftingOpen){RECT r{};GetClientRect(window,&r);clickCrafting(GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam),r.right-r.left,r.bottom-r.top);}
        else if(gInventoryOpen){RECT r{};GetClientRect(window,&r);clickInventory(GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam),r.right-r.left,r.bottom-r.top);}
        else gMiningHeld=true;
        return 0;
    case WM_LBUTTONUP:gMiningHeld=false;gMining.reset();return 0;
    case WM_RBUTTONDOWN:
        SetFocus(window);
        if(gInventoryOpen){RECT r{};GetClientRect(window,&r);splitInventoryAt(GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam),r.right-r.left,r.bottom-r.top);}
        else if(gInventory.equipment(EquipmentSlot::Offhand).item==ItemRegistry::defaults().find("minecraft:shield"))gShieldBlocking=true;
        else interactWithBlock(true);
        return 0;
    case WM_RBUTTONUP:gShieldBlocking=false;return 0;
    case WM_MOUSEWHEEL:if(!gCraftingOpen)gInventory.cycleHotbar(GET_WHEEL_DELTA_WPARAM(wParam)>0?-1:1);return 0;
    case WM_KILLFOCUS:
        for(bool& key:gKeys)key=false;
        gMouseKnown=false;gMiningHeld=false;gShieldBlocking=false;gMining.reset();return 0;
    case WM_CLOSE:DestroyWindow(window);return 0;
    case WM_DESTROY:savePlayerState();PostQuitMessage(0);return 0;
    default:return DefWindowProcA(window,message,wParam,lParam);
    }
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int showCommand) {
    WNDCLASSA wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=windowProc;wc.hInstance=instance;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=kWindowClass;
    if(!RegisterClassA(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 1;
    RECT rect{0,0,960,540};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
    gWindow=CreateWindowExA(0,kWindowClass,"VoxelCraft 0.5.2",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,
        nullptr,nullptr,instance,nullptr);
    if(!gWindow||!createContext(gWindow)){
        MessageBoxA(gWindow,"Could not create a Win32/WGL OpenGL context.","VoxelCraft",MB_ICONERROR);return 2;
    }
    if(!supportsOpenGL11()){
        MessageBoxA(gWindow,"VoxelCraft requires an OpenGL 1.1 compatible driver.","Unsupported OpenGL",MB_ICONERROR);
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(gContext);ReleaseDC(gWindow,gDevice);return 3;
    }
    initializeRendererCapabilities();
    setWorkingDirectoryToExecutable();
    loadTextureAtlas();initializeWorld();ShowWindow(gWindow,showCommand);UpdateWindow(gWindow);
    LARGE_INTEGER frequency{},last{},now{};QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&last);
    double frames=0.0;MSG message{};bool running=true;
    while(running){
        while(PeekMessageA(&message,nullptr,0,0,PM_REMOVE)){
            if(message.message==WM_QUIT){running=false;break;}
            TranslateMessage(&message);DispatchMessageA(&message);
        }
        if(!running)break;
        QueryPerformanceCounter(&now);
        const LARGE_INTEGER frameStart=now;
        const bool measuredOpenGL14=gUseOpenGL14Batch;
        const float dt=static_cast<float>(static_cast<double>(now.QuadPart-last.QuadPart)/static_cast<double>(frequency.QuadPart));
        last=now;updatePlayer(dt);
        gStreamStatus=gStreamer.update(gWorld,gPlayer.x,gPlayer.z,kWorldSeed,1,1);
        gLighting.step(gWorld,8192);
        if(gLighting.takeCompleted())gWorld.markAllDirty();
        rebuildDirtyMeshes();
        LARGE_INTEGER renderStart{},frameEnd{};
        QueryPerformanceCounter(&renderStart);
        RECT client{};GetClientRect(gWindow,&client);renderFrame(client.right-client.left,client.bottom-client.top);
        QueryPerformanceCounter(&frameEnd);
        RendererPerf& measured=measuredOpenGL14?gOpenGL14Perf:gOpenGL11Perf;
        ++measured.frames;
        measured.frameSeconds+=static_cast<double>(frameEnd.QuadPart-frameStart.QuadPart)/static_cast<double>(frequency.QuadPart);
        measured.renderSeconds+=static_cast<double>(frameEnd.QuadPart-renderStart.QuadPart)/static_cast<double>(frequency.QuadPart);
        ++frames;
        static LARGE_INTEGER titleStart=now;
        const double titleElapsed=static_cast<double>(now.QuadPart-titleStart.QuadPart)/static_cast<double>(frequency.QuadPart);
        if(titleElapsed>=1.0){
            PROCESS_MEMORY_COUNTERS counters{};counters.cb=sizeof(counters);
            const SIZE_T memory=GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters))?counters.WorkingSetSize:0;
            setTitle(frames/titleElapsed,memory);frames=0.0;titleStart=now;
        }
    }
    if(gAtlasTexture)glDeleteTextures(1,&gAtlasTexture);
    wglMakeCurrent(nullptr,nullptr);if(gContext)wglDeleteContext(gContext);
    if(gDevice)ReleaseDC(gWindow,gDevice);
    return 0;
}
