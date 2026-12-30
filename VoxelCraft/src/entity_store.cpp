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
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace voxelcraft {
namespace {
constexpr std::array<std::uint8_t,8> kMagic{{'V','X','E','N','T','I','T','Y'}};
constexpr std::uint32_t kVersion=1;
constexpr std::uint32_t kMaxDrops=4096;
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
        if(drops.size()>kMaxDrops){fail(error,"Too many dropped items to save.");return false;}
        std::vector<std::uint8_t> bytes;
        bytes.reserve(16U+drops.size()*64U+4U);
        bytes.insert(bytes.end(),kMagic.begin(),kMagic.end());
        put32(bytes,kVersion);put32(bytes,static_cast<std::uint32_t>(drops.size()));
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
        if(version!=kVersion||count>kMaxDrops){fail(error,"Entity save version or drop count is unsupported.");return false;}
        std::size_t offset=16U;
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
        if(offset!=bytes.size()-4U){fail(error,"Entity save contains trailing data.");return false;}
        if(!entities.restoreDrops(drops)){fail(error,"Could not restore dropped items.");return false;}
        if(error)error->clear();return true;
    }catch(...){fail(error,"Unexpected entity-load failure.");return false;}
}
} // namespace voxelcraft
