#include "../src/nightclub_spawn_policy.h"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace fixture {
unsigned checks=0,queued=0,bullets=0,impacts=0;
bool supported=true,cutscene=false,nested=false,unrelated=false,wrongOwner=false;
constexpr uint32_t session=0x10000,owner=0x20000,player=0x30000,weapon=0x40000;
constexpr uint32_t type=0x50000,fire=0x60000,guard=0x70000;
struct Block {uint32_t p;std::vector<uint8_t> bytes;};
std::vector<Block> blocks;
void Check(bool ok,const char* message){++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
Block* Region(uint32_t p,uint32_t n) {
  if(!p||uint64_t(p)+n>0x100000000ull)return nullptr;
  for(auto& b:blocks)if(p>=b.p&&uint64_t(p)+n<=uint64_t(b.p)+b.bytes.size())return &b;
  return nullptr;
}
void Add(uint32_t p,uint32_t n){blocks.push_back({p,std::vector<uint8_t>(n)});}
uint32_t Load(uint32_t p,uint32_t n=4) {
  const auto* b=Region(p,n);Check(b,"guest read is mapped");
  uint32_t v=0;for(unsigned i=0;i<n;++i)v=(v<<8)|b->bytes[p-b->p+i];return v;
}
void Store(uint32_t p,uint32_t v,uint32_t n=4) {
  auto* b=Region(p,n);Check(b,"fixture write is mapped");
  for(unsigned i=0;i<n;++i)b->bytes[p-b->p+n-i-1]=uint8_t(v>>(8*i));
}
void Float(uint32_t p,float v){Store(p,std::bit_cast<uint32_t>(v));}
}
union Register {uint64_t u64{};uint32_t u32;uint8_t u8;};
struct PPCContext {Register r3,r4,r8;uint32_t lr{};};
#define REX_LOAD_U32(p) fixture::Load(p)
#define REX_LOAD_U8(p) uint8_t(fixture::Load(p,1))
#define REX_EXTERN(name) void name(PPCContext&,uint8_t*)
#define REX_HOOK_RAW(name) void name(PPCContext& ctx,uint8_t* base)
namespace pdz_input {bool Supported(){return fixture::supported;}}
namespace pdz_cutscene {bool Active(){return fixture::cutscene;}}
// Scopes the .inl adds around the shot (DK Mode unlock, self-shot): nothing here.
namespace pdz_dk_mode {struct Shot {Shot(PPCContext&,uint8_t*){}};}
namespace pdz_self_shot {struct Arm {Arm(PPCContext&,uint8_t*){}};}
namespace pdz_population {
bool Readable(uint32_t p,uint32_t n){return fixture::Region(p,n)!=nullptr;}
#include "runtime_helpers.inc"
}
#include "../src/nightclub_suppressed_noise.inl"

void __imp__sub_8226FFD8(PPCContext&,uint8_t*){++fixture::queued;}
void __imp__sub_8223FC00(PPCContext& ctx,uint8_t* base) {
  using namespace fixture;
  ++bullets;++impacts; // Native hit/near-miss processing is never bypassed.
  const auto actor=ctx.r3.u32;
  if(nested&&actor==player) {
    auto inner=ctx;inner.r3.u64=guard;sub_8223FC00(inner,base);
  }
  if(unrelated) {
    auto damage=ctx;damage.r4.u64=actor;damage.lr=0x825A2BE4;
    sub_8226FFD8(damage,base);
  }
  ctx.r4.u64=wrongOwner?guard:actor;ctx.lr=0x822405E0;
  sub_8226FFD8(ctx,base);
  ctx.r3.u64=0x12345678; // Native return survives the scope wrapper.
}

int main() {
  using namespace fixture;
  Add(0x82D6BFD8,4);Add(0x82E36228,4);Add(session,44);Add(owner,968);
  Add(player,4084);Add(guard,4084);Add(weapon,1284);Add(type,4);Add(fire,84);
  Store(0x82D6BFD8,session);Store(session+25,1,1);Store(session+40,0);
  Store(0x82E36228,owner);Store(owner+964,player);
  Float(player+48,0);Float(player+52,200);Float(player+56,-2000);
  Store(player+4080,weapon);Store(weapon+92,player);Store(weapon+8,type);Store(type,0x10);
  Store(weapon+1280,fire);Store(fire+28,weapon);Store(fire+83,1,1);Store(fire+65,1,1);
  auto shoot=[&](unsigned mode=0,uint32_t actor=player) {
    queued=bullets=impacts=0;
    PPCContext ctx{};ctx.r3.u64=actor;ctx.r4.u64=weapon;ctx.r8.u64=mode;
    sub_8223FC00(ctx,nullptr);
    Check(ctx.r3.u32==0x12345678,"native shot result preserved");
    Check(impacts==bullets&&bullets>0,"native impact and near-miss path executes");
    Check(!pdz_population::active_club_shot,"shot scope does not leak");
  };
  for(unsigned mode:{0u,1u,2u}){shoot(mode);Check(queued==0,"silencer respected independently of attack mode");}
  Store(fire+83,0,1);shoot();Check(queued==1,"unsuppressed muzzle noise remains");
  Store(fire+83,1,1);Store(fire+65,0,1);shoot();Check(queued==1,"silencer capability alone is insufficient");
  Store(fire+65,2,1);shoot();Check(queued==1,"native suppressor bytes must share a bit");
  Store(fire+65,1,1);shoot(0,guard);Check(queued==1,"NPC shots remain native");
  unrelated=true;shoot();Check(queued==1,"damage/explosion noise during quiet shot remains");unrelated=false;
  wrongOwner=true;shoot();Check(queued==1,"another actor noise cannot be swallowed");wrongOwner=false;
  nested=true;shoot();Check(queued==1&&bullets==2,"recursive non-player shot remains loud; outer quiet scope restores");nested=false;
  PPCContext event{};event.r4.u64=player;event.lr=0x822405E0;
  queued=0;sub_8226FFD8(event,nullptr);Check(queued==1,"no firing scope means native noise");
  Float(player+56,-500);shoot();Check(queued==1,"outdoor shots remain native");Float(player+56,-2000);
  Float(player+48,std::numeric_limits<float>::quiet_NaN());shoot();Check(queued==1,"invalid coordinates fail to native");Float(player+48,0);
  Store(session+25,2,1);shoot();Check(queued==1,"other missions remain native");Store(session+25,1,1);
  Store(session+40,2);shoot();Check(queued==1,"multiplayer remains native");Store(session+40,0);
  supported=false;shoot();Check(queued==1,"unsupported guest remains native");supported=true;
  cutscene=true;shoot();Check(queued==1,"scripted cutscene remains native");cutscene=false;
  Store(player+4080,0);shoot();Check(queued==1,"holstered gun does not mute noise");
  Store(player+4076,weapon);shoot();Check(queued==0,"left-hand suppressed gun works too");
  Store(weapon+92,guard);shoot();Check(queued==1,"weapon must belong to local actor");Store(weapon+92,player);
  Store(weapon+1280,0xBAD00000);shoot();Check(queued==1,"invalid fire object fails to native");Store(weapon+1280,fire);
  Store(fire+28,0);shoot();Check(queued==1,"stale fire object fails to native");Store(fire+28,weapon);
  Store(type,0);shoot();Check(queued==1,"non-firearm item remains native");Store(type,0x10);
  Store(weapon+8,0xBAD00000);shoot();Check(queued==1,"invalid weapon type fails to native");
  std::cout<<"Nightclub suppressed-shot runtime: "<<checks<<" checks passed\n";
}
