"""View model field of view and offsets, and the first-person climb camera:
pure math (tests/view_model_test.cpp) and the hook wiring."""
from pathlib import Path
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
out = p / 'out/tests/view-model'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
obj, exe = out / 'view_model_test.obj', out / 'view_model_test.exe'
subprocess.run([str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
                '-UNDEBUG', str(p / 'tests/view_model_test.cpp'), '-c', '-o', str(obj)], check=True)
subprocess.run([str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

src = p / 'src'
vm = (src / 'view_model.cpp').read_text()
# FOV: the pass projection is scaled only around first-person draws and
# restored exactly; 0 (default) and gadget/cinematic views do nothing.
assert 'if (!(setting >= 40.0 && setting <= 120.0)) return;' in vm
assert 'if (!FirstPersonDraw(base, model, frameState, caller) || NativeOnly()) return;' in vm
assert 'ScaleProjection(projection, scale);' in vm
assert 'for (unsigned k = 0; k < 16; ++k) REX_STORE_U32(kProjection + k * 4, saved_[k]);' in vm
assert 'constexpr uint32_t kFirstPersonList = 0x82412338;' in vm
# Every pass of a first-person model uses the scaled projection (any camera's
# 0x100 flag), not only colour passes: depth drawn at the native size made the
# upscaler smear the hands and gun (29 Nov 2026 screenshot).
assert 'for (uint32_t camera = 0; camera < 4; ++camera) flags |= REX_LOAD_U32(model + 472 + camera * 8 + frame * 4);' in vm
assert 'ColourCamera' not in vm and 'ColourCamera' not in (src / 'first_person_body.h').read_text()
# First-person pixels always keep camera-locked motion: the SDK's object motion
# never tracks the first-person draws (its debug view showed the hands and gun
# dark while the world was green), so a locked distance of 0 left them with
# the camera's motion (soft when still, ghosting when turning).
probe = (src / 'render/engine/scene_probe.cpp').read_text()
assert 'marker.locked_distance = float(REXCVAR_GET(pdz_engine_scene_locked_distance));' in probe
assert 'own_motion' not in probe and 'ObjectMotionOn' not in probe
assert 'return setting >= 40.0 && setting <= 120.0 && std::isfinite(main) && std::abs(setting - main) >= 0.5;' in vm
sdk = (r / 'compatibility-v16/sdk/include/rex/graphics/native/scene_history.h').read_text()
assert '!(view.locked_distance > 0)' in sdk and 'return camera.far_host_depth;' in sdk
# The debug view row that found it (renderer debug views, applied at once).
classic_menu = (src / 'pd_menu_classic.h').read_text()
assert 'if(Choice("Motion debug view",view,labels,5))rex::cvar::SetFlagByName("native_scene_debug",values[view]);' in classic_menu
# A developer row only: not in a normal menu (settings files keep it off).
assert 'if(rex::cvar::GetFlagByName("dev_debug_runtime")=="true"){const char* labels[]=' in classic_menu
# The game's own motion blur: in the motion-vector pass (pass type 1) the
# previous positions come from the previous view-projection ([0x82E1C0DC]), so
# a first-person model's is scaled like the projection for the one draw that
# uses it (user: still smeared with the upscaler and frame generation off).
policy = (src / 'view_model_policy.h').read_text()
assert 'inline void ScaleClip(Mat4& m, float scale) {' in policy
assert 'constexpr uint32_t kPassType = 0x82E22554;' in vm and 'if (!Readable(kPassType, 4) || REX_LOAD_U32(kPassType) != 1) return 1.f;' in vm
assert 'constexpr uint32_t kPreviousView = 0x82E1C0DC;' in vm
assert 'constexpr uint32_t kPreviousInList = 0x82412514, kPreviousInPass = 0x82411C98;' in vm
assert 'if (site != kPreviousInList && site != kPreviousInPass) return 1.f;' in vm
assert 'const uint32_t model = ctx.r30.u32, frame = site == kPreviousInList ? ctx.r27.u32 : ctx.r28.u32;' in vm
assert 'if (!(flags & kFirstPersonFlag) || NativeOnly()) return 1.f;' in vm
hook = vm[vm.index('REX_HOOK_RAW(sub_8261DB40) {'):]
hook = hook[:hook.index('\n}')]
assert hook.index('RestorePrevious(base);') < hook.index('PreviousScale(ctx, base)') < hook.index('ScalePrevious(base, ctx.r30.u32, scale)') < hook.index('__imp__sub_8261DB40(ctx, base);')
destructor = vm[vm.index('Draw::~Draw() {'):]
destructor = destructor[:destructor.index('\n}')]
assert destructor.index('if (g_previous.model && g_previous.model == model_) RestorePrevious(base_);') < destructor.index('if (!edited_) return;')
assert 'if (REX_LOAD_U32(at) == previous.scaled[i]) REX_STORE_U32(at, previous.original[i]);' in vm
assert 'thread_local Previous g_previous;' in vm
assert 'base_(base), model_(model)' in vm and 'uint32_t model_ = 0;' in (src / 'view_model.h').read_text()
# Offsets: only the local player's first-person gun matrix write in
# sub_825B31D0, faded by the ADS weight recorded at sub_8252FAB0.
assert 'REX_HOOK_RAW(sub_823994F0) {\n  if (uint32_t(ctx.lr) == kGunMatrixWrite) OffsetGun(ctx, base);\n  __imp__sub_823994F0(ctx, base);\n}' in vm
assert 'constexpr uint32_t kGunMatrixWrite = 0x825B3A58;' in vm
assert 'if (!player || player != LocalPlayer(base)) return;' in vm
assert 'if ((offset[0] != 0.f || offset[1] != 0.f || offset[2] != 0.f) && !NativeOnly() &&' in vm
assert 'const auto move = CameraOffset(camera, offset, aim);' in vm
# Paused preview (pause menu, Extended options): the offsets are added to the
# frozen frame's first-person models by the difference since the last update;
# the field of view is read at every draw.
assert 'g_applied = {player, applied};' in vm and 'if (written) applied = offset;' in vm
assert 'for (uint32_t slot : {model + 40 + frame * 4, model + 52 + frame * 4})' in vm
assert 'Near(at, eye, kPreviewReach)' in vm and 'constexpr float kPreviewReach = 300.f;' in vm
preview = vm[vm.index('void PreviewPaused(uint8_t* base, bool active) {'):]
preview = preview[:preview.index('\n}')]
assert preview.index('if (!active) return;') < preview.index('NativeOnly()') < preview.index('change[k] = wanted[k] - baked.offset[k]') < preview.index('CameraOffset(camera, change, aim)') < preview.index('MoveFirstPersonModels(base, eye, move)')
assert 'void PreviewPaused(uint8_t* base, bool active);' in (src / 'view_model.h').read_text()
campaign = (src / 'native_campaign.cpp').read_text()
tick = campaign[campaign.index('void UpdateTick('):]
assert tick.index('PreviewPausedFov(call,base);') < tick.index('pdz_view_model::PreviewPaused(base,PauseMenuExtended(base));') < tick.index('const auto element=Element(call,rendered,base);')
assert 'bool PauseMenuExtended(uint8_t* base){' in campaign and 'return Valid(session,1)&&REX_LOAD_U8(session)!=0&&extendedFromPause;' in campaign
helps = (src / 'pd_menu_help.h').read_text()
for row in ('View model field of view', 'View model right (cm)', 'View model up (cm)', 'View model forward (cm)'):
    start = helps.index('{"' + row + '",')
    assert 'Updates the view while paused.' in helps[start:helps.index('"},', start)], row
patches = (src / 'game_patches.cpp').read_text()
hook = patches[patches.index('REX_HOOK_RAW(sub_8252FAB0)'):]
hook = hook[:hook.index('\n}')]
assert hook.index('if (force) ctx.f17.f64 = 1.0;') < hook.index('pdz_view_model::SetAimWeight(player, static_cast<float>(ctx.f17.f64));')
# Draw order in the per-model wrapper.
gore = (src / 'campaign_gore.cpp').read_text()
render = gore[gore.index('void pdz_gore::RenderModel('):]
render = render[:render.index('\n}\n')]
assert render.index('pdz_fp_body::Draw firstPerson(') < render.index('pdz_view_model::Draw viewModel(base,model,ctx.r6.u32,uint32_t(ctx.lr));') < render.index('__imp__sub_82711538(ctx,base);')

# Climb camera: pose after its evaluation, camera move after the camera's own
# motion, inside the player's update, never in third person or cinematics.
surface = (src / 'surface_runtime.cpp').read_text()
pose = surface[surface.index('REX_HOOK_RAW(sub_821EB9C8){'):]
pose = pose[:pose.index('\n}')]
assert pose.index('const auto actor=ctx.r3.u32;') < pose.index('__imp__sub_821EB9C8(ctx,base);') < pose.index('pdz_climb_camera::CapturePose(base,actor);')
third = (src / 'mod/third_person.cpp').read_text()
assert third.index('pdz_dance::RotateView(rocking,eye,look,up)') < third.index('pdz_climb_camera::Apply(base,mode,target,camera_dt,own_view);') < third.index('static bool lock_seen_this_zoom = false;')
assert 'const bool own_view=!offset_written&&!pdz_surface::IntroCameraActive()&&' in third
assert 'bool third_person::GadgetActive(){' in third
climb = (src / 'climb_camera.cpp').read_text()
assert 'constexpr uint32_t kClimbing = 3896;' in climb and 'constexpr uint32_t kMovedFields[3] = {4, 16, 188};' in climb
assert "if (!own_view || !REXCVAR_GET(pdz_first_person_body) || !target || target != LocalPlayer(base) ||" in climb
# The body is never moved for the climb (whole-body moves made the game re-place it).
assert 'skin' not in climb.split('void pdz_climb_camera::Apply')[1]

# Settings and menus.
cvars = (src / 'game_cvars.cpp').read_text()
for name in ('pdz_vm_fov', 'pdz_vm_offset_x', 'pdz_vm_offset_y', 'pdz_vm_offset_z'):
    assert f'REXCVAR_DEFINE_DOUBLE({name}, 0.0,' in cvars
    assert f'REXCVAR_DECLARE(double, {name});' in (src / 'game_cvars.h').read_text()
classic = (src / 'pd_menu_classic.h').read_text()
tab7 = classic[classic.index('if(tab==7){'):]
for row in ('Number("View model field of view",v,39.f,120.f,1.f,"pdz_vm_fov","Same")',
            'PD_FLOAT("View model right (cm)",pdz_vm_offset_x,-15.f,15.f,.5f);',
            'PD_FLOAT("View model up (cm)",pdz_vm_offset_y,-15.f,15.f,.5f);',
            'PD_FLOAT("View model forward (cm)",pdz_vm_offset_z,-15.f,15.f,.5f);'):
    assert row in tab7, row
overlay = (src / 'input_settings.h').read_text()
for name in ('pdz_vm_fov', 'pdz_vm_offset_x', 'pdz_vm_offset_y', 'pdz_vm_offset_z'):
    assert f'"{name}"' in overlay
# Object motion budget: the first-person hands and gun are the scene's last
# depth-writing draws, so a full capture buffer skips them first (soft and
# ghosting with a changed view model FOV). Raised before the renderer starts,
# right after the GPU plugin registers the setting; a user value is kept.
app = (src / 'perfectdarkzerorecomp_app.h').read_text()
pre = app[app.index('void OnPreSetup(rex::RuntimeConfig &config) override'):]
pre = pre[:pre.index('\n  }\n')]
assert pre.index('config.graphics = rex::system::LoadGpuPlugin(config.gpu_plugin, backend);') < pre.index(
    'rex::cvar::GetFlagSource("native_scene_object_motion_vertices") == rex::cvar::Source::kDefault')
assert 'rex::cvar::SetFlagByName("native_scene_object_motion_vertices", "8388608")' in pre
budget = (r / 'compatibility-v16/sdk/src/graphics/native/object_motion.cpp').read_text()
assert 'std::clamp(REXCVAR_GET(native_scene_object_motion_vertices), 1 << 16, 1 << 24)' in budget
assert 'return std::bit_ceil(std::max(vertex_count, uint32_t(64)));' in budget
print('View model FOV/offsets and climb camera wired.')

# Gadget screens (Locktopus rings): all four minigame draws take the gadget's scale.
for fn in ('826482E8', '8264A6D8', '8264B548', '8264C628'):
    assert f'REX_HOOK_RAW(sub_{fn}) {{ DrawMinigame(ctx, base, __imp__sub_{fn}); }}' in vm, fn
draw = vm[vm.index('void DrawMinigame('):]
assert draw.index('!NativeOnly()') < draw.index('ScaleClip(scaled, scale);') < draw.rindex('REX_STORE_U32(matrix + k * 4, saved[k]);')
print('Gadget screens follow the view model field of view.')
