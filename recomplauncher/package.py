"""Portable package builder. Run alongside recomplauncher.json. Python 3.11+, jsonschema."""
from pathlib import Path, PurePosixPath
import hashlib, json, zipfile, sys

HOST = 'PDZReinstatedTU3.exe'
REPO = '2023PerfectDark/Perfect-Dark-Zero-Reinstated'
PACKAGE = 'PDZ-Reinstated-RecompLauncher-v148.1-Windows-x64.zip'
def checked(p):
    p = p.absolute()
    if p.resolve() != p or any(t.exists() and getattr(t.lstat(),'st_file_attributes',0)&1024 for t in (p,*p.parents)):
        raise ValueError('Linked path: '+str(p))
    return p

def sha(path):
    with checked(path).open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def files(payload, host, helper):
    manifest = checked(payload/'payload.json')
    if sha(manifest) != 'e42c4dd066bc03b67bfc459bccbc003da243609e30c17f578be66b800490177b':
        raise ValueError('Expected v148 payload manifest')
    rows = json.loads(manifest.read_bytes())['files']
    runtime = {'rexruntime.dll','rexgpu-xenos.dll','rexgpu-native.dll','libxess.dll',
               'amd_fidelityfx_framegeneration_vk.dll','amd_fidelityfx_loader_vk.dll',
               'amd_fidelityfx_upscaler_vk.dll', 'gamecontrollerdb.txt', 'LICENSE','LICENSE.mousehook',
               'mod_assets/updater/changelog.txt'}
    package = {HOST:host}
    for r in rows:
        name = r['destination']
        if r['group'] not in ('tu3','common') or not (name in runtime or name.startswith(('licenses/','mod_assets/licenses/'))):
            continue
        src = checked(payload/r['source'])
        if not src.is_relative_to(payload) or sha(src) != r['sha256'] or src.stat().st_size != r['size']:
            raise ValueError('Unexpected runtime file: '+name)
        package[name] = src
    if len(package)!=51 or not runtime.issubset(package):
        raise ValueError('Incomplete runtime')
    package['PDZPrepare.exe'] = helper/'PDZPrepare.exe'
    for row in json.loads(checked(payload/'rev1-tools.json').read_bytes()):
        name = 'pdz-prepare/'+row['source']
        if name not in ('pdz-prepare/tools/rev1-image.exe','pdz-prepare/tools/rev1-tu3.delta','pdz-prepare/tools/rexruntime.dll'):
            raise ValueError(name)
        if sha(helper/name)!=row['sha256']: raise ValueError(name)
        package[name]=helper/name
    cfg=helper/'PDZPrepare.exe.config'
    if cfg.is_file(): package[cfg.name]=cfg
    return package

def pack(payload, host, helper, schema, dest):
    import jsonschema
    folder=checked(Path(__file__).absolute().parents[1])
    entries=files(checked(payload), checked(host), checked(helper))
    for name in ('recomplauncher.json','RecompLauncher.md'):
        entries[name]=folder/name
    spec=json.loads(checked(entries['recomplauncher.json']).read_bytes())
    jsonschema.validate(spec, json.loads(checked(schema).read_bytes()))
    if spec.get('repo')!=REPO or spec['start']['program']!=[HOST] or spec['prepare']['program']!=['PDZPrepare.exe']:
        raise ValueError('Incorrect manifest targets')
    dest=checked(dest)/PACKAGE
    with zipfile.ZipFile(dest, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name,path in sorted(entries.items()):
            rel=PurePosixPath(name)
            if rel.is_absolute() or '..' in rel.parts or ':' in name or '\\' in name: raise ValueError(name)
            z.write(checked(path), name)
    with zipfile.ZipFile(dest) as z:
        if len(set(n.lower() for n in z.namelist()))!=len(entries):raise ValueError('Duplicate file')
        for name,path in entries.items():
            with z.open(name) as f:
                if hashlib.file_digest(f,'sha256').hexdigest()!=sha(path):raise ValueError(name)
    line=sha(dest)+'  '+dest.name
    with dest.with_suffix('.zip.sha256').open('x',encoding='ascii',newline='\n') as f: f.write(line+'\n')
    print(line, dest.stat().st_size, len(entries), 'files')

if __name__=='__main__':
    if len(sys.argv)!=6: raise SystemExit('package.py <v148 installer payload parent> <launcher host exe> <helper folder> <schema.json> <fresh output folder>')
    pack(*(Path(s) for s in sys.argv[1:]))
