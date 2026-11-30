"""Regression for the first-person body: per-view arm separation, crouch
clearance and the draw gate that leaves native cover, third person, shadows and
other cameras on the native pose. Also checks the hooks stay wired."""
from pathlib import Path
import subprocess
r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/fp-body'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
name = 'first_person_body_test'
obj = out / (name + '.obj'); exe = out / (name + '.exe')
subprocess.run([str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
                '-UNDEBUG', str(p / 'tests' / (name + '.cpp')), '-c', '-o', str(obj)], check=True)
subprocess.run([str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

src = p / 'src'
holsters = (src / 'visible_holsters.cpp').read_text()
gore = (src / 'campaign_gore.cpp').read_text()
body = (src / 'first_person_body.cpp').read_text()
# Visibility: decide per pass, record only when native visibility had hidden the
# body from its own camera (true first person), never for cinematic cameras.
assert 'pdz_fp_body::BeginVisibility(base,player);' in holsters
assert "if(offset==72u && !cinematic && !(previous&bit))" in holsters
assert 'pdz_fp_body::RecordReveal(base,player,model,index,frame);' in holsters
assert 'REX_LOAD_U8(player + 4860) != 0' in body and 'case 1: case 3: case 5: case 6: return false;' in body
assert 'mode + 160 + k * 4' in body and 'if (!NativeFirstPerson(base, player))' in body
assert 'pdz_fp_body::Tick();' in holsters
# Draw: edit scoped around exactly one native model draw, after the gore scope.
render = gore[gore.index('void pdz_gore::RenderModel('):]
render = render[:render.index('\n}\n')]
assert render.index('HeadPalette heads(') < render.index('pdz_fp_body::Draw firstPerson(') < render.index('__imp__sub_82711538(ctx,base);')
# Render scopes name camera/pass; shadow passes are not colour passes.
assert 'REX_HOOK_RAW(sub_824119A0)' in body and 'REX_HOOK_RAW(sub_82412388)' in body
assert 'return pass == 0 || pass == 1 || pass == 3 || pass == 7 || pass == 8;' in body
# Only the pinned model's render-frame skin block is edited, and restored exactly.
assert 'REX_LOAD_U32(model + 60 + d.frame * 4)' in body
assert 'std::memcpy(REX_RAW_ADDR(block_), saved_.data(), saved_.size());' in body
assert 'model + 64' not in body and 'model+64' not in body
# Never move the whole body (hips, legs, base joint) in the first-person edit.
# Builds that did (a camera-distance offset, then a neck anchor; 29 Nov 2026)
# made the game place the native body 37-47 cm away from the camera instead of
# ~6-9 cm (logs 050/051; the gap fell back to ~8 cm whenever the move stopped).
# Only the upper body may lean back for crouch clearance (ShiftWeight).
policy = (src / 'first_person_body_policy.h').read_text()
assert 'm[14] -= shift * ShiftWeight(s, j);' in policy
assert 'm[12] +=' not in policy and 'm[12] -=' not in policy and 'm[13] +=' not in policy
assert 'NeckAnchor' not in policy and 'float forward' not in policy and 'Vec3 translate' not in policy
# The camera-distance and per-stance offset sliders feed the same upper-body
# move (NetShift through EditForFirstPerson), with crouch clearance computed
# for the offset, and default to 0 (the first build's view).
for cvar in ('pdz_fp_body_forward', 'pdz_fp_body_offset_1h', 'pdz_fp_body_offset_2h'):
    assert f'REXCVAR_DEFINE_DOUBLE({cvar}, 0.0,' in body
    assert f'REXCVAR_DECLARE(double, {cvar});' in (src / 'game_cvars.h').read_text()
assert 'centres[k][2] += offset;' in policy
assert "TorsoShift(s, skin, eye, float(REXCVAR_GET(pdz_fp_body_clearance)), offset)" in body
assert 'g_clearance.net = NetShift(g_clearance.shift, offset);' in body
assert 'EditForFirstPerson(s, side, skin.data(), shift);' in body
assert 'EditForFirstPerson(s, side, skin.data() + count, shift);' in body
assert 'r.stance.store(PlayerStance(base, player), std::memory_order_relaxed);' in body
overlay = (src / 'input_settings.h').read_text()
classic = (src / 'pd_menu_classic.h').read_text()
for label in ('Body camera distance (cm)', 'Body offset, one-handed (cm)', 'Body offset, two-handed (cm)'):
    assert label in overlay and label in classic
# On by default.
assert 'REXCVAR_DEFINE_BOOL(pdz_first_person_body, true,' in (src / 'game_cvars.cpp').read_text()
print('First-person body hooks wired; edits are per draw and restored.')
