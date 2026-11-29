"""Compile the unchanged Modern checkpoint policy with checked guest stubs."""
from pathlib import Path
import re
import runpy
import subprocess

root = Path(__file__).resolve().parents[1]
project = root / "compatibility-v16/ModdedTU3"
out = project / "out/tests/modern-checkpoints"
out.mkdir(parents=True, exist_ok=True)
source = (project / "src/modern_checkpoints.cpp").read_text()
start = source.index("bool PdzModernCheckpoints(")
(out / "modern_checkpoints.inc").write_text(source[start:])

# Audit the real patch against every stock translation unit, then compile only
# the actual difficulty gate and event-write path (including native flag gates).
patcher = runpy.run_path(str(root / "tools/patch-modern-checkpoints.py"))
snippets, cases = [], []
for index, site in enumerate(patcher["SITES"]):
    unit, function, destination, word, mask, maximum = site
    stock = (patcher["STOCK"] / f"pdzstocktu3_recomp.{unit}.cpp").read_text()
    patched = patcher["patch_text"](stock, *site[1:])
    old = f"if (ctx.cr6.gt) goto loc_{destination};"
    new = f"if (ctx.cr6.gt && !PdzModernCheckpoints(base)) goto loc_{destination};"
    assert patched.count(new) == 1
    assert patched.replace(new, old) == stock, "only the selected difficulty branch may change"
    assert patcher["patch_text"](patched, *site[1:]) == patched, "patch must be idempotent"
    decorated = "// previous unrelated patch\n" + stock + "\n// preserved tail patch\n"
    assert patcher["patch_text"](decorated, *site[1:]) == "// previous unrelated patch\n" + patched + "\n// preserved tail patch\n"
    try:
        patcher["patch_text"](stock, function, destination, word, 0x12345678, maximum)
    except AssertionError:
        pass
    else:
        raise AssertionError("mismatched checkpoint evidence must fail closed")

    pattern = (rf"// cmpwi cr6,r11,{maximum}\n\s*"
               rf"ctx\.cr6\.compare<int32_t>\(ctx\.r11\.s32, {maximum}, ctx\.xer\);\n\s*"
               rf"// bgt cr6,0x{destination.lower()}\n\s*")
    for variant, text, branch in (("stock", stock, old), ("patched", patched, new)):
        match = re.search(pattern + re.escape(branch), text)
        assert match
        begin = match.start()
        event = re.search(rf"ctx\.(r\d+)\.u64 = ctx\.\1\.u64 \| {mask};", text[match.end():match.end()+1700])
        assert event
        after_event = match.end() + event.end()
        store_pattern = rf"REX_STORE_U32\(ctx\.r\d+\.u32 \+ {word}, ctx\.{event[1]}\.u32\);"
        # Some native cases share the final event-word store via a jump label.
        tail = re.match(r"\s*// b 0x[0-9a-f]+\n\s*goto (loc_[0-9A-F]+);", text[after_event:])
        if tail:
            label = tail[1]
            label_start = text.index(label + ":")
            store = re.search(store_pattern, text[label_start:label_start+150])
            assert store
            store_end = label_start + store.end()
            block = text[begin:after_event + tail.end()] + "\n" + text[label_start:store_end]
        else:
            store = re.search(store_pattern, text[after_event:after_event+150])
            assert store
            store_end = after_event + store.end()
            block = text[begin:store_end]
        snippets.append(f"void gate_{index}_{variant}(GateContext& ctx, uint8_t* base) {{\n" +
                        block + f"\nloc_{destination}:\nreturn;\n}}\n")
    if unit == 37:
        # This same destination also receives an unrelated max-1 difficulty
        # gate. Its +16/0x20000 event is NOT the +12/0x20000000 checkpoint.
        unrelated = re.search(r"// cmpwi cr6,r11,1\n\s*ctx\.cr6\.compare<int32_t>\(ctx\.r11\.s32, 1, ctx\.xer\);\n\s*// bgt cr6,0x8234b2dc\n\s*" + re.escape(old), stock)
        assert unrelated and unrelated[0] in patched
        assert "ctx.r10.u64 = ctx.r10.u64 | 131072;" in stock[unrelated.end():unrelated.end()+500]
    denied_flags = 0x22 if unit == 149 else 0x2 if unit in (183, 153) else 0
    cases.append(f"{{gate_{index}_stock, gate_{index}_patched, {word}, {mask}u, {maximum}, {denied_flags}}}")
(out / "native_checkpoint_gates.inc").write_text("\n".join(snippets) +
    "\nconst GateCase gates[] = {\n" + ",\n".join(cases) + "\n};\n")
print(f"PASS: {len(cases)} actual checkpoint patches change exactly one audited branch; idempotency, prior edits, evidence rejection and unrelated shared destination preserved", flush=True)
compiler = root / "clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe"
vcvars = Path(r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")
if not compiler.is_file() or not vcvars.is_file():
    raise SystemExit("Modern-checkpoint tests require the workspace Clang and installed Visual Studio toolchain")
obj = out / "modern_checkpoints_test.obj"
exe = out / "modern_checkpoints_test.exe"
commands = [
    [str(compiler), "-std=c++23", "-O1", "-D_DLL", "-D_MT", "-Xclang", "--dependent-lib=msvcrt",
     "-I" + str(out), str(project / "tests/modern_checkpoints_test.cpp"), "-c", "-o", str(obj)],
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
