#include "voxelcraft/world_store.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <set>
#include <utility>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace voxelcraft {
namespace {
constexpr std::array<std::uint8_t,8> kMagic{{'V','X','C','R','A','F','T',0}};
constexpr std::array<std::uint8_t,8> kMetadataMagic{{'V','X','W','M','E','T','A',0}};
constexpr std::uint32_t kMetadataFormatVersion=1;
constexpr std::uint32_t kFormatVersion=1;
constexpr std::uint64_t kMaxSaveBytes=64ULL*1024ULL*1024ULL;
constexpr std::size_t kSectionBytes=8192U+2048U+2048U;
void fail(std::string* out,const char* message){if(out)*out=message;}
void appendU16(std::vector<std::uint8_t>& b,std::uint16_t v){
    b.push_back(static_cast<std::uint8_t>(v&0xffU)); b.push_back(static_cast<std::uint8_t>((v>>8U)&0xffU));
}
void appendU32(std::vector<std::uint8_t>& b,std::uint32_t v){
    for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>((v>>(i*8U))&0xffU));
}
std::uint32_t readU32(const std::vector<std::uint8_t>& b,std::size_t p){
    return static_cast<std::uint32_t>(b[p])|(static_cast<std::uint32_t>(b[p+1])<<8U)|
        (static_cast<std::uint32_t>(b[p+2])<<16U)|(static_cast<std::uint32_t>(b[p+3])<<24U);
}
std::int32_t readI32(const std::vector<std::uint8_t>& b,std::size_t p){
    const std::uint32_t raw=readU32(b,p);
    std::int32_t value=0;
    std::memcpy(&value,&raw,sizeof(value));
    return value;
}
std::uint16_t readU16(const std::vector<std::uint8_t>& b,std::size_t p){
    return static_cast<std::uint16_t>(b[p]|(static_cast<std::uint16_t>(b[p+1])<<8U));
}
std::uint32_t crc32(const std::uint8_t* data,std::size_t size){
    std::uint32_t crc=0xffffffffU;
    for(std::size_t i=0;i<size;++i){
        crc^=data[i];
        for(int bit=0;bit<8;++bit) crc=(crc&1U)?((crc>>1U)^0xedb88320U):(crc>>1U);
    }
    return ~crc;
}
}

bool WorldStore::save(const ChunkManager& world,const std::filesystem::path& path,std::string* error){
    try{
        if(path.empty()){fail(error,"Save path is empty.");return false;}
        const std::uint16_t sections=world.sectionCount();
        const std::size_t chunks=world.chunks().size();
        const std::uint64_t estimate=20ULL+static_cast<std::uint64_t>(chunks)*(8ULL+static_cast<std::uint64_t>(sections)*kSectionBytes)+4ULL;
        if(estimate>kMaxSaveBytes){fail(error,"World exceeds the 64 MiB safety limit.");return false;}
        std::vector<std::uint8_t> bytes;
        bytes.reserve(static_cast<std::size_t>(estimate));
        bytes.insert(bytes.end(),kMagic.begin(),kMagic.end());
        appendU32(bytes,kFormatVersion);
        appendU32(bytes,static_cast<std::uint32_t>(chunks));
        appendU16(bytes,sections); appendU16(bytes,0);
        for(const auto& entry:world.chunks()){
            appendU32(bytes,static_cast<std::uint32_t>(entry.first.x));
            appendU32(bytes,static_cast<std::uint32_t>(entry.first.z));
            const Chunk& chunk=entry.second;
            for(std::size_t s=0;s<chunk.sectionCount();++s){
                const ChunkSection* section=chunk.section(s);
                for(BlockId id:section->blocks()) appendU16(bytes,id);
                const auto& sky=section->skyLights().bytes();
                const auto& block=section->blockLights().bytes();
                bytes.insert(bytes.end(),sky.begin(),sky.end());
                bytes.insert(bytes.end(),block.begin(),block.end());
            }
        }
        appendU32(bytes,crc32(bytes.data(),bytes.size()));
        const auto parent=path.parent_path();
        if(!parent.empty()){
            std::error_code dirError;
            std::filesystem::create_directories(parent,dirError);
            if(dirError){fail(error,"Could not create save directory.");return false;}
        }
        std::filesystem::path temp=path; temp+=std::filesystem::path(".tmp");
        {
            std::ofstream output(temp,std::ios::binary|std::ios::trunc);
            if(!output){fail(error,"Could not open temporary save file.");return false;}
            output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            output.flush();
            if(!output){output.close();std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Writing temporary save failed.");return false;}
        }
#ifdef _WIN32
        if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Atomic save replacement failed.");return false;
        }
#else
        std::error_code renameError;
        std::filesystem::rename(temp,path,renameError);
        if(renameError){std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Atomic save replacement failed.");return false;}
#endif
        if(error) error->clear();
        return true;
    }catch(const std::exception&){
        fail(error,"Unexpected error while saving world.");return false;
    }
}

bool WorldStore::load(ChunkManager& world,const std::filesystem::path& path,std::string* error){
    try{
        if(path.empty()){fail(error,"Save path is empty.");return false;}
        std::error_code sizeError;
        const std::uint64_t size=std::filesystem::file_size(path,sizeError);
        if(sizeError||size<24||size>kMaxSaveBytes){fail(error,"Save file is missing, truncated or exceeds the safety limit.");return false;}
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        std::ifstream stream(path,std::ios::binary);
        if(!stream){fail(error,"Could not open world save.");return false;}
        stream.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        if(!stream||static_cast<std::size_t>(stream.gcount())!=bytes.size()){fail(error,"Could not read complete world save.");return false;}
        if(!std::equal(kMagic.begin(),kMagic.end(),bytes.begin())){fail(error,"World save magic does not match.");return false;}
        const std::uint32_t version=readU32(bytes,8);
        const std::uint32_t count=readU32(bytes,12);
        const std::uint16_t sections=readU16(bytes,16);
        if(version!=kFormatVersion||sections==0||sections>64||count>world.maxChunks()){
            fail(error,"Unsupported save version or world dimensions.");return false;
        }
        const std::uint64_t expected=20ULL+static_cast<std::uint64_t>(count)*(8ULL+static_cast<std::uint64_t>(sections)*kSectionBytes)+4ULL;
        if(expected!=size){fail(error,"World save length is inconsistent.");return false;}
        const std::uint32_t storedCrc=readU32(bytes,bytes.size()-4);
        if(storedCrc!=crc32(bytes.data(),bytes.size()-4)){fail(error,"World save checksum failed.");return false;}
        ChunkManager candidate(world.maxChunks(),sections);
        std::set<ChunkPos> seen;
        std::size_t cursor=20;
        for(std::uint32_t c=0;c<count;++c){
            const ChunkPos pos{readI32(bytes,cursor),readI32(bytes,cursor+4)};
            cursor+=8;
            if(!seen.insert(pos).second){fail(error,"Duplicate chunk coordinate in save.");return false;}
            Chunk* chunk=candidate.createChunk(pos);
            if(!chunk){fail(error,"Could not allocate world chunks.");return false;}
            for(std::size_t s=0;s<sections;++s){
                std::array<BlockId,kSectionVolume> blocks{};
                for(std::size_t i=0;i<blocks.size();++i){blocks[i]=readU16(bytes,cursor);cursor+=2;}
                std::array<std::uint8_t,kSectionVolume/2> skyBytes{},blockBytes{};
                std::copy_n(bytes.begin()+static_cast<std::ptrdiff_t>(cursor),skyBytes.size(),skyBytes.begin());
                cursor+=skyBytes.size();
                std::copy_n(bytes.begin()+static_cast<std::ptrdiff_t>(cursor),blockBytes.size(),blockBytes.begin());
                cursor+=blockBytes.size();
                NibbleArray sky,block; sky.setBytes(skyBytes); block.setBytes(blockBytes);
                ChunkSection* section=chunk->section(s);
                section->setBlocks(blocks);
                section->setLightArrays(sky,block);
            }
        }
        world=std::move(candidate);
        if(error) error->clear();
        return true;
    }catch(const std::exception&){
        fail(error,"Unexpected error while loading world.");return false;
    }
}

bool WorldStore::saveMetadata(const WorldMetadata& metadata,const std::filesystem::path& path,std::string* error){
    try{
        if(path.empty()||metadata.generatorVersion==0){fail(error,"World metadata path or generator version is invalid.");return false;}
        std::vector<std::uint8_t> bytes;
        bytes.reserve(24);
        bytes.insert(bytes.end(),kMetadataMagic.begin(),kMetadataMagic.end());
        appendU32(bytes,kMetadataFormatVersion);
        appendU32(bytes,metadata.seed);
        appendU32(bytes,metadata.generatorVersion);
        appendU32(bytes,crc32(bytes.data(),bytes.size()));
        const auto parent=path.parent_path();
        if(!parent.empty()){
            std::error_code dirError;
            std::filesystem::create_directories(parent,dirError);
            if(dirError){fail(error,"Could not create world metadata directory.");return false;}
        }
        std::filesystem::path temp=path;temp+=std::filesystem::path(".tmp");
        {
            std::ofstream output(temp,std::ios::binary|std::ios::trunc);
            if(!output){fail(error,"Could not open temporary world metadata file.");return false;}
            output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            output.flush();
            if(!output){output.close();std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Writing world metadata failed.");return false;}
        }
#ifdef _WIN32
        if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Atomic world metadata replacement failed.");return false;
        }
#else
        std::error_code renameError;
        std::filesystem::rename(temp,path,renameError);
        if(renameError){std::error_code ignored;std::filesystem::remove(temp,ignored);fail(error,"Atomic world metadata replacement failed.");return false;}
#endif
        if(error)error->clear();
        return true;
    }catch(const std::exception&){
        fail(error,"Unexpected error while saving world metadata.");return false;
    }
}

bool WorldStore::loadMetadata(WorldMetadata& metadata,const std::filesystem::path& path,std::string* error){
    try{
        if(path.empty()){fail(error,"World metadata path is empty.");return false;}
        std::error_code sizeError;
        const std::uint64_t size=std::filesystem::file_size(path,sizeError);
        if(sizeError||size!=24){fail(error,"World metadata is missing or has an invalid length.");return false;}
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        std::ifstream input(path,std::ios::binary);
        if(!input){fail(error,"Could not open world metadata.");return false;}
        input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        if(!input||static_cast<std::size_t>(input.gcount())!=bytes.size()){
            fail(error,"Could not read complete world metadata.");return false;
        }
        if(!std::equal(kMetadataMagic.begin(),kMetadataMagic.end(),bytes.begin())){
            fail(error,"World metadata magic does not match.");return false;
        }
        if(readU32(bytes,8)!=kMetadataFormatVersion||readU32(bytes,16)==0){
            fail(error,"Unsupported world metadata or generator version.");return false;
        }
        if(readU32(bytes,20)!=crc32(bytes.data(),20)){
            fail(error,"World metadata checksum failed.");return false;
        }
        WorldMetadata candidate;
        candidate.seed=readU32(bytes,12);
        candidate.generatorVersion=readU32(bytes,16);
        metadata=candidate;
        if(error)error->clear();
        return true;
    }catch(const std::exception&){
        fail(error,"Unexpected error while loading world metadata.");return false;
    }
}
} // namespace voxelcraft
