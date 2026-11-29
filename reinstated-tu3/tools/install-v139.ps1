$ErrorActionPreference = 'Stop'
$pdzRoot = Split-Path $PSScriptRoot -Parent
$pdzInstall = 'H:\Perfect Dark Zero Xbox360\Perfect Dark Zero Reinstated'
if (Get-Process PDZReinstatedTU3 -ErrorAction SilentlyContinue) { throw 'Close PDZ before installing.' }
if (-not (Test-Path -LiteralPath "$pdzInstall\PDZReinstatedTU3.exe")) { throw 'Installed game not found.' }
$pdzBackup = Join-Path $pdzRoot 'staging/pre-v139-installed'
New-Item -ItemType Directory -Force -Path $pdzBackup | Out-Null
$pdzFiles = @{
 'PDZReinstatedTU3.exe' = 'compatibility-v16/ModdedTU3/out/pdzmoddedtu3-next.exe'
 'rexruntime.dll' = 'compatibility-v16/ModdedTU3/out/rexruntime.dll'
 'rexgpu-xenos.dll' = 'compatibility-v16/ModdedTU3/out/rexgpu-xenos.dll'
 'mod_assets/updater/changelog.txt' = 'installer/payload/common/mod_assets/updater/changelog.txt'
}
foreach ($pdzRelative in $pdzFiles.Keys) {
 $pdzTarget = Join-Path $pdzInstall $pdzRelative
 $pdzSaved = Join-Path $pdzBackup $pdzRelative
 New-Item -ItemType Directory -Force -Path (Split-Path $pdzSaved -Parent) | Out-Null
 if ((Test-Path -LiteralPath $pdzTarget) -and -not (Test-Path -LiteralPath $pdzSaved)) { Copy-Item -LiteralPath $pdzTarget -Destination $pdzSaved }
}
foreach ($pdzRelative in $pdzFiles.Keys) {
 $pdzSource = Join-Path $pdzRoot $pdzFiles[$pdzRelative]
 $pdzTarget = Join-Path $pdzInstall $pdzRelative
 Copy-Item -LiteralPath $pdzSource -Destination $pdzTarget -Force
 if ((Get-FileHash -LiteralPath $pdzSource).Hash -ne (Get-FileHash -LiteralPath $pdzTarget).Hash) { throw "Hash mismatch: $pdzRelative" }
 Write-Output "Installed and verified $pdzRelative"
}
Write-Output 'v139 installed. Personal settings, saves and shader caches were preserved. Game left closed.'
