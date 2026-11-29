#pragma once
#include "nightclub_spawn_policy.h"
#include <vector>

namespace pdz_population {
// A guard encounter is spent when a player reaches its exclusion area. Use
// movement through a fixed authored location, never where an NPC walked or
// which way the camera happens to face. Retain the trail for late registrations.
inline constexpr float GuardProgressRadius = PlayerSpawnDistance;
inline constexpr size_t GuardTrailLimit = 8192;
inline bool GuardTrailReaches(Point anchor, Point from, Point to) {
  if (!Finite(anchor) || !Finite(from) || !Finite(to)) return false;
  const auto near = [&](Point p) {
    return std::abs(p.y-anchor.y) < SpawnFloorSeparation &&
      std::hypot(p.x-anchor.x,p.z-anchor.z) <= GuardProgressRadius;
  };
  if (near(from) || near(to)) return true;
  // Don't sweep a teleport or a jump between storeys through intervening rooms.
  if (std::abs(from.y-to.y) >= SpawnFloorSeparation ||
      std::hypot(to.x-from.x,to.z-from.z) > 2000.f) return false;
  const double dx=double(to.x)-from.x,dz=double(to.z)-from.z;
  const double length=dx*dx+dz*dz;
  if (length < 1.e-6) return false;
  const double t=std::clamp(((double(anchor.x)-from.x)*dx+
                           (double(anchor.z)-from.z)*dz)/length,0.,1.);
  return near({float(from.x+t*dx),float(from.y+t*(to.y-from.y)),float(from.z+t*dz)});
}
class GuardTraversal {
  struct Segment {Point from,to;};
  struct Track {uint32_t actor{};Point last{},latest{};};
  std::array<Track,4> tracks_{};
  std::vector<Segment> trail_;
  bool full_=false;
public:
  void Reset(){tracks_={};trail_.clear();full_=false;}
  void Observe(uint32_t actor,Point position){
    if (!actor || !Finite(position) || full_) return;
    auto track=std::find_if(tracks_.begin(),tracks_.end(),[&](const Track& t){return t.actor==actor;});
    if(track==tracks_.end()){
      track=std::find_if(tracks_.begin(),tracks_.end(),[](const Track& t){return !t.actor;});
      if(track==tracks_.end()){full_=true;return;}
      *track={actor,position,position};
      if(trail_.size()>=GuardTrailLimit){full_=true;return;}
      trail_.push_back({position,position});return;
    }
    track->latest=position;
    if(std::hypot(position.x-track->last.x,position.y-track->last.y,position.z-track->last.z)<50.f)return;
    if(trail_.size()>=GuardTrailLimit){full_=true;return;}
    trail_.push_back({track->last,position});track->last=position;
  }
  bool PassedSince(Point anchor,size_t& cursor)const{
    // On an exceptionally long run, fail closed instead of forgetting old
    // progress and letting cleared encounters reappear. Storage stays bounded.
    if(full_)return true;
    for(;cursor<trail_.size();++cursor)
      if(GuardTrailReaches(anchor,trail_[cursor].from,trail_[cursor].to))return true;
    // Sampling must not miss reaching an exclusion boundary between stored
    // breadcrumbs, even if the last movement was only a few centimetres.
    return std::any_of(tracks_.begin(),tracks_.end(),[&](const Track& t){
      return t.actor&&GuardTrailReaches(anchor,t.last,t.latest);
    });
  }
  bool Passed(Point anchor)const{size_t cursor=0;return PassedSince(anchor,cursor);}
};
struct GuardSpawnQuota {
  Point anchor{};
  unsigned limit{},spent{};
  size_t trail_cursor=0;
  bool initialized=false,expired=false;
  void Initialize(Point authored,unsigned count,unsigned already=0){
    if(initialized||!Finite(authored))return;
    anchor=authored;limit=count;spent=std::min(count,already);initialized=true;
  }
  unsigned Remaining()const{return initialized&&!expired?limit-spent:0;}
  unsigned Advance(const GuardTraversal& progress){
    if(!initialized||expired||!progress.PassedSince(anchor,trail_cursor))return 0;
    const auto cancelled=Remaining();expired=true;return cancelled;
  }
  void Consume(){if(spent<limit)++spent;}
};
inline bool GuardAhead(Point ground,Point player,Point cameraForward){
  if(!Finite(ground)||!Finite(player)||!Finite(cameraForward))return false;
  const double length=std::hypot(double(cameraForward.x),double(cameraForward.z));
  if(length<.1)return false; // Looking almost straight up/down has no safe front.
  return ((double(ground.x)-player.x)*cameraForward.x+
          (double(ground.z)-player.z)*cameraForward.z)/length > SpawnCapsuleRadius;
}
}
