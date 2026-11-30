"""DK Mode cheat: big heads, long arms and large guns drawn per model draw,
unlocked by the "DK Mode" achievement (miss three headshots while aiming at
maximum zoom). Builds and runs tests/dk_mode_test.cpp, then checks the wiring."""
from pathlib import Path
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/dk-mode'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
obj, exe = out / 'dk_mode_test.obj', out / 'dk_mode_test.exe'
subprocess.run([str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
                '-UNDEBUG', str(p / 'tests/dk_mode_test.cpp'), '-c', '-o', str(obj)], check=True)
subprocess.run([str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

src = p / 'src'
read = lambda name: (src / name).read_text()
def body(text, start):
    part = text[text.index(start):]
    return part[:part.index('\n}')]

dk = read('dk_mode.cpp')
header = read('dk_mode.h')
assert 'inline constexpr uint32_t Achievement = 0x10052;' in header
for other in ('nightclub_dance.h', 'self_shot.h'):
    assert 'Achievement = 0x10052' not in read(other)
assert 'info.label = "DK Mode";' in dk
assert 'info.unachieved_description = "Miss three headshots while aiming at maximum zoom.";' in dk

# Draw order: DK first (restored last), then gore, first-person body, view model.
gore = read('campaign_gore.cpp')
render = body(gore, 'void pdz_gore::RenderModel(')
order = ['pdz_dk_mode::Draw dkMode(base,model,ctx.r3.u32,ctx.r6.u32);', 'HeadPalette heads(',
         'pdz_fp_body::Draw firstPerson(', 'pdz_view_model::Draw viewModel(', '__imp__sub_82711538(ctx,base);']
assert [render.index(x) for x in order] == sorted(render.index(x) for x in order)
draw = body(dk, 'Draw::Draw(uint8_t* base, uint32_t model, uint32_t graph, uint32_t frameState)')
# Characters: humanoid rigs only, never her own models in her own first-person view.
assert 'if (const Rig* rig = RigOf(base, definition, g_render_rigs)) {' in draw
assert 'if (OwnFirstPerson(base, model, frame, frameState)) return;' in draw
assert 'const bool current = Edit(rig->s, rig->layout, skin.data());' in draw
assert 'const bool previous = Edit(rig->s, rig->layout, skin.data() + count);' in draw
# Guns: only a weapon object's own models, scaled with the holder's hands.
assert 'REX_LOAD_U32(weapon) != kWeaponVtable' in draw and 'ours |= REX_LOAD_U32(weapon + field) == model;' in draw
assert 'const Mat4 large = GunWorld(gun, ToWorld(chest, world));' in draw
assert 'std::memcpy(base_ + address_, saved_.data(), saved_.size());' in dk
assert 'constexpr uint32_t kWeaponModels[] = {72, 1236, 1240};' in dk  # never the first-person gun (+1080)

# Unlock: the shot scope before the self-shot Arm, the hit note before the
# self-shot refusal, the stop point, the enemy list and resets.
noise = read('nightclub_suppressed_noise.inl')
trace = body(noise, 'REX_HOOK_RAW(sub_8223FC00) {')
assert trace.index('const pdz_dk_mode::Shot dkShot(ctx,base);') < trace.index('const pdz_self_shot::Arm selfShot(ctx,base);') < trace.index('__imp__sub_8223FC00(ctx,base);')
hit = body(gore, 'REX_HOOK_RAW(sub_82549040){')
assert hit.index('pdz_dk_mode::NoteHit(base,ctx.r3.u32,ctx.r5.u32,ctx.r6.u32);') < hit.index('pdz_self_shot::RefuseHit(')
for fn in ('sub_825B74B8', 'sub_8223E398'):
    hook = body(dk, f'REX_HOOK_RAW({fn}) {{')
    assert f'__imp__{fn}(ctx, base);' in hook, fn
shot = body(dk, 'Shot::Shot(PPCContext& ctx, uint8_t* base)')
assert 'for (const uint32_t caller : kGunCallers) gun |= uint32_t(ctx.lr) == caller;' in shot
assert 'const bool at_max = AtMaximumZoom(target, current, maximum, timer);' in shot
assert 'REX_LOAD_U32(session + 40) != 0' in shot
judge = dk[dk.index('Shot::~Shot()'):]
judge = judge[:judge.index('\n}\n')]
assert 'if (shot.head_hit) return;' in judge and 'NearHead(shot.origin, shot.direction, travelled, head)' in judge
assert 'if (g_misses >= kMissesNeeded && !Unlocked()) {' in judge
# Hit areas: while a character's bullet hit test is open (sub_82544D88), the
# shape test of its models (sub_82522AD0) runs once per enlarged part with the
# ray taken back through the part's edit (Havok shapes take no scale), and the
# entity tree keeps characters whose enlarged parts the ray may reach. Never the
# local player's, and only for the bullet's own collector and filter.
hit_test = body(read('self_shot.cpp'), 'REX_HOOK_RAW(sub_82544D88) {')
assert hit_test.index('const pdz_dk_mode::HitTest dkHit(base, ctx.r3.u32);') < hit_test.index('__imp__sub_82544D88(ctx, base);')
assert 'return (type == 33 || type == 42) && entity != LocalPlayer(base);' in dk
scope = body(dk, 'HitTest::HitTest(uint8_t* base, uint32_t character)')
assert 'if (Enabled() && Readable(character, 4108) && EnlargedCharacter(base, character)) g_hit_character = character;' in scope
assert 'HitTest::~HitTest() { g_hit_character = previous_; }' in dk
assert 'kBulletCollector = 0x820973B0, kBulletFilter = 0x8223EA98, kBulletTest = 0x8223EC50;' in dk
test = body(dk, 'bool EnlargedTest(PPCContext& ctx, uint8_t* base) {')
for condition in ('if (!character) return false;', 'REX_LOAD_U32(collector) != kBulletCollector',
                  'REX_LOAD_U32(collector + 4) != character', 'if ((model != body && model != head) ||',
                  'const Rig* rig = RigOf(base, definition, g_sim_rigs);',
                  'if (!PartEdits(rig->s, rig->layout, skin.data(), edits)) return false;',
                  'PartsToTest(edits, pdz_gore::RemovedParts(base, body));'):
    assert condition in test, condition
# Each pass is closed right after its native test; the last native test runs
# with none. The skin matrices are only touched for box shapes, and restored.
order = ['TraceParts(', 'g_shape_pass = {rig, &parts, pass, head_model,', 'NativeTest(ctx, base, model, ray, ray + 16, collector);',
         'g_shape_pass = {};', 'const bool native_hit = NativeTest(',
         'std::memcpy(base + record, result.data(), kRecordBytes);', 'ctx.r3.u64 = any ? 1 : 0;']
assert [test.index(x) for x in order] == sorted(test.index(x) for x in order)
assert test.count('StoreMatrix(') == 1 and test.count('std::memcpy(base + block, native_block.data(), native_block.size());') == 1
assert test.index('if (!REX_LOAD_U32(definition + 40)) {') < test.index('StoreMatrix(') < test.index('native_block.size());') < test.index('TraceParts(')
place = body(dk, 'REX_HOOK_RAW(sub_82996AC0) {')
assert 'PassOf(p.rig->s, p.rig->layout, *p.parts, joint) != p.pass' in place
# The head's mesh hangs on the neck joint: in the head's pass the head joint
# places it (all of the head model; without one the body's neck mesh), the native
# pass keeps it, and what lies below the neck line is dropped.
assert 'if (p.head && (p.head_model || joint == kNeck)) {' in place and '} else if (!p.head_model && PassOf(' in place
assert place.index('StoreVec(base, to + 48, {m[12]') < place.index('kOutOfReach') < place.index('__imp__sub_82996AC0(ctx, base);')
assert 'const HitParts parts = head_model ? HeadOnly(every) : every;' in test
assert "pass >= 0 && pass == head_pass && (head_model || !head) ? &skin[kHead] : nullptr" in test
assert 'const int head_pass = Rotation(skin[kHead]) ? parts.Of(kHeadPart, 0) : -1;' in test
drop = body(dk, 'REX_HOOK_RAW(sub_824E4A50) {')
assert drop.index('if (g_shape_pass.head) {') < drop.index('if (!AboveNeck(at, g_shape_pass.pivot, g_shape_pass.up)) return;') < drop.index('__imp__sub_824E4A50(ctx, base);')
shapes = body(dk, 'REX_HOOK_RAW(sub_82522AD0) {')
assert 'if (EnlargedTest(ctx, base)) return;' in shapes and '__imp__sub_82522AD0(ctx, base);' in shapes
tree = body(dk, 'REX_HOOK_RAW(sub_82261890) {')
assert 'if (Enabled() && REX_LOAD_U32(query + 24) == kBulletFilter && REX_LOAD_U32(query + 28) == kBulletTest) {' in tree
assert '!SegmentNear(origin, direction, centre, radius) &&' in tree and 'radius + kBoundsMargin' in tree
assert tree.index('sub_82519DA0(ctx, base);') < tree.index('sub_8223EA98(ctx, base);') < tree.index('__imp__sub_82261890(ctx, base);')
for name in ('sub_82522AD0', 'sub_82261890', 'sub_82996AC0', 'sub_824E4A50'):
    owners = [f.name for f in src.rglob('*') if f.suffix in ('.cpp', '.h', '.inl') and f'REX_HOOK_RAW({name})' in f.read_text(errors='replace')]
    assert owners == ['dk_mode.cpp'], (name, owners)
assert 'RigOf(base, definition, g_render_rigs)' in draw
surface = read('surface_runtime.cpp')
assert 'pdz_dk_mode::ActorCreated(actor);' in body(surface, 'REX_HOOK_RAW(sub_8257F7E0){')
assert 'pdz_dk_mode::ActorDestroyed(actor);' in body(surface, 'REX_HOOK_RAW(sub_8257FF28){')
assert 'pdz_dk_mode::Reset();' in body(surface, 'REX_HOOK_RAW(sub_8261B6B0){')
assert 'pdz_dk_mode::Reset();' in body(read('campaign_rules.cpp'), 'REX_HOOK_RAW(sub_8214D888) {')
tick = body(read('visible_holsters.cpp'), 'REX_HOOK_RAW(sub_8251B718) {')
assert tick.index('__imp__sub_8251B718(ctx, base);') < tick.index('pdz_dk_mode::Tick();')

# Menus, popup, notice and receipt, like Invisibility.
classic = read('pd_menu_classic.h')
assert 'if(pdz_dk_mode::Unlocked()){PD_BOOL("DK Mode",pdz_dk_mode);}' in classic
assert 'else Text("DK Mode - miss three headshots at maximum zoom");' in classic
overlay = read('pd_menu_overlay.h')
assert 'classic_.Text(pdz_dk_mode::Unlocked()?"Unlocked: DK Mode":"Locked");' in overlay
assert 'if(s.dk_mode_reward_time)classic_.Text("New Cheat Available: DK Mode",tint);' in overlay
assert 'pdz_dk_mode::reward_progress.Acknowledge(result.dk_mode_reward_time)' in overlay
assert 'event.achievement.id==pdz_dk_mode::Achievement;' in read('achievement_popup.h')
app = read('perfectdarkzerorecomp_app.h')
assert app.index('pdz_self_shot::Register();') < app.index('pdz_dk_mode::Register();')
assert 'pdz_dk_mode::reward_progress.Configure(paths.user_data_root);' in app
assert '"dk-mode-reward-announced-v1.txt"' in read('dk_mode_reward.h')
assert 'pdz_dk_mode::reward_progress.Pending(unlocked)' in read('native_campaign.cpp')
assert 'REXCVAR_DEFINE_BOOL(pdz_dk_mode, false, "Cheats",' in read('game_cvars.cpp')
assert '{"DK Mode",' in read('pd_menu_help.h')
print('DK Mode effect, unlock and menus wired.')
