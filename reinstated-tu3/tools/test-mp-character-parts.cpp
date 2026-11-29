#include "../compatibility-v16/ModdedTU3/src/mp_character_parts.h"
#include <cassert>

int main(){
 // Persist by original native configuration index, even when compact roster
 // positions change after a middle bot is removed or another human joins.
 assert(pdz_mp::BotSettingsSlot(0)==1);
 assert(pdz_mp::BotSettingsSlot(7)==8);
 assert(pdz_mp::BotSettingsSlot(63)==64);
 assert(pdz_mp::BotSettingsSlot(64)==pdz_mp::SlotCount);
 assert(pdz_mp::BotSettingsSlot(0xffffffffu)==pdz_mp::SlotCount);
 const std::vector<pdz_mp::Character> catalog{
  {u"Custom body",110,157,110},
  {u"Native catalog body",50,8,103},
  {u"Alternate head",111,106,111}
 };
 pdz_mp::Character result{};
 // Regression: retail body 2 is not an extra-character catalog entry.
 assert(pdz_mp::CombineParts(catalog,0,3,2,true,4,result));
 assert(result.body==2&&result.head==106&&result.hands==2);
 // Native bodies with a known hand fallback keep it.
 assert(pdz_mp::CombineParts(catalog,0,1,50,true,8,result));
 assert(result.body==50&&result.head==157&&result.hands==103);
 // Changing only the body preserves the currently native head.
 assert(pdz_mp::CombineParts(catalog,1,0,2,true,4,result));
 assert(result.body==110&&result.head==4&&result.hands==110);
 // Whole-character selections and explicit independent parts retain semantics.
 assert(pdz_mp::CombineParts(catalog,1,0,2,false,4,result));
 assert(result.body==110&&result.head==157);
 assert(pdz_mp::CombineParts(catalog,2,3,2,true,4,result));
 assert(result.body==50&&result.head==106&&result.hands==103);
 assert(!pdz_mp::CombineParts(catalog,0,0,2,true,4,result));
 assert(!pdz_mp::CombineParts(catalog,4,0,2,true,4,result));
 assert(!pdz_mp::CombineParts(catalog,1,4,2,true,4,result));
 assert(!pdz_mp::CombineParts(catalog,0,1,0xffffffffu,true,4,result));
}
