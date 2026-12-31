#include "voxelcraft/entity_store.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>
#include <system_error>
#include <utility>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace voxelcraft {
namespace {
constexpr std::array<std::uint8_t,8> kMagic{{'V','X','E','N','T','I','T','Y'}};
constexpr std::uint32_t kVersion=6;
constexpr std::uint32_t kMaxDrops=4096;
constexpr std::uint32_t kMaxAnimals=24;
constexpr std::uint32_t kMaxHostiles=64;
constexpr std::uint32_t kMaxProjectiles=128;
constexpr std::uint64_t kMaxBytes=1024ULL*1024ULL;

void fail(std::string* error,const char* message){if(error)*error=message;}
void put8(std::vector<std::uint8_t>& bytes,std::uint8_t value){bytes.push_back(value);}
void put16(std::vector<std::uint8_t>& bytes,std::uint16_t value){
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value>>8U));
}
void put32(std::vector<std::uint8_t>& bytes,std::uint32_t value){
    for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<std::uint8_t>(value>>(8U*i)));
}
void putFloat(std::vector<std::uint8_t>& bytes,float value){
    std::uint32_t bits=0;std::memcpy(&bits,&value,sizeof(bits));put32(bytes,bits);
}
std::uint16_t get16(const std::vector<std::uint8_t>& bytes,std::size_t offset){
    return static_cast<std::uint16_t>(bytes[offset]|
        (static_cast<std::uint16_t>(bytes[offset+1])<<8U));
}
std::uint32_t get32(const std::vector<std::uint8_t>& bytes,std::size_t offset){
    return static_cast<std::uint32_t>(bytes[offset])|
        (static_cast<std::uint32_t>(bytes[offset+1])<<8U)|
        (static_cast<std::uint32_t>(bytes[offset+2])<<16U)|
        (static_cast<std::uint32_t>(bytes[offset+3])<<24U);
}
float getFloat(const std::vector<std::uint8_t>& bytes,std::size_t offset){
    const std::uint32_t bits=get32(bytes,offset);float value=0.0f;
    std::memcpy(&value,&bits,sizeof(value));return value;
}
std::uint32_t checksum(const std::uint8_t* data,std::size_t size){
    std::uint32_t value=0xffffffffU;
    for(std::size_t i=0;i<size;++i){
        value^=data[i];
        for(int bit=0;bit<8;++bit)
            value=(value&1U)?((value>>1U)^0xedb88320U):(value>>1U);
    }
    return ~value;
}
bool validAnimal(const AnimalEntity& animal) noexcept {
    return std::isfinite(animal.x)&&std::isfinite(animal.y)&&std::isfinite(animal.z)&&
        std::isfinite(animal.yaw)&&std::isfinite(animal.thinkTimer)&&std::isfinite(animal.walkTimer)&&
        std::isfinite(animal.knockbackX)&&std::isfinite(animal.knockbackZ)&&
        std::fabs(animal.knockbackX)<=5.0f&&std::fabs(animal.knockbackZ)<=5.0f&&
        std::fabs(animal.x)<=10000000.0f&&std::fabs(animal.y)<=10000000.0f&&std::fabs(animal.z)<=10000000.0f&&
        animal.yaw>=0.0f&&animal.yaw<360.0f&&animal.health>=1&&animal.health<=10&&
        animal.thinkTimer>=0.0f&&animal.thinkTimer<=60.0f&&
        animal.walkTimer>=0.0f&&animal.walkTimer<=60.0f&&animal.randomState!=0U&&
        static_cast<std::uint8_t>(animal.kind)<=static_cast<std::uint8_t>(AnimalKind::Cow);
}
int maxHostileHealth(HostileKind kind,std::uint8_t size) noexcept {
    switch(kind){
    case HostileKind::Spider:case HostileKind::CaveSpider:return 16;
    case HostileKind::Witch:case HostileKind::Pillager:case HostileKind::Vindicator:case HostileKind::Evoker:return 24;
    case HostileKind::Guardian:return 30;
    case HostileKind::Enderman:return 40;
    case HostileKind::ElderGuardian:return 80;
    case HostileKind::Ravager:return 60;
    case HostileKind::Vex:return 14;
    case HostileKind::Blaze:return 20;
    case HostileKind::Ghast:return 10;
    case HostileKind::Warden:return 500;
    case HostileKind::Breeze:return 30;
    case HostileKind::Bogged:return 16;
    case HostileKind::WitherSkeleton:return 20;
    case HostileKind::Shulker:return 30;
    case HostileKind::Wither:return 300;
    case HostileKind::Piglin:return 16;
    case HostileKind::PiglinBrute:return 50;
    case HostileKind::Hoglin:case HostileKind::Zoglin:return 40;
    case HostileKind::ZombieVillager:return 20;
    case HostileKind::Silverfish:case HostileKind::Endermite:return 8;
    case HostileKind::Slime:case HostileKind::MagmaCube:return static_cast<int>(size)*static_cast<int>(size);
    default:return 20;
    }
}
bool validHostile(const HostileMob& mob) noexcept {
    return std::isfinite(mob.x)&&std::isfinite(mob.y)&&std::isfinite(mob.z)&&
        std::isfinite(mob.yaw)&&std::isfinite(mob.attackCooldown)&&std::isfinite(mob.fuseTimer)&&std::isfinite(mob.burningTimer)&&
        std::isfinite(mob.knockbackX)&&std::isfinite(mob.knockbackZ)&&
        std::fabs(mob.x)<=10000000.0f&&std::fabs(mob.y)<=10000000.0f&&std::fabs(mob.z)<=10000000.0f&&
        mob.yaw>=0.0f&&mob.yaw<360.0f&&mob.health>=1&&mob.health<=maxHostileHealth(mob.kind,mob.size)&&
        mob.attackCooldown>=0.0f&&mob.attackCooldown<=30.0f&&mob.fuseTimer>=0.0f&&((mob.kind==HostileKind::Phantom||mob.kind==HostileKind::Vex||mob.kind==HostileKind::Blaze||mob.kind==HostileKind::Ghast||mob.kind==HostileKind::Wither)?mob.fuseTimer<=6.2833f:mob.fuseTimer<=2.0f)&&mob.burningTimer>=0.0f&&mob.burningTimer<1.0f&&
        std::fabs(mob.knockbackX)<=8.0f&&std::fabs(mob.knockbackZ)<=8.0f&&mob.randomState!=0U&&
        static_cast<std::uint8_t>(mob.kind)<=static_cast<std::uint8_t>(HostileKind::Wither)&&
        (mob.size==1U||mob.size==2U||mob.size==4U)&&
        ((mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)||mob.size==1U)&&
        (((mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)&&mob.health<=static_cast<int>(mob.size*mob.size))||((mob.kind!=HostileKind::Slime&&mob.kind!=HostileKind::MagmaCube)&&mob.size==1U));
}
bool validProjectile(const MobProjectile& p) noexcept {
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
        std::isfinite(p.velocityX)&&std::isfinite(p.velocityY)&&std::isfinite(p.velocityZ)&&
        std::isfinite(p.lifetime)&&std::fabs(p.x)<=10000000.0f&&std::fabs(p.y)<=10000000.0f&&
        std::fabs(p.z)<=10000000.0f&&std::fabs(p.velocityX)<=30.0f&&std::fabs(p.velocityY)<=30.0f&&
        std::fabs(p.velocityZ)<=30.0f&&p.lifetime>=0.0f&&p.lifetime<=10.0f&&
        static_cast<std::uint8_t>(p.kind)<=static_cast<std::uint8_t>(ProjectileKind::WitherSkull);
}
bool validDrop(const ItemDrop& drop) noexcept {
    if(!std::isfinite(drop.x)||!std::isfinite(drop.y)||!std::isfinite(drop.z)||
       !std::isfinite(drop.pickupDelay)||!std::isfinite(drop.velocityY)||
       !std::isfinite(drop.rotation)||drop.pickupDelay<0.0f||drop.pickupDelay>3600.0f||
       drop.velocityY < -18.0f||drop.velocityY > 18.0f||
       drop.rotation<0.0f||drop.rotation>=360.0f||drop.item==kInvalidItem||drop.count==0)
        return false;
    const auto& definition=ItemRegistry::defaults().get(drop.item);
    return definition.id!=kInvalidItem&&drop.count<=definition.maxStackSize;
}
}

bool EntityStore::save(const EntityManager& entities,const std::filesystem::path& path,
                       std::string* error){
    try{
        if(path.empty()){fail(error,"Entity save path is empty.");return false;}
        const auto& drops=entities.drops();
        const auto& animals=entities.animals();
        const auto& hostiles=entities.hostiles();
        const auto& projectiles=entities.projectiles();
        if(drops.size()>kMaxDrops){fail(error,"Too many dropped items to save.");return false;}
        if(animals.size()>kMaxAnimals){fail(error,"Too many animals to save.");return false;}
        if(hostiles.size()>kMaxHostiles||projectiles.size()>kMaxProjectiles){fail(error,"Too many hostile entities to save.");return false;}
        std::vector<std::uint8_t> bytes;
        bytes.reserve(28U+drops.size()*64U+animals.size()*48U+hostiles.size()*48U+projectiles.size()*32U+4U);
        bytes.insert(bytes.end(),kMagic.begin(),kMagic.end());
        put32(bytes,kVersion);put32(bytes,static_cast<std::uint32_t>(drops.size()));
        put32(bytes,static_cast<std::uint32_t>(animals.size()));
        put32(bytes,static_cast<std::uint32_t>(hostiles.size()));
        put32(bytes,static_cast<std::uint32_t>(projectiles.size()));
        const auto& registry=ItemRegistry::defaults();
        for(const auto& drop:drops){
            if(!validDrop(drop)){fail(error,"Dropped-item state is invalid.");return false;}
            const char* identifier=registry.get(drop.item).identifier;
            const std::size_t length=std::strlen(identifier);
            if(length==0||length>255){fail(error,"Dropped-item identifier is invalid.");return false;}
            putFloat(bytes,drop.x);putFloat(bytes,drop.y);putFloat(bytes,drop.z);
            putFloat(bytes,drop.pickupDelay);putFloat(bytes,drop.velocityY);putFloat(bytes,drop.rotation);
            put8(bytes,static_cast<std::uint8_t>(length));
            bytes.insert(bytes.end(),identifier,identifier+length);
            put16(bytes,drop.count);
            if(bytes.size()+4U>kMaxBytes){fail(error,"Dropped items exceed the save-size limit.");return false;}
        }
        for(const auto& animal:animals){
            if(!validAnimal(animal)){fail(error,"Animal state is invalid.");return false;}
            putFloat(bytes,animal.x);putFloat(bytes,animal.y);putFloat(bytes,animal.z);
            putFloat(bytes,animal.yaw);put32(bytes,static_cast<std::uint32_t>(animal.health));
            putFloat(bytes,animal.thinkTimer);putFloat(bytes,animal.walkTimer);
            putFloat(bytes,animal.knockbackX);putFloat(bytes,animal.knockbackZ);
            put32(bytes,animal.randomState);put8(bytes,static_cast<std::uint8_t>(animal.kind));
            if(bytes.size()+4U>kMaxBytes){fail(error,"Entities exceed the save-size limit.");return false;}
        }
        for(const auto& mob:hostiles){
            if(!validHostile(mob)){fail(error,"Hostile-mob state is invalid.");return false;}
            putFloat(bytes,mob.x);putFloat(bytes,mob.y);putFloat(bytes,mob.z);putFloat(bytes,mob.yaw);
            put32(bytes,static_cast<std::uint32_t>(mob.health));
            putFloat(bytes,mob.attackCooldown);putFloat(bytes,mob.fuseTimer);putFloat(bytes,mob.burningTimer);
            putFloat(bytes,mob.knockbackX);putFloat(bytes,mob.knockbackZ);
            put32(bytes,mob.randomState);put8(bytes,static_cast<std::uint8_t>(mob.kind));
            put8(bytes,mob.primed?1U:0U);put8(bytes,mob.size);
            if(bytes.size()+4U>kMaxBytes){fail(error,"Hostile mobs exceed the save-size limit.");return false;}
        }
        for(const auto& projectile:projectiles){
            if(!validProjectile(projectile)){fail(error,"Projectile state is invalid.");return false;}
            putFloat(bytes,projectile.x);putFloat(bytes,projectile.y);putFloat(bytes,projectile.z);
            putFloat(bytes,projectile.velocityX);putFloat(bytes,projectile.velocityY);putFloat(bytes,projectile.velocityZ);
            putFloat(bytes,projectile.lifetime);put8(bytes,static_cast<std::uint8_t>(projectile.kind));
            if(bytes.size()+4U>kMaxBytes){fail(error,"Projectiles exceed the save-size limit.");return false;}
        }
        put32(bytes,checksum(bytes.data(),bytes.size()));
        const auto parent=path.parent_path();
        if(!parent.empty()){
            std::error_code ec;std::filesystem::create_directories(parent,ec);
            if(ec){fail(error,"Could not create entity-save directory.");return false;}
        }
        auto temporary=path;temporary+=".tmp";
        {
            std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
            if(!output){fail(error,"Could not open entity-save temporary file.");return false;}
            output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            output.flush();
            if(!output){output.close();std::error_code ignored;std::filesystem::remove(temporary,ignored);
                fail(error,"Could not write entity save.");return false;}
        }
#ifdef _WIN32
        if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            std::error_code ignored;std::filesystem::remove(temporary,ignored);
            fail(error,"Atomic entity-save replacement failed.");return false;
        }
#else
        std::error_code ec;std::filesystem::rename(temporary,path,ec);
        if(ec){std::filesystem::remove(temporary,ec);fail(error,"Atomic entity-save replacement failed.");return false;}
#endif
        if(error)error->clear();return true;
    }catch(...){fail(error,"Unexpected entity-save failure.");return false;}
}

bool EntityStore::load(EntityManager& entities,const std::filesystem::path& path,
                       std::string* error){
    try{
        if(path.empty()){fail(error,"Entity save path is empty.");return false;}
        std::error_code ec;const std::uint64_t size=std::filesystem::file_size(path,ec);
        if(ec||size<20U||size>kMaxBytes){fail(error,"Entity save is missing, truncated or too large.");return false;}
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        std::ifstream input(path,std::ios::binary);
        if(!input){fail(error,"Could not open entity save.");return false;}
        input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        if(!input||static_cast<std::size_t>(input.gcount())!=bytes.size()||
           !std::equal(kMagic.begin(),kMagic.end(),bytes.begin())||
           get32(bytes,bytes.size()-4U)!=checksum(bytes.data(),bytes.size()-4U)){
            fail(error,"Entity save signature or checksum failed.");return false;
        }
        const std::uint32_t version=get32(bytes,8U),count=get32(bytes,12U);
        if((version<1U||version>kVersion)||count>kMaxDrops){
            fail(error,"Entity save version or drop count is unsupported.");return false;
        }
        if((version>=2U&&size<24U)||(version>=4U&&size<32U)){
            fail(error,"Entity save header is truncated.");return false;
        }
        const std::uint32_t animalCount=version>=2U?get32(bytes,16U):0U;
        const std::uint32_t hostileCount=version>=4U?get32(bytes,20U):0U;
        const std::uint32_t projectileCount=version>=4U?get32(bytes,24U):0U;
        if(animalCount>kMaxAnimals||hostileCount>kMaxHostiles||projectileCount>kMaxProjectiles){
            fail(error,"Entity save mob or animal counts are unsupported.");return false;
        }
        std::size_t offset=version>=4U?28U:(version>=2U?20U:16U);
        std::vector<ItemDrop> drops;drops.reserve(count);
        for(std::uint32_t i=0;i<count;++i){
            if(offset+25U>bytes.size()-4U){fail(error,"Entity save contains a truncated drop.");return false;}
            ItemDrop drop;
            drop.x=getFloat(bytes,offset);offset+=4U;
            drop.y=getFloat(bytes,offset);offset+=4U;
            drop.z=getFloat(bytes,offset);offset+=4U;
            drop.pickupDelay=getFloat(bytes,offset);offset+=4U;
            drop.velocityY=getFloat(bytes,offset);offset+=4U;
            drop.rotation=getFloat(bytes,offset);offset+=4U;
            const std::size_t length=bytes[offset++];
            if(length==0||offset+length+2U>bytes.size()-4U){fail(error,"Entity save contains an invalid item identifier.");return false;}
            const std::string identifier(reinterpret_cast<const char*>(bytes.data()+offset),length);
            offset+=length;drop.item=ItemRegistry::defaults().find(identifier.c_str());
            drop.count=get16(bytes,offset);offset+=2U;
            if(!validDrop(drop)){fail(error,"Entity save contains invalid dropped-item state.");return false;}
            drops.push_back(drop);
        }
        std::vector<AnimalEntity> animals;animals.reserve(animalCount);
        for(std::uint32_t i=0;i<animalCount;++i){
            if(offset+(version>=3U?41U:33U)>bytes.size()-4U){fail(error,"Entity save contains a truncated animal.");return false;}
            AnimalEntity animal;
            animal.x=getFloat(bytes,offset);offset+=4U;
            animal.y=getFloat(bytes,offset);offset+=4U;
            animal.z=getFloat(bytes,offset);offset+=4U;
            animal.yaw=getFloat(bytes,offset);offset+=4U;
            animal.health=static_cast<int>(get32(bytes,offset));offset+=4U;
            animal.thinkTimer=getFloat(bytes,offset);offset+=4U;
            animal.walkTimer=getFloat(bytes,offset);offset+=4U;
            if(version>=3U){
                if(offset+8U>bytes.size()-4U){fail(error,"Entity save contains truncated animal knockback state.");return false;}
                animal.knockbackX=getFloat(bytes,offset);offset+=4U;
                animal.knockbackZ=getFloat(bytes,offset);offset+=4U;
            }
            animal.randomState=get32(bytes,offset);offset+=4U;
            animal.kind=static_cast<AnimalKind>(bytes[offset++]);
            if(!validAnimal(animal)){fail(error,"Entity save contains invalid animal state.");return false;}
            animals.push_back(animal);
        }
        std::vector<HostileMob> hostiles;hostiles.reserve(hostileCount);
        for(std::uint32_t i=0;i<hostileCount;++i){
            if(offset+(version>=6U?47U:(version>=5U?46U:42U))>bytes.size()-4U){fail(error,"Entity save contains a truncated hostile mob.");return false;}
            HostileMob mob;
            mob.x=getFloat(bytes,offset);offset+=4U;
            mob.y=getFloat(bytes,offset);offset+=4U;
            mob.z=getFloat(bytes,offset);offset+=4U;
            mob.yaw=getFloat(bytes,offset);offset+=4U;
            mob.health=static_cast<int>(get32(bytes,offset));offset+=4U;
            mob.attackCooldown=getFloat(bytes,offset);offset+=4U;
            mob.fuseTimer=getFloat(bytes,offset);offset+=4U;
            if(version>=5U){mob.burningTimer=getFloat(bytes,offset);offset+=4U;}
            mob.knockbackX=getFloat(bytes,offset);offset+=4U;
            mob.knockbackZ=getFloat(bytes,offset);offset+=4U;
            mob.randomState=get32(bytes,offset);offset+=4U;
            mob.kind=static_cast<HostileKind>(bytes[offset++]);
            const std::uint8_t primed=bytes[offset++];
            if(primed>1U){fail(error,"Entity save contains invalid hostile state.");return false;}
            mob.primed=primed!=0U;
            if(version>=6U)mob.size=bytes[offset++];
            if(!validHostile(mob)){fail(error,"Entity save contains invalid hostile state.");return false;}
            hostiles.push_back(mob);
        }
        std::vector<MobProjectile> projectiles;projectiles.reserve(projectileCount);
        for(std::uint32_t i=0;i<projectileCount;++i){
            if(offset+29U>bytes.size()-4U){fail(error,"Entity save contains a truncated projectile.");return false;}
            MobProjectile projectile;
            projectile.x=getFloat(bytes,offset);offset+=4U;
            projectile.y=getFloat(bytes,offset);offset+=4U;
            projectile.z=getFloat(bytes,offset);offset+=4U;
            projectile.velocityX=getFloat(bytes,offset);offset+=4U;
            projectile.velocityY=getFloat(bytes,offset);offset+=4U;
            projectile.velocityZ=getFloat(bytes,offset);offset+=4U;
            projectile.lifetime=getFloat(bytes,offset);offset+=4U;
            projectile.kind=static_cast<ProjectileKind>(bytes[offset++]);
            if(!validProjectile(projectile)){fail(error,"Entity save contains invalid projectile state.");return false;}
            projectiles.push_back(projectile);
        }
        if(offset!=bytes.size()-4U){fail(error,"Entity save contains trailing data.");return false;}
        EntityManager restored;
        if(!restored.restoreDrops(drops)||!restored.restoreAnimals(animals)||
           !restored.restoreHostiles(hostiles)||!restored.restoreProjectiles(projectiles)){
            fail(error,"Could not restore entity state.");return false;
        }
        entities=std::move(restored);
        if(error)error->clear();return true;
    }catch(...){fail(error,"Unexpected entity-load failure.");return false;}
}
} // namespace voxelcraft
