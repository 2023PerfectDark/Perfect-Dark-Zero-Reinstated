#pragma once
#include "npc_placement_policy.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pdz_nightclub {
struct CrowdSample { bool near_line{}, blocks_line{}; };

// Centres are native world centimetres. Only dancers strictly between the
// shooter and player affect this line; vertical separation follows its slope.
inline CrowdSample PureCrowdSample(pdz_population::Point guard,
                                  pdz_population::Point player,
                                  pdz_population::Point dancer) {
  if (!pdz_population::Finite(guard) || !pdz_population::Finite(player) ||
      !pdz_population::Finite(dancer)) return {};
  const double dx = double(player.x) - guard.x, dz = double(player.z) - guard.z;
  const double lengthSquared = dx * dx + dz * dz;
  if (!(lengthSquared > 0.)) return {};
  const double fromX = double(dancer.x) - guard.x, fromZ = double(dancer.z) - guard.z;
  const double along = (fromX * dx + fromZ * dz) / lengthSquared;
  if (!(along > 0. && along < 1.)) return {};
  const double lineY = double(guard.y) + (double(player.y) - guard.y) * along;
  if (std::abs(double(dancer.y) - lineY) > 100.) return {};
  const double acrossX = fromX - along * dx, acrossZ = fromZ - along * dz;
  const double distanceSquared = acrossX * acrossX + acrossZ * acrossZ;
  return {distanceSquared <= 240. * 240., distanceSquared <= 65. * 65.};
}

class Identification {
 public:
  void Reset() {
    target_ = 0;
    last_ = started_ = 0.;
    hasClock_ = identified_ = attacked_ = false;
  }

  // True means hold fire. The caller supplies simulation time, so repeated
  // paused frames cannot consume the identification delay.
  bool Update(double simSeconds, uint32_t target, bool visible,
              unsigned movingCrowd, bool blocked, bool attacked = false) {
    if (!std::isfinite(simSeconds)) { Reset(); return true; }
    if (hasClock_ && (simSeconds < last_ || simSeconds - last_ > .5)) Reset();
    last_ = simSeconds;
    hasClock_ = true;
    if (!target || !visible || blocked) {
      target_ = 0; started_ = simSeconds;
      identified_ = attacked_ = false;
      return true;
    }
    if (target_ != target) {
      target_ = target; started_ = simSeconds;
      identified_ = attacked_ = false;
    }
    if (identified_) return false;
    // A single damage event accelerates this acquisition, even when the
    // caller's attacked signal is only raised for that simulation tick.
    attacked_ = attacked_ || attacked;
    const double crowd = std::min(movingCrowd, 4u);
    const double delay = attacked_ ? .35 + .1 * crowd : 1.2 + .4 * crowd;
    if (simSeconds - started_ + 1.e-9 >= delay) identified_ = true;
    return !identified_;
  }

 private:
  uint32_t target_{};
  double last_{}, started_{};
  bool hasClock_{}, identified_{}, attacked_{};
};

class PureDoorRelease {
 public:
  bool Observe(bool alarm) {
    if (!alarm || released_) return false;
    released_ = true;
    return true;
  }
  bool Released() const { return released_; }
  void Reset() { released_ = false; }

 private:
  bool released_{};
};
}
