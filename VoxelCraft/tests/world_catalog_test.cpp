#include "voxelcraft/world_catalog.hpp"
#include <filesystem>
#include <iostream>
#include <vector>
int main(){using namespace voxelcraft;auto p=std::filesystem::temp_directory_path()/"vx_world_catalog_test";std::error_code ec;std::filesystem::remove_all(p,ec);int n=0;auto c=[&](bool v,const char*s){if(!v){std::cerr<<"FAIL "<<s<<"\n";++n;}};std::string e;std::vector<WorldInfo>w;
c(isValidName("World_01"),"valid name");c(!isValidName("../bad"),"traversal");c(!isValidName("bad name"),"space");c(create(p,"World_01",0x12345678,&e),"create");c(!create(p,"World_01",1,&e),"duplicate");c(list(p,w,&e),"list");c(w.size()==1&&w[0].seed==0x12345678,"seed");c(!remove(p,"../bad",&e),"safe delete");c(remove(p,"World_01",&e),"delete");c(list(p,w,&e)&&w.empty(),"empty list");std::filesystem::remove_all(p,ec);return n?1:0;}