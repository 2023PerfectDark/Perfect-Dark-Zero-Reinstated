"""Run the actual Modern health hook and native recovery routine with checked memory."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / 'compatibility-v16/ModdedTU3'
out = project / 'out/tests/modern-health'
out.mkdir(parents=True, exist_ok=True)

def definition(text, marker):
    start = text.index(marker)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end] + '\n'

production = (project / 'src/campaign_rules.cpp').read_text()
(out / 'modern_health_helpers.inc').write_text('\n'.join(
    definition(production, marker) for marker in
    ('int Rules(', 'float ReadFloat(', 'void StoreFloat(', 'bool LocalPlayer(', 'void RecoverCheckpoint(')))
(out / 'modern_health_hook.inc').write_text(definition(production, 'REX_HOOK_RAW(sub_825A7848)'))
stock = root / 'compatibility-v16/StockTU3/generated/default'
native = definition((stock / 'pdzstocktu3_recomp.61.cpp').read_text(), 'DEFINE_REX_FUNC(sub_825A7848)')
assert 'if (!ctx.cr6.lt) goto loc_825A7998;' in native
assert 'ctx.r11.u32 + 2572' in native and 'ctx.r11.u32 + 336' in native
(out / 'native_health_recovery.inc').write_text(native.replace('DEFINE_REX_FUNC(sub_825A7848)', 'DEFINE_REX_FUNC(NativeRecovery)', 1))
setter = definition((stock / 'pdzstocktu3_recomp.29.cpp').read_text(), 'DEFINE_REX_FUNC(sub_825A9468)')
(out / 'native_health_setter.inc').write_text(setter)

compiler = root / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
vcvars = Path(r'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat')
obj, exe = out / 'modern_health_test.obj', out / 'modern_health_test.exe'
commands = [
    [str(compiler), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
     '-I' + str(out), str(project / 'tests/modern_health_test.cpp'), '-c', '-o', str(obj)],
    [str(compiler), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
     '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt', '-Xlinker',
     '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)],
    [str(exe)],
]
script = out / 'run.cmd'
script.write_text('@echo off\ncall "' + str(vcvars) + '" >nul\nif errorlevel 1 exit /b 1\n' +
    '\n'.join(subprocess.list2cmdline(command) + '\nif errorlevel 1 exit /b 1' for command in commands) + '\n')
subprocess.run(['cmd.exe', '/d', '/c', str(script)], check=True)
