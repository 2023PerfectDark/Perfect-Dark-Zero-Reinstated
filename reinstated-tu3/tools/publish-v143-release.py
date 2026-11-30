"""Publish the authorized v143 release after local and GitHub digest checks.

Run without --publish first (reads the live release only). Never run this without
the owner's explicit go-ahead: it replaces public downloads."""
from pathlib import Path
import argparse,hashlib,importlib.util,json,re,urllib.request

root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('publisher',root/'tools/publish-v140-release.py')
api=importlib.util.module_from_spec(spec);spec.loader.exec_module(api)
repo='repos/'+api.REPO
def digest(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def checked(asset,path):
    assert asset['state']=='uploaded' and asset['size']==path.stat().st_size
    assert asset.get('digest')=='sha256:'+digest(path),asset['name']

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--publish',action='store_true')
    args=parser.parse_args();token=api.credentials()
    release=api.request(repo+'/releases/tags/PDZInstaller',token)
    assert release['id']==424974360 and not release['draft'] and not release['prerelease']
    if not args.publish:
        print(json.dumps({k:release[k] for k in ('id','name','html_url','assets')},indent=2));return
    paths=[root/'releases/Perfect.Dark.Zero.Reinstated.v143.zip',
           root/'releases/PDZ-Reinstated-TU3-Update.zip',root/'releases/SHA256SUMS-v143.txt']
    expected={name:value for value,name in (line.split() for line in paths[-1].read_text().splitlines())}
    for path in paths[:2]:assert digest(path)==expected[path.name]
    assert json.loads((root/'installer/payload/common/mod_assets/updater/source.json').read_text())['installedAssetSha256']==expected[paths[1].name]
    backup=root/'staging/github-pre-v143';backup.mkdir(exist_ok=True)
    if not (backup/'release.json').exists():
        (backup/'release.json').write_text(json.dumps(release,indent=2),encoding='utf-8')
    backups={}
    for asset in release['assets']:
        if asset['name'].endswith('.v143.pending') or asset['name'] in (paths[0].name,paths[2].name):continue
        previous=backup/asset['name']
        candidates=[previous,root/'releases'/asset['name']]
        if asset['name']=='PDZ-Reinstated-TU3-Update.zip':
            candidates=list((root/'releases').glob('PDZ-Reinstated-TU3-Update-pre-*.zip'))+candidates
        valid=next((p for p in candidates if p.is_file() and p.stat().st_size==asset['size'] and
                    'sha256:'+digest(p)==asset.get('digest')),None)
        if valid is None:
            print('Backing up '+asset['name'],flush=True)
            req=urllib.request.Request(asset['browser_download_url'],headers={'User-Agent':'Reinstated-release-backup'})
            with urllib.request.urlopen(req,timeout=60) as response,previous.open('wb') as out:
                while chunk:=response.read(1024*1024):out.write(chunk)
            checked(asset,previous);valid=previous
        backups[asset['name']]=str(valid)
    (backup/'local-artifacts.json').write_text(json.dumps(backups,indent=2))
    staged=[]
    # All new files must be uploaded and digest-verified before replacing the old updater ZIP.
    for path in paths:
        assets=api.request(repo+'/releases/'+str(release['id'])+'/assets',token)
        direct=next((a for a in assets if a['name']==path.name and a.get('digest')=='sha256:'+digest(path)),None)
        pending=next((a for a in assets if a['name']==path.name+'.v143.pending'),None)
        if pending and not (pending.get('state')=='uploaded' and pending.get('size')==path.stat().st_size and
                            pending.get('digest')=='sha256:'+digest(path)):
            api.request(repo+'/releases/assets/'+str(pending['id']),token,'DELETE')
            pending=None
        if direct:asset=direct
        elif pending:asset=pending
        else:
            print('Uploading '+path.name+' ('+str(path.stat().st_size)+' bytes)',flush=True)
            asset=api.upload(release['id'],path,token,path.name+'.v143.pending')
        checked(asset,path);staged.append((path,asset));print('Verified '+path.name,flush=True)
    retired=[]
    for path,asset in staged:
        if asset['name']==path.name:continue
        assets=api.request(repo+'/releases/'+str(release['id'])+'/assets',token)
        old=next((a for a in assets if a['name']==path.name),None)
        if old:
            api.request(repo+'/releases/assets/'+str(old['id']),token,'PATCH',{'name':path.name+'.pre-v143'})
            retired.append(old)
        try:api.request(repo+'/releases/assets/'+str(asset['id']),token,'PATCH',{'name':path.name})
        except Exception:
            if old:api.request(repo+'/releases/assets/'+str(old['id']),token,'PATCH',{'name':path.name})
            raise
    api.request(repo+'/releases/'+str(release['id']),token,'PATCH',{
        'name':'Perfect Dark Zero Reinstated 2.2 — Installer Update v143',
        'body':(root/'staging/v143-release-body.txt').read_text(encoding='utf-8'),
        'make_latest':'true','draft':False,'prerelease':False})
    latest=api.request(repo+'/releases/latest',token);assert latest['id']==release['id']
    remote={a['name']:a for a in latest['assets']}
    for path in paths:checked(remote[path.name],path)
    # Remove superseded release assets only after every replacement is verified.
    for asset in latest['assets']:
        match=re.fullmatch(r'(?:Perfect\.Dark\.Zero\.Reinstated\.v(\d+)\.zip|SHA256SUMS-v(\d+)\.txt)',asset['name'])
        obsolete=bool(match and int(match.group(1) or match.group(2))<143)
        obsolete=obsolete or asset['id'] in {a['id'] for a in retired}
        obsolete=obsolete or (asset['name']=='PDZ-Reinstated-TU3-Update.zip.pre-v143' and asset['name'] in backups)
        obsolete=obsolete or any(asset['name']==p.name+'.v143.pending' and
                                remote[p.name]['digest']==asset.get('digest') for p in paths)
        if obsolete:
            api.request(repo+'/releases/assets/'+str(asset['id']),token,'DELETE')
            print('Replaced '+asset['name'],flush=True)
    latest=api.request(repo+'/releases/latest',token)
    remote={a['name']:a for a in latest['assets']}
    assert set(remote)=={p.name for p in paths},list(remote)
    for path in paths:checked(remote[path.name],path)
    receipt={'release':latest['html_url'],'name':latest['name'],'latest':True,
             'assets':[{k:a[k] for k in ('id','name','digest','size','browser_download_url')} for a in latest['assets']]}
    (root/'staging/v143-published.json').write_text(json.dumps(receipt,indent=2),encoding='utf-8')
    print(json.dumps(receipt,indent=2),flush=True)
if __name__=='__main__':main()
