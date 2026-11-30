"""Self-shot in first person and the "Intrusive Thoughts Wins Again" achievement
that unlocks Invisibility, wired like the dance floor achievement
(Invincibility). Builds and runs the pure tests, then checks the wiring."""
from pathlib import Path
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/self-shot'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
flags = ['-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt', '-UNDEBUG', '-I' + str(p / 'src')]
link = ['-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt', '-Xlinker', '/DEFAULTLIB:msvcrt',
        '-Xlinker', '/DEFAULTLIB:msvcprt', '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime']
for name, source in (('mission_summary_test', p / 'tests/mission_summary_test.cpp'),
                     ('dance_reward_progress_test', r / 'tools/test-dance-reward-progress.cpp')):
    obj, exe = out / (name + '.obj'), out / (name + '.exe')
    subprocess.run([str(compiler), *flags, str(source), '-c', '-o', str(obj)], check=True)
    subprocess.run([str(compiler), str(obj), *link, '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True, cwd=r)

src = p / 'src'
read = lambda name: (src / name).read_text()
shot = read('self_shot.cpp'); header = read('self_shot.h')
# The achievement, registered at startup like pdz_dance::Register.
assert 'inline constexpr uint32_t Achievement = 0x10051;' in header
assert 'info.label = "Intrusive Thoughts Wins Again";' in shot
assert 'void Award() { rex::system::UnlockAchievement(Achievement); }' in shot
assert 'bool Unlocked() { return rex::system::IsAchievementUnlocked(Achievement); }' in shot
app = read('perfectdarkzerorecomp_app.h')
assert app.index('pdz_dance::Register();') < app.index('pdz_self_shot::Register();')
assert 'pdz_self_shot::reward_progress.Configure(paths.user_data_root);' in app
# Invisibility is locked until the achievement, in the menu and in the effect.
classic = read('pd_menu_classic.h')
assert 'if(pdz_self_shot::Unlocked()){PD_BOOL("Invisibility",pdz_invisibility);}' in classic
assert 'else Text("Invisibility - unlock Intrusive Thoughts Wins Again");' in classic
assert classic.count('PD_BOOL("Invisibility",pdz_invisibility)') == 1
assert 'REXCVAR_GET(pdz_invisibility)&&pdz_self_shot::Unlocked()&&' in read('weapon_rules.cpp')
# Popup, mission-end notice (with its own receipt) and Unlocks page.
assert 'event.achievement.id==pdz_self_shot::Achievement' in read('achievement_popup.h')
overlay = read('pd_menu_overlay.h')
assert 'if(s.self_shot_reward_time)classic_.Text("New Cheat Available: Invisibility",tint);' in overlay
assert 'pdz_self_shot::reward_progress.Acknowledge(result.self_shot_reward_time)' in overlay
assert 'classic_.Text(pdz_self_shot::Unlocked()?"Unlocked: Intrusive Thoughts Wins Again":"Locked");' in overlay
assert 'Complete the campaign once.' not in overlay
campaign = read('native_campaign.cpp')
assert 'kernel->achievements().GetUnlockTime(pdz_self_shot::Achievement)' in campaign
assert 'if(pdz_self_shot::reward_progress.Pending(unlocked))s.self_shot_reward_time=unlocked;' in campaign
assert '"self-shot-reward-announced-v1.txt"' in read('self_shot_reward.h')
# self_shot.h stays free of <windows.h> (dance_reward_progress.h): its min/max
# macros broke nightclub headers; only the receipt header pulls it in.
assert 'dance_reward_progress.h"' not in header.replace('(nightclub_dance.h, dance_reward_progress.h)', '')
for user in ('perfectdarkzerorecomp_app.h', 'native_campaign.cpp', 'pd_menu_overlay.h'):
    assert '#include "self_shot_reward.h"' in read(user), user

# The shot itself stays native: her own gun trace (sub_8223FC00) gets the
# native "may hit the shooter" flag only when armed, her hit test may only
# report legs, and the bullet hit refuses any other self region.
noise = read('nightclub_suppressed_noise.inl')
trace = noise[noise.index('REX_HOOK_RAW(sub_8223FC00) {'):]
trace = trace[:trace.index('\n}')]
assert trace.index('pdz_population::ClubShot shot(') < trace.index('const pdz_self_shot::Arm selfShot(ctx,base);') < \
       trace.index('__imp__sub_8223FC00(ctx,base);')
for condition in ('if (!REXCVAR_GET(pdz_self_shot) || !REXCVAR_GET(pdz_first_person_body)) return 0;',
                  "if ((flags & ~8u) != 0 || ctx.r8.u32 == 1 || ctx.r9.u32 != 0) return 0;",
                  'if (!Readable(session, 44) || REX_LOAD_U32(session + 40) != 0) return 0;',
                  'if (!player || ctx.r3.u32 != player || !Readable(player, 6568)) return 0;',
                  'if (!pdz_fp_body::BodyVisible()) return 0;',
                  'if (!(length > 1.f) || !(dy / length < kSteepestAim)) return 0;',
                  'constexpr uint32_t kGunCallers[] = {0x825AAEE4, 0x8224444C, 0x8224DA48, 0x8224E110, 0x822558AC};',
                  'ctx.r7.u64 = ctx.r7.u32 | kHitShooter;', 'Arm::~Arm() { g_armed = previous_; }'):
    assert condition in shot, condition
# The DK Mode hit-area scope (dk_mode.cpp) opens the hook, then her legs-only test.
assert 'REX_HOOK_RAW(sub_82544D88) {\n  // DK Mode' in shot
assert 'const pdz_dk_mode::HitTest dkHit(base, ctx.r3.u32);\n  if (!g_armed || ctx.r3.u32 != g_armed) {' in shot
assert 'if (!LegRegion(region)) ctx.r3.u64 = 0;' in shot
assert 'ctx.r3.u64 = LegRegion(next) && !LegRegion(current) ? 1 : 0;' in shot
assert 'bool LegRegion(int32_t region) { return region >= 14 && region <= 19; }' in shot
gore = read('campaign_gore.cpp')
hit = gore[gore.index('REX_HOOK_RAW(sub_82549040){'):]
hit = hit[:hit.index('\n}')]
assert hit.index('if(pdz_self_shot::RefuseHit(base,ctx.r3.u32,ctx.r5.u32,ctx.r6.u32)){ctx.r3.u64=1;return;}') < \
       hit.index('WeaponGoreHit(ctx,base,false);')
assert 'if (!g_armed || victim != g_armed || shooter != g_armed) return false;' in shot
body = read('first_person_body.cpp')
assert 'bool BodyVisible() {' in body and 'tick - slot.tick.load(std::memory_order_relaxed) <= kStaleTicks) return true;' in body
print('Self-shot achievement, Invisibility unlock and leg-only self hit wired.')
