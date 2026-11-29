"""Exercise actual scoped hearing hooks and verify their native call-site evidence."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / 'compatibility-v16/ModdedTU3'
out = project / 'out/tests/nightclub-suppressed-noise'
out.mkdir(parents=True, exist_ok=True)

def definition(source, marker):
    start = source.index(marker)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end] + '\n'

population = (project / 'src/nightclub_population.cpp').read_text()
social = (project / 'src/nightclub_suspicion.inl').read_text()
(out / 'runtime_helpers.inc').write_text(
    ''.join(definition(population, x) for x in ('bool InsideClub(', 'Point Read(')) +
    ''.join(definition(social, x) for x in ('bool SocialMission(', 'uint32_t SocialPlayer(')))
stock = root / 'compatibility-v16/StockTU3'
unit = 'pdzstocktu3_recomp.16.cpp'
assert not (project / 'generated-patched' / unit).exists(), 'Re-audit overridden shot processing'
native = definition((stock / 'generated/default' / unit).read_text(), 'DEFINE_REX_FUNC(sub_8223FC00)')
assert 'ctx.lr = 0x822405E0;\n\tsub_8226FFD8(ctx, base);' in native
assert 'sub_8217A1C8(ctx, base);' in native, 'Keep native near-miss processing separate'
for unit, function in (('180', '8224F0E0'), ('35', '822594D0'), ('37', '8224C608')):
    native = definition((stock / f'generated/default/pdzstocktu3_recomp.{unit}.cpp').read_text(),
                        f'DEFINE_REX_FUNC(sub_{function})')
    assert '83(r3)' in native and '65(r3)' in native and '// and ' in native

clang = root / 'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
objdump = clang.with_name('llvm-objdump.exe')
machine = subprocess.check_output([str(objdump), '-d', '--x86-asm-syntax=intel',
    '--disassemble-symbols=__imp__sub_8223FC00', str(stock / 'out/pdzstocktu3_recomp.16.cpp.obj')], text=True)
assert '0x822405e0' in machine.lower(), 'Optimized native object must retain the hearing call-site LR'
obj = out / 'test.obj'
exe = out / 'test.exe'
commands = [
    [str(clang), '-std=c++23', '-O1', '-D_DLL', '-D_MT', '-Xclang', '--dependent-lib=msvcrt',
     '-I' + str(out), str(project / 'tests/nightclub_suppressed_noise_test.cpp'), '-c', '-o', str(obj)],
    [str(clang), str(obj), '-fuse-ld=lld-link', '-Xlinker', '/NODEFAULTLIB:libcmt',
     '-Xlinker', '/DEFAULTLIB:msvcrt', '-Xlinker', '/DEFAULTLIB:msvcprt', '-Xlinker',
     '/DEFAULTLIB:ucrt', '-Xlinker', '/DEFAULTLIB:vcruntime', '-o', str(exe)],
    [str(exe)],
]
vcvars = r'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat'
script = out / 'run.cmd'
script.write_text('@echo off\ncall "' + vcvars + '" >nul\nif errorlevel 1 exit /b 1\n' +
    '\n'.join(subprocess.list2cmdline(c) + '\nif errorlevel 1 exit /b 1' for c in commands) + '\n')
subprocess.run(['cmd.exe', '/d', '/c', str(script)], check=True)
print('Native suppressor getters, hearing call site, optimized LR store and actual hook tests passed')
