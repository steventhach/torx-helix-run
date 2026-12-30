[CmdletBinding()]
param([string]$EngineDir)
$ErrorActionPreference = 'Stop'
if (-not $EngineDir) {
    $EngineDir = (Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.6' -ErrorAction SilentlyContinue).InstalledDirectory
}
if (-not $EngineDir) { $EngineDir = Join-Path $env:ProgramFiles 'Epic Games\UE_5.6' }
$builder = Join-Path $EngineDir 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe'
$project = Join-Path $PSScriptRoot 'TorxHelix.uproject'
if (-not (Test-Path -LiteralPath $builder) -or -not (Test-Path -LiteralPath $editor)) {
   throw 'UE 5.6 was not found. For a custom location pass -EngineDir with the folder containing Engine.'
}
& $builder TorxHelixEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "UnrealBuildTool returned $LASTEXITCODE." }
& $editor $project
