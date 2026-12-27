#include "voxelcraft/player_store.hpp"
#include <array>
#include <algorithm>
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
namespace voxelcraft { namespace {
constexpr std::array<std::uint8_t,8> magic{{'V','X','P','L','A','Y','R',0}};
void fail(std::string* e,const char* m){if(e)*e=m;}
void u16(std::vector<std::uint8_t>& b,std::uint16_t x){b.push_back(static_cast<std::uint8_t>(x));b.push_back(static_cast<std::uint8_t>(x>>8U));}
void u32(std::vector<std::uint8_t>& b,std::uint32_t x){for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(x>>(8U*i)));}
std::uint16_t r16(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::uint16_t>(b[p]|(static_cast<std::uint16_t>(b[p+1])<<8U));}
std::uint32_t r32(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::uint32_t>(b[p])|(static_cast<std::uint32_t>(b[p+1])<<8U)|(static_cast<std::uint32_t>(b[p+2])<<16U)|(static_cast<std::uint32_t>(b[p+3])<<24U);}
std::uint32_t crc(const std::uint8_t* p,std::size_t n){std::uint32_t c=0xffffffffU;for(std::size_t i=0;i<n;++i){c^=p[i];for(int j=0;j<8;++j)c=(c&1U)?((c>>1U)^0xedb88320U):(c>>1U);}return ~c;}
void f32(std::vector<std::uint8_t>& b,float f){std::uint32_t v=0;std::memcpy(&v,&f,4);u32(b,v);}
float rf32(const std::vector<std::uint8_t>& b,std::size_t p){const auto v=r32(b,p);float f=0;std::memcpy(&f,&v,4);return f;}
}
bool PlayerStore::save(const std::filesystem::path& path,const PlayerState& p,const Inventory& inv,
                      const SurvivalState& s,std::string* error){
 try{
  if(path.empty()||!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)){fail(error,"Invalid player save path or position.");return false;}
  std::vector<std::uint8_t> b;b.insert(b.end(),magic.begin(),magic.end());u32(b,1);
  f32(b,p.x);f32(b,p.y);f32(b,p.z);u16(b,static_cast<std::uint16_t>(s.health));u16(b,static_cast<std::uint16_t>(s.hunger));
  u16(b,static_cast<std::uint16_t>(inv.selectedSlot()));u16(b,s.creative?1U:0U);
  for(const auto& slot:inv.slots()){u16(b,slot.block);u16(b,slot.count);}
  u32(b,crc(b.data(),b.size()));
  const auto parent=path.parent_path();if(!parent.empty()){std::error_code ec;std::filesystem::create_directories(parent,ec);if(ec){fail(error,"Could not create player-save directory.");return false;}}
  auto temp=path;temp+=".tmp";
  {std::ofstream out(temp,std::ios::binary|std::ios::trunc);if(!out){fail(error,"Could not open player-save temporary file.");return false;}
   out.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));out.flush();if(!out){fail(error,"Could not write player save.");return false;}}
#ifdef _WIN32
  if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){std::error_code ec;std::filesystem::remove(temp,ec);fail(error,"Atomic player-save replacement failed.");return false;}
#else
  std::error_code ec;std::filesystem::rename(temp,path,ec);if(ec){std::filesystem::remove(temp,ec);fail(error,"Atomic player-save replacement failed.");return false;}
#endif
  if(error)error->clear();
  return true;
 }catch(...){fail(error,"Unexpected player-save failure.");return false;}
}
bool PlayerStore::load(const std::filesystem::path& path,PlayerState& p,Inventory& inv,SurvivalState& s,std::string* error){
 try{
  std::error_code ec;const std::uint64_t fileSize=std::filesystem::file_size(path,ec);
  constexpr std::size_t expected=8+4+12+8+36*4+4;
  if(ec||fileSize!=expected){fail(error,"Player save is missing or has an invalid length.");return false;}
  std::vector<std::uint8_t> b(expected);std::ifstream in(path,std::ios::binary);if(!in){fail(error,"Could not open player save.");return false;}
  in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size()));
  if(!in||!std::equal(magic.begin(),magic.end(),b.begin())||r32(b,8)!=1||r32(b,b.size()-4)!=crc(b.data(),b.size()-4)){fail(error,"Player save signature, version or checksum failed.");return false;}
  PlayerState cp=p;Inventory ci;ci.clear();SurvivalState cs=s;
  cp.x=rf32(b,12);cp.y=rf32(b,16);cp.z=rf32(b,20);
  cs.health=static_cast<int>(r16(b,24));cs.hunger=static_cast<int>(r16(b,26));const auto selected=r16(b,28);const auto flags=r16(b,30);
  if(!std::isfinite(cp.x)||!std::isfinite(cp.y)||!std::isfinite(cp.z)||cs.health>20||cs.hunger>20||selected>=kHotbarSlots||(flags&~1U)){fail(error,"Player save contains invalid state.");return false;}
  cs.creative=(flags&1U)!=0;std::size_t pos=32;
  for(std::size_t i=0;i<kInventorySlots;++i){const auto id=r16(b,pos),count=r16(b,pos+2);pos+=4;
   if(count>kMaximumStack||(count==0)!=(id==kAir)||!ci.restoreSlot(i,id,count)){fail(error,"Player inventory data is invalid.");return false;}}
  if(!ci.restoreSelection(selected)){fail(error,"Player hotbar selection is invalid.");return false;}
  p=cp;inv=ci;s=cs;if(error)error->clear();return true;
 }catch(...){fail(error,"Unexpected player-load failure.");return false;}
}
} // namespace voxelcraft
