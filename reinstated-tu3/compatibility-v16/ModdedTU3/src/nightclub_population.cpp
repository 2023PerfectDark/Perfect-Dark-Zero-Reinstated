#include "generated/default/pdzstocktu3_init.h"
#include "nightclub_population.h"
#include "nightclub_dance.h"
#include "nightclub_dance_area.h"
#include "self_shot.h"
#include "dk_mode.h"
#include <rex/system/achievements.h>
#include "leave_encounter.h"
#include <mutex>
#include "perfect_dark_zero_mode.h"
#include "npc_placement_policy.h"
#include "nightclub_spawn_policy.h"
#include "nightclub_guard_spawn_policy.h"
#include "nightclub_collision_policy.h"
#include "nightclub_combat_policy.h"
#include "cutscene_timing.h"
#include "mousehook.h"
#include "nightclub_suspicion.h"
#include "game_cvars.h"
#include "utils.h"
#include <SDL3/SDL.h>
#include <map>
#include <rex/runtime.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>
#include <rex/logging.h>
#include <bit>
#include <vector>
#include <list>
#include <chrono>
#include <cstring>
#include <fstream>
#include <random>
#include <algorithm>
#include <limits>

REX_EXTERN(__imp__sub_8251EBD0);
bool Tu3CrowdHasModelBudget(uint8_t* base);
namespace pdz_population {
namespace {
struct Actor {uint32_t address{},setup{};unsigned copies{},candidate{};bool clone{};
  std::chrono::steady_clock::time_point retry{};
  bool floor_checked=false,reserved=false,sole_known=false;Point reservation{};float sole_offset=0;
  GuardSpawnQuota guard_quota{};EmbeddedAudit embedded{};
  bool physics_floor_known=false;float physics_floor_offset=0;};
std::list<Actor> actors;
std::mutex dance_mutex;
std::vector<Point> dance_anchors;
GuardTraversal guard_traversal;
std::vector<uint32_t> allocations;
bool spawning=false,placement_fault=false;
struct Diagnostics {unsigned ticks{},eligible{},health_rejected{},spacing{},ground{},path{},footprint{},visible{},spawn_attempts{},spawned{};float last_health{},ground_delta{};} diagnostic;
void Report() {
  if(rex::cvar::GetFlagByName("dev_debug_runtime")!="true")return;
  static auto next=std::chrono::steady_clock::time_point{};
  const auto now=std::chrono::steady_clock::now();if(now<next)return;
  next=now+std::chrono::seconds(5);
  std::ofstream out("nightclub-population-diagnostic.txt",std::ios::trunc);
  out<<"registered="<<actors.size()<<" ticks="<<diagnostic.ticks<<" eligible="<<diagnostic.eligible
    <<" health_rejected="<<diagnostic.health_rejected<<" last_health="<<diagnostic.last_health
    <<" spacing="<<diagnostic.spacing<<" ground="<<diagnostic.ground<<" ground_delta="<<diagnostic.ground_delta
    <<" path="<<diagnostic.path<<" footprint="<<diagnostic.footprint<<" visible="<<diagnostic.visible
    <<" spawn_attempts="<<diagnostic.spawn_attempts<<" spawned="<<diagnostic.spawned
    <<" placement_fault="<<placement_fault<<'\n';
}
unsigned source_cursor=0,floor_cursor=0,interior_cursor=0;
unsigned collision_cursor=0;
auto next_collision_audit=std::chrono::steady_clock::time_point{};
std::vector<float> interior_floors;
struct AuthoredFloorAnchor {uint32_t actor{},setup{};Point floor{};};
std::vector<AuthoredFloorAnchor> authored_floor_anchors;
std::mt19937 placement_random{std::random_device{}()};
// Club footprint from the live guest/guard positions; classify by authored
// spawn position so patrol movement cannot change an actor's quota.
bool InsideClub(Point p) {
  return InsideClubFootprint(p);
}
unsigned PopulationCopies(Point authored,uint32_t body) {
  if(!InsideClub(authored))return 1; // Outside: twice the original population.
  if(body>=79&&body<=82)return 863; // Dancer population remains unchanged.
  // The upstairs entrance room captured on 2026-11-25, beyond the three
  // doorway guards. Match its seven authored guard sources, not a broad club
  // AABB or a moving NPC/player position: adjacent rooms and storeys retain
  // their quotas. These are level coordinates, never heap actor addresses.
  constexpr std::array<Point,7> room_sources{{
    {849.265f,1608.f,-1862.824f}, {834.f,1609.f,-1363.f},
    {510.957f,1609.f,-1706.753f}, {-114.761f,1608.f,-3908.501f},
    {-273.107f,1608.f,-3836.601f}, {-225.244f,1608.f,-4049.130f},
    {-1033.061f,1608.f,-4086.842f}
  }};
  if(body==48&&std::any_of(room_sources.begin(),room_sources.end(),[&](Point p){
    return std::abs(authored.x-p.x)<8.f&&std::abs(authored.y-p.y)<8.f&&
           std::abs(authored.z-p.z)<8.f;
  }))return 1;
  return 2;
}
// Campaign rules 0: the Original play style (Modern 1, Classic 2 keep the
// added guards and their pending spawns).
bool OriginalStyle(){return REXCVAR_GET(pdz_campaign_rules)==0;}
bool style_reported=false;
unsigned ExtraCopies(uint8_t* base,const Actor& a) {
  const Point p{std::bit_cast<float>(REX_LOAD_U32(a.setup+4)),
    std::bit_cast<float>(REX_LOAD_U32(a.setup+8)),
    std::bit_cast<float>(REX_LOAD_U32(a.setup+12))};
  const auto body=REX_LOAD_U32(a.address+5280);
  return CopiesForStyle(OriginalStyle(),body>=79&&body<=82,PopulationCopies(p,body));
}
auto next_tick=std::chrono::steady_clock::time_point{};
bool Readable(uint32_t p,uint32_t length) {
  auto* rt=rex::Runtime::instance();if(!rt||!p||uint64_t(p)+length>0x100000000ull)return false;
  for(uint64_t at=p;at<uint64_t(p)+length;) {
    auto* h=rt->memory()->LookupHeap(uint32_t(at));uint32_t protection=0;
    if(!h||!h->QueryProtect(uint32_t(at),&protection)||!(protection&rex::memory::kMemoryProtectRead))return false;
    at=(at/h->page_size()+1)*h->page_size();
  }
  return true;
}
Point Read(uint8_t* base,uint32_t p) {
  return {std::bit_cast<float>(REX_LOAD_U32(p)),std::bit_cast<float>(REX_LOAD_U32(p+4)),std::bit_cast<float>(REX_LOAD_U32(p+8))};
}
void Write(uint8_t* base,uint32_t p,Point v) {
  REX_STORE_U32(p,std::bit_cast<uint32_t>(v.x));REX_STORE_U32(p+4,std::bit_cast<uint32_t>(v.y));REX_STORE_U32(p+8,std::bit_cast<uint32_t>(v.z));
}
struct Probe {bool valid=false,hit=false;uint32_t object=0;Point point{},normal{};};
Probe Trace(PPCContext call,uint8_t* base,uint32_t ignore,Point from,Point to) {
  if(!Finite(from)||!Finite(to)||call.r1.u32<4096)return {};
  call.r1.u32-=4096;if(!Readable(call.r1.u32,4096))return {};
  const auto a=call.r1.u32+256,b=a+16,out=b+16,point=out+16,normal=point+16;
  Write(base,a,from);Write(base,b,to);REX_STORE_U32(out,0);
  Write(base,point,to);Write(base,normal,{});
  REX_STORE_U32(call.r1.u32+84,0);REX_STORE_U32(call.r1.u32+92,0);REX_STORE_U32(call.r1.u32+100,0);
  call.r3.u64=ignore;call.r4.u64=a;call.r5.u64=b;call.r6.u64=4;
  call.r7.u64=out;call.r8.u64=0;call.r9.u64=point;call.r10.u64=normal;
  sub_82240620(call,base);
  return {true,call.r3.u8!=0,REX_LOAD_U32(out),Read(base,point),Read(base,normal)};
}
bool Ray(PPCContext call,uint8_t* base,uint32_t ignore,Point from,Point to,Point* contact=nullptr) {
  const auto result=Trace(call,base,ignore,from,to);
  if(contact)*contact=result.point;
  // Clearance fails closed; support/visibility use the full valid/hit result.
  return !result.valid||result.hit;
}
bool Floor(PPCContext call,uint8_t* base,uint32_t ignore,Point from,Point to,Point& ground) {
  const auto hit=Trace(call,base,ignore,from,to);
  if(!WorldFloorHit(hit.valid,hit.hit,hit.object,hit.point,hit.normal,from.y,to.y))return false;
  ground=hit.point;return true;
}
bool SourceFloor(PPCContext call,uint8_t* base,uint32_t actor,Point origin,Point& ground) {
  if(!Floor(call,base,actor,{origin.x,origin.y+30,origin.z},
            {origin.x,origin.y-350,origin.z},ground))return false;
  const float offset=origin.y-ground.y;
  return offset>=-30.f&&offset<=350.f;
}
struct Observer {uint32_t actor=0;Point eye{},forward{},position{};};
std::vector<Observer> observers;
bool ReadObservers(uint8_t* base) {
  observers.clear();
  for(unsigned i=0;i<4;++i) {
    const auto camera=REX_LOAD_U32(0x82D69048+i*4);
    if(!camera)continue;
    if(!Readable(camera,1092)){observers.clear();return false;}
    const auto view=REX_LOAD_U32(camera+60),actor=REX_LOAD_U32(camera+8);
    // Nonzero camera slots are registered native views. Never silently omit
    // one during a transition and spawn in front of that local player.
    if(!Readable(view,240)||!Readable(actor,60)){observers.clear();return false;}
    const auto eye=Read(base,view+224),back=Read(base,view+208),position=Read(base,actor+48);
    const float length=std::hypot(back.x,back.y,back.z);
    if(!Finite(eye)||!Finite(back)||!Finite(position)||length<.9f||length>1.1f){observers.clear();return false;}
    observers.push_back({actor,eye,{-back.x,-back.y,-back.z},position});
  }
  return !observers.empty();
}
bool HiddenPlacement(PPCContext call,uint8_t* base,Point ground,bool guard=false) {
  if(observers.empty()||!Finite(ground))return false;
  for(const auto& observer:observers) {
    if(!FarFromPlayer(ground,observer.position))return false;
    if(guard){
      if(!GuardAhead(ground,observer.position,observer.forward))return false;
    }else if(BehindCamera(ground,observer.eye,observer.forward))continue;
    // World geometry must hide the complete body. An NPC or a movable prop
    // cannot act as an occluder: it might move away on the next simulation tick.
    for(const auto offset:std::array<Point,7>{{{0,25,0},{0,95,0},{0,180,0},
        {55,95,0},{-55,95,0},{0,95,55},{0,95,-55}}}) {
      const Point target{ground.x+offset.x,ground.y+offset.y,ground.z+offset.z};
      const auto hit=Trace(call,base,observer.actor,observer.eye,target);
      const float distance=std::hypot(target.x-observer.eye.x,target.y-observer.eye.y,target.z-observer.eye.z);
      const float blocked=std::hypot(hit.point.x-observer.eye.x,hit.point.y-observer.eye.y,hit.point.z-observer.eye.z);
      if(!hit.valid||!hit.hit||hit.object||!Finite(hit.point)||blocked+20.f>=distance)return false;
    }
  }
  return true;
}
void ObserveGuardProgress(uint8_t* base) {
  // Position tracking is independent of camera validity, retries and model
  // capacity. A temporarily blocked spawn cannot survive walking past it.
  const auto owner=REX_LOAD_U32(0x82E36228);
  if(Readable(owner,968)){
    const auto player=REX_LOAD_U32(owner+964);
    if(Readable(player,60))guard_traversal.Observe(player,Read(base,player+48));
  }
  for(unsigned i=0;i<4;++i){
    const auto camera=REX_LOAD_U32(0x82D69048+i*4);
    if(!Readable(camera,12))continue;
    const auto player=REX_LOAD_U32(camera+8);
    if(Readable(player,60))guard_traversal.Observe(player,Read(base,player+48));
  }
  for(auto& a:actors){
    if(a.clone||!Readable(a.address,5284)||!Readable(a.setup,268))continue;
    const auto body=REX_LOAD_U32(a.address+5280);
    if((body>=79&&body<=82)||body==7||body==113||body==30||body==99||body==11||body==12)continue;
    if(!REX_LOAD_U32(a.setup+184)&&!REX_LOAD_U32(a.setup+196))continue;
    a.guard_quota.Initialize(Read(base,a.setup+4),ExtraCopies(base,a),a.copies);
    if(const auto cancelled=a.guard_quota.Advance(guard_traversal))
      REXLOG_INFO("Nightclub progress: cancelled {} pending guards at authored location ({:.1f},{:.1f},{:.1f}); quota retired",
        cancelled,a.guard_quota.anchor.x,a.guard_quota.anchor.y,a.guard_quota.anchor.z);
  }
}
void RememberFloors(PPCContext call,uint8_t* base) {
  std::vector<Actor*> pending;
  for(auto& a:actors)if(!a.clone&&!a.floor_checked)pending.push_back(&a);
  for(unsigned n=0;n<std::min<size_t>(2,pending.size());++n) {
    auto& a=*pending[(floor_cursor++)%pending.size()];
    if(!Readable(a.address,60)||!Readable(a.setup,268))continue;
    const auto origin=Read(base,a.address+48);
    if(!InsideClub(Read(base,a.setup+4))||!InsideClub(origin)){a.floor_checked=true;continue;}
    Point floor{};if(!SourceFloor(call,base,a.address,origin,floor))continue;
    a.floor_checked=true;a.sole_known=true;a.sole_offset=origin.y-floor.y;
    if(CheckSpawnVolume(floor,[&](Point from,Point to){return Trace(call,base,a.address,from,to);})==CollisionVolume::Clear)
      authored_floor_anchors.push_back({a.address,a.setup,floor});
    if(std::none_of(interior_floors.begin(),interior_floors.end(),[&](float y){return std::abs(y-floor.y)<100.f;}))
      interior_floors.push_back(floor.y);
  }
}
bool AuthoredFloorPath(PPCContext call,uint8_t* base,uint32_t source,Point ground){
  std::vector<const AuthoredFloorAnchor*> nearby;
  for(const auto& anchor:authored_floor_anchors)
    if(std::abs(anchor.floor.y-ground.y)<55.f)nearby.push_back(&anchor);
  std::sort(nearby.begin(),nearby.end(),[&](const auto* a,const auto* b){
    return std::hypot(a->floor.x-ground.x,a->floor.z-ground.z)<std::hypot(b->floor.x-ground.x,b->floor.z-ground.z);
  });
  for(unsigned i=0;i<std::min<size_t>(6,nearby.size());++i){
    const auto& anchor=*nearby[i];
    uint32_t ignore=source;
    const auto tracked=std::find_if(actors.begin(),actors.end(),[&](const Actor& a){
      return !a.clone&&a.address==anchor.actor&&a.setup==anchor.setup;
    });
    if(tracked!=actors.end()&&Readable(anchor.actor,13040))ignore=anchor.actor;
    bool clear=true;
    for(float height:{35.f,100.f,165.f})
      if(Ray(call,base,ignore,{anchor.floor.x,anchor.floor.y+height,anchor.floor.z},
                            {ground.x,ground.y+height,ground.z})||
         Ray(call,base,ignore,{ground.x,ground.y+height,ground.z},
                            {anchor.floor.x,anchor.floor.y+height,anchor.floor.z})){clear=false;break;}
    if(clear)return true;
  }
  return false;
}
bool Placement(PPCContext call,uint8_t* base,uint32_t source,Point origin,Point& p,
               std::span<const Point> occupied,bool local_path=true,
               float target_floor=std::numeric_limits<float>::quiet_NaN(),Point* placed_floor=nullptr) {
  // Actor transforms are not necessarily at the soles. Derive the native
  // origin-to-floor offset from the source rather than treating it as zero.
  Point source_floor{},ground{};
  if(!SourceFloor(call,base,source,origin,source_floor)) {
    ++diagnostic.ground;return false;
  }
  const float sole_offset=origin.y-source_floor.y;
  if(sole_offset < -30.f || sole_offset > 350.f) {
    ++diagnostic.ground;diagnostic.ground_delta=sole_offset;return false;
  }
  if(!std::isfinite(target_floor))target_floor=source_floor.y;
  if(!Floor(call,base,source,{p.x,target_floor+60,p.z},
          {p.x,target_floor-60,p.z},ground)||std::abs(ground.y-target_floor)>55.f) {
    ++diagnostic.ground;diagnostic.ground_delta=ground.y-target_floor;return false;
  }
  p.y=ground.y+sole_offset+2.f;
  // Compare feet on the actual floor, independently of each body's transform
  // origin; a tall origin offset cannot turn one floor into two spawn levels.
  const std::array<Point,1> source_occupied{source_floor};
  if(!SpawnSeparated(ground,occupied)||!SpawnSeparated(ground,source_occupied)){++diagnostic.spacing;return false;}
  // Check the path from the original actor and the new capsule's footprint.
  // A clear centre ray alone would allow half a character to intersect a wall.
  for(float height:{35.f,100.f,165.f}) {
    if(local_path&&(std::abs(origin.x-p.x)+std::abs(origin.z-p.z)>1.f)&&
       Ray(call,base,source,{origin.x,source_floor.y+height,origin.z},{p.x,ground.y+height,p.z})){++diagnostic.path;return false;}
  }
  if(CheckSpawnVolume(ground,[&](Point a,Point b){return Trace(call,base,source,a,b);})!=CollisionVolume::Clear){
    ++diagnostic.path;return false;
  }
  // Short rays wholly contained in a thick wall can all miss its surfaces.
  // The global dancer grid therefore also needs a path from authored free
  // space on this storey. A wall enclosing the destination blocks entry.
  if(!local_path&&InsideClub(ground)&&!AuthoredFloorPath(call,base,source,ground)){
    ++diagnostic.path;return false;
  }
  for(Point d:{Point{35,0,35},Point{-35,0,35},Point{35,0,-35},Point{-35,0,-35}}) {
    Point edge{};
    if(!Floor(call,base,source,{p.x+d.x,ground.y+35,p.z+d.z},{p.x+d.x,ground.y-40,p.z+d.z},edge)||
       !Finite(edge)||std::abs(edge.y-ground.y)>25){++diagnostic.footprint;return false;}
  }
  // Include the volume above the capsule, not just horizontal centre rays.
  if(Ray(call,base,source,{p.x,ground.y+10,p.z},{p.x,ground.y+190,p.z}))return false;
  if(placed_floor)*placed_floor=ground;
  return true;
}
bool Eligible(PPCContext call,uint8_t* base,const Actor& a,uint32_t player) {
  const auto table=REX_LOAD_U32(a.address);
  if(!Readable(table,336))return false;
  const auto fn=REX_LOAD_U32(table+332);if(fn<0x82100000||fn>=0x82D00000)return false;
  auto health=call;health.r1.u32-=2048;health.r3.u64=a.address;health.r4.u64=0;
  {auto ctx=health;REX_CALL_INDIRECT_FUNC(fn);health=ctx;}
  diagnostic.last_health=float(health.f1.f64);
  if(!std::isfinite(health.f1.f64)||health.f1.f64<=0){++diagnostic.health_rejected;return false;}
  const auto body=REX_LOAD_U32(a.address+5280);
  if(body==7||body==113||body==30||body==99||body==11||body==12)return false;
  if(body>=79&&body<=82)return true; // Native Nightclub guest/dancer bodies.
  if(!REX_LOAD_U32(a.setup+184)&&!REX_LOAD_U32(a.setup+196))return false;
  call.r1.u32-=2048;call.r3.u64=a.address;call.r4.u64=player;
  __imp__sub_8251EBD0(call,base);
  return !call.r3.u8; // Excludes friendly story actors, including Jack.
}
// Use the complete native nightclub behavior installed by sub_822B2778.
// A bare animation task can be displaced by the clone's default AI; this
// behavior owns the dance and the native danger/evacuation transitions.
void StartDance(PPCContext call,uint8_t* base,uint32_t actor,uint32_t body) {
  if(body<79||body>82)return;
  const uint32_t variant=(body==80||body==82)?4+placement_random()%2:1+placement_random()%3;
  call.r1.u32-=2048;if(!Readable(call.r1.u32,2048))return;
  call.r3.u64=120;sub_82178558(call,base);
  if(!call.r3.u32)return;
  call.r4.u64=0;call.r5.u64=variant;sub_821CAF90(call,base);
  const auto behavior=call.r3.u32;
  // Match the authored mission's transition out of the default behavior.
  const auto table=REX_LOAD_U32(actor);
  call.r3.u64=actor;call.r4.u64=0;
  const auto reset=REX_LOAD_U32(table+832);
  {auto ctx=call;REX_CALL_INDIRECT_FUNC(reset);call=ctx;}
  call.r3.u64=actor+6356;call.r4.u64=behavior;sub_821712D8(call,base);
}
bool PhysicsPosition(PPCContext call,uint8_t* base,uint32_t actor,Point& position) {
  if(!Readable(actor,232)||call.r1.u32<2048)return false;
  const auto component=REX_LOAD_U32(actor+228);if(!Readable(component,4))return false;
  const auto table=REX_LOAD_U32(component);if(!Readable(table,20))return false;
  const auto fn=REX_LOAD_U32(table+16);if(fn<0x82100000||fn>=0x82D00000)return false;
  call.r1.u32-=2048;if(!Readable(call.r1.u32,2048))return false;
  call.r3.u64=component;{auto ctx=call;REX_CALL_INDIRECT_FUNC(fn);call=ctx;}
  if(!Readable(call.r3.u32,52))return false;
  position=Read(base,call.r3.u32+40);return Finite(position);
}
#include "nightclub_collision_cleanup.inl"
void AuditAddedActors(PPCContext call,uint8_t* base,uint32_t player) {
  const auto now=std::chrono::steady_clock::now();if(now<next_collision_audit)return;
  next_collision_audit=now+std::chrono::milliseconds(50);
  std::vector<uint32_t> pending;
  for(const auto& a:actors)if(a.clone&&a.physics_floor_known)pending.push_back(a.address);
  // Bound work across the crowd, and reacquire every entry because retiring
  // a clone removes its mod-side registration immediately.
  for(unsigned n=0;n<std::min<size_t>(2,pending.size());++n){
    const auto actor=pending[(collision_cursor++)%pending.size()];
    auto found=std::find_if(actors.begin(),actors.end(),[&](const Actor& a){return a.address==actor;});
    if(found==actors.end()||!Readable(actor,13040)||!Eligible(call,base,*found,player))continue;
    Point physics{};
    if(!PhysicsPosition(call,base,actor,physics)){found->embedded.Observe(CollisionVolume::Unknown);continue;}
    const Point ground{physics.x,physics.y-found->physics_floor_offset,physics.z};
    const auto result=CheckEmbeddedVolume(ground,[&](Point a,Point b){return Trace(call,base,actor,a,b);});
    if(found->embedded.Observe(result)&&RetireAddedActor(call,base,actor))
      REXLOG_INFO("Nightclub population: removed wall-embedded added actor {:08X}; spawn quota stays spent",actor);
  }
}
bool Spawn(PPCContext call,uint8_t* base,Actor& original,Point point,Point floor) {
  const auto source_body=REX_LOAD_U32(original.address+5280);
  const bool guest=source_body>=79&&source_body<=82;
  if(!guest&&(!original.guard_quota.Remaining()||guard_traversal.Passed(floor)))return false;
  if(!HiddenPlacement(call,base,floor,!guest)){++diagnostic.visible;return false;}
  if(actors.size()>=1024)return false; // Never create an untracked reinforcement.
  if(!Tu3CrowdHasModelBudget(base))return false;
  ++diagnostic.spawn_attempts;
  const auto source_actor=original.address;
  Point source_physics{};
  const auto source_position=Read(base,source_actor+48);
  if(!Finite(source_position)||!PhysicsPosition(call,base,source_actor,source_physics))return false;
  // setup+4 is the physics/model origin, whereas actor+48 is the animated
  // bounding-sphere centre. Keep the physics capsule centred on the checked
  // floor cell and retain its actual height above the floor.
  const Point setup_point{floor.x,point.y+source_physics.y-source_position.y,floor.z};
  if(!Finite(setup_point))return false;
  // Mission scripts assign civilian allegiance to the authored actor after
  // construction. Its setup block alone does not contain that runtime state.
  const std::array<uint16_t,3> allegiance{REX_LOAD_U16(source_actor+128),
    REX_LOAD_U16(source_actor+130),REX_LOAD_U16(source_actor+132)};
  const auto factory=REX_LOAD_U32(0x82D6BFD8+76);
  if(!Readable(factory,8))return false;
  call.r1.u32-=4096;call.r3.u64=factory;call.r4.u64=33;sub_82522510(call,base);
  const auto size=call.r3.u32;
  if(size<268||size>4096||!Readable(original.setup,size))return false;
  auto* memory=rex::Runtime::instance()->memory();
  const auto setup=memory->SystemHeapAlloc(size+16,16);if(!setup)return false;
  allocations.push_back(setup);
  std::memcpy(base+setup,base+original.setup,size);
  base[setup+size]=0;REX_STORE_U32(setup+52,setup+size);
  Write(base,setup+4,setup_point);
  spawning=true;
  call.r3.u64=factory;call.r4.u64=33;call.r5.u64=setup;call.r6.u64=1;call.r7.u64=1;
  sub_82522438(call,base);
  spawning=false;
  if(!Readable(call.r3.u32,13040))return false;
  const auto spawned_actor=call.r3.u32;
  // Construction consumes this ticket even if collision validation removes
  // the resulting actor. Invalid or deleted copies never refill elsewhere.
  for(auto& a:actors)if(a.address==source_actor){++a.copies;if(!guest)a.guard_quota.Consume();break;}
  Point actual_physics{};
  auto at_target=[&](){return PhysicsPosition(call,base,spawned_actor,actual_physics)&&
    std::hypot(actual_physics.x-setup_point.x,actual_physics.y-setup_point.y,actual_physics.z-setup_point.z)<=5.f;};
  if(!at_target()) {
    // Use the already-verified native physics setter, never force an animated
    // bounding-sphere centre back to a guessed position.
    Write(base,call.r1.u32+256,setup_point);
    call.r3.u64=spawned_actor;call.r4.u64=call.r1.u32+256;sub_82215ED8(call,base);
    if(!at_target()) {
      const bool retired=RetireAddedActor(call,base,spawned_actor);
      placement_fault=!retired;
      REXLOG_WARN("Nightclub population: rejected misplaced added actor {:08X}, retired={}; quota stays spent",spawned_actor,retired);
      return true;
    }
  }
  const Point settled_floor{actual_physics.x,floor.y+actual_physics.y-setup_point.y,actual_physics.z};
  if(CheckSpawnVolume(settled_floor,[&](Point a,Point b){return Trace(call,base,spawned_actor,a,b);})!=CollisionVolume::Clear){
    const bool retired=RetireAddedActor(call,base,spawned_actor);
    placement_fault=!retired;
    REXLOG_WARN("Nightclub population: rejected added actor {:08X} after final collision validation, retired={}; quota stays spent",spawned_actor,retired);
    return true;
  }
  // The native constructor is allowed to settle the actor. Retain the checked
  // destination as a reservation even if its AI subsequently walks away.
  for(auto& a:actors)if(a.address==spawned_actor){
    a.reserved=true;a.reservation=floor;a.sole_known=true;
    a.sole_offset=Read(base,spawned_actor+48).y-floor.y;
    a.physics_floor_known=true;a.physics_floor_offset=actual_physics.y-floor.y;break;
  }
  if(guest){
    // Copy only the native allegiance masks, never AI pointers or task lists.
    for(unsigned i=0;i<allegiance.size();++i)
      REX_STORE_U16(spawned_actor+128+i*2,allegiance[i]);
    REXLOG_INFO("Nightclub civilian clone: source {:08X} clone {:08X} allegiance {}/{}/{}",
      source_actor,spawned_actor,allegiance[0],allegiance[1],allegiance[2]);
  }
  StartDance(call,base,spawned_actor,REX_LOAD_U32(spawned_actor+5280));
  ++diagnostic.spawned;
  // Native construction can invoke callbacks; reacquire the source entry.
  for(auto& a:actors)if(a.address==source_actor) {
    REXLOG_INFO("Nightclub population: extra {} actor {:08X} source {:08X} floor ({:.1f},{:.1f},{:.1f}) physics ({:.1f},{:.1f},{:.1f}); hidden placement verified",
      a.copies,spawned_actor,source_actor,floor.x,floor.y,floor.z,actual_physics.x,actual_physics.y,actual_physics.z);
    break;
  }
  return true;
}
bool LeaveMember(uint32_t actor);
bool DoorMember(uint32_t actor);
#include "nightclub_suspicion.inl"
#include "leave_encounter.inl"
#include "door_guards.inl"
}
bool FriendlyOverride(uint8_t* base,uint32_t a,uint32_t b,bool native_friend,bool& result) {
  if(!SocialMission(base))return false;
  const auto player=SocialPlayer(base);
  const auto guard=a==player?b:(b==player?a:0);
  if(!guard||guard==player)return false;
  if(!Readable(guard,60))return false;
  auto found=suspicion.find(guard);
  if(found==suspicion.end()) {
    if(!SocialGuard(base,guard)||(native_friend&&REX_LOAD_U32(guard+5280)!=48))return false;
    found=suspicion.try_emplace(guard).first;
  }
  // Outside warning guards must not acquire Joanna as an enemy before the
  // warning sequence escalates (or they are attacked). Suppressing gunfire
  // alone still lets native combat AI pursue and melee her on sight.
  if(LeaveMember(guard)){result=found->second.exposure.Stage()!=pdz_nightclub::SuspicionStage::Hostile;return true;}
  if(DoorMember(guard)){result=false;return true;}
  result=found->second.exposure.Stage()!=pdz_nightclub::SuspicionStage::Hostile&&Unarmed(base,player);
  return true;
}
bool HoldFire(PPCContext& ctx,uint8_t* base,uint32_t shooter) {
  if(!SocialMission(base))return false;
  if(!Readable(shooter,60))return false;
  auto found=suspicion.find(shooter);
  if(found==suspicion.end()){
    if(!SocialGuard(base,shooter))return false;
    found=suspicion.try_emplace(shooter).first;
  }
  if(!LeaveMember(shooter)&&!DoorMember(shooter)&&!Unarmed(base,SocialPlayer(base)))found->second.exposure.hostile=true;
  if(found->second.exposure.Stage()!=pdz_nightclub::SuspicionStage::Hostile)return true;
  return CombatHold(ctx,base,shooter);
}
void Created(uint8_t* base,uint32_t actor,uint32_t setup) {
  if(!Readable(actor,13040)||!Readable(setup,268))return;
  for(const auto& a:actors)if(a.address==actor)return;
  if(actors.size()<1024)actors.push_back({actor,setup,0,0,spawning});
  const auto body=REX_LOAD_U32(actor+5280);
  // Original authored dancers identify the dance floor; clones never expand it.
  if(!spawning&&SocialMission(base)&&body>=79&&body<=82){
    const auto p=Read(base,setup+4);
    if(InsideClub(p)){std::lock_guard lock(dance_mutex);dance_anchors.push_back(p);}
  }
}
void Destroyed(uint32_t actor) {pdz_custom::Forget(actor);suspicion.erase(actor);CombatForget(actor);DoorForget(actor);if(actor==leave_guard)leave_guard=0;for(auto& a:leave_backup)if(a==actor)a=0;actors.remove_if([&](const Actor& a){return a.address==actor;});}
void LevelEnded() {
  {std::lock_guard lock(dance_mutex);dance_anchors.clear();}
  LeaveReset();DoorReset();CombatReset();
  pdz_custom::Reset();
  actors.clear();
  diagnostic={};
  suspicion.clear();social_last={};reply_pending=false;StopReply();
  for(auto p:allocations)rex::Runtime::instance()->memory()->SystemHeapFree(p);
  allocations.clear();next_tick={};spawning=false;placement_fault=false;style_reported=false;
  source_cursor=floor_cursor=interior_cursor=0;interior_floors.clear();authored_floor_anchors.clear();observers.clear();
  guard_traversal.Reset();
  collision_cursor=0;next_collision_audit={};
}
void Tick(PPCContext& ctx,uint8_t* base) {
  if(spawning)return; // Do not audit a constructor's partially initialized actor.
  if(SocialMission(base)&&!pdz_cutscene::Active())ObserveGuardProgress(base);
  // Relocation helpers run before the population loop. Give them this frame's
  // complete view set rather than last frame's camera/position snapshots.
  if(!SocialMission(base)||pdz_cutscene::Active()||!pdz_input::CrosshairVisible()||!ReadObservers(base))observers.clear();
  if(SocialMission(base)&&!pdz_cutscene::Active()&&!REX_LOAD_U8(REX_LOAD_U32(0x82D6BFD8))){
    const auto player=SocialPlayer(base);
    if(Readable(player,60))AuditAddedActors(ctx,base,player);
  }
  LeaveTick(ctx,base);
  // Alarm release must survive camera transitions or deferred crowd spawning.
  DoorAlarmTick(ctx,base);
  SocialTick(ctx,base);
  CombatTick(ctx,base);
  ++diagnostic.ticks;Report();
  if(!pdz_input::Supported()||spawning||placement_fault)return;
  const auto session=REX_LOAD_U32(0x82D6BFD8);
  if(!Readable(session,44)||REX_LOAD_U8(session+25)!=1||REX_LOAD_U32(session+40)>1||REX_LOAD_U8(session))return;
  const auto owner=REX_LOAD_U32(0x82E36228);
  if(!Readable(owner,968))return;
  const auto player=REX_LOAD_U32(owner+964);if(!Readable(player,60))return;
  // No camera guess during loading or cinematic camera switches. Pending
  // population stays queued until a safe, unseen destination is available.
  if(pdz_cutscene::Active()||!pdz_input::CrosshairVisible()||observers.empty())return;
  DoorTick(ctx,base);
  const auto now=std::chrono::steady_clock::now();if(now<next_tick)return;
  next_tick=now+std::chrono::milliseconds(50);
  if(!style_reported){
    style_reported=true;
    if(OriginalStyle())REXLOG_INFO("Nightclub population: Original play style, no added enemies or pending guards; the crowd keeps its own count");
  }
  if(!Tu3CrowdHasModelBudget(base))return;
  RememberFloors(ctx,base);
  std::vector<Point> occupied{Read(base,player+48)};
  for(const auto& a:actors) {
    if(Readable(a.address,60)) {
      auto feet=Read(base,a.address+48);
      if(a.sole_known){feet.y-=a.sole_offset;occupied.push_back(feet);}
      else {
        // Until its native floor has been sampled, conservatively cover the
        // allowed range of origin-to-sole offsets rather than guessing one.
        occupied.push_back(feet);feet.y-=175.f;occupied.push_back(feet);
        feet.y-=175.f;occupied.push_back(feet);
      }
    }
    if(a.reserved)occupied.push_back(a.reservation);
  }
  std::vector<Actor*> sources;
  for(auto& a:actors)if(!a.clone)sources.push_back(&a);
  // Give every authored source a turn instead of letting the first dancer's
  // large quota starve guards and other areas of the building.
  for(unsigned n=0;n<std::min<size_t>(8,sources.size());++n) {
    auto& a=*sources[(source_cursor++)%sources.size()];
    if(a.clone||now<a.retry||!Readable(a.address,13040)||!Readable(a.setup,268))continue;
    if(a.copies>=ExtraCopies(base,a))continue;
    const auto body=REX_LOAD_U32(a.address+5280);
    const bool guest=body>=79&&body<=82;
    if(!guest&&!a.guard_quota.Remaining())continue;
    if(a.candidate>=32)a.candidate=0;
    if(!Eligible(ctx,base,a,player))continue;
    ++diagnostic.eligible;
    const auto origin=Read(base,a.address+48);if(!Finite(origin))continue;
    const bool interior=InsideClub(Read(base,a.setup+4));
    if(guest&&interior&&interior_floors.empty())continue;
    // Bound expensive geometry work per frame; try other slots on later ticks.
    for(unsigned attempt=0;attempt<2&&a.candidate<32;++attempt) {
      auto point=Candidate(guest?origin:a.guard_quota.anchor,a.candidate++);
      float target_floor=std::numeric_limits<float>::quiet_NaN();
      if(!guest){
        // Pending guards stay in their authored encounter on its own floor.
        // Never move a passed encounter's quota to the global dancer grid.
        Point anchor_floor{};
        if(!SourceFloor(ctx,base,a.address,a.guard_quota.anchor,anchor_floor))continue;
        target_floor=anchor_floor.y;point.y=target_floor;
        if(guard_traversal.Passed(point)||!HiddenPlacement(ctx,base,point,true)){++diagnostic.visible;continue;}
      }else if(interior) {
        const unsigned index=interior_cursor++;
        target_floor=interior_floors[index%interior_floors.size()];
        point=InteriorCandidate(index/interior_floors.size(),target_floor);
        // Cheap view/distance rejection before the footprint probes. The final
        // grounded capsule is checked again immediately before construction.
        if(!HiddenPlacement(ctx,base,point)){++diagnostic.visible;continue;}
      }
      Point floor{};
      if(Placement(ctx,base,a.address,origin,point,occupied,!interior||!guest,target_floor,&floor)&&
         Spawn(ctx,base,a,point,floor))return;
    }
    if(a.candidate>=32)a.retry=now+std::chrono::seconds(5);
    return;
  }
}
}

// Shared native capacity extension; extra population remains Nightclub-only. Preserve native sentinel addresses
// and list headers because retail iteration references them directly.
namespace {
constexpr uint32_t kCrowdCapacity=1024,kRetailCapacity=150,kCharacterStride=13056;
uint32_t crowd_storage=0;
bool initializing_crowd_storage=false;
std::array<uint32_t,2> crowd_list_nodes{};
bool CrowdLevel(uint8_t* base) {
  const auto session=REX_LOAD_U32(0x82D6BFD8);
  return pdz_population::Readable(session,44)&&REX_LOAD_U8(session+25)==1&&REX_LOAD_U32(session+40)<=1;
}
void ExtendCrowdLists(uint8_t* base) {
  if(!crowd_storage)return;
  constexpr std::array<uint32_t,2> lists{0x82E454A0,0x82E44D80};
  for(unsigned list=0;list<lists.size();++list) {
    const auto header=lists[list],sentinel=header+1800;
    // The reset hook runs only after native list clearing. Never splice into
    // an active list or move its native header/sentinel.
    if(REX_LOAD_U32(header+1816)!=0||REX_LOAD_U32(header+1812)!=header)continue;
    if(!crowd_list_nodes[list])crowd_list_nodes[list]=rex::Runtime::instance()->memory()->SystemHeapAlloc((kCrowdCapacity-kRetailCapacity)*12,16);
    const auto first=crowd_list_nodes[list];if(!first)continue;
    const auto count=kCrowdCapacity-kRetailCapacity,last=first+(count-1)*12;
    for(uint32_t i=0;i<count;++i) {
      const auto node=first+i*12;
      REX_STORE_U32(node,0);
      REX_STORE_U32(node+4,i?node-12:header+1788);
      REX_STORE_U32(node+8,i+1<count?node+12:sentinel);
    }
    REX_STORE_U32(header+1796,first);
    REX_STORE_U32(sentinel+4,last);
  }
}
}
REX_EXTERN(__imp__sub_8239D810);
REX_HOOK_RAW(sub_8239D810) {
  const bool crowd=initializing_crowd_storage&&
    ctx.r3.u32==128&&ctx.r4.u32==kRetailCapacity*kCharacterStride&&ctx.r5.u32==3;
  const PPCContext original=ctx;
  if(crowd)ctx.r4.u64=kCrowdCapacity*kCharacterStride;
  __imp__sub_8239D810(ctx,base);
  if(crowd) {
    crowd_storage=ctx.r3.u32;
    if(!crowd_storage) {
      // Retail pool construction dereferences this allocation unconditionally.
      // A larger request can exceed the native arena; retry its original size
      // and leave both the pool and registry lists at retail capacity.
      ctx=original;
      __imp__sub_8239D810(ctx,base);
      REXLOG_WARN("Expanded character arena unavailable; retaining retail capacity");
    }
  }
}
REX_EXTERN(__imp__sub_82638A50);
REX_HOOK_RAW(sub_82638A50) {
  if(crowd_storage&&ctx.r6.u32==crowd_storage&&
     ctx.r4.u32==kCharacterStride&&ctx.r5.u32==kRetailCapacity)ctx.r5.u64=kCrowdCapacity;
  __imp__sub_82638A50(ctx,base);
}
REX_EXTERN(__imp__sub_82156DB8);
REX_HOOK_RAW(sub_82156DB8) {
  __imp__sub_82156DB8(ctx,base);
  ExtendCrowdLists(base);
}

REX_EXTERN(__imp__sub_821420F8);
REX_HOOK_RAW(sub_821420F8) {
  // Recompiled direct calls do not reliably retain a native LR call-site.
  // Scope the allocation override to the actual pool initializer instead.
  initializing_crowd_storage=true;
  crowd_storage=0;
  __imp__sub_821420F8(ctx,base);
  initializing_crowd_storage=false;
  if(rex::cvar::GetFlagByName("dev_debug_runtime")!="true")return;
  std::ofstream report("nightclub-capacity-init.txt",std::ios::trunc);
  const auto manager=REX_LOAD_U32(0x82D6BFD8+28);
  report<<"allocated_storage="<<crowd_storage;
  if(pdz_population::Readable(manager,756))report<<" capacity="<<REX_LOAD_U32(manager+744);
  report<<" nodes="<<crowd_list_nodes[0]<<","<<crowd_list_nodes[1]<<'\n';
}




namespace pdz_leave {
std::string Message(){
 std::lock_guard lock(pdz_population::leave_message_mutex);
 return std::chrono::steady_clock::now()<pdz_population::leave_message_until?pdz_population::leave_message:std::string{};
}
}

#include "nightclub_suppressed_noise.inl"


namespace pdz_dance {
bool Eligible(PPCContext& ctx,uint8_t* base,uint32_t player){
 using namespace pdz_population;
 if(!SocialMission(base)||pdz_cutscene::Active()||!pdz_input::WeatherVisible()||
    !Readable(player,6564)||!Unarmed(base,player))return false;
 const auto session=REX_LOAD_U32(0x82D6BFD8);
 if(REX_LOAD_U8(session))return false;
 const auto manager=REX_LOAD_U32(0x82D6BFF4);
 if(!Readable(manager,732))return false;
 const auto level=REX_LOAD_U32(manager+728);
 if(!Readable(level,85)||REX_LOAD_U8(level+84))return false;
 const auto health=REX_LOAD_U32(player+6560);
 if(!Readable(health,984))return false;
 const auto hp=std::bit_cast<float>(REX_LOAD_U32(health+980));
 if(!std::isfinite(hp)||hp<=0)return false;
 const auto position=Read(base,player+48);
 std::vector<Point> anchors;{std::lock_guard lock(dance_mutex);anchors=dance_anchors;}

 if(!OnDanceFloor(position,anchors))return false;
 for(auto p:FloorAnchors(anchors)){
    // Keep nearby bar/stair rooms on the other side of a wall out of the floor.
    const auto ray=Trace(ctx,base,player,{position.x,position.y+30,position.z},{p.x,p.y+80,p.z});
    if(ray.valid&&!ray.hit)return true;
  }
 return false;
}
void Register(){
 rex::system::AchievementInfo info;
 info.id=Achievement;info.label="She too surrendered to the music";
 info.description="Perfect Rhythm: stand unarmed on the Nightclub dance floor for 10 seconds before the alarm. Invincibility unlocked.";
 info.unachieved_description="Surrender to the music in Nightclub.";
 rex::system::RegisterAchievement(std::move(info));
}
void Award(){rex::system::UnlockAchievement(Achievement);}
bool Unlocked(){return rex::system::IsAchievementUnlocked(Achievement);}
}
