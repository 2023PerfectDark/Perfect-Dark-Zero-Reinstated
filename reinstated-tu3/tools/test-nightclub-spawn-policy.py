"""Build and run the production Nightclub placement-policy regression tests."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
out = project / "out/tests/nightclub-spawn-policy"
out.mkdir(parents=True, exist_ok=True)
compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
if not compiler.is_file() or not vcvars.is_file():
    raise SystemExit("Nightclub tests require the workspace Clang and installed Visual Studio toolchain")
obj = out / "nightclub_spawn_policy_test.obj"
exe = out / "nightclub_spawn_policy_test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     str(project / "tests/nightclub_spawn_policy_test.cpp"), "-c", "-o", str(obj)],
    [str(compiler), str(obj), "-fuse-ld=lld-link", "-Xlinker", "/NODEFAULTLIB:libcmt",
     "-Xlinker", "/DEFAULTLIB:msvcrt", "-Xlinker", "/DEFAULTLIB:msvcprt", "-Xlinker",
     "/DEFAULTLIB:ucrt", "-Xlinker", "/DEFAULTLIB:vcruntime", "-o", str(exe)],
    [str(exe)],
]
script = out / "run.cmd"
script.write_text(
    '@echo off\ncall "' + str(vcvars) + '" >nul\nif errorlevel 1 exit /b 1\n' +
    "\n".join(subprocess.list2cmdline(command) + "\nif errorlevel 1 exit /b 1" for command in commands) +
    "\n", encoding="utf-8")
subprocess.run(["cmd.exe", "/d", "/c", str(script)], check=True)
