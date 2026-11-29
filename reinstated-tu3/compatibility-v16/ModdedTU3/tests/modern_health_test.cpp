#include "../src/campaign_logic.h"
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <vector>

namespace fixture {
constexpr uint32_t session=0x200000,local=0x210000,player=0x220000,health=0x230000,
  other=0x240000,otherHealth=0x250000,table=0x260000,hud=0x270000,stack=0x300000;
std::map<uint32_t,std::vector<uint8_t>> blocks;
unsigned checks=0,writes=0,nativeCalls=0,healthSets=0,hudEvents=0;
int rules=1;
bool supported=true,nativeEnabled=true;
void Check(bool result,const char* text){++checks;if(!result){std::cerr<<"FAIL: "<<text<<'\n';std::exit(1);}}
auto Region(uint32_t address,uint32_t bytes){
  auto it=blocks.upper_bound(address);
  if(it==blocks.begin())return blocks.end();--it;
  return uint64_t(address)+bytes<=uint64_t(it->first)+it->second.size()?it:blocks.end();
}
uint64_t Load(uint32_t address,unsigned bytes){
  const auto it=Region(address,bytes);Check(it!=blocks.end(),"native/hook reads stay in fixture ranges");
  uint64_t value=0;for(unsigned i=0;i<bytes;++i)value=(value<<8)|it->second[address-it->first+i];return value;
}
void Store(uint32_t address,uint64_t value,unsigned bytes=4){
  const auto it=Region(address,bytes);Check(it!=blocks.end(),"native/hook writes stay in fixture ranges");
  for(unsigned i=0;i<bytes;++i)it->second[address-it->first+bytes-i-1]=uint8_t(value>>(i*8));++writes;
}
float Float(uint32_t p){return std::bit_cast<float>(uint32_t(Load(p,4)));}
void Float(uint32_t p,float v){Store(p,std::bit_cast<uint32_t>(v));}
}
union Reg {uint64_t u64{};int64_t s64;uint32_t u32;int32_t s32;};
union FP {double f64{};uint64_t u64;};
union PPCRegister {uint32_t u32{};float f32;};
struct CR {
  bool lt{},gt{},eq{},so{};
  template<class T>void compare(T a,T b,int){lt=a<b;gt=a>b;eq=a==b;so=false;}
  void compare(double a,double b){lt=a<b;gt=a>b;eq=a==b;so=std::isnan(a)||std::isnan(b);}
};
struct PPCContext {
  Reg r1,r3,r4,r5,r11,r12,r30,r31,ctr;
  FP f0,f1,f13,f31;
  CR cr0,cr6;
  int xer{};uint64_t lr{};
  struct {void disableFlushMode(){}}fpscr;
};
namespace pdz_input {bool Supported(){return fixture::supported;}}
namespace pdz_challenge {void Tick(PPCContext&,uint8_t*,uint32_t){}}
namespace pdz_position {void Tick(PPCContext&,uint8_t*,uint32_t){}}
namespace pdz_checkpoint {void Observe(uint8_t*){}}
bool Readable(uint32_t p,uint32_t size){return fixture::Region(p,size)!=fixture::blocks.end();}
#define REXCVAR_GET(name) fixture::rules
#define REX_LOAD_U32(p) uint32_t(fixture::Load(uint32_t(p),4))
#define REX_LOAD_U8(p) uint8_t(fixture::Load(uint32_t(p),1))
#define REX_LOAD_U64(p) fixture::Load(uint32_t(p),8)
#define REX_STORE_U32(p,v) fixture::Store(uint32_t(p),v,4)
#define REX_STORE_U64(p,v) fixture::Store(uint32_t(p),v,8)
#define REX_FUNC_PROLOGUE()
#define DEFINE_REX_FUNC(name) void name(PPCContext& ctx,uint8_t* base)
#define REX_HOOK_RAW(name) void name(PPCContext& ctx,uint8_t* base)
void Indirect(PPCContext& ctx,uint8_t* base,uint32_t fn){
  const auto h=REX_LOAD_U32(ctx.r3.u32+6560);
  if(fn==1)ctx.f1.f64=fixture::Float(h+980);
  else if(fn==2)ctx.f1.f64=fixture::Float(h+984);
  else if(fn==3){fixture::Float(h+980,float(ctx.f1.f64));++fixture::healthSets;}
  else fixture::Check(false,"only health getter, ceiling getter and setter virtuals are called");
}
#define REX_CALL_INDIRECT_FUNC(fn) Indirect(ctx,base,fn)
// Unrelated HUD/statistics callbacks. The actual native delayed recovery body
// below still performs its native ceiling read and health setter itself.
void sub_82268030(PPCContext&,uint8_t*){++fixture::hudEvents;}
void sub_824BF9C0(PPCContext& ctx,uint8_t*){ctx.r3.u64=0;}
void sub_824B49E8(PPCContext&,uint8_t*){}
void sub_824B3DE8(PPCContext& ctx,uint8_t*){
  fixture::Float(ctx.r3.u32,std::clamp(std::floor(fixture::Float(ctx.r3.u32)+.5f),0.f,100.f));
}
#include "native_health_setter.inc"
#include "native_health_recovery.inc"
void __imp__sub_825A7848(PPCContext& ctx,uint8_t* base){
  ++fixture::nativeCalls;if(fixture::nativeEnabled)NativeRecovery(ctx,base);
}
pdz_campaign::CheckpointRecovery checkpoint;
#include "modern_health_helpers.inc"
#include "modern_health_hook.inc"

namespace fixture {
void Reset(float current=40,float ceiling=65,float timer=0){
  blocks.clear();rules=1;supported=true;nativeEnabled=true;
  for(const auto [address,size]:std::vector<std::pair<uint32_t,unsigned>>{
      {session,44},{local,968},{player,6584},{health,2580},{other,6584},{otherHealth,2580},
      {table,348},{hud,64},{stack,4096},{0x82D6BFD8,4},{0x82E36228,4},{0x82E426F8,1},
      {0x82089540,4},{0x8208BCF8,4},{0x820DFCA4,4}})blocks[address].resize(size);
  Store(0x82D6BFD8,session);Store(0x82E36228,local);Store(local+964,player);
  Store(player,table);Store(other,table);Store(player+6560,health);Store(other+6560,otherHealth);
  Store(health+964,player);Store(otherHealth+964,other);
  Store(player+6580,hud);Store(hud+16,health);
  Store(table+332,1);Store(table+336,2);Store(table+344,3);
  Float(health+980,current);Float(health+984,ceiling);Float(health+2572,timer);Float(health+988,37);
  Float(otherHealth+980,current);Float(otherHealth+984,ceiling);Float(otherHealth+2572,timer);Float(otherHealth+988,37);
  Float(0x82089540,5);Float(0x8208BCF8,100);Float(0x820DFCA4,0);
  writes=nativeCalls=healthSets=hudEvents=0;checkpoint.ResetMission();
}
void Tick(float dt,uint32_t actor=player){
  PPCContext ctx;ctx.r1.u32=stack+4096;ctx.r3.u32=actor;ctx.f1.f64=dt;sub_825A7848(ctx,nullptr);
}
void Advance(float seconds,unsigned fps=60,uint32_t actor=player){
  for(unsigned i=0;i<unsigned(seconds*fps);++i)Tick(1.f/fps,actor);
}
}
int main(){
  using namespace fixture;
  for(unsigned fps:{30,60,144,240}){
    Reset();Advance(4.f,fps);
    Check(Float(health+980)==40&&Float(health+984)==100,"Modern removes injury persistently without instant healing");
    Check(healthSets==0&&Float(health+988)==37,"native recovery delay and armor are preserved");
    Advance(2.f,fps);
    Check(Float(health+980)==100&&Float(health+984)==100,"native delayed recovery and permanent ceiling reach100");
    Check(healthSets==1&&hudEvents==1,"one native recovery event with original HUD notification");
    Advance(6.f,fps);Check(healthSets==1,"no recurring artificial healing after native recovery");
  }
  Reset(65,65,7);Tick(.1f);
  Check(Float(health+984)==100&&Float(health+980)==65&&Float(health+2572)<.11f,"completed injured recovery rearms native delay instead of instant healing");
  Advance(4.f);Check(Float(health+980)==65,"rearmed recovery still waits five seconds");
  Advance(2.f);Check(Float(health+980)==100,"loaded or toggled Modern injury fully recovers");
  Reset(100,65,7);Tick(.1f);Check(Float(health+984)==100&&Float(health+2572)==7,"full health clears injury without rearming delay");
  Reset();for(unsigned i=0;i<1000;++i)Tick(0);Check(Float(health+980)==40&&Float(health+2572)==0,"paused updates never heal or advance delay");
  Advance(6);Check(Float(health+980)==100,"normal time resumes recovery after pause");
  for(unsigned hit=1;hit<5;++hit){
    Float(health+980,100-19.f*hit);Float(health+984,100-7.f*hit);Float(health+2572,0);
    Advance(6);Check(Float(health+980)==100&&Float(health+984)==100,"repeated injuries recover fully without accumulating permanent cap");
  }
  for(unsigned exclusion=0;exclusion<6;++exclusion){
    Reset();uint32_t actor=player,h=health;
    if(exclusion==0)rules=0;
    if(exclusion==1)Store(session+40,1);
    if(exclusion==2)Store(session+40,2);
    if(exclusion==3)supported=false;
    if(exclusion==4){actor=other;h=otherHealth;}
    if(exclusion==5)Store(health+964,other);
    Advance(6,60,actor);Check(Float(h+980)==65&&Float(h+984)==65,"Original, non-solo, unsupported and nonowned actors retain native permanent injury");
  }
  Reset();rules=2;Advance(6);Check(Float(health+980)==40&&Float(health+984)==65&&nativeCalls==0,"Classic keeps checkpoint-only recovery and injury");
  Store(0x82E426F8,0x40,1);Tick(.1f);Check(Float(health+980)==65&&Float(health+984)==65,"Classic checkpoint still heals only up to native injured ceiling");
  for(const float current:{0.f,-1.f,101.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}){
    Reset(current,65);nativeEnabled=false;Tick(.1f);
    Check(Float(health+984)==65&&writes==0,"dead or invalid current health receives no Modern repair writes");
  }
  for(const float ceiling:{-1.f,101.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}){
    Reset(40,ceiling);nativeEnabled=false;Tick(.1f);
    Check(writes==0,"invalid injury ceiling receives no Modern repair writes");
  }
  Reset(40,65,std::numeric_limits<float>::quiet_NaN());nativeEnabled=false;Tick(.1f);
  Check(Float(health+984)==100&&std::isnan(Float(health+2572)),"repair does not invent recovery timing for an invalid clock");
  for(unsigned invalid=0;invalid<3;++invalid){
    Reset();nativeEnabled=false;
    if(invalid==0)Store(player+6560,0);
    if(invalid==1)blocks[health].resize(2579);
    if(invalid==2)Store(local+964,0);
    const auto before=writes;Tick(.1f);Check(writes==before,"invalid ownership or health range cannot be written");
  }
  std::cout<<"PASS: "<<checks<<" Modern health hook/native recovery checks; full ceiling, native delay, repeated damage, pause, Classic/Original and scope exclusions\n";
}
