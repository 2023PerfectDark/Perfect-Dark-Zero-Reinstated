"""Offline migration test: the published v142 updater installs the v143 package.

Like test-v142-legacy-update.py (the v140 helper), but the old installation is a
real v142 one: its root runtime files and updater helper come from the published
v142 update ZIP (releases/PDZ-Reinstated-TU3-Update-pre-v143.zip). The v142 helper
accepts all ten root runtime files directly, so after the update every one must be
the v143 file, the bridge must change nothing, and personal files must survive.
The game launch is intercepted; nothing is downloaded and the real installation
is not touched. Compile staging/test-runtime-update-bridge.exe first.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import time
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PREVIOUS = ROOT / 'releases/PDZ-Reinstated-TU3-Update-pre-v143.zip'
EXTRAS = (
    'rexgpu-native.dll', 'amd_fidelityfx_loader_vk.dll',
    'amd_fidelityfx_upscaler_vk.dll', 'amd_fidelityfx_framegeneration_vk.dll',
    'nvngx_dlss.dll', 'nvngx_dlssg.dll', 'libxess.dll',
)
CORE = ('PDZReinstatedTU3.exe', 'rexruntime.dll', 'rexgpu-xenos.dll')
ALL = CORE + EXTRAS


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest().upper()


def quote(value):
    return "'" + str(value).replace("'", "''") + "'"


def run(command, log):
    result = subprocess.run(command, text=True, capture_output=True, timeout=600)
    log.write_text(result.stdout + result.stderr, encoding='utf-8')
    if result.returncode:
        raise RuntimeError(f'{log.name}: {result.returncode}\n{(result.stdout + result.stderr)[-5000:]}')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('archive', type=Path)
    parser.add_argument('--probe', type=Path, default=ROOT / 'staging/test-runtime-update-bridge.exe')
    args = parser.parse_args()
    archive_path = args.archive.resolve()
    assert archive_path != PREVIOUS.resolve()
    work = ROOT / 'staging' / f'v143-from-v142-update-{time.time_ns()}'
    install = work / 'installation'
    install.mkdir(parents=True)
    with zipfile.ZipFile(PREVIOUS) as old:
        helper = old.read('PDZ-Recomp/mod_assets/updater/update.ps1').decode('utf-8-sig')
        old_manifest = json.loads(old.read('PDZ-Recomp/SHA256SUMS.json'))
        for name in ALL:
            (install / name).write_bytes(old.read('PDZ-Recomp/' + name))
            assert digest(install / name) == old_manifest[name].upper(), name
        # The installed v142 keeps the bridge's compatibility copies too.
        for name in EXTRAS:
            target = install / 'mod_assets/updater/runtime-2.2' / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(old.read('PDZ-Recomp/mod_assets/updater/runtime-2.2/' + name))
    with zipfile.ZipFile(archive_path) as archive:
        manifest = json.loads(archive.read('PDZ-Recomp/SHA256SUMS.json'))
        for name, expected in manifest.items():
            with archive.open('PDZ-Recomp/' + name) as stream:
                actual = hashlib.file_digest(stream, 'sha256').hexdigest()
            assert actual.lower() == expected.lower(), name
        for name in EXTRAS:
            assert manifest[name].lower() == manifest['mod_assets/updater/runtime-2.2/' + name].lower(), name
    changed = [name for name in ALL if manifest[name].upper() != digest(install / name)]
    assert changed, 'The v143 package does not change any runtime file'
    sentinels = {
        'settings/settings.toml': 'Keep my personal graphics settings',
        'settings/hardware.toml': 'pdz_fov = 120.0\npdz_campaign_rules = 1\n',
        'user/mod-progress/mp-characters.cfg': 'Keep my customized characters',
        'user/profiles/test.save': 'Keep my save data',
        'shadercache/personal.bin': 'Keep my shader cache',
        'mod_assets/mine/personal.txt': 'Keep a personal mod asset',
    }
    for name, content in sentinels.items():
        path = install / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding='utf-8')
    source = install / 'mod_assets/updater/source.json'
    source.parent.mkdir(parents=True, exist_ok=True)
    config = dict(repository='2023PerfectDark/Perfect-Dark-Zero-Reinstated',
                  asset='PDZ-Reinstated-TU3-Update.zip', installedTag='PDZInstaller',
                  installedPublishedAt='2026-11-28T00:00:00Z',
                  installedAssetSha256=hashlib.sha256(PREVIOUS.read_bytes()).hexdigest().upper(),
                  preserveSentinel='existing update source')
    source.write_text(json.dumps(config), encoding='utf-8')
    expected = digest(archive_path)
    assert config['installedAssetSha256'] != expected

    normalized = helper.replace('\r\n', '\n')
    prefix = normalized[:normalized.index("try {\n  NoLinks $work")]
    extraction_start = normalized.index('  $archive = [IO.Compression.ZipFile]::OpenRead($zipPath)')
    extraction_end = normalized.index("\n} catch {\n  State 'error'", extraction_start)
    staging_script = work / 'v142-stage.ps1'
    staging_script.write_text(prefix + '\n$zipPath=' + quote(archive_path) +
                              '\n$expected=' + quote(expected) +
                              "\n$published='2026-11-29T00:00:00Z'" +
                              "\n$release=@{tag_name='PDZInstaller'}\n" +
                              normalized[extraction_start:extraction_end], encoding='utf-8-sig')
    ps = ['powershell.exe', '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass']
    run(ps + ['-File', str(staging_script), '-Action', 'Download', '-Root', str(install)], work / 'stage.log')
    plan = json.loads((install / '.pdz-update/plan.json').read_text(encoding='utf-8-sig'))
    names = {entry['name'] for entry in plan['files']}
    for name in ALL:
        assert name in names, f'The v142 updater skipped {name}'
    for name in EXTRAS:
        assert 'mod_assets/updater/runtime-2.2/' + name in names, name
    for name in ('mod_assets/mission0/english/scientist-elevator.wav', 'mod_assets/mission0/german/scientist-elevator.wav'):
        assert name in names, name

    old_script = work / 'v142-install.ps1'
    old_script.write_text(helper, encoding='utf-8-sig')
    wrapper = work / 'install-wrapper.ps1'
    wrapper.write_text("""$ErrorActionPreference='Stop'
function Start-Process {
 param([string]$FilePath,[string]$WorkingDirectory,[string]$WindowStyle)
 if($FilePath -ne (Join-Path $WorkingDirectory 'PDZReinstatedTU3.exe')){throw 'Unexpected relaunch'}
 if($WindowStyle -ne 'Hidden'){throw 'Unexpected window style'}
 [IO.File]::WriteAllText((Join-Path $WorkingDirectory '.pdz-update/launch-intercepted.txt'),$FilePath)
}
& """ + quote(old_script) + ' -Action Install -Root ' + quote(install) +
                       ' -GameProcessId 2147483647\n', encoding='utf-8-sig')
    run(ps + ['-File', str(wrapper)], work / 'install.log')
    assert (install / '.pdz-update/launch-intercepted.txt').is_file()
    assert (install / '.pdz-update/success.json').is_file()
    for entry in plan['files']:
        assert digest(install / entry['name']) == entry['sha256'].upper(), entry['name']
    for name in ALL:
        assert digest(install / name) == manifest[name].upper(), name
    for name, content in sentinels.items():
        assert (install / name).read_text(encoding='utf-8') == content, name
    updated = json.loads(source.read_text(encoding='utf-8-sig'))
    assert updated['installedAssetSha256'].upper() == expected
    for key in ('repository', 'asset', 'preserveSentinel'):
        assert updated[key] == config[key], key

    # The v143 EXE's startup bridge: nothing to do, and the native plugin loads.
    before = {name: (install / name).stat().st_mtime_ns for name in ALL}
    run([str(args.probe.resolve()), '--installed-root', str(install)], work / 'bridge.log')
    run([str(args.probe.resolve()), '--installed-root', str(install)], work / 'bridge-repeat.log')
    assert before == {name: (install / name).stat().st_mtime_ns for name in ALL}, 'The bridge changed files'

    report = dict(result='passed', archive=str(archive_path), sha256=expected,
                  previous=str(PREVIOUS), previous_sha256=hashlib.sha256(PREVIOUS.read_bytes()).hexdigest().upper(),
                  helper_sha256=hashlib.sha256(helper.encode()).hexdigest().upper(),
                  changed_runtime_files=changed, manifest_files=len(manifest), plan_files=len(plan['files']),
                  runtime={name: manifest[name] for name in ALL}, protected_files=list(sentinels),
                  native_plugin_load='passed', repeat_migration='unchanged',
                  source_configuration='preserved and version updated')
    (work / 'validation.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print('PASS: the published v142 updater installs v143 over v142: every file verified, personal data kept, bridge unchanged.')
    print(work / 'validation.json')


if __name__ == '__main__':
    main()
