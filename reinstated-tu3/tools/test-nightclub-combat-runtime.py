"""Run actual Nightclub runtime/door code and firing hooks with native-call stubs."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
out = project / "out/tests/nightclub-combat-runtime"
out.mkdir(parents=True, exist_ok=True)

def definition(source, marker, semicolon=False):
    start = source.index(marker)
    opening = source.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    if semicolon:
        assert source[end] == ";"
        end += 1
    return source[start:end] + "\n"

population = (project / "src/nightclub_population.cpp").read_text()
social = (project / "src/nightclub_suspicion.inl").read_text()
ally = (project / "src/coop_ally.cpp").read_text()
(out / "runtime_actor.inc").write_text(definition(population, "struct Actor {", True))
(out / "runtime_helpers.inc").write_text(
    "\n".join(definition(population, marker) for marker in ("bool InsideClub(", "Point Read(", "void Write(")) +
    "\n".join(definition(social, marker) for marker in ("bool SocialMission(", "uint32_t SocialPlayer(", "bool Unarmed(", "bool SocialGuard(")))
(out / "runtime_entrypoints.inc").write_text(
    definition(population, "bool HoldFire(") + definition(population, "void Destroyed("))
(out / "runtime_fire_hooks.inc").write_text(
    definition(ally, "REX_HOOK_RAW(sub_8223AC88)") + definition(ally, "REX_HOOK_RAW(sub_82588040)"))

compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
if not compiler.is_file() or not vcvars.is_file():
    raise SystemExit("Nightclub runtime tests require workspace Clang and the Visual Studio toolchain")
obj = out / "nightclub_combat_runtime_test.obj"
exe = out / "nightclub_combat_runtime_test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     "-I" + str(out), str(project / "tests/nightclub_combat_runtime_test.cpp"), "-c", "-o", str(obj)],
    [str(compiler), str(obj), "-fuse-ld=lld-link", "-Xlinker", "/NODEFAULTLIB:libcmt",
     "-Xlinker", "/DEFAULTLIB:msvcrt", "-Xlinker", "/DEFAULTLIB:msvcprt", "-Xlinker",
     "/DEFAULTLIB:ucrt", "-Xlinker", "/DEFAULTLIB:vcruntime", "-o", str(exe)],
    [str(exe)],
]
script = out / "run.cmd"
script.write_text('@echo off\ncall "' + str(vcvars) + '" >nul\nif errorlevel 1 exit /b 1\n' +
    "\n".join(subprocess.list2cmdline(command) + "\nif errorlevel 1 exit /b 1" for command in commands) + "\n")
subprocess.run(["cmd.exe", "/d", "/c", str(script)], check=True)
