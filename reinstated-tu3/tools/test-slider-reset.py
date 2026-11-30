"""Double-click reset for settings sliders, the Field of view tab, the
third-person FOV and thigh pistols in first person.

Builds tests/slider_reset_test.cpp with the SDK's ImGui 1.92.5 sources (the
same version rexruntime.dll uses) and runs it, then checks the menu wiring."""
from pathlib import Path
import re
import subprocess

r = Path(__file__).resolve().parent.parent
p = r / 'compatibility-v16/ModdedTU3'
imgui = r / 'compatibility-v16/sdk/thirdparty/imgui'
out = p / 'out/tests/slider-reset'; out.mkdir(parents=True, exist_ok=True)
compiler = r / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
flags = ['-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt', '-UNDEBUG',
         '-DIMGUI_DISABLE_WIN32_FUNCTIONS', '-I' + str(p / 'tests/fakes'), '-I' + str(imgui)]
sources = [p / 'tests/slider_reset_test.cpp'] + [imgui / n for n in
           ('imgui.cpp', 'imgui_draw.cpp', 'imgui_tables.cpp', 'imgui_widgets.cpp')]
objects = []
for source in sources:
    obj = out / (source.stem + '.obj')
    if source.parent == imgui and obj.exists() and obj.stat().st_mtime > source.stat().st_mtime:
        objects.append(obj); continue
    subprocess.run([str(compiler), *flags, str(source), '-c', '-o', str(obj)], check=True)
    objects.append(obj)
exe = out / 'slider_reset_test.exe'
subprocess.run([str(compiler), *map(str, objects), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
                '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt',
                '-Xlinker', '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

src = p / 'src'
overlay = (src / 'input_settings.h').read_text()
keybinds = (src / 'keybind_editor.h').read_text()
classic = (src / 'pd_menu_classic.h').read_text()
pd_overlay = (src / 'pd_menu_overlay.h').read_text()

# F4 overlay and keybind editor: every slider goes through pdz_slider, and each
# one names the setting it writes on the next REXCVAR_SET.
assert 'ImGui::SliderFloat(' not in overlay and 'ImGui::SliderInt(' not in overlay
assert 'ImGui::SliderFloat(' not in keybinds and 'ImGui::SliderInt(' not in keybinds
calls = list(re.finditer(r'pdz_slider::(?:Float|Int)\("([^"]+)", "(\w+)"', overlay))
assert len(calls) == 12, len(calls)
for call in calls:
    written = re.search(r'REXCVAR_SET\((\w+),', overlay[call.end():]).group(1)
    assert written == call.group(2), (call.group(1), call.group(2), written)
assert 'pdz_slider::Fixed("Text size",editorScale,1.2f,3.5f,"%.2fx",kEditorScale);' in keybinds
assert 'static float editorScale=kEditorScale;' in keybinds

# Classic rows: every Number row names its setting; a reset skips the
# keyboard step (which would clamp a default that lies off the rail).
assert '#define PD_FLOAT(label,name,lo,hi,step) {float v=float(REXCVAR_GET(name));if(Number(label,v,lo,hi,step,#name))' in classic
assert '#define PD_INT(label,name,lo,hi,step) {float v=float(REXCVAR_GET(name));if(Number(label,v,lo,hi,step,#name))' in classic
assert 'if(Number(label,v,lo,hi,step,name)&&rex::cvar::SetFlagByName(name,' in classic
assert 'Number("Native resolution scale",scale,1,4,.25f,"native_resolution_scale")' in classic
assert 'Number("Third-person field of view",v,39.f,120.f,1.f,"pdz_tp_fov","Same")' in classic
assert 'if(reset){value=float(*reset);dragging_slider_=0;}' in classic and '}else if(active&&!reset){' in classic
assert 'classic_.Number(label,v,10.f,1000.f,10.f,#name)' in pd_overlay
for number in re.finditer(r'[^A-Za-z_]Number\(([^;]*)', classic + pd_overlay):
    if number.group(0).startswith(' Number(const char*'):
        continue
    assert number.group(1).count(',') >= 5, number.group(0)[:80]
assert 'classic_.SliderSelected()' in pd_overlay and 'pdz_slider::kHint' in pd_overlay

# Field of view tab: eighth tab with the first- and third-person FOV.
assert 'static constexpr int kTabCount=8;' in pd_overlay and '"Display","Field of view"};' in pd_overlay
assert not re.search(r'%7|\?7:|:7;', pd_overlay)
tab7 = classic[classic.index('if(tab==7){'):]
tab7 = tab7[:tab7.index('\n    }\n') if '\n    }\n' in tab7 else tab7.index('\r\n    }\r\n')]
assert 'PD_FLOAT("Field of view",pdz_fov,40.f,120.f,1.f);' in tab7 and '"pdz_tp_fov"' in tab7
assert classic.count('PD_FLOAT("Field of view",pdz_fov') == 1
# The Camera and character rows moved from Graphics to this tab (user's
# screenshot): each exists once, here, between the FOV and view model rows.
for row in ('Section("Camera and character");', 'PD_BOOL("First-person body",pdz_first_person_body);',
            'PD_FLOAT("Body camera distance (cm)",pdz_fp_body_forward,-10.f,20.f,1.f);',
            'PD_FLOAT("Body offset, one-handed (cm)",pdz_fp_body_offset_1h,-15.f,15.f,1.f);',
            'PD_FLOAT("Body offset, two-handed (cm)",pdz_fp_body_offset_2h,-15.f,15.f,1.f);',
            'PD_BOOL("Visible holstered weapons",pdz_visible_holsters);',
            'PD_BOOL("Third-person camera",pdz_tp_enable);',
            'if(Toggle("Breathing sway / head roll",headMotion))'):
    assert row in tab7 and classic.count(row) == 1, row
assert tab7.index('Section("Field of view");') < tab7.index('Section("Camera and character");') < \
       tab7.index('Section("View model");')

# Third-person FOV: the scale holds pdz_tp_fov only around the player's
# gameplay camera update, and zoom is measured against the scale in use.
third = (src / 'mod/third_person.cpp').read_text()
update = third[third.index('g_collision_mode = offset_written ? mode : 0;'):]
update = update[:update.index('g_collision_mode = 0;')]
assert update.index('game_patches::OverrideFov(') < update.index('__imp__sub_82214C48(ctx, base);') < \
       update.index('if (fov_override) game_patches::RestoreFov();')
assert 'offset_written && tp_fov >= 40.0' in update
assert 'fov < g_fov_scale - kZoomExit : fov < g_fov_scale - kZoomEnter' in third
assert 'kBaseFov' not in third
patches = (src / 'game_patches.cpp').read_text()
assert 'if (!g_fov_overridden && !WriteFovScale(fov)) return;' in patches
assert 'REXCVAR_DEFINE_DOUBLE(pdz_tp_fov, 0.0,' in (src / 'game_cvars.cpp').read_text()

# Thigh pistols: visible to the first-person camera only while the
# first-person body is on; back weapons keep the native culling.
holsters = (src / 'visible_holsters.cpp').read_text()
assert 'constexpr bool ThighPost(size_t post) { return post == 2 || post == 3; }' in holsters
assert 'if (ThighPost(post))\n      REX_STORE_U8(slot.object + 966,\n                   REXCVAR_GET(pdz_first_person_body) ? 0 : slot.first_person_cull);' in holsters
assert 'attachments[index].first_person_cull = REX_LOAD_U8(object + 966);' in holsters
print('Slider resets, Field of view tab, third-person FOV and thigh pistols wired.')
