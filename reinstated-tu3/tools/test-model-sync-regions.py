"""Exercise the production model-sync preflight and native generated copies."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root/'compatibility-v16/ModdedTU3'
out = project/'out/tests/model-sync-regions'
out.mkdir(parents=True,exist_ok=True)
source = (root/'compatibility-v16/StockTU3/generated/default/pdzstocktu3_recomp.69.cpp').read_text()
start = source.index('DEFINE_REX_FUNC(sub_8270B238) {')
end = source.index('\nDEFINE_REX_FUNC(',start+1)
(out/'native_model_sync.inc').write_text(source[start:end])
compiler = root/'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
obj = out/'model_sync_regions_test.obj'
exe = out/'model_sync_regions_test.exe'
subprocess.run([str(compiler),'-std=c++23','-O1','-D_DLL','-D_MT','-Xclang','--dependent-lib=msvcrt',
    '-I'+str(out),str(project/'tests/model_sync_regions_test.cpp'),'-c','-o',str(obj)],check=True)
subprocess.run([str(compiler),str(obj),'-fuse-ld=lld-link','-Xlinker','/NODEFAULTLIB:libcmt',
    '-Xlinker','/DEFAULTLIB:msvcrt','-Xlinker','/DEFAULTLIB:msvcprt','-Xlinker','/DEFAULTLIB:ucrt',
    '-Xlinker','/DEFAULTLIB:vcruntime','-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
