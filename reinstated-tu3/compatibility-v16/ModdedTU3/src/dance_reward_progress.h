#pragma once
#include <windows.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>

namespace pdz_dance {
// A receipt for the mission-end notification, not the achievement itself.
// Timestamp identity permits a relocked/re-earned achievement to announce again.
// Default-constructed it is the dance floor reward's receipt; other cheat
// rewards (self_shot.h) pass their own file, marker and name.
class Progress {
 public:
  Progress() = default;
  Progress(const char* file_name,const char* magic,const char* name)
      :file_name_(file_name),magic_(magic),name_(name){}
  void Configure(const std::filesystem::path& root) {
    std::lock_guard lock(mutex_);
    file_.clear(); acknowledged_=0; error_.clear();
    if(root.empty()){error_=std::string(name_)+" profile path is unavailable.";return;}
    file_=root/"mod-progress"/file_name_;
    try {
      const auto state=Read(file_,acknowledged_);
      if(state==ReadState::Invalid)
        error_="Unrecognized "+std::string(name_)+" receipt; existing file preserved.";
    } catch(const std::exception& e){error_=e.what();}
  }
  bool Pending(uint64_t unlock_time) const {
    std::lock_guard lock(mutex_);
    return !file_.empty()&&error_.empty()&&unlock_time&&unlock_time!=acknowledged_;
  }
  std::string Error() const {std::lock_guard lock(mutex_);return error_;}
  bool Acknowledge(uint64_t unlock_time) {
    std::lock_guard lock(mutex_);
    if(file_.empty()||!error_.empty()||!unlock_time)return false;
    if(unlock_time==acknowledged_)return true;
    std::filesystem::path temporary;
    bool temporary_created=false;
    try {
      // Do not replace an invalid or externally changed progress file.
      uint64_t current=0;
      const auto state=Read(file_,current);
      if(state==ReadState::Invalid||current!=acknowledged_){
        error_=std::string(name_)+" receipt changed on disk; existing file preserved.";
        return false;
      }
      std::filesystem::create_directories(file_.parent_path());
      temporary=file_;
      temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L"."+
                 std::to_wstring(GetTickCount64())+L".tmp";
      const auto text=std::string(magic_)+"\n"+std::to_string(unlock_time)+"\n";
      const auto handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,
                                    CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
      if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("Could not create "+std::string(name_)+" receipt.");
      temporary_created=true;
      DWORD written=0;
      const bool saved=WriteFile(handle,text.data(),static_cast<DWORD>(text.size()),&written,nullptr)&&
                       written==text.size()&&FlushFileBuffers(handle);
      CloseHandle(handle);
      if(!saved)throw std::runtime_error("Could not flush "+std::string(name_)+" receipt.");
      if(!MoveFileExW(temporary.c_str(),file_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Could not commit "+std::string(name_)+" receipt.");
      acknowledged_=unlock_time;
      return true;
    } catch(const std::exception& e){
      if(temporary_created)DeleteFileW(temporary.c_str());
      error_=e.what();return false;
    }
  }
 private:
  enum class ReadState {Missing,Valid,Invalid};
  ReadState Read(const std::filesystem::path& path,uint64_t& timestamp) const {
    timestamp=0;
    if(!std::filesystem::exists(path))return ReadState::Missing;
    if(!std::filesystem::is_regular_file(path)||std::filesystem::file_size(path)>128)
      return ReadState::Invalid;
    std::ifstream input(path,std::ios::binary);
    if(!input)throw std::runtime_error("Could not read "+std::string(name_)+" receipt.");
    std::string magic,value,trailing;
    if(!std::getline(input,magic)||!std::getline(input,value)||magic!=magic_||value.empty())
      return ReadState::Invalid;
    uint64_t parsed=0;
    for(const char c:value){
      if(c<'0'||c>'9'||parsed>((std::numeric_limits<uint64_t>::max)()-(c-'0'))/10)
        return ReadState::Invalid;
      parsed=parsed*10+(c-'0');
    }
    if(!parsed||std::getline(input,trailing)||input.bad())return ReadState::Invalid;
    timestamp=parsed;return ReadState::Valid;
  }
  const char* file_name_="dance-reward-announced-v1.txt";
  const char* magic_="PDZ_DANCE_REWARD_ANNOUNCED_V1";
  const char* name_="dance reward";
  mutable std::mutex mutex_;
  std::filesystem::path file_;
  uint64_t acknowledged_=0;
  std::string error_;
};
inline Progress reward_progress;
}
