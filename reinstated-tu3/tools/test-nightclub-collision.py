"""Compile production geometry/removal helpers and verify native delete evidence."""
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
native = root / "compatibility-v16/StockTU3/generated/default"
mark = (native / "pdzstocktu3_recomp.102.cpp").read_text()
mark = re.search(r"DEFINE_REX_FUNC\(sub_8251E618\).*?(?=\nDEFINE_REX_FUNC)", mark, re.S).group()
assert "ctx.r11.u64 | 32768" in mark
assert "REX_STORE_U32(ctx.r3.u32 + 64, ctx.r11.u32)" in mark
tick = (native / "pdzstocktu3_recomp.43.cpp").read_text()
tick = re.search(r"DEFINE_REX_FUNC\(sub_8251B978\).*?(?=\nDEFINE_REX_FUNC)", tick, re.S).group()
assert "rlwinm. r10,r11,17,31,31" in tick
assert "if (!ctx.cr0.eq) goto loc_8251BC4C" in tick
delete = tick.split("loc_8251BC4C:")[1].split("loc_8251BC64:")[0]
assert "ctx.r4.s64 = 1" in delete and "REX_LOAD_U32(ctx.r11.u32 + 0)" in delete
assert "REX_CALL_INDIRECT_FUNC(ctx.ctr.u32)" in delete
constructor = (native / "pdzstocktu3_recomp.7.cpp").read_text()
constructor = re.search(r"DEFINE_REX_FUNC\(sub_82515DF0\).*?(?=\nDEFINE_REX_FUNC)", constructor, re.S).group()
assert "ctx.r10.u64 = ctx.r4.u64" in constructor
assert "REX_STORE_U32(ctx.r31.u32 + 84, ctx.r10.u32)" in constructor
assert "REX_STORE_U32(ctx.r31.u32 + 12, ctx.r5.u32)" in constructor
print("Verified native deferred-delete mark and virtual destructor consumer", flush=True)

out = project / "out/tests/nightclub-collision"
out.mkdir(parents=True, exist_ok=True)
compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
if not compiler.is_file() or not vcvars.is_file():
    raise SystemExit("Nightclub tests require workspace Clang and Visual Studio")
obj, exe = out / "collision_test.obj", out / "collision_test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     str(project / "tests/nightclub_collision_test.cpp"), "-c", "-o", str(obj)],
    [str(compiler), str(obj), "-fuse-ld=lld-link", "-Xlinker", "/NODEFAULTLIB:libcmt",
     "-Xlinker", "/DEFAULTLIB:msvcrt", "-Xlinker", "/DEFAULTLIB:msvcprt", "-Xlinker",
     "/DEFAULTLIB:ucrt", "-Xlinker", "/DEFAULTLIB:vcruntime", "-o", str(exe)],
    [str(exe)],
]
script = out / "run.cmd"
script.write_text('@echo off\ncall "' + str(vcvars) + '" >nul\nif errorlevel 1 exit /b 1\n' +
    "\n".join(subprocess.list2cmdline(command) + "\nif errorlevel 1 exit /b 1" for command in commands) +
    "\n", encoding="utf-8")
subprocess.run(["cmd.exe", "/d", "/c", str(script)], check=True)
