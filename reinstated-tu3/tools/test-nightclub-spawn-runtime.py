"""Compile actual Nightclub visibility/path functions with native trace stubs."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
out = project / "out/tests/nightclub-spawn-runtime"
out.mkdir(parents=True, exist_ok=True)

def definition(source, marker, semicolon=False):
    start = source.index(marker)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    if semicolon:
        assert source[end] == ";"
        end += 1
    return source[start:end] + "\n"

source = (project / "src/nightclub_population.cpp").read_text()
(out / "spawn_runtime_types.inc").write_text("\n".join(
    definition(source, marker, True) for marker in
    ("struct Actor {", "struct Observer {", "struct AuthoredFloorAnchor {", "struct Probe {")))
(out / "spawn_runtime_functions.inc").write_text("\n".join(
    definition(source, marker) for marker in ("bool InsideClub(", "unsigned PopulationCopies(",
        "bool Ray(", "bool HiddenPlacement(", "bool AuthoredFloorPath(")))

compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
obj, exe = out / "test.obj", out / "test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     "-I" + str(out), str(project / "tests/nightclub_spawn_runtime_test.cpp"), "-c", "-o", str(obj)],
    [str(compiler), str(obj), "-fuse-ld=lld-link", "-Xlinker", "/NODEFAULTLIB:libcmt",
     "-Xlinker", "/DEFAULTLIB:msvcrt", "-Xlinker", "/DEFAULTLIB:msvcprt", "-Xlinker",
     "/DEFAULTLIB:ucrt", "-Xlinker", "/DEFAULTLIB:vcruntime", "-o", str(exe)],
    [str(exe)],
]
script = out / "run.cmd"
script.write_text('@echo off\ncall "' + str(vcvars) + '" >nul\nif errorlevel 1 exit /b 1\n' +
    "\n".join(subprocess.list2cmdline(command) + "\nif errorlevel 1 exit /b 1" for command in commands) + "\n")
subprocess.run(["cmd.exe", "/d", "/c", str(script)], check=True)
