from pathlib import Path
import hashlib, json, shutil
root = Path(__file__).resolve().parents[1]
notes = '''Perfect Dark Zero Reinstated 1.8 - v136 (2026-10-30)
Headshots only: new unlocked solo-mission challenge in Extended Options / Challenges.
Off by default. Enemy body impacts are rejected before damage and dismemberment;
headshots and radial explosions keep normal damage. Player and ally damage is unchanged.
The toggle applies immediately and is saved to hardware.toml.
Hit-policy tests and compilation passed. In-game damage verification is pending.

'''
for p in [root/'installer/payload/common/mod_assets/updater/changelog.txt',
          root/'compatibility-v16/ModdedTU3/mod_assets/updater/changelog.txt']:
    old = p.read_text(encoding='utf-8')
    if not old.startswith(notes): p.write_text(notes + old, encoding='utf-8')
manifest_path = root/'installer/payload.json'
manifest = json.loads(manifest_path.read_text())
for row in manifest['files']:
    if row['group'] == 'tu3' and row['destination'] == 'PDZReinstatedTU3.exe':
        shutil.copy2(root/'compatibility-v16/ModdedTU3/out/pdzmoddedtu3-next.exe', root/'installer'/row['source'])
    if (row['group'] == 'tu3' and row['destination'] == 'PDZReinstatedTU3.exe') or row['destination'] == 'mod_assets/updater/changelog.txt':
        p = root/'installer'/row['source']
        with p.open('rb') as f: digest = hashlib.file_digest(f, 'sha256').hexdigest()
        row.update(size=p.stat().st_size, sha256=digest)
manifest['version'] = 'Perfect Dark Zero: Reinstated v136 - 2026-10-30 (TU3 base 1.8)'
manifest_path.write_text(json.dumps(manifest, indent=2)+'\n')
(root/'staging/v136-validation.txt').write_text(notes, encoding='utf-8')
print('v136 installer payload and changelog staged; public release unchanged.')
