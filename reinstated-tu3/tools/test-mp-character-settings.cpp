#include "../compatibility-v16/ModdedTU3/src/mp_character_settings.h"
#include <cassert>

using pdz_mp::config::Settings;
using pdz_mp::config::Store;
namespace fs=std::filesystem;
std::string Read(const fs::path& path){std::ifstream input(path,std::ios::binary);return {std::istreambuf_iterator<char>(input),{}};}
void Write(const fs::path& path,const std::string& text){fs::create_directories(path.parent_path());std::ofstream output(path,std::ios::binary);output<<text;assert(output.good());}
std::string Legacy(unsigned version,const Settings& settings){
 std::ostringstream output;output<<version<<' '<<settings.armor<<' '<<settings.teams[0]<<' '<<settings.teams[1];
 for(unsigned i=0;i<32;++i)output<<' '<<settings.choices[i];
 if(version>=2)for(auto& team:settings.teamChoices)for(unsigned i=0;i<32;++i)output<<' '<<team[i];
 if(version>=3)for(unsigned i=0;i<32;++i)output<<' '<<settings.heads[i];
 if(version>=4)for(unsigned i=0;i<32;++i)output<<' '<<settings.independent[i];
 return output.str()+"\n";
}
int main(){
 const auto root=fs::absolute(fs::path("staging")/("mp-settings-tests-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64())));
 Settings selected;selected.choices[1]=8;selected.heads[1]=26;selected.independent[1]=1;selected.teams={1,2};selected.teamChoices[0][3]=44;
 for(unsigned version=1;version<=4;++version){
  const auto profile=root/std::to_string(version),legacy=profile/"legacy.cfg";
  Write(legacy,Legacy(version,selected));
  Store store;store.Configure(profile/"user",{legacy});Settings loaded;
  assert(store.Load(loaded,50));assert(loaded.choices[1]==8);
  assert(loaded.teamChoices[0][3]==(version>=2?44u:0u));
  assert(loaded.heads[1]==(version>=3?26u:0u));
  assert(loaded.independent[1]==(version>=4?1u:0u));
  assert(loaded.choices[32]==0&&loaded.heads[64]==0&&loaded.independent[64]==0);
  assert(store.Save(selected));assert(Read(legacy)==Legacy(version,selected));
  Store reopened;reopened.Configure(profile/"user",{legacy});Settings persisted;
  assert(reopened.Load(persisted,50));
  assert(pdz_mp::config::Serialize(persisted)==pdz_mp::config::Serialize(selected));
 }
 // Version 5 stores all 64 native bot configuration slots without reindexing.
 Settings full=selected;full.choices[pdz_mp::BotSettingsSlot(63)]=49;full.heads[64]=50;full.independent[64]=1;
 Store expanded;expanded.Configure(root/"expanded");Settings expandedLoaded;
 assert(expanded.Load(expandedLoaded,50));assert(expanded.Save(full));
 Store expandedAgain;expandedAgain.Configure(root/"expanded");assert(expandedAgain.Load(expandedLoaded,50));
 assert(expandedLoaded.choices[64]==49&&expandedLoaded.heads[64]==50&&expandedLoaded.independent[64]==1);
 assert(expandedLoaded.choices[1]==8&&expandedLoaded.choices[63]==0);
 // A corrupt primary file must never fall through to legacy/default settings.
 Store corrupt;corrupt.Configure(root/"corrupt");Write(corrupt.Path(),"4 truncated\n");Settings untouched;
 assert(!corrupt.Load(untouched,50));assert(!corrupt.Save(selected));assert(Read(corrupt.Path())=="4 truncated\n");
 // Out-of-range IDs and trailing garbage leave the caller's prior state intact.
 Settings prior=selected,invalid=selected;invalid.heads[2]=51;
 assert(!pdz_mp::config::Parse(pdz_mp::config::Serialize(invalid),50,prior));assert(prior.heads[2]==0);
 assert(!pdz_mp::config::Parse(pdz_mp::config::Serialize(selected)+"unexpected",50,prior));
 // Changes made by another process are preserved instead of being overwritten.
 Store changed;changed.Configure(root/"changed");Settings defaults;
 assert(changed.Load(defaults,50));assert(changed.Save(selected));
 Settings external=selected;external.choices[1]=9;const auto externalText=pdz_mp::config::Serialize(external);
 Write(changed.Path(),externalText);assert(!changed.Save(selected));assert(Read(changed.Path())==externalText);
 // An unwritable destination reports failure and leaves existing file intact.
 Store readonly;readonly.Configure(root/"readonly");assert(readonly.Load(defaults,50));assert(readonly.Save(selected));
 assert(SetFileAttributesW(readonly.Path().c_str(),FILE_ATTRIBUTE_READONLY));
 assert(!readonly.Save(external));assert(!readonly.Error().empty());assert(Read(readonly.Path())==pdz_mp::config::Serialize(selected));
 assert(SetFileAttributesW(readonly.Path().c_str(),FILE_ATTRIBUTE_NORMAL));
 // A parent-path collision cannot truncate the unrelated file.
 const auto collision=root/"collision";Write(collision,"unrelated data");
 Store blocked;blocked.Configure(collision);assert(!blocked.Load(defaults,50)||!blocked.Save(selected));
 assert(Read(collision)=="unrelated data");
 // Empty configuration must never fall back to the process working directory.
 Store noRoot;noRoot.Configure({});assert(!noRoot.Load(defaults,50));assert(!noRoot.Save(selected));
}
