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
# Original play style: the added guards and their pending (later) spawns stop,
# and with them the stair and parking guards, which are built from copies. The
# dancing crowd keeps its own count. (Modern and Classic are unchanged.)
assert '#include "game_cvars.h"' in source
assert 'bool OriginalStyle(){return REXCVAR_GET(pdz_campaign_rules)==0;}' in source
assert 'return CopiesForStyle(OriginalStyle(),body>=79&&body<=82,PopulationCopies(p,body));' in source
assert 'a.guard_quota.Initialize(Read(base,a.setup+4),ExtraCopies(base,a),a.copies);' in source
assert 'if(a.copies>=ExtraCopies(base,a))continue;' in source
assert 'style_reported=false;' in source[source.index('void LevelEnded() {'):source.index('void Tick(')]
policy = (project / "src/nightclub_spawn_policy.h").read_text()
assert 'return original_style && !guest ? 0u : copies;' in policy
assert 'if(!a.clone||LeaveMember(a.address)||DoorMember(a.address)' in (project / "src/door_guards.inl").read_text()
assert '!a.clone||!SocialGuard(base,a.address)' in (project / "src/leave_encounter.inl").read_text()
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
