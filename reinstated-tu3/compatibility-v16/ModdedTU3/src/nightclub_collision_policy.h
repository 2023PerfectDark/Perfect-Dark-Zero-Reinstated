#pragma once
#include "npc_placement_policy.h"
#include <array>
#include <cstdint>

namespace pdz_population {
enum class CollisionVolume { Clear, Blocked, Unknown };

namespace collision_detail {
inline constexpr std::array<Point, 8> ring{{
    {1,0,0}, {.70710678f,0,.70710678f}, {0,0,1},
    {-.70710678f,0,.70710678f}, {-1,0,0},
    {-.70710678f,0,-.70710678f}, {0,0,-1},
    {.70710678f,0,-.70710678f}}};
inline Point Offset(Point p, Point d, float radius, float height) {
  return {p.x+d.x*radius,p.y+height,p.z+d.z*radius};
}
template<class Probe>
bool ValidProbe(const Probe& probe, Point from, Point to) {
  if (!probe.valid) return false;
  if (!probe.hit) return true;
  if (!Finite(probe.point)||!Finite(probe.normal)) return false;
  const double dx=double(to.x)-from.x,dy=double(to.y)-from.y,dz=double(to.z)-from.z;
  const double px=double(probe.point.x)-from.x,py=double(probe.point.y)-from.y,pz=double(probe.point.z)-from.z;
  const double square=dx*dx+dy*dy+dz*dz;
  if (square<1.e-6) return false;
  const double t=(px*dx+py*dy+pz*dz)/square;
  // Reject corrupt/stale contact data instead of treating it as wall proof.
  return t>=-.02&&t<=1.02&&
    std::hypot(px-t*dx,py-t*dy,pz-t*dz)<=2.;
}
}

// Trace both directions: a centre-out trace can start on the back of a
// one-sided wall and miss it entirely. Diameters also cover diagonal corners;
// perimeter and vertical segments cover the space between radial samples.
// All geometry queries must succeed before a new actor can be constructed.
template<class Trace>
CollisionVolume CheckSpawnVolume(Point ground, Trace&& trace) {
  if (!Finite(ground)) return CollisionVolume::Unknown;
  bool blocked=false;
  auto segment=[&](Point a,Point b) {
    const auto forward=trace(a,b),back=trace(b,a);
    if (!collision_detail::ValidProbe(forward,a,b)||
        !collision_detail::ValidProbe(back,b,a)) return false;
    blocked|=forward.hit||back.hit;
    return true;
  };
  constexpr float radius=55.f;
  for (const float height:{35.f,100.f,165.f}) {
    for (unsigned i=0;i<4;++i)
      if(!segment(collision_detail::Offset(ground,collision_detail::ring[i],radius,height),
                  collision_detail::Offset(ground,collision_detail::ring[i+4],radius,height)))
        return CollisionVolume::Unknown;
    for (unsigned i=0;i<8;++i)
      if(!segment(collision_detail::Offset(ground,collision_detail::ring[i],radius,height),
                  collision_detail::Offset(ground,collision_detail::ring[(i+1)%8],radius,height)))
        return CollisionVolume::Unknown;
    if(blocked)return CollisionVolume::Blocked;
  }
  for(unsigned i=0;i<8;++i)
    if(!segment(collision_detail::Offset(ground,collision_detail::ring[i],radius,15.f),
                collision_detail::Offset(ground,collision_detail::ring[i],radius,180.f)))
      return CollisionVolume::Unknown;
  if(!segment({ground.x,ground.y+10.f,ground.z},{ground.x,ground.y+180.f,ground.z}))
    return CollisionVolume::Unknown;
  return blocked?CollisionVolume::Blocked:CollisionVolume::Clear;
}

// Post-spawn cleanup is deliberately narrower than spawn clearance. A live
// actor touching a wall, another actor, stairs, or a low ceiling is not proof
// that its body is embedded. Require static wall surfaces crossing the inner
// torso at two independent heights; never infer embedding from a failed ray.
template<class Trace>
CollisionVolume CheckEmbeddedVolume(Point ground, Trace&& trace) {
  if(!Finite(ground))return CollisionVolume::Unknown;
  unsigned bands=0;
  for(const float height:{45.f,100.f,150.f}) {
    bool wall=false;
    for(unsigned i=0;i<4;++i) {
      const auto a=collision_detail::Offset(ground,collision_detail::ring[i],25.f,height);
      const auto b=collision_detail::Offset(ground,collision_detail::ring[i+4],25.f,height);
      const auto forward=trace(a,b),back=trace(b,a);
      if(!collision_detail::ValidProbe(forward,a,b)||
         !collision_detail::ValidProbe(back,b,a))return CollisionVolume::Unknown;
      for(const auto& hit:{forward,back}) {
        if(!hit.hit||hit.object)continue;
        const double length=std::hypot(double(hit.normal.x),double(hit.normal.y),double(hit.normal.z));
        if(length<.1)return CollisionVolume::Unknown;
        // Ignore walkable/slope/ceiling surfaces, and contacts exactly on the
        // inner-volume boundary (animated shoulders can graze that boundary).
        const double distance=std::hypot(double(hit.point.x)-ground.x,double(hit.point.z)-ground.z);
        wall|=std::abs(hit.normal.y)/length<.5&&distance<24.;
      }
    }
    bands+=wall;
  }
  return bands>=2?CollisionVolume::Blocked:CollisionVolume::Clear;
}

struct EmbeddedAudit {
  unsigned consecutive{};
  bool Observe(CollisionVolume volume) {
    if(volume!=CollisionVolume::Blocked){consecutive=0;return false;}
    if(consecutive<2)++consecutive;
    return consecutive>=2;
  }
};

// Ownership and identity must both survive until removal. A stale registration
// must never delete an authored actor that later reused the same pool slot.
inline bool CanRetireAddedActor(bool clone,bool owned_setup,uint32_t tracked_setup,
                               uint32_t live_setup,uint32_t type,uint32_t destructor) {
  return clone&&owned_setup&&tracked_setup&&tracked_setup==live_setup&&
      type==33&&destructor==0x8257FF28u;
}
}
