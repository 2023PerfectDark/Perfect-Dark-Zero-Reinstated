#pragma once
#include "mp_characters.h"
#include <windows.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace pdz_mp::config {
struct Settings {
 bool armor=true;
 std::array<unsigned,2> teams{};
 std::array<unsigned,SlotCount> choices{},heads{},independent{};
 std::array<std::array<unsigned,SlotCount>,2> teamChoices{};
};
inline bool Parse(const std::string& text,unsigned catalogSize,Settings& result){
 std::istringstream input(text);unsigned version=0,armor=1;Settings parsed;
 input>>version;
 if(version<1||version>5)return false;
 const auto slots=version>=5?SlotCount:32u;
 input>>armor>>parsed.teams[0]>>parsed.teams[1];
 for(unsigned i=0;i<slots;++i)input>>parsed.choices[i];
 if(version>=2)for(auto& team:parsed.teamChoices)for(unsigned i=0;i<slots;++i)input>>team[i];
 if(version>=3)for(unsigned i=0;i<slots;++i)input>>parsed.heads[i];
 if(version>=4)for(unsigned i=0;i<slots;++i)input>>parsed.independent[i];
 if(!input||armor>1||parsed.teams[0]>2||parsed.teams[1]>2)return false;
 for(auto choice:parsed.choices)if(choice>catalogSize)return false;
 for(auto choice:parsed.heads)if(choice>catalogSize)return false;
 for(auto independent:parsed.independent)if(independent>1)return false;
 for(const auto& team:parsed.teamChoices)for(auto choice:team)if(choice>catalogSize)return false;
 std::string extra;if(input>>extra)return false;
 parsed.armor=armor!=0;result=parsed;return true;
}
inline std::string Serialize(const Settings& settings){
 std::ostringstream output;
 output<<5<<' '<<settings.armor<<' '<<settings.teams[0]<<' '<<settings.teams[1];
 for(auto choice:settings.choices)output<<' '<<choice;
 for(const auto& team:settings.teamChoices)for(auto choice:team)output<<' '<<choice;
 for(auto choice:settings.heads)output<<' '<<choice;
 for(auto independent:settings.independent)output<<' '<<independent;
 output<<'\n';return output.str();
}
// Caller serializes access. Existing/legacy files are never truncated: writes
// commit a flushed temporary file, and an invalid or externally changed file
// is preserved instead of being silently replaced with defaults.
class Store {
 public:
  void Configure(const std::filesystem::path& root,std::vector<std::filesystem::path> legacy={}){
   file_=root.empty()?std::filesystem::path{}:root/"mod-progress"/"mp-characters.cfg";
   legacy_=std::move(legacy);source_.clear();baseline_.clear();error_.clear();
   ready_=false;exists_=false;
   if(file_.empty())error_="Multiplayer character profile path is unavailable.";
  }
  bool Load(Settings& settings,unsigned catalogSize){
   if(file_.empty())return false;
   try {
    std::string text;
    if(Read(file_,text)){
     if(!Parse(text,catalogSize,settings))throw std::runtime_error("Invalid multiplayer character settings; existing file preserved.");
     exists_=true;baseline_=text;source_=file_;
    }else{
     for(const auto& path:legacy_)if(!path.empty()&&path!=file_&&Read(path,text)){
      if(!Parse(text,catalogSize,settings))throw std::runtime_error("Invalid legacy multiplayer character settings; existing file preserved.");
      source_=path;break;
     }
    }
    ready_=true;error_.clear();return true;
   }catch(const std::exception& e){ready_=false;error_=e.what();return false;}
  }
  bool Save(const Settings& settings){
   if(!ready_)return false;
   std::filesystem::path temporary;bool created=false;
   try {
    std::string current;
    if(Read(file_,current)!=exists_||(exists_&&current!=baseline_))
     throw std::runtime_error("Multiplayer character settings changed on disk; existing file preserved.");
    const auto text=Serialize(settings);
    std::filesystem::create_directories(file_.parent_path());
    static std::atomic<unsigned> sequence{0};
    temporary=file_;
    temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L"."+
               std::to_wstring(GetTickCount64())+L"."+std::to_wstring(sequence.fetch_add(1))+L".tmp";
    const auto handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("Could not create multiplayer character settings file.");
    created=true;DWORD written=0;
    const bool saved=WriteFile(handle,text.data(),static_cast<DWORD>(text.size()),&written,nullptr)&&
                     written==text.size()&&FlushFileBuffers(handle);
    CloseHandle(handle);
    if(!saved)throw std::runtime_error("Could not flush multiplayer character settings.");
    if(!MoveFileExW(temporary.c_str(),file_.c_str(),MOVEFILE_WRITE_THROUGH|(exists_?MOVEFILE_REPLACE_EXISTING:0)))
     throw std::runtime_error("Could not commit multiplayer character settings.");
    baseline_=text;exists_=true;source_=file_;error_.clear();return true;
   }catch(const std::exception& e){
    if(created)DeleteFileW(temporary.c_str());
    error_=e.what();return false;
   }
  }
  const std::string& Error()const{return error_;}
  const std::filesystem::path& Path()const{return file_;}
  const std::filesystem::path& Source()const{return source_;}
 private:
  static bool Read(const std::filesystem::path& path,std::string& text){
   text.clear();
   if(!std::filesystem::exists(path))return false;
   if(!std::filesystem::is_regular_file(path)||std::filesystem::file_size(path)>4096)
    throw std::runtime_error("Invalid multiplayer character settings file; existing data preserved.");
   std::ifstream input(path,std::ios::binary);
   if(!input)throw std::runtime_error("Could not read multiplayer character settings.");
   text.assign(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
   if(input.bad())throw std::runtime_error("Could not read complete multiplayer character settings.");
   return true;
  }
  std::filesystem::path file_,source_;
  std::vector<std::filesystem::path> legacy_;
  std::string baseline_,error_;
  bool ready_=false,exists_=false;
};
}
