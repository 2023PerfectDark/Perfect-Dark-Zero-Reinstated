#include "dance_reward_progress.h"
#include <cassert>
#include <iostream>
#include <iterator>
#include <thread>
#include <vector>
namespace fs=std::filesystem;
std::string Read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void Write(const fs::path& p,const std::string& data){std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<data;assert(f.good());}
int main(){
 const auto root=fs::current_path()/"staging"/("dance-reward-progress-test-"+std::to_string(GetCurrentProcessId()));
 assert(!fs::exists(root));fs::create_directories(root);
 const auto receipt=root/"mod-progress/dance-reward-announced-v1.txt";
 constexpr uint64_t first=134403855557419833,second=first+20000;
 pdz_dance::Progress p;
 assert(!p.Pending(first)&&!p.Acknowledge(first));
 p.Configure(root);
 assert(p.Error().empty()&&!p.Pending(0)&&p.Pending(first));
 assert(!fs::exists(receipt)); // Checking or restarting never consumes a reward.
 pdz_dance::Progress restarted;restarted.Configure(root);assert(restarted.Pending(first));
 assert(p.Acknowledge(first)&&!p.Pending(first)&&p.Error().empty());
 const auto first_bytes=Read(receipt);
 const auto first_write=fs::last_write_time(receipt);
 assert(p.Acknowledge(first)&&Read(receipt)==first_bytes&&fs::last_write_time(receipt)==first_write);
 restarted.Configure(root);assert(!restarted.Pending(first)&&restarted.Pending(second));
 assert(restarted.Acknowledge(second));
 p.Configure(root);assert(!p.Pending(second)&&p.Pending(first)); // Restored/re-earned identity.
 assert(p.Acknowledge(first));
 std::vector<std::thread> workers;
 for(int i=0;i<8;++i)workers.emplace_back([&]{for(int j=0;j<25;++j){p.Pending(second);assert(p.Acknowledge(second));p.Error();}});
 for(auto& worker:workers)worker.join();
 restarted.Configure(root);assert(!restarted.Pending(second));
 // Invalid and future-format receipts must never be replaced.
 for(const auto& invalid:std::vector<std::string>{"unknown\n1\n","PDZ_DANCE_REWARD_ANNOUNCED_V1\n0\n",
     "PDZ_DANCE_REWARD_ANNOUNCED_V1\n18446744073709551616\n","PDZ_DANCE_REWARD_ANNOUNCED_V1\n2\nextra\n"}){
  Write(receipt,invalid);p.Configure(root);
  assert(!p.Error().empty()&&!p.Pending(first)&&!p.Acknowledge(first)&&Read(receipt)==invalid);
 }
 Write(receipt,first_bytes);p.Configure(root);
 Write(receipt,"external edit\n");assert(!p.Acknowledge(second)&&Read(receipt)=="external edit\n");
 // A second cheat reward (self_shot.h) keeps its own receipt file and marker,
 // and never touches the dance floor receipt.
 pdz_dance::Progress other{"self-shot-reward-announced-v1.txt","PDZ_SELF_SHOT_REWARD_ANNOUNCED_V1","self-shot reward"};
 other.Configure(root);
 assert(other.Error().empty()&&other.Pending(first)&&other.Acknowledge(first)&&!other.Pending(first));
 assert(Read(root/"mod-progress/self-shot-reward-announced-v1.txt")==
        "PDZ_SELF_SHOT_REWARD_ANNOUNCED_V1\n"+std::to_string(first)+"\n");
 assert(Read(receipt)=="external edit\n");
 pdz_dance::Progress reread{"self-shot-reward-announced-v1.txt","PDZ_SELF_SHOT_REWARD_ANNOUNCED_V1","self-shot reward"};
 reread.Configure(root);assert(!reread.Pending(first)&&reread.Pending(second));
 // Restrict cleanup to files beneath the exact directory this test created.
 for(const auto& entry:fs::directory_iterator(root/"mod-progress")){
  assert(entry.is_regular_file());fs::remove(entry.path());
 }
 fs::remove(root/"mod-progress");fs::remove(root);
 std::cout<<"Dance reward receipt persistence, replay, invalid-file and concurrency tests passed\n";
}
