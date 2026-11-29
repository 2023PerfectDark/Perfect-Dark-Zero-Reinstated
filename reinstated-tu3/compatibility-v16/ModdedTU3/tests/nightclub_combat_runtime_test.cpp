#include "../src/nightclub_combat_policy.h"
#include "../src/nightclub_spawn_policy.h"
#include "../src/nightclub_guard_spawn_policy.h"
#include "../src/nightclub_collision_policy.h"
#include "../src/nightclub_suspicion.h"
#include <array>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <string>
#include <vector>

namespace fixture {
unsigned checks=0, writes=0, animationCalls=0, projectileCalls=0, traceCalls=0;
unsigned moveCalls=0, placementCalls=0, eligibleCalls=0, aimCalls=0, forgotten=0;
bool supported=true, cutscene=false, sightClear=true;
uint32_t sightObject=0;
constexpr uint32_t session=0x10000, owner=0x20000, player=0x30000, guard=0x40000;
constexpr uint32_t stack=0x800000, table=0x900000, manager=0x910000, level=0x920000;
constexpr uint32_t weapon=0x930000, animation=0x940000, event=0x950000;
struct Block {uint32_t address; std::vector<uint8_t> bytes;};
std::vector<Block> blocks;
std::map<uint32_t,float> health;
void Check(bool condition,const char* message) {
  ++checks;if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
Block* Region(uint32_t p,uint32_t n) {
  if(!p||uint64_t(p)+n>0x100000000ull)return nullptr;
  for(auto& b:blocks)if(p>=b.address&&uint64_t(p)+n<=uint64_t(b.address)+b.bytes.size())return &b;
  return nullptr;
}
void Add(uint32_t p,uint32_t n){Check(!Region(p,n),"fixture regions remain distinct");blocks.push_back({p,std::vector<uint8_t>(n)});}
uint32_t Load(uint32_t p,uint32_t n=4) {
  auto* b=Region(p,n);Check(b,"actual runtime guest reads stay in valid memory");
  uint32_t result=0;for(unsigned i=0;i<n;++i)result=(result<<8)|b->bytes[p-b->address+i];return result;
}
void Store(uint32_t p,uint32_t v,uint32_t n=4) {
  auto* b=Region(p,n);Check(b,"actual runtime guest writes stay in valid memory");
  for(unsigned i=0;i<n;++i)b->bytes[p-b->address+n-i-1]=uint8_t(v>>(i*8));++writes;
}
void Float(uint32_t p,float v){Store(p,std::bit_cast<uint32_t>(v));}
float Float(uint32_t p){return std::bit_cast<float>(Load(p));}
void SetPoint(uint32_t p,pdz_population::Point v){Float(p,v.x);Float(p+4,v.y);Float(p+8,v.z);}
void Time(float t){Float(0x82E2F334,t);}
}
union Register {uint64_t u64{};int64_t s64;uint32_t u32;uint8_t u8;};
struct PPCContext {Register r1,r3,r4,r5,r6,r7,r8;struct {double f64{};} f1;};
#define REX_LOAD_U32(p) fixture::Load(p)
#define REX_LOAD_U16(p) fixture::Load(p,2)
#define REX_LOAD_U8(p) uint8_t(fixture::Load(p,1))
#define REX_STORE_U32(p,v) fixture::Store(p,v)
#define REXLOG_INFO(...) ((void)0)
#define REX_HOOK_RAW(name) void name(PPCContext& ctx,uint8_t* base)
void NativeHealth(PPCContext& ctx,uint32_t fn) {
  fixture::Check(fn==0x82100010,"expected native health virtual call");
  ctx.f1.f64=fixture::health.at(ctx.r3.u32);
}
#define REX_CALL_INDIRECT_FUNC(fn) NativeHealth(ctx,fn)
void sub_82413B18(PPCContext&,uint8_t*){fixture::Check(false,"head fallback is not requested without a model");}
void sub_82215ED8(PPCContext&,uint8_t*){++fixture::moveCalls;}
namespace pdz_input {bool Supported(){return fixture::supported;}bool CrosshairVisible(){return true;}}
namespace pdz_cutscene {bool Active(){return fixture::cutscene;}}
namespace rex::cvar {std::string GetFlagByName(const char*){return "false";}}
namespace pdz_custom {
void Forget(uint32_t){++fixture::forgotten;}
void Fire(PPCContext&,uint8_t*){++fixture::projectileCalls;}
}

namespace pdz_population {
#include "runtime_actor.inc"
std::list<Actor> actors;
GuardTraversal guard_traversal;
struct SocialGuardState {pdz_nightclub::Suspicion exposure;bool aiming=false;};
std::map<uint32_t,SocialGuardState> suspicion;
uint32_t leave_guard=0;std::array<uint32_t,2> leave_backup{};
bool LeaveMember(uint32_t actor){return actor&&actor==leave_guard;}
bool Readable(uint32_t p,uint32_t n){return fixture::Region(p,n)!=nullptr;}
#include "runtime_helpers.inc"
struct Probe {bool valid=false,hit=false;uint32_t object=0;Point point{},normal{};};
Probe Trace(PPCContext,uint8_t*,uint32_t,Point from,Point to){
  ++fixture::traceCalls;
  fixture::Check(Finite(from)&&Finite(to),"runtime passes finite actor centres to native sight trace");
  return {true,!fixture::sightClear,fixture::sightObject,{},{}};
}
void GuardAim(PPCContext,uint8_t*,uint32_t,uint32_t,bool enabled){++fixture::aimCalls;}
bool Eligible(PPCContext,uint8_t*,const Actor&,uint32_t){++fixture::eligibleCalls;return true;}
bool SourceFloor(PPCContext,uint8_t*,uint32_t,Point,Point&){++fixture::placementCalls;return false;}
bool Floor(PPCContext,uint8_t*,uint32_t,Point,Point,Point&){++fixture::placementCalls;return false;}
bool HiddenPlacement(PPCContext,uint8_t*,Point,bool=false){++fixture::placementCalls;return false;}
bool PhysicsPosition(PPCContext,uint8_t*,uint32_t,Point&){++fixture::placementCalls;return false;}
void GuardFace(PPCContext,uint8_t*,uint32_t,uint32_t){}
void GuardVoice(PPCContext,uint8_t*,uint32_t,const char*){}
void LeaveSay(const char*){}
#include "../src/nightclub_combat.inl"
#include "../src/door_guards.inl"
#include "runtime_entrypoints.inc"
}

// Unrelated co-op paths remain inactive; complete production hook bodies still
// compile and invoke their normal native fallbacks whenever our guard permits.
namespace pdz_klobb {bool HandleReloadSound(PPCContext&,uint8_t*){return false;}}
namespace pdz_coop {enum class Partner{Ally,Player};struct SyncDecision{bool fire=false;};}
uint32_t ally=0,player=0,sync_weapon=0;
bool sync_formation=false,sync_firing=false,sync_discharged=false;
struct {bool IsDown(pdz_coop::Partner){return false;}} rescue;
pdz_population::Point sync_shot_origin{},sync_shot_head{};
bool Campaign(uint8_t*){return false;}
using pdz_population::Readable;
void WritePoint(uint8_t* base,uint32_t p,pdz_population::Point v){pdz_population::Write(base,p,v);}
pdz_coop::SyncDecision UpdateSync(PPCContext&,uint8_t*,bool){return {};}
void FireSynchronized(PPCContext,uint8_t*,pdz_coop::SyncDecision){}
void __imp__sub_8223AC88(PPCContext&,uint8_t*){++fixture::animationCalls;}
#include "runtime_fire_hooks.inc"

namespace fixture {
PPCContext Context(){PPCContext ctx;ctx.r1.u32=stack+8192;return ctx;}
void AddActor(uint32_t actor,pdz_population::Point position,bool authoredInside=true,unsigned body=48){
  Add(actor,13040);Add(actor+0x4000,268);
  Store(actor,table);SetPoint(actor+48,position);Store(actor+5280,body);
  Store(actor+12628,player);Store(actor+0x4000+184,1);
  SetPoint(actor+0x4000+4,authoredInside?position:pdz_population::Point{8000,100,-2000});
  health[actor]=100.f;
  pdz_population::actors.push_back({actor,actor+0x4000});
}
void Reset(){
  pdz_population::CombatReset();pdz_population::DoorReset();pdz_population::actors.clear();pdz_population::suspicion.clear();
  pdz_population::guard_traversal.Reset();
  pdz_population::leave_guard=0;pdz_population::leave_backup={};
  blocks.clear();health.clear();supported=true;cutscene=false;sightClear=true;sightObject=0;
  Add(0x82D6B000,0x2000);Add(0x82E36228,4);Add(0x82E2F334,4);Add(0x82FBE3C0,4);
  Add(session,44);Add(owner,968);Add(stack,8192);Add(table,336);Store(table+332,0x82100010);
  Store(0x82D6BFD8,session);Store(session+25,1,1);Store(0x82E36228,owner);Store(owner+964,player);
  Add(player,13040);Store(player,table);SetPoint(player+48,{1000,100,-2000});health[player]=100.f;
  AddActor(guard,{0,100,-2000});pdz_population::suspicion[guard].exposure.hostile=true;
  Add(manager,732);Add(level,85);Store(0x82D6BFF4,manager);Store(manager+728,level);
  Add(weapon,96);Add(animation,32);Add(event,6);Store(weapon+92,guard);Store(animation+28,weapon);Store(event+4,1,2);
  Time(0.f);
  writes=animationCalls=projectileCalls=traceCalls=moveCalls=placementCalls=eligibleCalls=aimCalls=forgotten=0;
}
void Tick(float time){Time(time);auto ctx=Context();pdz_population::CombatTick(ctx,nullptr);}
void Advance(float start,float end){for(float time=start;time<end+.001f;time+=.1f)Tick(time);}
void Hooks(bool expectedHold){
  const auto animationBefore=animationCalls,projectileBefore=projectileCalls;
  auto ctx=Context();ctx.r3.u32=animation;ctx.r4.u32=event;sub_8223AC88(ctx,nullptr);
  if(expectedHold)Check(ctx.r3.u32==1,"held animation reports event handled");
  ctx=Context();ctx.r3.u32=weapon;ctx.r4.u32=guard;sub_82588040(ctx,nullptr);
  if(expectedHold)Check(ctx.r3.u32==0,"held projectile reports no shot");
  Check(animationCalls-animationBefore==unsigned(!expectedHold),"animation hook agrees with combat hold decision");
  Check(projectileCalls-projectileBefore==unsigned(!expectedHold),"projectile hook agrees with same combat hold decision");
}
void DoorFixture(){
  Reset();
  for(unsigned slot=0;slot<3;++slot){
    const auto a=guard+slot*0x10000,nav=0xA00000+slot*0x1000;
    if(slot)AddActor(a,{float(slot*100),100,-2000});
    Add(nav,192);Store(a+12528,nav);Float(nav+184,111.f*(slot+1));Float(nav+188,1000.f);
    pdz_population::door_guards[slot]=a;pdz_population::door_assigned[slot]=true;
    pdz_population::door_posts[slot]=pdz_population::Read(nullptr,a+48);
    pdz_population::suspicion[a].exposure.hostile=false;pdz_population::suspicion[a].aiming=true;
    for(auto& tracked:pdz_population::actors)if(tracked.address==a)tracked.reserved=true;
  }
}
}

int main(){
  using namespace fixture;
  using namespace pdz_population;
  Reset();Hooks(true);Advance(.1f,2.f);Hooks(false);
  Advance(2.1f,4.f);Hooks(false);
  Check(club_recognition.at(fixture::guard).evaluated>3.8,"simulation tick maintains recognition between slow shots");
  Reset();SetPoint(fixture::guard+0x4000+4,{8000,100,-2000});Tick(0);Hooks(false);
  Check(club_recognition.empty(),"authored exterior guard remains excluded after entering club");
  Reset();Store(session+25,2,1);Tick(0);Hooks(false);Check(club_recognition.empty(),"other mission bypasses combat modification");
  Reset();Store(fixture::guard+12652,0x12345678);Tick(0);Hooks(false);Check(club_recognition.empty(),"nonplayer priority target is preserved");
  Reset();Advance(0,.4f);Store(session,1,1);
  for(unsigned i=0;i<200;++i){auto ctx=Context();CombatTick(ctx,nullptr);Hooks(true);}
  Store(session,0,1);Advance(.5f,1.6f);Hooks(false);
  Reset();Advance(0,1.5f);Hooks(false);sightClear=false;Tick(1.7f);Hooks(true);
  sightClear=true;Advance(1.8f,2.4f);Hooks(true);Advance(2.5f,3.3f);Hooks(false);
  Store(fixture::guard+12628,0);Tick(3.5f);Hooks(false);
  Store(fixture::guard+12628,fixture::player);Tick(3.6f);Hooks(true);Advance(3.7f,5.f);Hooks(false);

  // Only living panicked dancers contribute; a stationary body may physically
  // block the line but cannot add the moving-crowd identification delay.
  Reset();
  for(unsigned i=0;i<7;++i){
    const auto a=0x100000+i*0x10000;AddActor(a,{float(400+i*15),100,-1900},true,i==4?48:79+i%4);
    Store(a+6252,i==1?0:0x10);if(i==3)health[a]=0;
  }
  SetPoint(0x150000+48,{8000,100,-1900});
  auto ctx=Context();CombatSampleCrowd(ctx,nullptr,0.);
  for(unsigned i:{0u,1u,3u,4u}){auto p=Read(nullptr,0x100000+i*0x10000+48);p.x+=10;SetPoint(0x100000+i*0x10000+48,p);}
  auto teleported=Read(nullptr,0x160000+48);teleported.x+=250;SetPoint(0x160000+48,teleported);
  CombatSampleCrowd(ctx,nullptr,.125);unsigned moving=0;
  const auto crowd=CombatCrowd(Read(nullptr,fixture::guard+48),Read(nullptr,fixture::player+48),moving);
  Check(combat_dancers.size()==3&&moving==1&&crowd.near_line&&!crowd.blocks_line,"crowd excludes calm, dead, non-dancer and outside actors, plus stationary/teleport movement");
  Tick(.125f);Hooks(true);
  SetPoint(0x100000+48,{500,100,-2000});Tick(.3f);Hooks(true);Check(club_recognition.at(fixture::guard).blocked,"panicked dancer directly between guard and player blocks shot");
  SetPoint(0x100000+48,{500,100,-1500});Advance(.4f,3.5f);Hooks(false);
  Destroyed(0x100000);Check(!crowd_motion.contains(0x100000)&&std::none_of(combat_dancers.begin(),combat_dancers.end(),[](auto d){return d.actor==0x100000;}),"destruction removes crowd and movement snapshots");
  Destroyed(fixture::guard);Check(!club_recognition.contains(fixture::guard)&&!suspicion.contains(fixture::guard)&&forgotten==2,"destruction removes recognition and social state through actual entrypoint");

  DoorFixture();ctx=Context();DoorTick(ctx,nullptr);
  for(unsigned slot=0;slot<3;++slot)Check(Float(0xA00000+slot*0x1000+184)==0.f&&door_nav[slot].known,"held post saves native speed before zeroing it");
  DoorTick(ctx,nullptr);Check(door_nav[0].speed==111.f,"repeated holds do not overwrite saved speed with our zero");
  const auto replacementNav=0xB00000;Add(replacementNav,192);Store(fixture::guard+0x10000+12528,replacementNav);
  Float(0xA02000+184,77.f);Store(level+84,1,1);DoorAlarmTick(ctx,nullptr);
  Check(DoorReleased()&&Float(0xA00000+184)==111.f,"alarm restores saved speed on same zero-held navigation component");
  Check(Float(replacementNav+184)==0.f,"changed navigation component never receives stale speed");
  Check(Float(0xA02000+184)==77.f,"new native speed takes precedence over saved request");
  for(const auto& a:actors)Check(!a.reserved&&suspicion.at(a.address).exposure.hostile&&!suspicion.at(a.address).aiming,"release removes post reservation and warning aim");
  const auto beforeWrites=writes,beforeEligible=eligibleCalls,beforePlacement=placementCalls,beforeMove=moveCalls;
  door_assigned[2]=false;Store(level+84,0,1);const auto afterAlarmClear=writes;
  for(unsigned i=0;i<10;++i)DoorTick(ctx,nullptr);
  Check(writes==afterAlarmClear&&eligibleCalls==beforeEligible&&placementCalls==beforePlacement&&moveCalls==beforeMove&&!door_assigned[2],"released door never holds movement or assigns another post again");
  Destroyed(fixture::guard);Check(!door_guards[0]&&!door_nav[0].known&&door_assigned[0],"destroyed post stays consumed and drops saved navigation state");

  DoorFixture();ctx=Context();DoorTick(ctx,nullptr);
  Float(0xA00000+188,50.f);Float(0xA01000+188,0.f);Float(0xA02000+188,100.f);
  Store(level+84,1,1);DoorAlarmTick(ctx,nullptr);
  Check(Float(0xA00000+184)==50.f&&Float(0xA01000+184)==0.f&&Float(0xA02000+184)==100.f,
        "alarm restoration honors reduced native speed caps including a complete stop");
  DoorFixture();Float(0xA00000+184,-1.f);Float(0xA01000+184,0.f);DoorTick(ctx,nullptr);
  Check(!door_nav[0].known&&door_nav[1].known&&door_nav[1].speed==0.f,
        "holding rejects negative speed requests but preserves a legitimate initial zero");
  Store(level+84,1,1);DoorAlarmTick(ctx,nullptr);
  Check(Float(0xA00000+184)==0.f&&Float(0xA01000+184)==0.f,
        "alarm cannot restore a negative speed or invent movement from an initial zero");

  for(unsigned invalid=0;invalid<5;++invalid){
    DoorFixture();Store(level+84,1,1);
    if(invalid==0)Store(0x82D6BFF4,0);
    if(invalid==1)Region(manager,732)->bytes.resize(731);
    if(invalid==2)Store(manager+728,0);
    if(invalid==3)Region(level,85)->bytes.resize(84);
    if(invalid==4)Store(session+25,2,1);
    const auto before=writes;DoorAlarmTick(ctx,nullptr);
    Check(!DoorReleased()&&writes==before,"invalid alarm state or other mission cannot release or modify guards");
  }
  DoorFixture();const auto before=writes;DoorAlarmTick(ctx,nullptr);
  Check(!DoorReleased()&&writes==before,"valid alarm-off state leaves guards unchanged");
  std::cout<<"PASS: "<<checks<<" actual Nightclub runtime/hook/door checks; slow-fire, scope, pause, crowd, reacquisition, destruction and alarm navigation restoration\n";
}
