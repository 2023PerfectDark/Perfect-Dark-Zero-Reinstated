"""Refresh unpublished v141 artifacts after preserving the previous package."""
from pathlib import Path
import hashlib, json, shutil, zipfile

root = Path(__file__).resolve().parents[1]
installer = root / 'installer'
def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

old_note = ('Input focus: held movement keys resume after a brief foreground-window handoff. '
        'Mouse capture changes no longer clear held keyboard input. Recovered keys do not replay '
        'fire, reload, pause, menu, camera or inspection actions; normal Alt-Tab still releases input. '
        'Focus handoffs now log the receiving process name for diagnosis. The input-driver and '
        'mousehook regression tests passed; an in-game focus-loss check remains.\n\n')
pending_note = ('Input focus: held movement resumes after brief focus handoffs, confirmed in gameplay. '
        'Mouse capture changes no longer clear held keyboard input. Recovered keys do not replay '
        'fire, reload, pause, menu, camera or inspection actions; normal Alt-Tab still releases input. '
        'Input-driver and mousehook regression tests passed.\n\n'
        'Window responsiveness: unchanged mouse-capture requests no longer flood the UI queue. '
        'Queued UI work runs in bounded batches, with Windows messages processed between batches. '
        'Window settings and UI state now use one shared runtime instead of duplicate EXE state. '
        'These changes address the unresponsive-window replacement observed during desktop flashes. '
        'The build and targeted tests passed, and the correction is installed for testing; '
        'in-game desktop-flash verification remains pending. Focus handoffs and slow UI events '
        'are logged for diagnosis.\n\n')
note = pending_note.replace(
    'The build and targeted tests passed, and the correction is installed for testing; '
    'in-game desktop-flash verification remains pending.',
    'The build and targeted tests passed. Initial gameplay comparison showed no desktop '
    'flashes; longer-session testing remains.')
for path in [installer/'README.txt', installer/'VALIDATION.txt',
             installer/'payload/common/mod_assets/updater/changelog.txt',
             root/'compatibility-v16/ModdedTU3/mod_assets/updater/changelog.txt']:
    data = path.read_text(encoding='utf-8-sig')
    data = data.replace(old_note, '').replace(pending_note, '')
    if note not in data:
        title, rest = data.split('\n\n', 1)
        path.write_text(title+'\n\n'+note+rest, encoding='utf-8')

manifest = json.loads((installer/'payload.json').read_text())
runtime = {'PDZReinstatedTU3.exe':'pdzmoddedtu3-next.exe',
           'rexruntime.dll':'rexruntime.dll', 'rexgpu-xenos.dll':'rexgpu-xenos.dll',
           'rexgpu-native.dll':'rexgpu-native.dll'}
for row in manifest['files']:
    if row['group'] == 'tu3' and row['destination'] in runtime:
        shutil.copy2(root/'compatibility-v16/ModdedTU3/out'/runtime[row['destination']], installer/row['source'])
    path = installer/row['source']
    row.update(size=path.stat().st_size, sha256=digest(path))

target = root/'releases/PDZ-Reinstated-TU3-Update.zip'
backup = root/'staging/pre-ui-dispatch-fix/release/PDZ-Reinstated-TU3-Update.zip'
assert backup.is_file(), 'Preserve the previous v141 release artifacts before refreshing'
assert not target.exists(), 'Move the current update ZIP to a checked backup before refreshing'
required = set(runtime) | {'gamecontrollerdb.txt',
    'assets/pdz/ASSETS/PackageData/832751055.pkg',
    'assets/pdz/aid_darkcharacter_guns_klobb_fp_klobb/default.dbm'}
rows = [r for r in manifest['files'] if r['group'] in ('common','tu3')
        and (r['destination'] in required or r['destination'].startswith('mod_assets/'))
        and r['destination'] != 'mod_assets/updater/source.json']
assert len({r['destination'].lower() for r in rows}) == len(rows)
with zipfile.ZipFile(target,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
    hashes = {}
    for row in rows:
        path = installer/row['source']
        assert digest(path) == row['sha256']
        hashes[row['destination']] = row['sha256']
        archive.write(path,'PDZ-Recomp/'+row['destination'])
    archive.writestr('PDZ-Recomp/SHA256SUMS.json',json.dumps(hashes,indent=2))
with zipfile.ZipFile(target) as archive: assert archive.testzip() is None
path = installer/'payload/common/mod_assets/updater/source.json'
config = json.loads(path.read_text())
config['installedAssetSha256'] = digest(target)
path.write_text(json.dumps(config,indent=2)+'\n')
row = next(r for r in manifest['files'] if r['destination']=='mod_assets/updater/source.json')
row.update(size=path.stat().st_size, sha256=digest(path))
shutil.copy2(path,root/'compatibility-v16/ModdedTU3/mod_assets/updater/source.json')
(installer/'payload.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Focus and UI-dispatch corrections included in unpublished v141 payload; update ZIP verified',flush=True)
