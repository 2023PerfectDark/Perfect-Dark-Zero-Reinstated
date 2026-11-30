#pragma once
#include "npc_placement_policy.h"
#include <algorithm>
#include <cstdint>

namespace pdz_population {
// Centimetres in native world coordinates. Centre the grid inside the sampled
// club bounds [-2700,2850] x [-4650,-850]; collision checks still decide which
// cells contain a usable floor on each storey.
inline constexpr unsigned InteriorColumns = 18;
inline constexpr unsigned InteriorRows = 12;
inline constexpr unsigned InteriorSlotCount = InteriorColumns * InteriorRows;
inline constexpr float InteriorCellSpacing = 320.f;
inline constexpr float SpawnSeparation = 230.f;
inline constexpr float SpawnFloorSeparation = 220.f;
inline constexpr float PlayerSpawnDistance = 800.f;
inline constexpr float SpawnCapsuleHeight = 180.f;
inline constexpr float SpawnCapsuleRadius = 55.f;

inline Point InteriorCandidate(unsigned index, float groundY) {
  // 73 is coprime to 216. Visit every cell exactly once while successive
  // candidates jump between areas rather than filling one adjacent row.
  const auto slot = ((index % InteriorSlotCount) * 73u + 37u) % InteriorSlotCount;
  return {-2645.f + InteriorCellSpacing * float(slot % InteriorColumns),
          groundY,
          -4510.f + InteriorCellSpacing * float(slot / InteriorColumns)};
}

// Added copies of one authored character. The Original play style keeps Mission
// 1's own enemies: no added guards, and so no pending guards later either. The
// dancing guests are the crowd, not enemies, and keep theirs in every style.
inline unsigned CopiesForStyle(bool original_style, bool guest, unsigned copies) {
  return original_style && !guest ? 0u : copies;
}

inline bool InsideClubFootprint(Point p) {
  return Finite(p) && p.x >= -3800.f && p.x <= 3000.f &&
         p.z >= -4900.f && p.z <= -650.f;
}

inline bool SpawnSeparated(Point p, std::span<const Point> others) {
  if (!Finite(p)) return false;
  for (const auto q : others) {
    if (!Finite(q)) return false;
    const double dx = double(p.x) - q.x, dz = double(p.z) - q.z;
    if (std::abs(double(p.y) - q.y) < SpawnFloorSeparation &&
        dx * dx + dz * dz < double(SpawnSeparation) * SpawnSeparation)
      return false;
  }
  return true;
}

inline bool FarFromPlayer(Point ground, Point player) {
  if (!Finite(ground) || !Finite(player)) return false;
  const double dx = double(ground.x) - player.x;
  const double dy = double(ground.y) - player.y;
  const double dz = double(ground.z) - player.z;
  return dx * dx + dy * dy + dz * dz >=
         double(PlayerSpawnDistance) * PlayerSpawnDistance;
}

inline bool WorldFloorHit(bool valid, bool hit, uint32_t object, Point contact,
                          Point normal, float fromY, float toY) {
  if (!valid || !hit || object || !Finite(contact) || !Finite(normal) ||
      !std::isfinite(fromY) || !std::isfinite(toY) || fromY < toY)
    return false;
  const double length = std::hypot(double(normal.x), double(normal.y), double(normal.z));
  return length >= .1f && normal.y / length >= .65f &&
         double(contact.y) <= double(fromY) + 1. &&
         double(contact.y) >= double(toY) - 1.;
}

inline bool BehindCamera(Point ground, Point eye, Point forward) {
  if (!Finite(ground) || !Finite(eye) || !Finite(forward)) return false;
  const double length = std::hypot(double(forward.x), double(forward.y),
                                   double(forward.z));
  if (length < 1.e-6) return false;
  const double fx = forward.x / length, fy = forward.y / length,
               fz = forward.z / length;
  const double centre = (double(ground.x) - eye.x) * fx +
                        (double(ground.y) - eye.y) * fy +
                        (double(ground.z) - eye.z) * fz;
  // A capsule extends from the floor to 180 cm. Its centreline endpoints
  // are 55 and 125 cm above the floor; the sphere radius covers every point
  // around both endpoints. Touching the view plane is not safely hidden.
  const double lower = centre + SpawnCapsuleRadius * fy;
  const double upper = centre + (SpawnCapsuleHeight - SpawnCapsuleRadius) * fy;
  return std::max(lower, upper) + SpawnCapsuleRadius < 0.;
}
}
