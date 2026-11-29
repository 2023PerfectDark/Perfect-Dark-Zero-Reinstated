"""Exercise the actual bot-constructor hook with a simulated native binder."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
out=root/'staging/mp-bot-hook-tests'
out.mkdir(exist_ok=True)
source=(root/'compatibility-v16/ModdedTU3/src/mp_characters.cpp').read_text()
def definition(marker,semicolon=False):
 start=source.index(marker);end=source.index('{',start)+1;depth=1
 while depth:
  depth+=(source[end]=='{')-(source[end]=='}');end+=1
 if semicolon:end+=1
 return source[start:end]+'\n'
(out/'bot_hooks.inc').write_text(definition('struct BotSpawn {',True)+
 'thread_local BotSpawn* currentBotSpawn=nullptr;\n'+
 definition('REX_HOOK_RAW(sub_82537AC8)')+definition('REX_HOOK_RAW(sub_82546218)'))
(out/'randomizer.inc').write_text('\n'.join(definition(marker) for marker in (
 'const std::vector<Character>& Characters()', 'void ChoosePart(',
 'std::vector<unsigned> PartChoices(', 'void RandomPart(')))
compiler=root/'clang+llvm-20.1.8-x86_64-pc-windows-msvc/bin/clang++.exe'
exe=out/'mp-bot-hooks.exe'
command=[str(compiler),'-std=c++23','-I'+str(out),str(root/'tools/test-mp-bot-hooks.cpp'),'-o',str(exe)]
script=out/'run.cmd'
script.write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n'+
 subprocess.list2cmdline(command)+'\nif errorlevel 1 exit /b 1\n'+subprocess.list2cmdline([str(exe)])+'\n')
subprocess.run(['cmd.exe','/d','/c',str(script)],check=True)
random_exe=out/'mp-randomizer.exe'
random_command=[str(compiler),'-std=c++23','-I'+str(out),str(root/'tools/test-mp-randomizer.cpp'),'-o',str(random_exe)]
script.write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n'+
 subprocess.list2cmdline(random_command)+'\nif errorlevel 1 exit /b 1\n'+subprocess.list2cmdline([str(random_exe)])+'\n')
subprocess.run(['cmd.exe','/d','/c',str(script)],check=True)
