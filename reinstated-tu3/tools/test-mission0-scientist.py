"""Mission 0 (DataCore) left-behind scientist line: builds and runs the pure
policy tests (tests/mission0_scientist_test.cpp), then checks the wiring and
the language clips."""
from pathlib import Path
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/mission0-scientist'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
obj, exe = out / 'mission0_scientist_test.obj', out / 'mission0_scientist_test.exe'
subprocess.run([str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
                '-UNDEBUG', str(p / 'tests/mission0_scientist_test.cpp'), '-c', '-o', str(obj)], check=True)
subprocess.run([str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

src = p / 'src'
read = lambda name: (src / name).read_text()
m0 = read('mission0_scientist.cpp')
# TU3 addresses checked against StockTU3 generated code (see the file header).
for fact in ('kLevelRoot = 0x82D6BFF4, kLevel0Vtable = 0x820A1610',
             'kLiftField = 10088, kLiftVtable = 0x820C6DC0, kLiftType = 39, kLiftState = 1124',
             'kCoopField = 10172', 'kGroupField = 1392, kGroupVtable = 0x820A182C',
             'kParent = 92, kVoiceBank = 12704, kSci1Voice = 15',
             'kHealthGetter = 332;'):
    assert fact in m0, fact
# Living = the class's own health getter (as campaign_gore/coop_ally read
# characters) and not knocked out. The +992 byte of the AI health block read
# every living scientist as "not living" in the first in-game test.
health = m0[m0.index('float NativeHealth('):]
health = health[:health.index('\n}\n')]
assert 'ctx.r4.u64 = 0;' in health and 'REX_CALL_INDIRECT_FUNC(fn);' in health
assert 'if (fn < 0x82100000 || fn >= 0x82D00000) return NAN;' in health
assert 'm.info.alive = m.health > 0.f && !m.knocked;' in m0
assert '+ 992' not in m0 and '6352)' not in m0
# The old relative path and the unverified TU0 list offsets are gone.
assert '43180' not in m0 and '"mod_assets/mission0/scientist-elevator.wav"' not in m0
assert 'utils::RepoRoot() / relative' in m0
# Played only once playback actually started; settled before any later ride.
judge = m0[m0.index('void Judge('):]
judge = judge[:judge.index('\n}\n')]
assert judge.index('!voice.Play(SpeakerGains(ctx, base, speaker.position))') < judge.index('attempt.settled = true;\n  attempt.speaking = true;')
assert 'if (!Solo(base, session, level))' in judge
# A ride inside the intro or ending cinematic is never judged.
assert judge.index('pdz_surface::IntroCameraActive() || pdz_surface::EndingCameraActive()') < judge.index('const auto result = Decide(')
# Judged at the press: each lift start function runs the judge BEFORE its
# native call (the yell comes ahead of the lift's enemy alert), only for lift A
# at the start (state 1). A departure no start function saw is judged at once.
for fn, call in (('sub_825A0790', 'pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, ctx.r4.u32, "use");'),
                 ('sub_825A0700', 'pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, 0, "start A");'),
                 ('sub_825A0730', 'pdz_mission0::LiftStarting(ctx, base, ctx.r3.u32, 0, "start B");')):
    hook = m0[m0.index(f'REX_HOOK_RAW({fn}) {{'):]
    hook = hook[:hook.index('\n}')]
    assert hook.index(call) < hook.index(f'__imp__{fn}(ctx, base);'), fn
starting = m0[m0.index('void LiftStarting('):]
starting = starting[:starting.index('\n}\n')]
assert 'lift != LiftA(base, level) || !PressStartsRide(int(REX_LOAD_U32(lift + kLiftState)))' in starting
assert "if (attempt.settled ||" in starting and "Judge(ctx, base, session, level, lift, true);" in starting
assert 'if (!attempt.settled && !attempt.ride_judged && Departing(previous, state))' in m0
assert "Judge(ctx, base, session, level, lift, false);" in m0
assert "if (at_press && result.decision == Decision::kJoannaNotAboard) attempt.ride_judged = false;" in m0
assert 'if (RideOver(state)) attempt.ride_judged = false;' in m0
assert 'judge_at' not in m0 and 'kJudgeDelaySeconds' not in m0
# Knocked out = a knockout animation death_voice saw, never the state bit that
# DataCore's walking scientists carry (second in-game test: health 100 and the
# bit set on all four).
assert 'm.knocked = pdz_death_voice::KnockoutAnimationActive(base, m.actor);' in m0
assert 'KnockedOut(' not in m0
dv = read('death_voice.cpp')
active = dv[dv.index('bool KnockoutAnimationActive('):]
active = active[:active.index('\n}')]
assert '6272' not in active and 'id.knockoutAnimation&&!id.screamUsed' in active
observe = dv[dv.index('void ObserveKnockoutAnimation('):]
observe = observe[:observe.index('\n}')]
assert observe.index('if(!id.screamUsed)id.knockedOut=down;') < observe.index('id.knockoutAnimation=down&&!id.screamUsed;')
assert 'bool KnockoutAnimationActive(uint8_t*,uint32_t actor);' in read('death_voice.h')
# Pauses with the game; fails closed when the lift or group can't be read.
assert 'const bool pause = REX_LOAD_U8(session) != 0 || REXCVAR_GET(pdz_menu_mode);' in m0
assert 'if (!members || members > kMaxScientists || !Readable(entries, members * 8)) return false;' in m0

# Hooks: the entity tick after the native update, and both resets.
holsters = read('visible_holsters.cpp')
tick = holsters[holsters.index('REX_HOOK_RAW(sub_8251B718) {'):]
tick = tick[:tick.index('\n}')]
assert tick.index('__imp__sub_8251B718(ctx, base);') < tick.index('pdz_mission0::Tick(ctx,base);')
surface = read('surface_runtime.cpp')
ended = surface[surface.index('REX_HOOK_RAW(sub_8261B6B0){'):]
ended = ended[:ended.index('\n}')]
assert ended.index('__imp__sub_8261B6B0(ctx,base);') < ended.index('pdz_mission0::Reset();')
rules = read('campaign_rules.cpp')
load = rules[rules.index('REX_HOOK_RAW(sub_8214D888) {'):]
load = load[:load.index('\n}')]
assert 'pdz_mission0::Reset();' in load
# The disconnected earlier attempt is retired.
assert not (src / 'mission0_dialogue.inl').exists() and not (src / 'mission0_dialogue.h').exists()

# Clips: every dub language, the English one the earlier work shipped.
assets = p / 'mod_assets/mission0'
legacy = (assets / 'scientist-elevator.wav').read_bytes()
assert (assets / 'english/scientist-elevator.wav').read_bytes() == legacy
for language in ('english', 'german', 'japanese', 'latam', 'spanish', 'french', 'italian'):
    clip = assets / language / 'scientist-elevator.wav'
    export = r / f'exports/all-audio-wav/{language}/Voices/sci1_gen_s/sci1_gen_s__0318.wav'
    assert clip.read_bytes() == export.read_bytes(), language
    assert clip.read_bytes()[:4] == b'RIFF' and clip.read_bytes()[8:12] == b'WAVE', language
print('Mission 0 scientist line: policy, wiring and clips checked.')
