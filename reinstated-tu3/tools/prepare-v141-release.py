from pathlib import Path
import hashlib,json,shutil,zipfile
root=Path(__file__).resolve().parents[1]
inst=root/'installer'
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
notes="Perfect Dark Zero Reinstated 2.1 - v141 (November 23, 2026)\n\nUpdated to the recomp 2.1 SDK, including renderer, audio, input and runtime fixes. Extended Options > Graphics > Renderer now offers Native Vulkan alongside the existing Xenos renderers. Native supports fractional resolution scaling in quarter steps and background shader compilation. Save settings and restart to change renderer or native resolution scale. Existing Xenos settings and live Xenos resolution controls are preserved.\n\nNative uses its own shader cache. The optional completed-playthrough cache continues to seed Xenos; Native builds a separate cache as you play. Native shader loading uses the renderer's background/synchronous option rather than Reinstated's Xenos loading-screen wait. The v139 startup mapping fix and v140 Direct3D 12 VSync correction are retained.\n\n"
notes += "Gameplay: ported the recomp 2.1 distant-window-light, Bridge turret, idle-fidget, screen-flicker, low-edge movement, and AI trigger/taunt timing corrections to verified TU3 addresses. Reinstated's existing door, menu, mouse, lockpicking and intro-skip implementations remain in place.\n\nNative Vulkan is optional and experimental. An initial GPU device-loss occurred during testing; later 1x and 1.25x launches, including a fresh-cache launch, succeeded. Long-session and mission-specific validation remain necessary. Xenos remains the default.\n\n"
for p in [inst/'payload/common/mod_assets/updater/changelog.txt',root/'compatibility-v16/ModdedTU3/mod_assets/updater/changelog.txt']:
    if not p.read_text(encoding='utf-8').startswith(notes): p.write_text(notes+p.read_text(encoding='utf-8'),encoding='utf-8')
for name in ['README.txt','VALIDATION.txt']:
    p=inst/name
    p.write_text(notes+'\nPrevious release documentation:\n\n'+p.read_text(encoding='utf-8-sig'),encoding='utf-8')
manifest=json.loads((inst/'payload.json').read_text())
if not any(r['group']=='tu3' and r['destination']=='rexgpu-native.dll' for r in manifest['files']):
    manifest['files'].append({'source':'payload/tu3/rexgpu-native.dll','destination':'rexgpu-native.dll','group':'tu3'})
for row in manifest['files']:
    if row['group']=='tu3' and row['destination'] in ['PDZReinstatedTU3.exe','rexruntime.dll','rexgpu-xenos.dll','rexgpu-native.dll']:
        name='pdzmoddedtu3-next.exe' if row['destination'].endswith('.exe') else row['destination']
        shutil.copy2(root/'compatibility-v16/ModdedTU3/out'/name,inst/row['source'])
    if row['group']=='tu3' or row['destination']=='mod_assets/updater/changelog.txt':
        p=inst/row['source'];row.update(size=p.stat().st_size,sha256=digest(p))
manifest['version']='Perfect Dark Zero: Reinstated v141 - 2026-11-23 (TU3 base 2.1)'
target=root/'releases/PDZ-Reinstated-TU3-Update.zip'
backup=root/'releases/PDZ-Reinstated-TU3-Update-pre-v141.zip'
if not backup.exists():shutil.copy2(target,backup)
required={'PDZReinstatedTU3.exe','rexruntime.dll','rexgpu-xenos.dll','rexgpu-native.dll','gamecontrollerdb.txt','assets/pdz/ASSETS/PackageData/832751055.pkg','assets/pdz/aid_darkcharacter_guns_klobb_fp_klobb/default.dbm'}
rows=[r for r in manifest['files'] if r['group'] in ('common','tu3') and (r['destination'] in required or r['destination'].startswith('mod_assets/')) and r['destination']!='mod_assets/updater/source.json']
assert len({r['destination'].lower() for r in rows})==len(rows)
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    hashes={}
    for row in rows:
        p=inst/row['source'];assert digest(p)==row['sha256']
        hashes[row['destination']]=row['sha256'];z.write(p,'PDZ-Recomp/'+row['destination'])
    z.writestr('PDZ-Recomp/SHA256SUMS.json',json.dumps(hashes,indent=2))
with zipfile.ZipFile(target) as z:assert z.testzip() is None
p=inst/'payload/common/mod_assets/updater/source.json'
config=json.loads(p.read_text());config.update(installedTag='PDZInstaller',installedAssetSha256=digest(target));p.write_text(json.dumps(config,indent=2)+'\n')
row=next(r for r in manifest['files'] if r['destination']=='mod_assets/updater/source.json');row.update(size=p.stat().st_size,sha256=digest(p))
shutil.copy2(p,root/'compatibility-v16/ModdedTU3/mod_assets/updater/source.json')
(inst/'payload.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('v141 payload and runtime ZIP verified',flush=True)

