"""Read-only public update checks in isolated installations; never installs.

Run only after publishing the final v143 artifacts (it needs the publication
receipt and the saved pre-v143 release metadata). Each published helper executes
its real Check action: v140 and v142 must report the update as available, v143
as current. The fixtures contain placeholder EXEs and no user data.
"""
from pathlib import Path
import argparse
import json
import subprocess
import time
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ASSET = 'PDZ-Reinstated-TU3-Update.zip'
HELPER = 'PDZ-Recomp/mod_assets/updater/update.ps1'


def quote(value):
    return "'" + str(value).replace("'", "''") + "'"


def load(path):
    return json.loads((ROOT / path).read_text(encoding='utf-8'))


def zipped_helper(name):
    with zipfile.ZipFile(ROOT / 'releases' / name) as archive:
        return archive.read(HELPER)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check-public', action='store_true', required=True)
    parser.parse_args()
    receipt = load('staging/v143-published.json')
    published = next(a for a in receipt['assets'] if a['name'] == ASSET)
    current = load('installer/payload/common/mod_assets/updater/source.json')
    assert current['installedAssetSha256'].lower() == published['digest'].removeprefix('sha256:').lower()

    def installed(release):
        """The update source an installation of that release has recorded."""
        asset = next(a for a in release['assets'] if a['name'] == ASSET)
        config = dict(current)
        config.update(installedAssetSha256=asset['digest'].removeprefix('sha256:'),
                      installedPublishedAt=asset['updated_at'], installedTag=release['tag_name'])
        assert config['installedAssetSha256'] != current['installedAssetSha256']
        return config

    cases = (
        ('v140', installed(load('staging/github-pre-v142/release.json')),
         zipped_helper('PDZ-Reinstated-TU3-Update-pre-v141.zip'), 'available'),
        ('v142', installed(load('staging/github-pre-v143/release.json')),
         zipped_helper('PDZ-Reinstated-TU3-Update-pre-v143.zip'), 'available'),
        ('v143', current, (ROOT / 'installer/payload/common/mod_assets/updater/update.ps1').read_bytes(), 'current'),
    )
    work = ROOT / 'staging' / ('public-update-check-' + str(time.time_ns()))
    work.mkdir()
    results = []
    for name, config, helper, expected in cases:
        install = work / name
        helper_path = install / 'mod_assets/updater/update.ps1'
        helper_path.parent.mkdir(parents=True)
        helper_path.write_bytes(helper)
        (helper_path.parent / 'source.json').write_text(json.dumps(config), encoding='utf-8')
        (install / 'PDZReinstatedTU3.exe').write_text('Read-only update-check fixture; not executable.', encoding='utf-8')
        command = ('& ([scriptblock]::Create([IO.File]::ReadAllText(' + quote(helper_path) +
                   '))) -Action Check -Root ' + quote(install))
        process = subprocess.run(['powershell.exe', '-NoLogo', '-NoProfile', '-NonInteractive', '-Command', command],
                                 capture_output=True, text=True, timeout=75)
        (install / 'check.log').write_text(process.stdout + process.stderr, encoding='utf-8')
        status = (install / '.pdz-update/status.txt').read_text(encoding='utf-8-sig').splitlines()
        result = dict(build=name, expected=expected, phase=status[0], message=status[2], exit_code=process.returncode)
        results.append(result)
        print(json.dumps(result), flush=True)
        assert process.returncode == 0 and status[0] == expected, result
        assert not (install / '.pdz-update/download.zip').exists()
        assert not (install / '.pdz-update/plan.json').exists()
        assert (install / 'PDZReinstatedTU3.exe').read_text().startswith('Read-only')
    (work / 'validation.json').write_text(json.dumps(dict(published_digest=published['digest'], checks=results), indent=2) + '\n',
                                          encoding='utf-8')
    print(work / 'validation.json')


if __name__ == '__main__':
    main()
