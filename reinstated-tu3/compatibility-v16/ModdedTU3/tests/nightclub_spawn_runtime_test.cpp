#include "../src/nightclub_guard_spawn_policy.h"
#include "../src/nightclub_collision_policy.h"
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <list>
#include <set>

struct PPCContext {};
namespace pdz_population {
#include "spawn_runtime_types.inc"
std::list<Actor> actors;
std::vector<Observer> observers;
std::vector<AuthoredFloorAnchor> authored_floor_anchors;
struct TraceCall {uint32_t ignore;Point from,to;};
std::vector<TraceCall> calls;
std::set<uint32_t> valid_actors;
std::function<Probe(uint32_t,Point,Point)> trace_impl;
bool Readable(uint32_t address,uint32_t size){return valid_actors.contains(address)&&size<=13040;}
Probe Trace(PPCContext,uint8_t*,uint32_t ignore,Point from,Point to){
  calls.push_back({ignore,from,to});return trace_impl(ignore,from,to);
}
#include "spawn_runtime_functions.inc"
}

namespace {
using namespace pdz_population;
unsigned checks=0;
void Check(bool value,const char* message){
  ++checks;if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
Probe Block(Point from,Point to,float t=.5f,uint32_t object=0){
  return {true,true,object,{from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t,from.z+(to.z-from.z)*t},{1,0,0}};
}
void Reset(){
  actors.clear();observers={{1,{0,150,0},{0,0,1},{0,0,0}}};authored_floor_anchors.clear();calls.clear();valid_actors.clear();
  trace_impl=[](uint32_t,Point from,Point to){return Block(from,to);};
}
void Anchor(uint32_t actor,Point floor,bool readable=true,uint32_t setup=0){
  if(!setup)setup=actor+100;
  actors.push_back({actor,setup});authored_floor_anchors.push_back({actor,setup,floor});
  if(readable)valid_actors.insert(actor);
}
bool Hidden(Point point,bool guard=true){calls.clear();return HiddenPlacement({},nullptr,point,guard);}
bool Path(Point point,uint32_t source=99){calls.clear();return AuthoredFloorPath({},nullptr,source,point);}
}

int main(){
  using namespace pdz_population;
  // Live authored anchors in the requested room. A nearby source outside the
  // room, or another floor at the same XZ, must not inherit the reduction.
  const std::array<Point,7> room{{
    {849.265f,1608.f,-1862.824f}, {834.f,1609.f,-1363.f},
    {510.957f,1609.f,-1706.753f}, {-114.761f,1608.f,-3908.501f},
    {-273.107f,1608.f,-3836.601f}, {-225.244f,1608.f,-4049.130f},
    {-1033.061f,1608.f,-4086.842f}
  }};
  unsigned total=0;
  for(const auto p:room){
    total+=PopulationCopies(p,48);
    Check(PopulationCopies(p,48)==1,"requested room gets one extra per authored guard instead of two");
    Check(PopulationCopies({p.x+.1f,p.y-.1f,p.z+.1f},48)==1,"small coordinate rounding does not lose the room match");
    for(float floor:{-193.f,150.f,488.f,975.f,1825.f,2029.f,2756.f})
      Check(PopulationCopies({p.x,floor,p.z},48)==2,"other storeys retain their original guard count");
    for(uint32_t body:{79u,80u,81u,82u})
      Check(PopulationCopies(p,body)==863,"dancer quota is unchanged even at a targeted guard position");
    Check(PopulationCopies(p,83)==2,"other character types do not acquire the guard-specific reduction");
  }
  Check(total==7,"seven room sources now allow seven extra guards rather than fourteen");
  Check(PopulationCopies({2412.45f,1659.46f,-2781.81f},48)==2,"three-guard doorway is outside the room-source reduction");
  Check(PopulationCopies({2193.964f,1825.f,-4455.27f},48)==2,"neighboring transition source remains unchanged");
  Check(PopulationCopies({-689.76f,2029.222f,-3638.741f},48)==2,"next upstairs room remains unchanged");
  Check(PopulationCopies({-5000,0,0},48)==1,"outside club quota remains unchanged");
  for(const auto p:std::array<Point,6>{{{842,1609,-1363},{826,1609,-1363},
      {834,1617,-1363},{834,1601,-1363},{834,1609,-1355},{834,1609,-1371}}})
    Check(PopulationCopies(p,48)==2,"exact eight-centimetre source tolerance cannot broaden into nearby space");
  GuardTraversal room_progress;
  GuardSpawnQuota room_quota,other_quota;
  room_quota.Initialize(room.front(),PopulationCopies(room.front(),48));
  other_quota.Initialize({2193.964f,1825.f,-4455.27f},2);
  room_progress.Observe(1,room.front());
  Check(room_quota.Advance(room_progress)==1&&room_quota.Remaining()==0,
        "pushing to the room source still permanently cancels its reduced remaining quota");
  Check(other_quota.Advance(room_progress)==0&&other_quota.Remaining()==2,
        "cancelled room guards are not transferred to other encounters");
  Reset();
  Check(Hidden({0,0,1000}),"guard ahead and completely occluded by static world is accepted");
  Check(std::all_of(calls.begin(),calls.end(),[](auto c){return c.ignore==1;}),"visibility trace ignores observing player only");
  Check(!Hidden({0,0,-1000})&&calls.empty(),"hidden guard behind player is rejected before tracing");
  Check(Hidden({0,0,-1000},false)&&calls.empty(),"dancer retains valid behind-camera placement rule");
  Check(!Hidden({0,0,799})&&calls.empty(),"nearby guard cannot pop into player exclusion radius");
  Check(Hidden({0,0,800}),"occluded forward placement exactly at distance limit remains eligible");
  trace_impl=[](uint32_t,Point,Point to){return Probe{true,false,0,to,{}};};
  Check(!Hidden({0,0,1000}),"visible guard is rejected even when ahead");
  Check(!Hidden({0,0,1000},false),"visible forward dancer is rejected too");
  trace_impl=[](uint32_t,Point from,Point to){return Block(from,to,.5f,123);};
  Check(!Hidden({0,0,1000}),"movable prop or another NPC cannot hide a guard spawn");
  trace_impl=[](uint32_t,Point,Point){return Probe{};};
  Check(!Hidden({0,0,1000}),"invalid collision query defers spawning");
  trace_impl=[](uint32_t,Point from,Point to){auto hit=Block(from,to);hit.point.x=std::numeric_limits<float>::quiet_NaN();return hit;};
  Check(!Hidden({0,0,1000}),"invalid world contact defers spawning");
  trace_impl=[](uint32_t,Point from,Point to){return Block(from,to,.99f);};
  Check(!Hidden({0,0,1000}),"world hit too close to target cannot prove occlusion");
  trace_impl=[](uint32_t,Point from,Point to){return Block(from,to,1.1f);};
  Check(!Hidden({0,0,1000}),"contact beyond target cannot prove occlusion");
  for(unsigned exposed=0;exposed<7;++exposed){
    unsigned n=0;
    trace_impl=[&](uint32_t,Point from,Point to){return n++==exposed?Probe{true,false,0,to,{}}:Block(from,to);};
    Check(!Hidden({0,0,1000}),"every body sample must be occluded; exposed head/torso/side rejects spawn");
  }
  Reset();observers.push_back({2,{100,150,0},{0,0,1},{100,0,0}});
  Check(Hidden({0,0,1000}),"guard is ahead and occluded for both local observers");
  trace_impl=[](uint32_t ignore,Point from,Point to){return ignore==2?Probe{true,false,0,to,{}}:Block(from,to);};
  Check(!Hidden({0,0,1000}),"second observer seeing spawn vetoes first observer occlusion");
  Reset();observers.push_back({2,{0,150,2000},{0,0,1},{0,0,2000}});
  Check(!Hidden({0,0,1000}),"guard behind any local observer is rejected");
  Reset();observers.clear();Check(!Hidden({0,0,1000}),"missing observers never permits spawning");
  Reset();Check(!Hidden({0,std::numeric_limits<float>::infinity(),1000}),"invalid destination is rejected");

  Reset();trace_impl=[](uint32_t,Point,Point to){return Probe{true,false,0,to,{}};};
  Check(!Path({1000,0,0}),"no authored free-space anchor rejects global placement");
  Anchor(10,{0,0,0});
  Check(Path({1000,0,0}),"clear body-height path from authored free space accepts destination");
  Check(calls.size()==6&&std::all_of(calls.begin(),calls.end(),[](auto c){return c.ignore==10;}),
        "three bidirectional body-height paths ignore their original anchor actor");
  std::set<float> heights;for(const auto& c:calls)heights.insert(c.from.y);
  Check(heights==std::set<float>{35,100,165},"path validates lower body, torso and head space");
  Check(Path({1000,54.99f,0}),"floor within55cm can use authored free-space anchor");
  Check(!Path({1000,55,0})&&calls.empty(),"anchor on another floor at exact threshold cannot validate spawn");
  for(float blocked_height:{35.f,100.f,165.f}){
    trace_impl=[=](uint32_t,Point from,Point to){
      return from.y==blocked_height?Block(from,to):Probe{true,false,0,to,{}};
    };
    Check(!Path({1000,0,0}),"a wall at any required body height rejects authored path");
  }
  trace_impl=[](uint32_t,Point from,Point to){return from.x>to.x?Block(from,to):Probe{true,false,0,to,{}};};
  Check(!Path({1000,0,0}),"reverse-only one-sided collision rejects path even when forward ray misses");
  trace_impl=[](uint32_t,Point,Point){return Probe{};};
  Check(!Path({1000,0,0}),"invalid authored-path query fails closed");

  // A destination centred in a thick solid has no surface inside its short
  // capsule probes. Entry from a known authored free point must still cross
  // the wall's exterior face and reject it.
  trace_impl=[](uint32_t,Point from,Point to){
    if(from.x<900&&to.x>=900)return Block(from,to,(900-from.x)/(to.x-from.x));
    return Probe{true,false,0,to,{}};
  };
  Check(CheckSpawnVolume({1000,0,0},[](Point from,Point to){return trace_impl(99,from,to);})==CollisionVolume::Clear,
        "fixture reproduces local probes missing surfaces while wholly inside thick wall");
  Check(!Path({1000,0,0}),"authored entry path rejects otherwise invisible thick-wall containment");

  trace_impl=[](uint32_t,Point,Point to){return Probe{true,false,0,to,{}};};
  valid_actors.clear();Check(Path({1000,0,0})&&calls.front().ignore==99,"unmapped anchor actor cannot become ignored stale pointer");
  valid_actors.insert(10);actors.front().setup=999;
  Check(Path({1000,0,0})&&calls.front().ignore==99,"reused actor with changed setup falls back to source ignore");
  actors.front().setup=110;actors.front().clone=true;
  Check(Path({1000,0,0})&&calls.front().ignore==99,"clone cannot impersonate authored anchor identity");

  Reset();
  for(unsigned i=7;i>0;--i)Anchor(i,{float(i*100),0,0});
  trace_impl=[](uint32_t,Point from,Point to){
    return std::max(from.x,to.x)<700?Block(from,to):Probe{true,false,0,to,{}};
  };
  Check(!Path({0,0,0}),"query work is bounded to six nearest anchors rather than seventh clear path");
  Check(std::none_of(calls.begin(),calls.end(),[](auto c){return c.from.x==700||c.to.x==700;}),"nearest anchor sorting is independent of registration order");
  trace_impl=[](uint32_t,Point from,Point to){
    return std::max(from.x,to.x)<200?Block(from,to):Probe{true,false,0,to,{}};
  };
  Check(Path({0,0,0}),"blocked nearest anchor does not prevent a second valid same-floor path");

  std::cout<<"PASS: "<<checks<<" actual Nightclub visibility/authored-path runtime checks\n";
}
