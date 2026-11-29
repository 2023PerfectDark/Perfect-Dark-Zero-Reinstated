"""Compile the unchanged availability policy and hook with read-only guest stubs."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
out = project / "out/tests/mission-access"
out.mkdir(parents=True, exist_ok=True)
source = (project / "src/mission_access.cpp").read_text()
start = source.index("bool PerfectAgentTestAvailable(")
(out / "mission_access_hook.inc").write_text("namespace pdz_mission_access {\n" + source[start:])
compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
if not compiler.is_file() or not vcvars.is_file():
    raise SystemExit("Mission-access tests require the workspace Clang and installed Visual Studio toolchain")
obj = out / "mission_access_test.obj"
exe = out / "mission_access_test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     "-I" + str(out), str(project / "tests/mission_access_test.cpp"), "-c", "-o", str(obj)],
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
