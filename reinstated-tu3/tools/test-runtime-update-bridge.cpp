#include "../compatibility-v16/ModdedTU3/src/runtime_update_bridge.h"
#include <windows.h>
#include <cassert>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using pdz_update_bridge::File;
constexpr char abcHash[]="BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD";
void Write(const fs::path& path,const std::string& value){fs::create_directories(path.parent_path());std::ofstream f(path,std::ios::binary);f<<value;assert(f.good());}
std::string Read(const fs::path& path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
 if(argc==3&&std::string(argv[1])=="--installed-root"){
  const auto root=fs::absolute(argv[2]);std::string error;
  if(!pdz_update_bridge::Ensure(root,error)){std::cerr<<error<<"\n";return 1;}
  auto module=LoadLibraryExW((root/"rexgpu-native.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if(!module){std::cerr<<"Native DLL load failed: "<<GetLastError()<<"\n";return 1;}
  FreeLibrary(module);std::cout<<"Installed runtime migration and native DLL loading passed.\n";return 0;
 }
 const auto work=fs::absolute(fs::path("staging")/("runtime-bridge-tests-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64())));
 constexpr File file{L"rexgpu-native.dll",abcHash};std::string error;
 const auto fresh=work/"fresh";Write(fresh/"mod_assets/updater/runtime-2.2/rexgpu-native.dll","abc");
 // Old helper stages compatibility DLLs because mod_assets is already allowed.
 // No root plugin exists until the startup preflight completes migration.
 Write(fresh/"user/settings.txt","untouched profile");
 assert(pdz_update_bridge::Apply(fresh,{&file,1},error));assert(Read(fresh/file.name)=="abc");
 const auto writeTime=fs::last_write_time(fresh/file.name);
 assert(pdz_update_bridge::Apply(fresh,{&file,1},error));assert(fs::last_write_time(fresh/file.name)==writeTime);
 assert(Read(fresh/"user/settings.txt")=="untouched profile");
 const auto existing=work/"existing";Write(existing/file.name,"old plugin");Write(existing/"mod_assets/updater/runtime-2.2"/file.name,"abc");
 assert(pdz_update_bridge::Apply(existing,{&file,1},error));assert(Read(existing/file.name)=="abc");
 bool backedUp=false;for(const auto& p:fs::recursive_directory_iterator(existing/".pdz-update"))if(p.is_regular_file()&&Read(p.path())=="old plugin")backedUp=true;
 assert(backedUp);
 const auto invalid=work/"invalid";Write(invalid/file.name,"old plugin");Write(invalid/"mod_assets/updater/runtime-2.2"/file.name,"corrupted");
 assert(!pdz_update_bridge::Apply(invalid,{&file,1},error));assert(Read(invalid/file.name)=="old plugin");
 const File escaping{L"../outside.dll",abcHash};assert(!pdz_update_bridge::Apply(fresh,{&escaping,1},error));
 // Verify all sources before changing the first file.
 const File pair[]={{L"rexgpu-native.dll",abcHash},{L"libxess.dll",abcHash}};
 const auto badSecond=work/"bad-second";Write(badSecond/file.name,"old first");Write(badSecond/"mod_assets/updater/runtime-2.2"/file.name,"abc");
 Write(badSecond/"mod_assets/updater/runtime-2.2/libxess.dll","bad");
 assert(!pdz_update_bridge::Apply(badSecond,pair,error));assert(Read(badSecond/file.name)=="old first");
 // A locked second destination must roll the already-installed first back.
 const auto locked=work/"locked";Write(locked/file.name,"first before");Write(locked/"libxess.dll","second before");
 Write(locked/"mod_assets/updater/runtime-2.2"/file.name,"abc");Write(locked/"mod_assets/updater/runtime-2.2/libxess.dll","abc");
 const auto lock=CreateFileW((locked/"libxess.dll").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);assert(lock!=INVALID_HANDLE_VALUE);
 assert(!pdz_update_bridge::Apply(locked,pair,error));CloseHandle(lock);
 assert(Read(locked/file.name)=="first before"&&Read(locked/"libxess.dll")=="second before");
 // Verify the actual pinned 2.2 runtime bundle used by the release.
 if(argc==2){
  const auto binaries=fs::absolute(argv[1]),actual=work/"actual-v140-migration";
  fs::create_directories(actual/"mod_assets/updater/runtime-2.2");
  for(const auto& entry:pdz_update_bridge::Files())fs::copy_file(binaries/entry.name,actual/"mod_assets/updater/runtime-2.2"/entry.name);
  // v140's helper already accepts and installs these matching core binaries.
  fs::copy_file(binaries/"rexruntime.dll",actual/"rexruntime.dll");
  fs::copy_file(binaries/"rexgpu-xenos.dll",actual/"rexgpu-xenos.dll");
  assert(pdz_update_bridge::Ensure(actual,error));
  auto module=LoadLibraryExW((actual/"rexgpu-native.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if(!module)std::cerr<<"Native DLL load failed: "<<GetLastError()<<"\n";
  assert(module);FreeLibrary(module);
  assert(pdz_update_bridge::Ensure(actual,error));
 }
 std::cout<<"Runtime bridge tests passed: migration, idempotence, checksum rejection, rollback, fixed paths, native DLL loading.\n";
}
