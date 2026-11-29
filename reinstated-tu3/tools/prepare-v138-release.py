from pathlib import Path
import hashlib,json,shutil,zipfile
root=Path(__file__).resolve().parents[1]
inst=root/'installer'
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
notes="Perfect Dark Zero: Reinstated 2.0 - v138\nNovember 6, 2026\n\nUpdated to recomp 2.0 SDK dba1a70bc19b829ed83a5cdf146c29a863578291.\nIncludes upstream GPU/CPU optimizations and rendering fixes for z-fighting,\nglare and smoke. Native memory copy/fill/move hooks are mapped to TU3 with\nfallbacks for overlapping copies, special memory ranges and fill values.\nReinstated retains its generated-code register settings for hook compatibility.\n\nReinstated gameplay, controls, animated PD menu, live graphics settings,\nshader loading choices and Rev 1 support are preserved. Fresh installs enable\nupstream's unchanged-upload optimization. Existing settings and saves are kept.\nThe completed-playthrough shader cache remains an optional installer choice.\n\nIncludes Headshots only, Backpack reload and Manual Reload challenges/assists.\nSDK/game builds and targeted regression checks passed; in-game verification of\nthis upgrade remains pending. Direct3D 11 remains experimental. Random bot\nhead/body selection remains unresolved.\n\n"
for p in [inst/'payload/common/mod_assets/updater/changelog.txt',root/'compatibility-v16/ModdedTU3/mod_assets/updater/changelog.txt']:
    p.write_text(notes,encoding='utf-8')
for name in ['README.txt','VALIDATION.txt']:
    p=inst/name
    p.write_text(notes+'\nPrevious release documentation:\n\n'+p.read_text(encoding='utf-8-sig'),encoding='utf-8')
manifest=json.loads((inst/'payload.json').read_text())
for row in manifest['files']:
    if row['group']=='tu3' and row['destination'] in ['PDZReinstatedTU3.exe','rexruntime.dll','rexgpu-xenos.dll']:
        name='pdzmoddedtu3-next.exe' if row['destination'].endswith('.exe') else row['destination']
        shutil.copy2(root/'compatibility-v16/ModdedTU3/out'/name,inst/row['source'])
    if row['group']=='tu3' or row['destination']=='mod_assets/updater/changelog.txt':
        p=inst/row['source'];row.update(size=p.stat().st_size,sha256=digest(p))
manifest['version']='Perfect Dark Zero: Reinstated v138 - 2026-11-06 (TU3 base 2.0)'
target=root/'releases/PDZ-Reinstated-TU3-Update.zip'
backup=root/'releases/PDZ-Reinstated-TU3-Update-pre-v138.zip'
if not backup.exists():shutil.copy2(target,backup)
required={'PDZReinstatedTU3.exe','rexruntime.dll','rexgpu-xenos.dll','gamecontrollerdb.txt','assets/pdz/ASSETS/PackageData/832751055.pkg','assets/pdz/aid_darkcharacter_guns_klobb_fp_klobb/default.dbm'}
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
print('v138 payload and runtime ZIP verified',flush=True)
