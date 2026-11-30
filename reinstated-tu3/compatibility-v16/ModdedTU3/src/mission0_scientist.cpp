// Mission 0 (DataCore): a scientist yells when Joanna rides lift A away and
// leaves every living scientist behind (decisions in mission0_scientist_policy.h).
// The ride is judged when she presses A on the lift at the start, before the
// game's own handler runs, so the yell comes ahead of the enemy alert that the
// lift sets off (user, 29 Nov 2026: "it should trigger before the line
// alerting I'm on the north elevator ... immediately when I press A on the
// elevator and no scientists are on it"). A departure no hooked start function
// saw is judged at once as a fallback.
//
// TU3 facts used here (StockTU3 generated code, checked 29 Nov 2026):
// - Level object [[[0x82D6BFF4]+728]+116]; DataCore's has vtable 0x820A1610.
// - Lift A: [level+10088], vtable 0x820C6DC0, type [lift+12] == 39; its state
//   word is lift+1124 (sub_825A0350; states in the policy header).
// - An actor standing on the lift has it as parent: [actor+92] == lift.
// - Scientists: the group embedded at level+1392 (vtable 0x820A182C), count
//   [group+4], member i at [[group+44]+8*i+4] (sub_822F5410), type 33.
// - Living: health above 0 from the actor's own class getter, vtable +332 with
//   r4 = 0 (as campaign_gore.cpp and coop_ally.cpp read characters; AI
//   characters keep it at [[actor+6352]+980] through sub_8252D658, players at
//   [[actor+6560]+980]). Not knocked out: a knockout animation death_voice
//   saw the AI play (pdz_death_voice::KnockoutAnimationActive). Two flags
//   that looked like "dead" and "knocked out" are set on DataCore's living,
//   walking scientists, so neither is used: the byte [[actor+6352]+992]
//   (sub_8252CD98/sub_8252CDB8; first in-game test 13:52) and state 6272
//   bit 23 (pdz_death_voice::KnockedOut's fallback, which also mutes native
//   speech in sub_8262AE38/sub_8262AF60; second test 14:09 logged health 100
//   and the bit for all four).
// - Voice bank [actor+12704]: 15 Scientist 1, 16 Scientist 2.
// - Solo campaign: [0x82D6BFD8]+40 == 0 and no co-op partner at [level+10172].
// - Joanna: [[0x82E36228]+964], position +48.
// The clip is the file the earlier Mission 0 work chose: Scientist 1's generic
// bank, track 318 (cue 79, shot_by_friend_team). It plays on its own SDL
// stream because the native cue picks one of its variations at random.
#include "mission0_scientist.h"
#include "mission0_scientist_policy.h"
#include "death_voice.h"
#include "game_cvars.h"
#include "mousehook.h"
#include "surface_runtime.h"
#include "utils.h"
#include "generated/default/pdzstocktu3_init.h"
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace {
using namespace mission0_policy;
using Clock = std::chrono::steady_clock;
using Vec = std::array<float, 3>;

constexpr uint32_t kLevelRoot = 0x82D6BFF4, kLevel0Vtable = 0x820A1610;
constexpr uint32_t kLiftField = 10088, kLiftVtable = 0x820C6DC0, kLiftType = 39, kLiftState = 1124;
constexpr uint32_t kCoopField = 10172;
constexpr uint32_t kGroupField = 1392, kGroupVtable = 0x820A182C;
constexpr uint32_t kMaxScientists = 8;
constexpr uint32_t kCharacterType = 33;
constexpr uint32_t kParent = 92, kVoiceBank = 12704, kSci1Voice = 15;
constexpr uint32_t kHealthGetter = 332;  // vtable slot, f1 = health (r4 = 0)
constexpr uint32_t kLocalPlayer = 0x82E36228, kSession = 0x82D6BFD8, kCamera = 0x82D69048;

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
float LoadFloat(uint8_t* base, uint32_t address) { return std::bit_cast<float>(REX_LOAD_U32(address)); }
Vec LoadVec(uint8_t* base, uint32_t address) {
  return {LoadFloat(base, address), LoadFloat(base, address + 4), LoadFloat(base, address + 8)};
}
bool Finite(const Vec& v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }
float Distance2(const Vec& a, const Vec& b) {
  float sum = 0.f;
  for (unsigned k = 0; k < 3; ++k) sum += (a[k] - b[k]) * (a[k] - b[k]);
  return sum;
}

uint32_t MissionLevel(uint8_t* base) {
  const auto root = REX_LOAD_U32(kLevelRoot);
  if (!Readable(root, 732)) return 0;
  const auto game = REX_LOAD_U32(root + 728);
  if (!Readable(game, 120)) return 0;
  const auto level = REX_LOAD_U32(game + 116);
  if (!Readable(level, kCoopField + 4) || REX_LOAD_U32(level) != kLevel0Vtable) return 0;
  return level;
}
uint32_t LiftA(uint8_t* base, uint32_t level) {
  const auto lift = REX_LOAD_U32(level + kLiftField);
  if (!Readable(lift, kLiftState + 4) || REX_LOAD_U32(lift) != kLiftVtable ||
      REX_LOAD_U32(lift + 12) != kLiftType) return 0;
  return lift;
}
uint32_t Joanna(uint8_t* base) {
  const auto local = REX_LOAD_U32(kLocalPlayer);
  if (!Readable(local, 968)) return 0;
  const auto player = REX_LOAD_U32(local + 964);
  return Readable(player, kParent + 4) ? player : 0;
}
bool Solo(uint8_t* base, uint32_t session, uint32_t level) {
  return REX_LOAD_U32(session + 40) == 0 && REX_LOAD_U32(level + kCoopField) == 0;
}

// The actor's health through its class's own getter. NaN when the getter
// can't be called safely (then the scientist counts as not living).
float NativeHealth(PPCContext ctx, uint8_t* base, uint32_t actor) {
  if (!Readable(actor, 4)) return NAN;
  const auto table = REX_LOAD_U32(actor);
  if (!Readable(table, kHealthGetter + 4)) return NAN;
  const auto fn = REX_LOAD_U32(table + kHealthGetter);
  if (fn < 0x82100000 || fn >= 0x82D00000) return NAN;
  if (ctx.r1.u32 < 4096 || !Readable(ctx.r1.u32 - 2048, 2048)) return NAN;
  ctx.r1.u32 -= 2048;
  ctx.r3.u64 = actor;
  ctx.r4.u64 = 0;
  REX_CALL_INDIRECT_FUNC(fn);
  return float(ctx.f1.f64);
}

struct Member {
  uint32_t actor = 0, voice = 0;
  float health = NAN;
  bool knocked = false;
  Vec position{};
  Scientist info{};
};
// The level's scientist group. False (fail closed) when it can't be read.
bool ReadScientists(PPCContext& ctx, uint8_t* base, uint32_t level, uint32_t lift, const Vec& joanna,
                    std::array<Member, kMaxScientists>& out, uint32_t& count) {
  const uint32_t group = level + kGroupField;
  count = 0;
  if (REX_LOAD_U32(group) != kGroupVtable) return false;
  const auto members = REX_LOAD_U32(group + 4), entries = REX_LOAD_U32(group + 44);
  if (!members || members > kMaxScientists || !Readable(entries, members * 8)) return false;
  for (uint32_t i = 0; i < members; ++i) {
    Member m;
    m.actor = REX_LOAD_U32(entries + i * 8 + 4);
    m.info.distance2 = NAN;
    if (m.actor && Readable(m.actor, kVoiceBank + 4) && REX_LOAD_U32(m.actor + 12) == kCharacterType) {
      m.health = NativeHealth(ctx, base, m.actor);
      m.knocked = pdz_death_voice::KnockoutAnimationActive(base, m.actor);
      m.info.alive = m.health > 0.f && !m.knocked;  // NaN: not living
      m.info.aboard = REX_LOAD_U32(m.actor + kParent) == lift;
      m.voice = REX_LOAD_U32(m.actor + kVoiceBank);
      m.info.sci1 = m.voice == kSci1Voice;
      m.position = LoadVec(base, m.actor + 48);
      if (Finite(m.position)) m.info.distance2 = Distance2(m.position, joanna);
    }
    out[i] = m;
  }
  count = members;
  return true;
}

// One mono clip, mixed to stereo on its own playback stream.
class Voice {
 public:
  // At exit the callback must stop before this object goes. SDL_Quit, when it
  // already ran, destroyed the stream itself.
  ~Voice() {
    if (stream_ && SDL_WasInit(SDL_INIT_AUDIO)) SDL_DestroyAudioStream(stream_);
  }
  // Decodes the clip for `dub` (file I/O: when arming and on a language change).
  bool Load(int dub) {
    if (dub == language_) return true;
    std::vector<float> samples;
    std::string used;
    for (const auto& relative : ClipPaths(dub)) {
      const auto path = utils::RepoRoot() / relative;
      std::error_code error;
      if (!std::filesystem::exists(path, error)) continue;
      const auto utf8 = path.u8string();
      SDL_AudioSpec spec{};
      Uint8* bytes = nullptr;
      Uint32 size = 0;
      if (!SDL_LoadWAV(reinterpret_cast<const char*>(utf8.c_str()), &spec, &bytes, &size)) {
        REXLOG_ERROR("Mission 0 scientist line: load failed: {}: {}", path.string(), SDL_GetError());
        continue;
      }
      const SDL_AudioSpec mono{SDL_AUDIO_F32, 1, 48000};
      Uint8* converted = nullptr;
      int count = 0;
      if (size < 16u * 1024 * 1024 &&
          SDL_ConvertAudioSamples(&spec, bytes, int(size), &mono, &converted, &count) && count > 0) {
        samples.resize(size_t(count) / sizeof(float));
        std::memcpy(samples.data(), converted, samples.size() * sizeof(float));
      } else {
        REXLOG_ERROR("Mission 0 scientist line: convert failed: {}: {}", path.string(), SDL_GetError());
      }
      SDL_free(converted);
      SDL_free(bytes);
      if (!samples.empty()) { used = path.string(); break; }
    }
    if (samples.empty()) {
      REXLOG_ERROR("Mission 0 scientist line: no clip for language {}", LanguageFolder(dub));
      language_ = -1;
      return false;
    }
    const double seconds = double(samples.size()) / 48000.0;
    {
      std::lock_guard lock(mutex_);
      clip_.swap(samples);
      cursor_ = 0;
      playing_ = false;
    }
    language_ = dub;
    REXLOG_INFO("Mission 0 scientist line: clip {} ({:.2f} s)", used, seconds);
    return true;
  }
  bool Open() {
    {
      std::lock_guard lock(mutex_);
      if (stream_) return true;
    }
    if (!initialized_) initialized_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (!initialized_) {
      REXLOG_ERROR("Mission 0 scientist line: audio init failed: {}", SDL_GetError());
      return false;
    }
    const SDL_AudioSpec stereo{SDL_AUDIO_F32, 2, 48000};
    auto* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &stereo, Callback, this);
    if (stream && !SDL_ResumeAudioStreamDevice(stream)) {
      SDL_DestroyAudioStream(stream);
      stream = nullptr;
    }
    if (!stream) {
      REXLOG_ERROR("Mission 0 scientist line: playback stream failed: {}", SDL_GetError());
      return false;
    }
    std::lock_guard lock(mutex_);
    stream_ = stream;
    return true;
  }
  // Any thread. The stream is destroyed outside the lock its callback takes.
  void Close() {
    SDL_AudioStream* stream = nullptr;
    {
      std::lock_guard lock(mutex_);
      std::swap(stream, stream_);
      playing_ = false;
      cursor_ = 0;
    }
    if (stream) SDL_DestroyAudioStream(stream);
  }
  bool Play(const std::array<float, 2>& gains) {
    std::lock_guard lock(mutex_);
    if (!stream_ || clip_.empty()) return false;
    cursor_ = 0;
    left_ = gains[0];
    right_ = gains[1];
    playing_ = true;
    return true;
  }
  void SetGains(const std::array<float, 2>& gains) {
    std::lock_guard lock(mutex_);
    left_ = gains[0];
    right_ = gains[1];
  }
  bool Playing() {
    std::lock_guard lock(mutex_);
    return playing_;
  }
  void Stop() {
    std::lock_guard lock(mutex_);
    playing_ = false;
    cursor_ = 0;
  }
  void Pause(bool pause) { paused_.store(pause, std::memory_order_relaxed); }

 private:
  static void SDLCALL Callback(void* userdata, SDL_AudioStream* stream, int additional, int) {
    auto& self = *static_cast<Voice*>(userdata);
    std::array<float, 1024> pcm{};
    while (additional >= int(2 * sizeof(float))) {
      const int frames = std::min(additional / int(2 * sizeof(float)), 512);
      pcm.fill(0.f);
      {
        std::lock_guard lock(self.mutex_);
        if (self.playing_ && !self.paused_.load(std::memory_order_relaxed)) {
          for (int i = 0; i < frames && self.cursor_ < self.clip_.size(); ++i) {
            const float v = self.clip_[self.cursor_++];
            pcm[i * 2] = std::clamp(v * self.left_, -.98f, .98f);
            pcm[i * 2 + 1] = std::clamp(v * self.right_, -.98f, .98f);
          }
          if (self.cursor_ >= self.clip_.size()) self.playing_ = false;
        }
      }
      const int bytes = frames * 2 * int(sizeof(float));
      if (!SDL_PutAudioStreamData(stream, pcm.data(), bytes)) break;
      additional -= bytes;
    }
  }

  std::mutex mutex_;
  std::vector<float> clip_;  // mono, 48 kHz
  size_t cursor_ = 0;
  bool playing_ = false;
  float left_ = 0.f, right_ = 0.f;
  std::atomic<bool> paused_{false};
  SDL_AudioStream* stream_ = nullptr;
  bool initialized_ = false;  // update thread only
  int language_ = -1;         // update thread only
} voice;

// One mission attempt, update thread only.
struct Attempt {
  uint32_t level = 0, lift = 0;
  int lift_state = -1;
  bool settled = false;      // the attempt's one opportunity is used
  bool ride_judged = false;  // this ride from the start was judged (press or departure)
  bool speaking = false;
  uint32_t speaker = 0;
  Vec speaker_position{};
} attempt;
std::atomic<bool> reset_requested{false};
Clock::time_point next_tick{};

int DubLanguage() { return std::clamp(int(REXCVAR_GET(pdz_dub_language)), 0, 6); }

// The game's voice volume (channel 13), as the death voices read it.
float VoiceVolume(PPCContext& ctx, uint8_t* base) {
  auto call = ctx;
  if (call.r1.u32 < 512 || !Readable(call.r1.u32 - 512, 512)) return 1.f;
  call.r1.u32 -= 512;
  call.r3.u64 = 13;
  call.r4.u64 = REX_LOAD_U8(0x82E67C48 + 13 * 32 + 28);
  sub_821FC158(call, base);
  return std::clamp(float(call.r3.u32) / 255.f, 0.f, 1.f);
}
std::array<float, 2> SpeakerGains(PPCContext& ctx, uint8_t* base, const Vec& position) {
  const float volume = VoiceVolume(ctx, base);
  const auto camera = REX_LOAD_U32(kCamera);
  if (!Readable(camera, 64)) return Gains(volume, 0.f, 0.f);
  const auto view = REX_LOAD_U32(camera + 60);
  if (!Readable(view, 240)) return Gains(volume, 0.f, 0.f);
  const auto eye = LoadVec(base, view + 224), right = LoadVec(base, view + 176);
  if (!Finite(eye) || !Finite(right)) return Gains(volume, 0.f, 0.f);
  float side = 0.f;
  for (unsigned k = 0; k < 3; ++k) side += (position[k] - eye[k]) * right[k];
  return Gains(volume, Distance2(position, eye), side);
}

void Arm(uint8_t* base, uint32_t level) {
  voice.Stop();
  attempt = {};
  attempt.level = level;
  const bool clip = voice.Load(DubLanguage());
  const bool stream = clip && voice.Open();
  const auto lift = LiftA(base, level);
  const Vec at = lift ? LoadVec(base, lift + 48) : Vec{};
  REXLOG_INFO("Mission 0 scientist line armed: level {:08X}, lift A {:08X} state {} at ({:.0f}, {:.0f}, {:.0f}), audio {}",
              level, lift, lift ? int(REX_LOAD_U32(lift + kLiftState)) : -1, at[0], at[1], at[2],
              stream ? "ready" : "unavailable");
}

// `at_press`: a lift start function, before the native call; otherwise the
// fallback, the first sample after the lift left the start.
void Judge(PPCContext& ctx, uint8_t* base, uint32_t session, uint32_t level, uint32_t lift, bool at_press) {
  const char* moment = at_press ? "press" : "departure";
  attempt.ride_judged = true;
  if (!Solo(base, session, level)) {
    REXLOG_INFO("Mission 0 scientist line: off outside solo campaign");
    attempt.settled = true;
    return;
  }
  if (pdz_surface::IntroCameraActive() || pdz_surface::EndingCameraActive()) {
    REXLOG_INFO("Mission 0 scientist line: ride not judged, cinematic camera active");
    return;
  }
  const auto joanna = Joanna(base);
  const Vec at = joanna ? LoadVec(base, joanna + 48) : Vec{NAN, NAN, NAN};
  if (!joanna || !Finite(at)) {
    REXLOG_INFO("Mission 0 scientist line: ride not judged, local player unreadable");
    return;
  }
  const bool aboard = REX_LOAD_U32(joanna + kParent) == lift;
  std::array<Member, kMaxScientists> members{};
  uint32_t count = 0;
  if (!ReadScientists(ctx, base, level, lift, at, members, count)) {
    REXLOG_INFO("Mission 0 scientist line: ride not judged, scientist group unreadable");
    return;
  }
  std::array<Scientist, kMaxScientists> info{};
  std::string detail;
  for (uint32_t i = 0; i < count; ++i) {
    info[i] = members[i].info;
    char text[128];
    std::snprintf(text, sizeof(text), " [%08X %s (health %.1f%s)%s voice %u %.1f m]", members[i].actor,
                  members[i].info.alive ? "living" : "not living", members[i].health,
                  members[i].knocked ? ", knocked out" : "", members[i].info.aboard ? " aboard" : "",
                  members[i].voice, std::sqrt(members[i].info.distance2) / 100.f);
    detail += text;
  }
  const auto result = Decide(aboard, info.data(), count);
  REXLOG_INFO("Mission 0 scientist line: ride judged at the {}: {} (Joanna aboard {}){}", moment,
              Name(result.decision), aboard, detail);
  if (result.decision != Decision::kSpeak) {
    if (Settles(result.decision)) attempt.settled = true;
    // Before the lift moves she may not be linked to it yet: the departure
    // then judges this same ride (a later yell beats none).
    if (at_press && result.decision == Decision::kJoannaNotAboard) attempt.ride_judged = false;
    return;
  }
  const auto& speaker = members[size_t(result.speaker)];
  if (!voice.Load(DubLanguage()) || !voice.Open() || !voice.Play(SpeakerGains(ctx, base, speaker.position))) {
    REXLOG_ERROR("Mission 0 scientist line: playback failed for {:08X}; the next ride can try again", speaker.actor);
    return;
  }
  attempt.settled = true;
  attempt.speaking = true;
  attempt.speaker = speaker.actor;
  attempt.speaker_position = speaker.position;
  REXLOG_INFO("Mission 0 scientist line: {:08X} (voice {}) yells, {:.1f} m away, language {}", speaker.actor,
              speaker.voice, std::sqrt(speaker.info.distance2) / 100.f, LanguageFolder(DubLanguage()));
}

// The line follows its speaker in the stereo field until it ends.
void Follow(PPCContext& ctx, uint8_t* base) {
  if (!voice.Playing()) {
    attempt.speaking = false;
    REXLOG_INFO("Mission 0 scientist line: finished");
    return;
  }
  if (Readable(attempt.speaker, 60)) {
    const auto position = LoadVec(base, attempt.speaker + 48);
    if (Finite(position)) attempt.speaker_position = position;
  }
  voice.SetGains(SpeakerGains(ctx, base, attempt.speaker_position));
}
}  // namespace

namespace pdz_mission0 {
void Tick(PPCContext& ctx, uint8_t* base) {
  if (!pdz_input::Supported()) return;
  const auto now = Clock::now();
  if (now < next_tick) return;
  next_tick = now + std::chrono::milliseconds(50);
  if (reset_requested.exchange(false) && attempt.level) {
    REXLOG_INFO("Mission 0 scientist line: reset");
    attempt = {};
  }
  const auto level = MissionLevel(base);
  if (!level) {
    if (attempt.level) REXLOG_INFO("Mission 0 scientist line: disarmed");
    attempt = {};
    voice.Close();
    return;
  }
  if (level != attempt.level) Arm(base, level);
  const auto session = REX_LOAD_U32(kSession);
  if (!Readable(session, 44)) return;
  const bool pause = REX_LOAD_U8(session) != 0 || REXCVAR_GET(pdz_menu_mode);
  voice.Pause(pause);
  if (pause) return;

  const auto lift = LiftA(base, level);
  if (!lift) {  // fail closed: no departure from an unreadable lift
    attempt.lift = 0;
    attempt.lift_state = -1;
  } else {
    if (lift != attempt.lift) {
      attempt.lift = lift;
      attempt.lift_state = -1;
    }
    const int state = int(REX_LOAD_U32(lift + kLiftState));
    const int previous = attempt.lift_state;
    attempt.lift_state = state;
    if (previous != state && previous >= 0)
      REXLOG_INFO("Mission 0 lift A state {} -> {}", previous, state);
    if (RideOver(state)) attempt.ride_judged = false;
    // Fallback: a ride from the start that no hooked start function judged.
    if (!attempt.settled && !attempt.ride_judged && Departing(previous, state))
      Judge(ctx, base, session, level, lift, false);
  }
  if (attempt.speaking) Follow(ctx, base);
}

// A lift start function, before its native call: pressing A on lift A at the
// start (state 1) judges the ride right away, so the yell starts at the press,
// ahead of the level's reaction to the lift (the enemy alert).
void LiftStarting(PPCContext& ctx, uint8_t* base, uint32_t lift, uint32_t activator, const char* path) {
  if (!pdz_input::Supported()) return;
  const auto level = MissionLevel(base);
  if (!level) return;
  if (level != attempt.level) Arm(base, level);
  if (attempt.settled || lift != LiftA(base, level) || !PressStartsRide(int(REX_LOAD_U32(lift + kLiftState))))
    return;
  const auto session = REX_LOAD_U32(kSession);
  if (!Readable(session, 44) || REX_LOAD_U8(session) != 0) return;
  const auto joanna = Joanna(base);
  REXLOG_INFO("Mission 0 lift A started from the start ({}; activator {:08X}{})", path, activator,
              activator && activator == joanna ? ", Joanna" : "");
  Judge(ctx, base, session, level, lift, true);
}

void Reset() {
  voice.Stop();
  reset_requested.store(true);
}
}  // namespace pdz_mission0

// Lift start functions (r3 the lift). sub_825A0790 is the use handler that
// pressing A on a lift calls (r4 the activator): state 0 -> 5 or 1 -> 7, then
// the door, then a lift event (sub_825178B0, type 3). sub_825A0700 and
// sub_825A0730 turn 1 into 7 without an activator.
REX_EXTERN(__imp__sub_825A0790);
REX_HOOK_RAW(sub_825A0790) {
  pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, ctx.r4.u32, "use");
  __imp__sub_825A0790(ctx, base);
}
REX_EXTERN(__imp__sub_825A0700);
REX_HOOK_RAW(sub_825A0700) {
  pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, 0, "start A");
  __imp__sub_825A0700(ctx, base);
}
REX_EXTERN(__imp__sub_825A0730);
REX_HOOK_RAW(sub_825A0730) {
  pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, 0, "start B");
  __imp__sub_825A0730(ctx, base);
}
