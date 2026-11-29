#include "../compatibility-v16/ModdedTU3/src/mp_character_parts.h"
#include <array>
#include <cassert>
#include <cstring>
union Register {uint64_t u64=0;uint32_t u32;};
struct PPCContext {Register r3,r4,r5;uint64_t lr=0;};
static std::array<uint8_t,65536> memory;
static bool multiplayer=true,available=true;
static unsigned configIndex=7,bodyChoice=1,headChoice=2,selectionSlot=999,prepareCalls=0,lastVariation=99;
static uint64_t binderCaller=0x82537E64;
static std::vector<uint32_t> owners{0x200,0x300};
static const std::vector<pdz_mp::Character> catalog{{u"Body",50,8,103},{u"Head",54,20,115}};
static uint32_t Load(uint32_t address){uint32_t value;std::memcpy(&value,memory.data()+address,4);return value;}
static void Store(uint32_t address,uint32_t value){std::memcpy(memory.data()+address,&value,4);}
#define REX_LOAD_U32(address) Load(address)
#define REX_STORE_U32(address,value) Store(address,value)
#define REX_HOOK_RAW(name) void name(PPCContext& ctx,uint8_t* base)
#define REXLOG_INFO(...) ((void)0)
#define REXLOG_WARN(...) ((void)0)
bool Valid(uint32_t address,unsigned size){return address&&uint64_t(address)+size<=memory.size();}
bool Multiplayer(uint8_t*){return multiplayer;}
std::vector<uint32_t> Owners(uint8_t*){return owners;}
unsigned BotSlot(PPCContext&,uint8_t*,uint32_t){return pdz_mp::BotSettingsSlot(configIndex);}
unsigned Selected(PPCContext&,uint8_t*,unsigned slot,uint32_t,uint32_t){selectionSlot=slot;return bodyChoice;}
namespace pdz_mp {
unsigned HeadChoice(unsigned){return headChoice;}
bool IndependentParts(unsigned){return true;}
}
const pdz_mp::Character* Prepare(uint8_t*,unsigned body,unsigned head,unsigned nativeBody,bool independent,unsigned nativeHead){
 ++prepareCalls;static pdz_mp::Character result;
 return available&&pdz_mp::CombineParts(catalog,body,head,nativeBody,independent,nativeHead,result)?&result:nullptr;
}
uint32_t Definition(uint8_t*,unsigned id,bool head=false){return (head?0x6000:0x5000)+id*4;}
struct Applied {uint32_t owner=0,actor=0;unsigned choice=0;};
static std::array<Applied,pdz_mp::SlotCount> applied;
void __imp__sub_82537AC8(PPCContext&,uint8_t*);
void __imp__sub_82546218(PPCContext&,uint8_t*);
void sub_82546218(PPCContext&,uint8_t*);
#include "bot_hooks.inc"
void __imp__sub_82546218(PPCContext& ctx,uint8_t* base){
 Store(ctx.r3.u32+5280,ctx.r4.u32);Store(ctx.r3.u32+5264,Definition(base,ctx.r4.u32));lastVariation=ctx.r5.u32;
}
void __imp__sub_82537AC8(PPCContext& ctx,uint8_t* base){
 const auto actor=ctx.r3.u32,descriptor=ctx.r4.u32;
 // Retail finalizes native model IDs late, after entering the constructor.
 Store(descriptor+192,2);Store(descriptor+196,4);
 ctx.r3.u64=actor;ctx.r4.u64=2;ctx.r5.u64=3;ctx.lr=binderCaller;
 sub_82546218(ctx,base);
 const auto head=Load(descriptor+196);
 Store(actor+5284,head);Store(actor+5268,Definition(base,head,true));ctx.r3.u64=actor;
}
void Run(uint32_t owner=0x300){
 memory.fill(0);prepareCalls=0;selectionSlot=999;lastVariation=99;applied={};
 PPCContext ctx;ctx.r3.u64=0x1000;ctx.r4.u64=0x800;ctx.r5.u64=owner;
 sub_82537AC8(ctx,memory.data());assert(!currentBotSpawn);
}
int main(){
 Run();assert(selectionSlot==8);assert(Load(0x1000+5280)==50&&Load(0x1000+5284)==20);
 assert(applied[8].actor==0x1000&&applied[1].actor==0);assert(lastVariation==0);
 // Removing a preceding roster entry cannot move original config 7 to slot 1.
 owners={0x300};Run();assert(selectionSlot==8&&applied[8].actor==0x1000);
 configIndex=63;Run();assert(selectionSlot==64&&applied[64].actor==0x1000);
 configIndex=64;Run();assert(prepareCalls==0&&Load(0x1000+5280)==2);
 configIndex=7;bodyChoice=0;Run();assert(Load(0x1000+5280)==2&&Load(0x1000+5284)==20&&lastVariation==3);
 bodyChoice=1;headChoice=0;Run();assert(Load(0x1000+5280)==50&&Load(0x1000+5284)==4);
 headChoice=2;available=false;Run();assert(Load(0x1000+5280)==2&&Load(0x1000+5284)==4&&applied[8].actor==0);
 available=true;multiplayer=false;Run();assert(prepareCalls==0&&Load(0x1000+5280)==2);
 multiplayer=true;Run(0x999);assert(prepareCalls==0&&Load(0x1000+5280)==2);
 binderCaller=0x1234;Run();assert(prepareCalls==0&&Load(0x1000+5280)==2);
}
