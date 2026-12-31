#include "voxelcraft/player_store.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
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
void u8(std::vector<std::uint8_t>& b,std::uint8_t x){b.push_back(x);}
void u16(std::vector<std::uint8_t>& b,std::uint16_t x){b.push_back(static_cast<std::uint8_t>(x));b.push_back(static_cast<std::uint8_t>(x>>8U));}
void u32(std::vector<std::uint8_t>& b,std::uint32_t x){for(unsigned i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(x>>(8U*i)));}
std::uint16_t r16(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::uint16_t>(b[p]|(static_cast<std::uint16_t>(b[p+1])<<8U));}
std::uint32_t r32(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::uint32_t>(b[p])|(static_cast<std::uint32_t>(b[p+1])<<8U)|(static_cast<std::uint32_t>(b[p+2])<<16U)|(static_cast<std::uint32_t>(b[p+3])<<24U);}
std::uint32_t crc(const std::uint8_t* p,std::size_t n){std::uint32_t c=0xffffffffU;for(std::size_t i=0;i<n;++i){c^=p[i];for(int j=0;j<8;++j)c=(c&1U)?((c>>1U)^0xedb88320U):(c>>1U);}return ~c;}
void f32(std::vector<std::uint8_t>& b,float f){std::uint32_t v=0;std::memcpy(&v,&f,4);u32(b,v);}
float rf32(const std::vector<std::uint8_t>& b,std::size_t p){const auto v=r32(b,p);float f=0;std::memcpy(&f,&v,4);return f;}
ItemId legacyItem(std::uint16_t id) noexcept {
    switch(id){
    case 0:return kInvalidItem;
    case 1:return 1398; case 2:return 491; case 3:return 621;
    case 4:return 584; case 5:return 594; case 6:return 975;
    case 7:return 974; case 8:return 976; case 9:return 1294;
    case 10:return kInvalidItem; case 11:return 292;
    case 100:return 33; case 101:return 1396;
    default:return kInvalidItem;
    }
}
}
bool PlayerStore::save(const std::filesystem::path& path,const PlayerState& p,const Inventory& inv,
                      const SurvivalState& s,std::string* error){
 try{
  if(path.empty()||!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(s.saturation)||s.saturation<0.0f||s.saturation>static_cast<float>(s.hunger)){fail(error,"Invalid player save path or position.");return false;}
  std::array<bool,kStatusEffectSlots> seenEffects{};
  for(const auto& effect:s.effects)if(effect.active()){
   const std::uint8_t kind=static_cast<std::uint8_t>(effect.kind);
   if(kind>static_cast<std::uint8_t>(StatusEffectKind::Levitation)||effect.amplifier>3||
      !std::isfinite(effect.duration)||effect.duration<=0.0f||effect.duration>3600.0f||
      !std::isfinite(effect.tickTimer)||effect.tickTimer<0.0f||effect.tickTimer>1.0f||seenEffects[kind]){
    fail(error,"Player status effect is invalid.");return false;
   }
   seenEffects[kind]=true;
  }
  std::vector<std::uint8_t> b;b.insert(b.end(),magic.begin(),magic.end());u32(b,9);
  f32(b,p.x);f32(b,p.y);f32(b,p.z);u16(b,static_cast<std::uint16_t>(s.health));u16(b,static_cast<std::uint16_t>(s.hunger));
  f32(b,s.saturation);u16(b,static_cast<std::uint16_t>(inv.selectedSlot()));u16(b,s.creative?1U:0U);
  for(const auto& effect:s.effects){
   if(!effect.active()){u8(b,0xffU);u8(b,0);f32(b,0.0f);f32(b,0.0f);}
   else{u8(b,static_cast<std::uint8_t>(effect.kind));u8(b,effect.amplifier);f32(b,effect.duration);f32(b,effect.tickTimer);}
  }
  const auto& registry=ItemRegistry::defaults();
  const auto appendSlot=[&](const InventorySlot& slot)->bool{
   const char* identifier=slot.empty()?"":registry.get(slot.item).identifier;
   const std::size_t length=std::strlen(identifier);
   if(length>255)return false;
   u8(b,static_cast<std::uint8_t>(length));
   b.insert(b.end(),identifier,identifier+length);
   u16(b,slot.count);u16(b,slot.damage);return true;
  };
  for(const auto& slot:inv.slots())if(!appendSlot(slot)){fail(error,"Item identifier is too long to save.");return false;}
  for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand})
   if(!appendSlot(inv.equipment(slot))){fail(error,"Equipment identifier is too long to save.");return false;}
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
  if(ec||fileSize<36){fail(error,"Player save is missing or has an invalid length.");return false;}
  std::vector<std::uint8_t> b(static_cast<std::size_t>(fileSize));std::ifstream in(path,std::ios::binary);
  if(!in){fail(error,"Could not open player save.");return false;}
  in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size()));
  if(!in||b.size()<36||!std::equal(magic.begin(),magic.end(),b.begin())||r32(b,b.size()-4)!=crc(b.data(),b.size()-4)){
   fail(error,"Player save signature or checksum failed.");return false;
  }
  const std::uint32_t version=r32(b,8);
  if(version<1||version>9){fail(error,"Unsupported player-save version.");return false;}
  if(version==1&&b.size()!=8+4+12+8+36*4+4){fail(error,"Legacy player save has an invalid length.");return false;}
  PlayerState cp=p;Inventory ci;ci.clear();SurvivalState cs=s;
  cp.x=rf32(b,12);cp.y=rf32(b,16);cp.z=rf32(b,20);
  cs.health=static_cast<int>(r16(b,24));cs.hunger=static_cast<int>(r16(b,26));
  const float saturation=version>=5?rf32(b,28):std::min(5.0f,static_cast<float>(cs.hunger));
  const std::size_t stateOffset=version>=5?32U:28U;
  const auto selected=r16(b,stateOffset);const auto flags=r16(b,stateOffset+2U);
  if(!std::isfinite(cp.x)||!std::isfinite(cp.y)||!std::isfinite(cp.z)||cs.health>20||cs.hunger>20||
     !std::isfinite(saturation)||saturation<0.0f||saturation>static_cast<float>(cs.hunger)||
     selected>=kHotbarSlots||(flags&~1U)){
   fail(error,"Player save contains invalid state.");return false;
  }
  cs.saturation=saturation;cs.creative=(flags&1U)!=0;cs.effects={};
  std::size_t pos=version>=9?106U:(version>=8?96U:(version>=7?86U:(version>=6?76U:(version>=5?36U:32U))));
  if(version>=6){
   const std::size_t effectCount=version>=9?kStatusEffectSlots:(version>=8?6U:(version>=7?5U:4U));
   if(36U+10U*effectCount>b.size()-4U){fail(error,"Player status-effect data is truncated.");return false;}
   std::array<bool,kStatusEffectSlots> seen{};
   for(std::size_t i=0;i<effectCount;++i){
    const std::uint8_t kind=b[36U+i*10U],amplifier=b[37U+i*10U];
    const float duration=rf32(b,38U+i*10U),tickTimer=rf32(b,42U+i*10U);
    if(kind==0xffU){
     if(amplifier!=0||duration!=0.0f||tickTimer!=0.0f){fail(error,"Player empty status-effect slot is invalid.");return false;}
     continue;
    }
    const auto maxEffectKind=static_cast<std::uint8_t>(version>=9?StatusEffectKind::Levitation:(version>=8?StatusEffectKind::Wither:StatusEffectKind::Burning));
    if(kind>maxEffectKind||amplifier>3||
       !std::isfinite(duration)||duration<=0.0f||duration>3600.0f||
       !std::isfinite(tickTimer)||tickTimer<0.0f||tickTimer>1.0f||seen[kind]){
     fail(error,"Player status-effect data is invalid.");return false;
    }
    seen[kind]=true;
    cs.effects[i]={static_cast<StatusEffectKind>(kind),amplifier,duration,tickTimer};
   }
  }
  for(std::size_t i=0;i<kInventorySlots;++i){
   ItemId id=kInvalidItem;std::uint16_t count=0,damage=0;
   if(version==1){
    const auto oldId=r16(b,pos);count=r16(b,pos+2);pos+=4;id=legacyItem(oldId);
    if(oldId!=0&&id==kInvalidItem){fail(error,"Legacy player save contains an unknown item.");return false;}
   }else{
    if(pos>=b.size()-4){fail(error,"Player inventory data is truncated.");return false;}
    const std::size_t length=b[pos++];
    const std::size_t extra=version>=3?4U:2U;
    if(pos+length+extra>b.size()-4){fail(error,"Player inventory identifier is truncated.");return false;}
    if(length){const std::string identifier(reinterpret_cast<const char*>(b.data()+pos),length);id=ItemRegistry::defaults().find(identifier.c_str());}
    pos+=length;count=r16(b,pos);pos+=2;
    if(version>=3){damage=r16(b,pos);pos+=2;}
    if(length&&id==kInvalidItem){fail(error,"Player save references an unknown item identifier.");return false;}
   }
   if((count==0)!=(id==kInvalidItem)||!ci.restoreSlot(i,id,count,damage)){
    fail(error,"Player inventory data is invalid.");return false;
   }
  }
  if(version>=4){
   for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet,EquipmentSlot::Offhand}){
    if(pos>=b.size()-4){fail(error,"Player equipment data is truncated.");return false;}
    const std::size_t length=b[pos++];
    if(pos+length+4>b.size()-4){fail(error,"Player equipment identifier is truncated.");return false;}
    ItemId id=kInvalidItem;
    if(length){const std::string identifier(reinterpret_cast<const char*>(b.data()+pos),length);id=ItemRegistry::defaults().find(identifier.c_str());}
    pos+=length;const auto count=r16(b,pos);pos+=2;const auto damage=r16(b,pos);pos+=2;
    if((length&&id==kInvalidItem)||!ci.restoreEquipmentSlot(slot,id,count,damage)){
     fail(error,"Player equipment data is invalid.");return false;
    }
   }
  }
  if(version>=2&&pos!=b.size()-4){fail(error,"Player save contains trailing inventory data.");return false;}
  if(!ci.restoreSelection(selected)){fail(error,"Player hotbar selection is invalid.");return false;}
  p=cp;inv=ci;s=cs;if(error)error->clear();return true;
 }catch(...){fail(error,"Unexpected player-load failure.");return false;}
}
} // namespace voxelcraft
