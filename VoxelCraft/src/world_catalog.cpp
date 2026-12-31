#include "voxelcraft/world_catalog.hpp"
#include <algorithm>
#include <array>
#include <fstream>
namespace voxelcraft { namespace {
constexpr std::array<char,8> magic{{'V','X','W','O','R','L','D','1'}};
void fail(std::string* e,const char* m){if(e)*e=m;}
bool read(const std::filesystem::path& p,WorldInfo& w){
 std::ifstream f(p/"world.vxmeta",std::ios::binary);std::array<unsigned char,12>b{};
 if(!f.read(reinterpret_cast<char*>(b.data()),12)||!std::equal(magic.begin(),magic.end(),reinterpret_cast<const char*>(b.data())))return false;
 char extra;if(f.read(&extra,1))return false;
 w.name=p.filename().string();w.seed=std::uint32_t(b[8])|(std::uint32_t(b[9])<<8)|(std::uint32_t(b[10])<<16)|(std::uint32_t(b[11])<<24);return true;
}}
bool WorldCatalog::isValidName(const std::string& n){
 if(n.empty()||n.size()>32)return false;
 return std::all_of(n.begin(),n.end(),[](unsigned char c){return(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';});
}
bool WorldCatalog::list(const std::filesystem::path& root,std::vector<WorldInfo>& out,std::string* e){
 try{out.clear();std::error_code ec;if(!std::filesystem::exists(root,ec)){if(ec){fail(e,"Cannot inspect worlds directory.");return false;}if(e)e->clear();return true;}
 if(!std::filesystem::is_directory(root,ec)||ec){fail(e,"Worlds path is not a directory.");return false;}
 for(std::filesystem::directory_iterator i(root,ec),end;i!=end&&!ec;i.increment(ec)){auto s=i->symlink_status(ec);if(ec)break;if(std::filesystem::is_symlink(s)||!std::filesystem::is_directory(s))continue;WorldInfo w;if(isValidName(i->path().filename().string())&&read(i->path(),w))out.push_back(w);}
 if(ec){fail(e,"Could not enumerate worlds.");return false;}std::sort(out.begin(),out.end(),[](const auto&a,const auto&b){return a.name<b.name;});if(e)e->clear();return true;
 }catch(...){fail(e,"Unexpected world listing error.");return false;}
}
bool WorldCatalog::create(const std::filesystem::path& root,const std::string& n,std::uint32_t seed,std::string* e){
 try{if(!isValidName(n)){fail(e,"Name must be 1-32 letters, digits, underscores or hyphens.");return false;}std::error_code ec;std::filesystem::create_directories(root,ec);if(ec){fail(e,"Cannot create worlds directory.");return false;}auto p=root/n;if(std::filesystem::exists(p,ec)||ec){fail(e,"World already exists or cannot be checked.");return false;}if(!std::filesystem::create_directory(p,ec)||ec){fail(e,"Cannot create world directory.");return false;}
 std::ofstream f(p/"world.vxmeta",std::ios::binary|std::ios::trunc);if(!f){std::filesystem::remove(p,ec);fail(e,"Cannot create metadata.");return false;}f.write(magic.data(),8);for(unsigned i=0;i<4;++i)f.put(char(seed>>(i*8)));f.flush();if(!f){f.close();std::filesystem::remove_all(p,ec);fail(e,"Cannot write metadata.");return false;}if(e)e->clear();return true;
 }catch(...){fail(e,"Unexpected world creation error.");return false;}
}
bool WorldCatalog::remove(const std::filesystem::path& root,const std::string& n,std::string* e){
 try{if(!isValidName(n)){fail(e,"Invalid world name.");return false;}auto p=root/n;std::error_code ec;auto s=std::filesystem::symlink_status(p,ec);WorldInfo w;if(ec||std::filesystem::is_symlink(s)||!std::filesystem::is_directory(s)||!read(p,w)){fail(e,"Refusing to delete an invalid or unrecognized world.");return false;}auto count=std::filesystem::remove_all(p,ec);if(ec||!count){fail(e,"Could not delete world.");return false;}if(e)e->clear();return true;
 }catch(...){fail(e,"Unexpected world deletion error.");return false;}
}
}