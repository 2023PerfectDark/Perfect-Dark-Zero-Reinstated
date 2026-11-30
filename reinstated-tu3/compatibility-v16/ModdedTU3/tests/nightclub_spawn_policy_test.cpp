#include "../src/nightclub_spawn_policy.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <set>
#include <utility>
#include <vector>

namespace {
unsigned checks = 0;
void Check(bool condition, const char* message) {
  ++checks;
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}
}

int main() {
  using namespace pdz_population;
  std::set<std::pair<float, float>> cells;
  std::vector<Point> candidates;
  for (unsigned i = 0; i < InteriorSlotCount; ++i) {
    const auto p = InteriorCandidate(i, 200.f);
    const auto repeat = InteriorCandidate(i + InteriorSlotCount, 200.f);
    const auto balcony = InteriorCandidate(i, 1030.f);
    Check(Finite(p) && InsideClubFootprint(p), "every candidate is inside the club");
    Check(p.x >= -2700.f && p.x <= 2850.f && p.z >= -4650.f && p.z <= -850.f,
          "candidate stays inside the approved sampling bounds");
    Check(p.x == repeat.x && p.y == repeat.y && p.z == repeat.z,
          "candidate permutation repeats deterministically");
    Check(balcony.x == p.x && balcony.z == p.z && balcony.y == 1030.f,
          "candidate preserves the supplied floor height");
    Check(cells.insert({p.x, p.z}).second, "permutation visits no cell twice");
    Check(SpawnSeparated(p, candidates), "grid never overlaps previous slots");
    if (!candidates.empty()) {
      const auto previous = candidates.back();
      Check(std::hypot(p.x - previous.x, p.z - previous.z) >= 1000.f,
            "successive placements spread across distant parts of the floor");
    }
    candidates.push_back(p);
  }
  Check(cells.size() == 18u * 12u, "permutation covers the entire grid");
  std::set<float> columns, rows;
  for (auto [x, z] : cells) { columns.insert(x); rows.insert(z); }
  Check(columns.size() == 18 && rows.size() == 12, "all grid columns and rows are covered");
  Check(*columns.begin() == -2645.f && *columns.rbegin() == 2795.f &&
        *rows.begin() == -4510.f && *rows.rbegin() == -990.f,
        "grid is centred within the sampling bounds");
  const auto maximumIndex = std::numeric_limits<unsigned>::max();
  const auto huge = InteriorCandidate(maximumIndex, 0.f);
  const auto reduced = InteriorCandidate(maximumIndex % InteriorSlotCount, 0.f);
  Check(huge.x == reduced.x && huge.z == reduced.z, "cursor reduction prevents arithmetic overflow");

  const std::array<Point, 1> occupied{{{0, 0, 0}}};
  Check(!SpawnSeparated({0, 0, 0}, occupied), "identical positions overlap");
  Check(!SpawnSeparated({229.99f, 0, 0}, occupied), "horizontal distance below the limit is rejected");
  Check(SpawnSeparated({230.f, 0, 0}, occupied), "exact horizontal separation is allowed");
  Check(!SpawnSeparated({160, 0, 160}, occupied), "diagonal overlap uses radial distance");
  Check(SpawnSeparated({170, 0, 170}, occupied), "clear diagonal spacing is allowed");
  Check(!SpawnSeparated({0, 219.99f, 0}, occupied), "nearby vertical stacking is rejected");
  Check(SpawnSeparated({0, 220.f, 0}, occupied), "distinct floor at exact vertical threshold is allowed");
  Check(SpawnSeparated({0, -220.f, 0}, occupied), "vertical floor separation works in either direction");
  Check(SpawnSeparated({0, 1030, 0}, occupied), "separate storeys can use the same horizontal cell");

  Check(!FarFromPlayer({799.99f, 0, 0}, {}), "nearby player rejects a spawn");
  Check(FarFromPlayer({800.f, 0, 0}, {}), "exact player distance is allowed");
  Check(!FarFromPlayer({0, 799.99f, 0}, {}), "nearby floor above player still rejects a spawn");
  Check(FarFromPlayer({0, 800.f, 0}, {}), "player distance is three dimensional");
  Check(FarFromPlayer({480, 0, 640}, {}), "diagonal player distance handles exact boundary");

  Check(WorldFloorHit(true, true, 0, {40, 0, 50}, {0, 1, 0}, 60, -60),
        "valid static world floor is accepted");
  Check(!WorldFloorHit(false, true, 0, {}, {0, 1, 0}, 60, -60),
        "an invalid scratch-stack probe is never floor support");
  Check(!WorldFloorHit(true, false, 0, {0, -60, 0}, {0, 1, 0}, 60, -60),
        "no-hit return point is not floor support");
  Check(!WorldFloorHit(true, true, 0x1000, {}, {0, 1, 0}, 60, -60),
        "an NPC or movable prop cannot support a spawn");
  Check(!WorldFloorHit(true, true, 0, {}, {}, 60, -60),
        "an absent normal is not a floor");
  Check(!WorldFloorHit(true, true, 0, {}, {0, .099f, 0}, 60, -60),
        "an unreliable tiny normal is rejected");
  Check(WorldFloorHit(true, true, 0, {}, {0, .1f, 0}, 60, -60),
        "minimum valid normal magnitude is accepted");
  Check(WorldFloorHit(true, true, 0, {}, {.75f, 1, 0}, 60, -60),
        "walkable sloped floor is accepted");
  Check(!WorldFloorHit(true, true, 0, {}, {1, .5f, 0}, 60, -60),
        "steep slope is rejected");
  Check(!WorldFloorHit(true, true, 0, {}, {1, 0, 0}, 60, -60) &&
        !WorldFloorHit(true, true, 0, {}, {0, -1, 0}, 60, -60),
        "walls and undersides are not floors");
  Check(WorldFloorHit(true, true, 0, {0, 61, 0}, {0, 1, 0}, 60, -60) &&
        WorldFloorHit(true, true, 0, {0, -61, 0}, {0, 1, 0}, 60, -60),
        "exact one-centimetre endpoint tolerance is accepted");
  Check(!WorldFloorHit(true, true, 0, {0, 61.01f, 0}, {0, 1, 0}, 60, -60) &&
        !WorldFloorHit(true, true, 0, {0, -61.01f, 0}, {0, 1, 0}, 60, -60),
        "contact beyond ray endpoints is rejected");
  Check(!WorldFloorHit(true, true, 0, {}, {0, 1, 0}, -60, 60),
        "an inverted support probe is rejected");

  Check(BehindCamera({0, 0, -100}, {0, 150, 0}, {0, 0, 1}), "entire capsule behind level camera is hidden");
  Check(!BehindCamera({0, 0, 100}, {0, 150, 0}, {0, 0, 1}), "forward spawn is visible");
  Check(!BehindCamera({0, 0, -55}, {0, 150, 0}, {0, 0, 1}), "capsule touching camera plane is rejected");
  Check(BehindCamera({0, 0, -55.01f}, {0, 150, 0}, {0, 0, 100}), "unnormalized camera direction is normalized");
  Check(!BehindCamera({0, 0, 0}, {0, 180, 0}, {0, 1, 0}), "upward camera includes the head boundary");
  Check(BehindCamera({0, 0, 0}, {0, 181, 0}, {0, 1, 0}), "capsule below upward camera is hidden");
  Check(!BehindCamera({0, 0, 0}, {0, 0, 0}, {0, -1, 0}), "downward camera includes the feet boundary");
  Check(BehindCamera({0, 0, 0}, {0, -1, 0}, {0, -1, 0}), "capsule above downward camera is hidden");
  Check(!BehindCamera({0, 0, -100}, {0, 150, 0}, {}), "zero camera direction defers spawning");
  Check(!BehindCamera({0, 0, -100}, {0, 150, 0}, {0, 0, 1.e-8f}), "degenerate camera direction defers spawning");

  // Every accepted capsule must also have all sampled surface points behind
  // the plane, including steep camera pitch and diagonal directions.
  for (const Point forward : {Point{0, 0, 1}, Point{1, .8f, 1}, Point{-1, -.8f, 1}, Point{0, 1, 0}}) {
    const Point eye{20, 150, 30};
    for (const Point ground : {Point{0, 0, -1000}, Point{-1000, 0, -1000}, Point{1000, 0, -1000}}) {
      if (!BehindCamera(ground, eye, forward)) continue;
      for (const float centreY : {55.f, 125.f}) {
        for (int latitude = -90; latitude <= 90; latitude += 15) {
          const double a = latitude * 3.141592653589793 / 180.;
          for (int longitude = 0; longitude < 360; longitude += 15) {
            const double b = longitude * 3.141592653589793 / 180.;
            const double dx = ground.x + 55. * std::cos(a) * std::cos(b) - eye.x;
            const double dy = ground.y + centreY + 55. * std::sin(a) - eye.y;
            const double dz = ground.z + 55. * std::cos(a) * std::sin(b) - eye.z;
            Check(dx * forward.x + dy * forward.y + dz * forward.z < 0.,
                  "accepted capsule is entirely behind the view plane");
          }
        }
      }
    }
  }

  for (float bad : {std::numeric_limits<float>::quiet_NaN(),
                    std::numeric_limits<float>::infinity(),
                    -std::numeric_limits<float>::infinity()}) {
    for (unsigned axis = 0; axis < 3; ++axis) {
      Point invalid{};
      if (axis == 0) invalid.x = bad;
      if (axis == 1) invalid.y = bad;
      if (axis == 2) invalid.z = bad;
      const std::array<Point, 1> broken{{invalid}};
      Check(!InsideClubFootprint(invalid), "invalid position is outside club");
      Check(!SpawnSeparated(invalid, occupied) && !SpawnSeparated({}, broken), "invalid occupancy defers spawning");
      Check(!FarFromPlayer(invalid, {}) && !FarFromPlayer({}, invalid), "invalid player position defers spawning");
      Check(!BehindCamera(invalid, {}, {0, 0, 1}) &&
            !BehindCamera({}, invalid, {0, 0, 1}) && !BehindCamera({}, {}, invalid),
            "invalid camera or capsule data defers spawning");
      Check(!WorldFloorHit(true, true, 0, invalid, {0, 1, 0}, 60, -60) &&
            !WorldFloorHit(true, true, 0, {}, invalid, 60, -60),
            "invalid support contact or normal defers spawning");
    }
    Check(!WorldFloorHit(true, true, 0, {}, {0, 1, 0}, bad, -60) &&
          !WorldFloorHit(true, true, 0, {}, {0, 1, 0}, 60, bad),
          "invalid ray endpoint height defers spawning");
  }
  Check(InsideClubFootprint({-3800, 0, -4900}) && InsideClubFootprint({3000, 0, -650}),
        "authored club footprint includes its boundary");
  Check(!InsideClubFootprint({3001, 0, -650}) && !InsideClubFootprint({0, 0, -649}),
        "outside actors are excluded from the interior policy");
  // Play styles: Original keeps Mission 1's own enemies, so no added guards and
  // no pending guards later. The dancing crowd is not an enemy, and Modern and
  // Classic keep both.
  for (const unsigned copies : {0u, 1u, 2u, 863u}) {
    Check(CopiesForStyle(true, false, copies) == 0u, "the Original play style adds no enemies");
    Check(CopiesForStyle(true, true, copies) == copies, "the Original play style keeps the dancing crowd");
    Check(CopiesForStyle(false, false, copies) == copies && CopiesForStyle(false, true, copies) == copies,
          "the other play styles keep their population");
  }
  std::cout << "PASS: " << checks << " Nightclub spawn-policy checks\n";
}
