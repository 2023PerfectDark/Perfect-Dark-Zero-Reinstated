// First-person camera during obstacle climbs (see climb_camera.h).
//
// Climb state (TU3, sub_824FC280): the byte at player+3896 is set when a climb
// starts (0x824FC448, animation 204) and cleared at its end (0x824FC934) or by
// the abort sub_824FC9F0. Meanwhile the camera (sub_82214C48) stays at the
// player position plus the fixed eye height, while the body plays the vault.
// The pose is captured right after its evaluation, which writes this frame's
// skin buffer [model+60+frame*4] (frame = [0x82FBE3C0]).
#include "climb_camera.h"
#include "climb_camera_policy.h"
#include "generated/default/pdzstocktu3_init.h"
#include "game_cvars.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <bit>
#include <chrono>
#include <cmath>
#include <mutex>

namespace {
using namespace climb_policy;

constexpr uint32_t kModelPool = 0x82E75160, kModelStride = 512, kModelCount = 2500;
constexpr uint32_t kFrameIndex = 0x82FBE3C0;
constexpr uint32_t kLocalPlayer = 0x82E36228;  // +964: local player
constexpr uint32_t kClimbing = 3896;           // byte on the player: climb in progress
constexpr unsigned kJoints = 109, kThorax = 9, kNeck = 13, kHead = 17;
// Camera mode fields moved together: position, look point, eye.
constexpr uint32_t kMovedFields[3] = {4, 16, 188};

bool Readable(uint32_t address, uint32_t bytes) {
  auto* rt = rex::Runtime::instance();
  if (!rt || !address || !bytes || uint64_t(address) + bytes > 0x100000000ull) return false;
  for (uint64_t p = address; p < uint64_t(address) + bytes;) {
    auto* heap = rt->memory()->LookupHeap(uint32_t(p));
    uint32_t protection = 0;
    if (!heap || !heap->QueryProtect(uint32_t(p), &protection) ||
        !(protection & rex::memory::kMemoryProtectRead)) return false;
    p = (p / heap->page_size() + 1) * heap->page_size();
  }
  return true;
}
float LoadFloat(uint8_t* base, uint32_t address) {
  return std::bit_cast<float>(REX_LOAD_U32(address));
}
void StoreFloat(uint8_t* base, uint32_t address, float value) {
  REX_STORE_U32(address, std::bit_cast<uint32_t>(value));
}
uint32_t LocalPlayer(uint8_t* base) {
  const auto local = REX_LOAD_U32(kLocalPlayer);
  return Readable(local, 968) ? REX_LOAD_U32(local + 964) : 0;
}

struct Pose {
  Vec3 head{};
  Rotation rotation{};
  bool valid = false;
  std::chrono::steady_clock::time_point time{};
};
std::mutex g_mutex;  // the pose and camera updates may run on different threads
Pose g_pose;

// Camera update thread only.
float g_weight = 0.f;
Vec3 g_start{};
bool g_start_valid = false;
bool g_logged = false;
unsigned g_reports = 0;
}  // namespace

void pdz_climb_camera::CapturePose(uint8_t* base, uint32_t actor) {
  if (!REXCVAR_GET(pdz_first_person_body) || !actor || actor != LocalPlayer(base) ||
      !Readable(actor, 76)) return;
  const auto model = REX_LOAD_U32(actor + 72);
  if (model < kModelPool || (model - kModelPool) % kModelStride ||
      (model - kModelPool) / kModelStride >= kModelCount || !Readable(model, 68)) return;
  const auto frame = REX_LOAD_U32(kFrameIndex);
  if (frame > 1) return;
  const auto definition = REX_LOAD_U32(model);
  if (!Readable(definition, 16)) return;
  const auto skeleton = REX_LOAD_U32(definition + 12);
  if (!Readable(skeleton, 56)) return;
  const auto count = REX_LOAD_U32(skeleton + 48), bind = REX_LOAD_U32(skeleton + 52);
  // The Rare humanoid layout (first_person_body_policy.h): head, neck, thorax.
  if (count != kJoints || !Readable(bind, count * 36) ||
      int16_t(REX_LOAD_U16(bind + kHead * 36 + 24)) != int(kNeck) ||
      int16_t(REX_LOAD_U16(bind + kNeck * 36 + 24)) != int(kThorax)) return;
  const auto block = REX_LOAD_U32(model + 60 + frame * 4);
  const auto world = REX_LOAD_U32(model + 40 + frame * 4);
  if (!Readable(block + kHead * 64, 64) || !Readable(world, 48)) return;
  Vec3 joint{};
  for (unsigned k = 0; k < 3; ++k) joint[k] = LoadFloat(base, bind + kHead * 36 + 12 + k * 4);
  float m[16];
  for (unsigned k = 0; k < 16; ++k) m[k] = LoadFloat(base, block + kHead * 64 + k * 4);
  Pose pose;
  for (unsigned k = 0; k < 3; ++k)
    pose.head[k] = joint[0] * m[k] + joint[1] * m[4 + k] + joint[2] * m[8 + k] + m[12 + k];
  for (unsigned row = 0; row < 3; ++row)
    for (unsigned k = 0; k < 3; ++k) pose.rotation[row * 3 + k] = LoadFloat(base, world + row * 16 + k * 4);
  for (float v : pose.head)
    if (!std::isfinite(v)) return;
  for (float v : pose.rotation)
    if (!std::isfinite(v)) return;
  pose.valid = true;
  pose.time = std::chrono::steady_clock::now();
  std::lock_guard lock(g_mutex);
  g_pose = pose;
}

void pdz_climb_camera::Apply(uint8_t* base, uint32_t mode, uint32_t target, float seconds, bool own_view) {
  if (!own_view || !REXCVAR_GET(pdz_first_person_body) || !target || target != LocalPlayer(base) ||
      !Readable(target + kClimbing, 1) || !Readable(mode, 200)) {
    g_weight = 0.f;
    g_start_valid = false;
    return;
  }
  Pose pose;
  {
    std::lock_guard lock(g_mutex);
    pose = g_pose;
  }
  const bool fresh = pose.valid &&
                     std::chrono::steady_clock::now() - pose.time < std::chrono::milliseconds(500);
  const bool climbing = REX_LOAD_U8(target + kClimbing) != 0;
  if (!climbing && g_weight <= 0.f) {
    // Not climbing: keep the head position as the next climb's starting point.
    g_start_valid = fresh;
    if (fresh) g_start = pose.head;
    g_logged = false;
    return;
  }
  g_weight = Blend(g_weight, climbing && fresh && g_start_valid, seconds);
  if (g_weight <= 0.f || !fresh || !g_start_valid) return;
  const auto move = CameraMove(pose.head, g_start, pose.rotation, g_weight);
  // The same move for position, look point and eye keeps the aim direction;
  // the native update rebuilds all three next frame, so it never accumulates.
  for (const uint32_t field : kMovedFields)
    for (unsigned k = 0; k < 3; ++k)
      StoreFloat(base, mode + field + k * 4, LoadFloat(base, mode + field + k * 4) + move[k]);
  if (!g_logged && g_weight >= 1.f && g_reports < 32) {
    g_logged = true;
    ++g_reports;
    REXLOG_INFO("First-person climb: camera follows the head, moved ({:.1f},{:.1f},{:.1f}) cm",
                move[0], move[1], move[2]);
  }
}
