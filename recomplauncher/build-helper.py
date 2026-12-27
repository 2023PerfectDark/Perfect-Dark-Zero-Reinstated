"""Compile the portable setup helper. Invoke from a Windows checkout of this tag."""
import hashlib,json,os,subprocess,sys
from pathlib import Path

def checked(p):
    p=p.absolute()
    if p.resolve()!=p or any(x.exists() and getattr(x.lstat(),'st_file_attributes',0)&1024 for x in (p,*p.parents)):
        raise ValueError('Choose a path without links or junctions')
    return p

if len(sys.argv)!=3:raise SystemExit('build-helper.py <v148 installer tools folder> <fresh output folder>')
src=checked(Path(__file__).parent/'setup')
tools=checked(Path(sys.argv[1]))
dest=checked(Path(sys.argv[2]))
dest.mkdir()
work=dest/'pdz-prepare/tools'
work.mkdir(parents=True)
for entry in json.loads(checked(src/'rev1-tools.json').read_bytes()):
    key=entry['source']
    if key not in ('tools/rev1-image.exe','tools/rexruntime.dll','tools/rev1-tu3.delta'):raise ValueError(key)
    blob=checked(tools/Path(key).name).read_bytes()
    if hashlib.sha256(blob).hexdigest()!=entry['sha256']:raise ValueError('Mismatched tool '+key)
    with (work/Path(key).name).open('xb') as f:f.write(blob)
csc=checked(Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe')
resources=['retail-index.json','rev1-index.json','rev1-tools.json','tu3.json','extras.json']
sources=['Readers.cs','Rev1.cs','Prepare.cs','ReinstatedExtras.cs']
subprocess.run([str(csc),'/nologo','/target:exe','/platform:x64','/optimize+','/nowarn:0649',
    '/win32manifest:'+str(checked(src/'prepare.manifest')),'/out:'+str(dest/'PDZPrepare.exe'),
    '/r:System.Web.Extensions.dll','/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll',
    *['/resource:'+str(checked(src/r))+','+r for r in resources],
    *[str(checked(src/s)) for s in sources]],check=True,cwd=dest)
