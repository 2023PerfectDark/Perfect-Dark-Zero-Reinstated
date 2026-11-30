#include "runtime_update_bridge.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <atomic>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace pdz_update_bridge {
namespace fs=std::filesystem;
const std::array<File,7>& Files(){
 static constexpr std::array<File,7> files{{
  // Native renderer with first-person object motion (29 Nov 2026). Earlier:
  // the v142 release renderer 2FDC0D9314A28E3D1A88BF762A8693EE4238FEE8A71418B2EE1B6E54DA2BF350
  // and the test build with per-frame diagnostics
  // 8E58FF0CC0FE4F93061F2B793C2E36108A9173A066C6A205037C260884A5AD34.
  {L"rexgpu-native.dll","5F351CBB6F3B339AE07BA2E5BE5C622E438113FFBFBCE09638F4CEB0F3A656DE"},
  {L"amd_fidelityfx_loader_vk.dll","38A56A01FB3565C0757D9F5C1E4E69DE4B65E5F2E5769B323B200DC1F142BAB9"},
  {L"amd_fidelityfx_upscaler_vk.dll","4A7E895AF6E0B615D40A84D59EB8C2B1054AD91CDD0C739567940270D51BDAB7"},
  {L"amd_fidelityfx_framegeneration_vk.dll","D002DABFF8C5E71EAA715FC99438CD4DC81230262A7897B16BC402EFEC3498B4"},
  {L"nvngx_dlss.dll","D00B5B0AB29C3CA101B70C3A5ECB3A01B7EF33766A3383A28A18623083E6123E"},
  {L"nvngx_dlssg.dll","8D59D49B36410DD6B62FEF2503A5871D347415BD85D943FA0848563A95DD50C7"},
  {L"libxess.dll","251659DD84A3E84DE67C886A4186E01F3ECA49B00641906FE38BB6B807E5D5B7"}
 }};
 return files;
}
namespace {
void NoLinks(const fs::path& root,const fs::path& path){
 const auto relative=path.lexically_relative(root);
 if(relative.empty()&&path!=root)throw std::runtime_error("Invalid runtime update path.");
 for(const auto& part:relative)if(part==L"..")throw std::runtime_error("Runtime update path escapes installation.");
 for(auto current=path;;current=current.parent_path()){
  const auto attrs=GetFileAttributesW(current.c_str());
  if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_REPARSE_POINT))
   throw std::runtime_error("Runtime update path contains a filesystem link.");
  if(current==root)break;
  if(current.empty()||current==current.parent_path())throw std::runtime_error("Invalid runtime update parent.");
 }
}
std::string Hash(const fs::path& path){
 if(!fs::is_regular_file(path)||fs::file_size(path)>256ull*1024*1024)
  throw std::runtime_error("Runtime component is missing or has an invalid size.");
 struct Crypto {
  HCRYPTPROV provider=0;HCRYPTHASH hash=0;
  ~Crypto(){if(hash)CryptDestroyHash(hash);if(provider)CryptReleaseContext(provider,0);}
 } crypto;
 if(!CryptAcquireContextW(&crypto.provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT)||
    !CryptCreateHash(crypto.provider,CALG_SHA_256,0,0,&crypto.hash))
  throw std::runtime_error("Could not initialize runtime checksum verification.");
 std::ifstream input(path,std::ios::binary);if(!input)throw std::runtime_error("Could not read runtime component.");
 std::array<char,131072> buffer;
 while(input){input.read(buffer.data(),buffer.size());const auto count=input.gcount();
  if(count&&!CryptHashData(crypto.hash,reinterpret_cast<const BYTE*>(buffer.data()),DWORD(count),0))
   throw std::runtime_error("Runtime checksum verification failed.");
 }
 if(input.bad())throw std::runtime_error("Could not read complete runtime component.");
 std::array<BYTE,32> digest{};DWORD size=DWORD(digest.size());
 if(!CryptGetHashParam(crypto.hash,HP_HASHVAL,digest.data(),&size,0)||size!=digest.size())
  throw std::runtime_error("Could not finish runtime checksum verification.");
 constexpr char hex[]="0123456789ABCDEF";std::string result;result.reserve(64);
 for(auto b:digest){result+=hex[b>>4];result+=hex[b&15];}return result;
}
struct Change {fs::path source,destination,temporary,backup;std::string hash;bool existed=false,committed=false;};
}
bool Apply(const fs::path& installRoot,std::span<const File> files,std::string& error){
 std::vector<Change> changes;
 try {
  const auto root=fs::absolute(installRoot).lexically_normal();
  NoLinks(root,root);
  const auto bundle=root/L"mod_assets/updater/runtime-2.2";
  for(const auto& file:files){
   if(!file.name||!file.sha256||std::none_of(Files().begin(),Files().end(),[&](const auto& allowed){return std::wstring_view(file.name)==allowed.name;}))
    throw std::runtime_error("Unexpected runtime component name.");
   const std::string hash=file.sha256;
   if(hash.size()!=64||hash.find_first_not_of("0123456789ABCDEF")!=std::string::npos)
    throw std::runtime_error("Invalid expected runtime checksum.");
   Change change;change.source=bundle/file.name;change.destination=root/file.name;change.hash=hash;
   NoLinks(root,change.destination);change.existed=fs::exists(change.destination);
   if(change.existed&&Hash(change.destination)==hash)continue;
   NoLinks(root,change.source);
   if(Hash(change.source)!=hash)throw std::runtime_error("Runtime update compatibility copy failed verification.");
   changes.push_back(std::move(change));
  }
  if(changes.empty()){error.clear();return true;}
  // Validate every source before replacing any destination. The old updater
  // already verifies these same bytes against the GitHub-authenticated ZIP.
  static std::atomic<unsigned> sequence{0};
  const auto suffix=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(sequence.fetch_add(1));
  const auto backup=root/L".pdz-update"/(L"runtime-backup-"+suffix);
  NoLinks(root,backup);fs::create_directories(backup);
  for(auto& change:changes){
   change.backup=backup/change.destination.filename();
   change.temporary=root/(L"."+change.destination.filename().wstring()+L"."+suffix+L".tmp");
   NoLinks(root,change.temporary);
   fs::copy_file(change.source,change.temporary,fs::copy_options::none);
   if(Hash(change.temporary)!=change.hash)throw std::runtime_error("Runtime staging verification failed.");
   if(change.existed)fs::copy_file(change.destination,change.backup,fs::copy_options::none);
   if(!MoveFileExW(change.temporary.c_str(),change.destination.c_str(),MOVEFILE_WRITE_THROUGH|(change.existed?MOVEFILE_REPLACE_EXISTING:0)))
    throw std::runtime_error("Could not install a runtime component. Close other copies of PDZ and retry.");
   change.temporary.clear();change.committed=true;
  }
  error.clear();return true;
 }catch(const std::exception& exception){
  bool rollback=true;
  for(auto it=changes.rbegin();it!=changes.rend();++it){
   std::error_code ec;
   if(it->committed){
    if(it->existed)fs::copy_file(it->backup,it->destination,fs::copy_options::overwrite_existing,ec);
    else fs::remove(it->destination,ec);
    rollback=rollback&&!ec;
   }
   if(!it->temporary.empty())fs::remove(it->temporary,ec);
  }
  error=exception.what();
  if(!rollback)error+=" Restore the runtime-backup files in .pdz-update before retrying.";
  return false;
 }
}
bool Ensure(const fs::path& root,std::string& error){return Apply(root,Files(),error);}
}
