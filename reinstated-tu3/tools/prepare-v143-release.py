"""Stage current verified runtime plus the legacy-updater migration payload."""
from pathlib import Path
import hashlib,json,shutil,zipfile
root=Path(__file__).resolve().parents[1]
inst=root/'installer'; build=root/'compatibility-v16/ModdedTU3/out'
runtime=['PDZReinstatedTU3.exe','rexruntime.dll','rexgpu-xenos.dll','rexgpu-native.dll',
 'amd_fidelityfx_loader_vk.dll','amd_fidelityfx_upscaler_vk.dll',
 'amd_fidelityfx_framegeneration_vk.dll','nvngx_dlss.dll','nvngx_dlssg.dll','libxess.dll']
extras=runtime[3:]
def digest(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
backup=root/'staging/pre-v143-release-payload'
if not backup.exists():
    backup.mkdir()
    for name in ['payload.json','README.txt','VALIDATION.txt']:
        shutil.copy2(inst/name,backup/name)
    shutil.copytree(inst/'payload/common/mod_assets/updater',backup/'updater')
manifest=json.loads((inst/'payload.json').read_text())
notes=(root/'staging/v143-changelog.txt').read_text(encoding='utf-8')
for path in [inst/'payload/common/mod_assets/updater/changelog.txt',root/'compatibility-v16/ModdedTU3/mod_assets/updater/changelog.txt']:
    old=path.read_text(encoding='utf-8-sig')
    if not old.startswith(notes):path.write_text(notes+'\n'+old,encoding='utf-8')
def add(source,destination,group):
    target=inst/'payload'/group/destination
    target.parent.mkdir(parents=True,exist_ok=True)
    if source.resolve()!=target.resolve():shutil.copy2(source,target)
    row=dict(source=target.relative_to(inst).as_posix(),destination=destination,group=group,
             size=target.stat().st_size,sha256=digest(target))
    found=[i for i,x in enumerate(manifest['files']) if (x['group'],x['destination'])==(group,destination)]
    assert len(found)<=1,destination
    if found:manifest['files'][found[0]]=row
    else:manifest['files'].append(row)
for name in runtime:
    source=build/('pdzmoddedtu3-next.exe' if name.endswith('.exe') else name)
    add(source,name,'tu3')
for name in extras:
    add(build/name,'mod_assets/updater/runtime-2.2/'+name,'tu3')
license_paths={
 'DLSS-LICENSE.txt':'dlss-sdk-310.9.16/LICENSE.txt',
 'FSR-LICENSE.md':'fsr-sdk-2.4.0/Kits/FidelityFX/docs/license.md',
 'XeSS-LICENSE.txt':'xess-sdk-3.0.2/LICENSE.txt',
 'XeSS-third-party-programs.txt':'xess-sdk-3.0.2/third-party-programs.txt'}
for name,relative in license_paths.items():
    add(root/'compatibility-v16/sdk/thirdparty'/relative,'mod_assets/licenses/recomp-2.2/'+name,'tu3')
add(root/'compatibility-v16/ModdedTU3/resources/achievement/LICENSE.txt','mod_assets/licenses/achievement-CodePen-MIT.txt','common')
# New in v143: the PD menu's MIT notice the game already refers to, and the
# Data Core scientist lines (one per dub language, the same line in each).
add(root/'compatibility-v16/ModdedTU3/mod_assets/licenses/perfect-dark-menu-MIT.txt','mod_assets/licenses/perfect-dark-menu-MIT.txt','common')
for language in ('english','german','japanese','latam','spanish','french','italian'):
    add(root/'compatibility-v16/ModdedTU3/mod_assets/mission0'/language/'scientist-elevator.wav',
        'mod_assets/mission0/'+language+'/scientist-elevator.wav','common')
for name in ['changelog.txt','update.ps1']:
    add(inst/'payload/common/mod_assets/updater'/name,'mod_assets/updater/'+name,'common')
manifest['version']='Perfect Dark Zero: Reinstated v143 Release - 2026-11-30 (TU3 base 2.2)'
for row in manifest['files']:
    path=inst/row['source']
    assert path.stat().st_size==row['size'] and digest(path)==row['sha256'],path
target=root/'releases/PDZ-Reinstated-TU3-Update.zip'
previous=root/'releases/PDZ-Reinstated-TU3-Update-pre-v143.zip'
if target.exists() and not previous.exists():shutil.copy2(target,previous)
required=set(runtime)|{'gamecontrollerdb.txt','assets/pdz/ASSETS/PackageData/832751055.pkg',
 'assets/pdz/aid_darkcharacter_guns_klobb_fp_klobb/default.dbm'}
rows=[r for r in manifest['files'] if r['group'] in ('common','tu3') and
 (r['destination'] in required or r['destination'].startswith('mod_assets/')) and
 r['destination']!='mod_assets/updater/source.json']
assert len({r['destination'].lower() for r in rows})==len(rows)
assert required.issubset({r['destination'] for r in rows})
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
    checks={}
    for row in rows:
        source=inst/row['source'];checks[row['destination']]=row['sha256']
        archive.write(source,'PDZ-Recomp/'+row['destination'])
    archive.writestr('PDZ-Recomp/SHA256SUMS.json',json.dumps(checks,indent=2))
with zipfile.ZipFile(target) as archive:assert archive.testzip() is None
config=inst/'payload/common/mod_assets/updater/source.json'
value=json.loads(config.read_text());value.update(installedTag='PDZInstaller',installedAssetSha256=digest(target))
config.write_text(json.dumps(value,indent=2)+'\n')
add(config,'mod_assets/updater/source.json','common')
shutil.copy2(config,root/'compatibility-v16/ModdedTU3/mod_assets/updater/source.json')
(inst/'payload.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps({'version':manifest['version'],'update_bytes':target.stat().st_size,
 'update_sha256':digest(target),'runtime':{name:digest(inst/'payload/tu3'/name) for name in runtime}},indent=2),flush=True)
