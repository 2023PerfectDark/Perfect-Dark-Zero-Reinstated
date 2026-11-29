#include "../compatibility-v16/ModdedTU3/src/mp_characters.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <mutex>
#include <random>
#include <set>
struct Settings {
 std::array<unsigned,pdz_mp::SlotCount> choices{},heads{},independent{};
 std::array<std::array<unsigned,pdz_mp::SlotCount>,2> teamChoices{};
} settings;
std::mutex settingsMutex;
unsigned saves=0;
void Load(){}
void Save(){++saves;}
namespace pdz_mp {
unsigned HeadChoice(unsigned slot){return slot<SlotCount?settings.heads[slot]:0;}
unsigned Choice(unsigned slot,int){return slot<SlotCount?settings.choices[slot]:0;}
#include "randomizer.inc"
}
int main(){
 const auto& catalog=pdz_mp::Characters();
 for(unsigned action=0;action<6;++action){
  const bool head=action>=3;const unsigned gender=action%3==2?0:action%3+1;
  const auto pool=pdz_mp::PartChoices(head,gender);assert(pool.size()>1);
  std::set<unsigned> ids;
  for(auto choice:pool){assert(choice&&choice<=catalog.size());assert(ids.insert(head?catalog[choice-1].head:catalog[choice-1].body).second);}
  settings={};settings.choices[64]=2;settings.heads[64]=3;settings.independent[64]=1;
  settings.choices[8]=19;settings.heads[8]=20;
  for(unsigned attempt=0;attempt<300;++attempt){
   const auto previous=head?settings.heads[64]:settings.choices[64];const auto saveCount=saves;
   pdz_mp::RandomPart(64,head,gender);
   const auto selected=head?settings.heads[64]:settings.choices[64];
   assert(std::find(pool.begin(),pool.end(),selected)!=pool.end());
   assert((head?catalog[previous-1].head:catalog[previous-1].body)!=(head?catalog[selected-1].head:catalog[selected-1].body));
   assert(saves==saveCount+1&&settings.independent[64]);
   assert(head?settings.choices[64]==2:settings.heads[64]==3);
   assert(settings.choices[8]==19&&settings.heads[8]==20);
  }
 }
 // First independent body change preserves the old whole-character head.
 settings={};settings.choices[1]=2;pdz_mp::ChoosePart(1,5,false);
 assert(settings.choices[1]==5&&settings.heads[1]==2&&settings.independent[1]);
 const auto count=saves;pdz_mp::RandomPart(pdz_mp::SlotCount,false,0);assert(saves==count);
}
