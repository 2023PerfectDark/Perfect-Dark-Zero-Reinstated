"""Exercise real old/new PowerShell allowlists without network or installation."""
from pathlib import Path
import re,subprocess,zipfile
root=Path(__file__).resolve().parents[1]
with zipfile.ZipFile(root/'releases/PDZ-Reinstated-TU3-Update-pre-v141.zip') as archive:
    legacy=archive.read('PDZ-Recomp/mod_assets/updater/update.ps1').decode('utf-8-sig')
current=(root/'installer/payload/common/mod_assets/updater/update.ps1').read_text(encoding='utf-8-sig')
def function(source,name):
    match=re.search(r'^function '+name+r'\([^\n]+\) \{\r?\n.*?^\}',source,re.M|re.S)
    assert match,name
    return match.group()
code=function(legacy,'Allowed').replace('function Allowed(','function LegacyAllowed(',1)+'\n'+function(current,'Allowed')+'\n'+function(current,'SafeRelative')+r'''
$files=@('rexgpu-native.dll','amd_fidelityfx_loader_vk.dll','amd_fidelityfx_upscaler_vk.dll',
 'amd_fidelityfx_framegeneration_vk.dll','nvngx_dlss.dll','nvngx_dlssg.dll','libxess.dll')
foreach($name in $files){
 if(LegacyAllowed $name){throw "Legacy fixture unexpectedly accepts $name"}
 if(!(Allowed $name)){throw "New helper rejected $name"}
 if(!(LegacyAllowed ('mod_assets/updater/runtime-2.2/'+$name))){throw "Old helper cannot stage compatibility copy $name"}
}
foreach($name in @('settings/hardware.toml','user/mod-progress/mp-characters.cfg','mod_assets/updater/source.json','unexpected.dll')){
 if((Allowed $name) -or (LegacyAllowed $name)){throw "Unexpected protected-file access: $name"}
}
foreach($name in @('PDZ-Recomp/../rexgpu-native.dll','PDZ-Recomp/mod_assets/../../rexgpu-native.dll','PDZ-Recomp/C:/bad.dll')){
 $rejected=$false;try{SafeRelative $name | Out-Null}catch{$rejected=$true}
 if(!$rejected){throw 'Traversal accepted'}
}
Write-Output 'Updater compatibility passed: v140 stages all seven bridge files, v142 accepts all runtime DLLs, protected files remain excluded.'
'''
subprocess.run(['powershell.exe','-NoLogo','-NoProfile','-NonInteractive','-Command',code],check=True)
