"""Read-only public update checks in isolated installations; never installs.

Run only after publishing the final artifacts. Both original helpers execute
their real Check action. The fixtures contain placeholder EXEs and no user data.
"""
from pathlib import Path
import argparse
import json
import subprocess
import time
import zipfile

ROOT=Path(__file__).resolve().parents[1]


def quote(value):
    return "'"+str(value).replace("'","''")+"'"


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--check-public',action='store_true',required=True)
    args=parser.parse_args()
    receipt=json.loads((ROOT/'staging/v142-published.json').read_text(encoding='utf-8'))
    published=next(a for a in receipt['assets'] if a['name']=='PDZ-Reinstated-TU3-Update.zip')
    previous=json.loads((ROOT/'staging/github-pre-v142/release.json').read_text(encoding='utf-8'))
    old_asset=next(a for a in previous['assets'] if a['name']=='PDZ-Reinstated-TU3-Update.zip')
    current=json.loads((ROOT/'installer/payload/common/mod_assets/updater/source.json').read_text(encoding='utf-8'))
    assert current['installedAssetSha256'].lower()==published['digest'].removeprefix('sha256:').lower()
    old=dict(current)
    old.update(installedAssetSha256=old_asset['digest'].removeprefix('sha256:'),
               installedPublishedAt=old_asset['updated_at'],installedTag=previous['tag_name'])
    assert old['installedAssetSha256']!=current['installedAssetSha256']
    with zipfile.ZipFile(ROOT/'releases/PDZ-Reinstated-TU3-Update-pre-v141.zip') as archive:
        legacy_helper=archive.read('PDZ-Recomp/mod_assets/updater/update.ps1')
    current_helper=(ROOT/'installer/payload/common/mod_assets/updater/update.ps1').read_bytes()
    work=ROOT/'staging'/('public-update-check-'+str(time.time_ns()))
    work.mkdir()
    results=[]
    for name,config,helper,expected in (
        ('v140',old,legacy_helper,'available'),('v142',current,current_helper,'current')):
        install=work/name
        helper_path=install/'mod_assets/updater/update.ps1'
        helper_path.parent.mkdir(parents=True)
        helper_path.write_bytes(helper)
        (helper_path.parent/'source.json').write_text(json.dumps(config),encoding='utf-8')
        (install/'PDZReinstatedTU3.exe').write_text('Read-only update-check fixture; not executable.',encoding='utf-8')
        command='& ([scriptblock]::Create([IO.File]::ReadAllText('+quote(helper_path)+'))) -Action Check -Root '+quote(install)
        process=subprocess.run(['powershell.exe','-NoLogo','-NoProfile','-NonInteractive','-Command',command],
                               capture_output=True,text=True,timeout=75)
        (install/'check.log').write_text(process.stdout+process.stderr,encoding='utf-8')
        status=(install/'.pdz-update/status.txt').read_text(encoding='utf-8-sig').splitlines()
        result=dict(build=name,expected=expected,phase=status[0],message=status[2],exit_code=process.returncode)
        results.append(result)
        print(json.dumps(result),flush=True)
        assert process.returncode==0 and status[0]==expected,result
        assert not (install/'.pdz-update/download.zip').exists()
        assert not (install/'.pdz-update/plan.json').exists()
        assert (install/'PDZReinstatedTU3.exe').read_text().startswith('Read-only')
    (work/'validation.json').write_text(json.dumps(dict(published_digest=published['digest'],checks=results),indent=2)+'\n',encoding='utf-8')
    print(work/'validation.json')


if __name__=='__main__':main()
