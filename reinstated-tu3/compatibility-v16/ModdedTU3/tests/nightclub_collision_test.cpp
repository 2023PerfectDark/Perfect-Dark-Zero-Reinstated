#include "../src/nightclub_collision_policy.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <list>
#include <map>
#include <vector>

using namespace pdz_population;
struct Probe {bool valid=true,hit=false;uint32_t object{};Point point{},normal{};};
struct Wall {
  Point point{},normal{1,0,0};
  float low=-1000,high=1000;
  uint32_t object{};
  Probe operator()(Point from,Point to) const {
    const auto dot=[&](Point p){return (p.x-point.x)*normal.x+(p.y-point.y)*normal.y+(p.z-point.z)*normal.z;};
    const float a=dot(from),b=dot(to);
    if(a<=0||b>=0)return {};// Native front-face-only triangle behavior.
    const float t=a/(a-b);
    Point hit{from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t,from.z+(to.z-from.z)*t};
    if(hit.y<low||hit.y>high)return {};
    return {true,true,object,hit,normal};
  }
};

// Compile and exercise the actual native retirement wrapper too, with a
// simulated guest address space. This catches loss of ownership validation or
// bypassing the native deferred-delete API without launching the game.
struct Register {uint64_t u64{};};
struct PPCContext {Register r3;};
static std::map<uint32_t,uint32_t> memory;
static unsigned mark_calls{},destroyed_calls{};
static uint32_t Load(uint32_t at){return memory[at];}
#define REX_LOAD_U32(at) Load(at)
static void sub_8251E618(PPCContext& call,uint8_t*) {
  ++mark_calls;memory[uint32_t(call.r3.u64)+64]|=0x8000u;
}
namespace pdz_population {
struct Actor {uint32_t address{},setup{};bool clone{};};
static std::list<Actor> actors;
static std::vector<uint32_t> allocations;
static bool Readable(uint32_t at,uint32_t){return at!=0;}
void Destroyed(uint32_t actor) {
  ++destroyed_calls;
  actors.remove_if([&](const Actor& a){return a.address==actor;});
}
#include "../src/nightclub_collision_cleanup.inl"
}

int main() {
  const Point origin{};
  const auto clear=[](Point,Point){return Probe{};};
  assert(CheckSpawnVolume(origin,clear)==CollisionVolume::Clear);
  assert(CheckEmbeddedVolume(origin,clear)==CollisionVolume::Clear);
  Wall inside{{10,0,0},{1,0,0}};
  // The previous centre-out positive ray misses the back of this wall.
  assert(!inside({0,100,0},{45,100,0}).hit);
  assert(CheckSpawnVolume(origin,inside)==CollisionVolume::Blocked);
  assert(CheckEmbeddedVolume(origin,inside)==CollisionVolume::Blocked);
  Wall near{{45,0,0},{1,0,0}};
  assert(CheckSpawnVolume(origin,near)==CollisionVolume::Blocked);
  assert(CheckEmbeddedVolume(origin,near)==CollisionVolume::Clear);
  Wall beyond{{56,0,0},{1,0,0}};
  assert(CheckSpawnVolume(origin,beyond)==CollisionVolume::Clear);
  // A small diagonal column misses all four former axis probes.
  const auto corner=[](Point from,Point to) {
    Wall diagonal{{36,0,36},{.70710678f,0,.70710678f}};
    auto hit=diagonal(from,to);
    if(hit.hit&&(std::abs(hit.point.x-36)>5||std::abs(hit.point.z-36)>5))return Probe{};
    return hit;
  };
  assert(!corner({0,100,0},{45,100,0}).hit);
  assert(!corner({0,100,0},{0,100,45}).hit);
  assert(CheckSpawnVolume(origin,corner)==CollisionVolume::Blocked);
  Wall ankle{{10,0,0},{1,0,0},0,55};
  assert(CheckSpawnVolume(origin,ankle)==CollisionVolume::Blocked);
  assert(CheckEmbeddedVolume(origin,ankle)==CollisionVolume::Clear);
  Wall moving_prop=inside;moving_prop.object=0x1234;
  assert(CheckSpawnVolume(origin,moving_prop)==CollisionVolume::Blocked);
  assert(CheckEmbeddedVolume(origin,moving_prop)==CollisionVolume::Clear);
  Wall floor{{0,0,0},{0,1,0}};
  assert(CheckSpawnVolume(origin,floor)==CollisionVolume::Clear);
  assert(CheckEmbeddedVolume(origin,floor)==CollisionVolume::Clear);
  const auto failure=[](Point,Point){return Probe{false};};
  assert(CheckSpawnVolume(origin,failure)==CollisionVolume::Unknown);
  assert(CheckEmbeddedVolume(origin,failure)==CollisionVolume::Unknown);
  const auto invalid=[](Point,Point){return Probe{true,true,0,{100000,100000,100000},{1,0,0}};};
  assert(CheckSpawnVolume(origin,invalid)==CollisionVolume::Unknown);
  assert(CheckEmbeddedVolume(origin,invalid)==CollisionVolume::Unknown);
  assert(CheckSpawnVolume({NAN,0,0},clear)==CollisionVolume::Unknown);
  unsigned calls=0;
  auto fail_after_hits=[&](Point a,Point b){return ++calls>12?Probe{false}:inside(a,b);};
  assert(CheckEmbeddedVolume(origin,fail_after_hits)==CollisionVolume::Unknown);
  EmbeddedAudit audit;
  assert(!audit.Observe(CollisionVolume::Blocked));
  assert(audit.Observe(CollisionVolume::Blocked));
  assert(!audit.Observe(CollisionVolume::Unknown));
  assert(!audit.Observe(CollisionVolume::Blocked));
  assert(!audit.Observe(CollisionVolume::Clear));
  assert(!audit.Observe(CollisionVolume::Blocked));
  assert(audit.Observe(CollisionVolume::Blocked));

  constexpr uint32_t actor=0x1000,setup=0x2000,table=0x3000;
  memory={{actor,table},{table,0x8257FF28},{actor+12,33},{actor+84,setup},{actor+64,0x10}};
  actors={{actor,setup,false}};allocations={setup};
  assert(!RetireAddedActor({},nullptr,actor)); // authored actor
  actors.front().clone=true;allocations.clear();
  assert(!RetireAddedActor({},nullptr,actor)); // unauthenticated setup
  allocations={setup};memory[actor+84]=setup+1;
  assert(!RetireAddedActor({},nullptr,actor)); // reused pool slot
  memory[actor+84]=setup;memory[table]=0x8252B248;
  assert(!RetireAddedActor({},nullptr,actor)); // different class
  memory[table]=0x8257FF28;memory[actor+12]=1;
  assert(!RetireAddedActor({},nullptr,actor));
  assert(mark_calls==0&&destroyed_calls==0);
  memory[actor+12]=33;
  assert(RetireAddedActor({},nullptr,actor));
  assert(mark_calls==1&&destroyed_calls==1&&actors.empty());
  assert(memory[actor+64]==0x8010); // unrelated native flags preserved
  assert(allocations.size()==1); // native destructor may still use setup
  assert(!RetireAddedActor({},nullptr,actor)); // no double scheduling
  std::cout<<"Nightclub collision and deferred-retirement tests passed\n";
}
