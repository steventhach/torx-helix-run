# Run from the x64 Native Tools Developer PowerShell for Visual Studio.
[CmdletBinding()]
param([switch]$RunTests)
$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    foreach ($tool in 'cl.exe','lib.exe','rc.exe') {
        if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Open the x64 Visual Studio Developer PowerShell. Missing $tool" }
    }
    $sdk='BuildWork\OpenXR-SDK-release-1.1.67'
    $archive='Desktop\External\OpenXR-SDK-1.1.67.zip'
    if ((Get-FileHash -LiteralPath $archive).Hash -ne '281E8717D8EAE9637C0B009D6EB60C1B92CBC7EB38653DF480855BDD9BDCDE49') { throw 'OpenXR archive does not match release.' }
    New-Item -ItemType Directory -Path 'BuildWork\library','Play','BuildWork\Captures' -Force | Out-Null
    if (-not (Test-Path -LiteralPath $sdk)) { Expand-Archive -LiteralPath $archive -DestinationPath BuildWork }
    $files = @('android_utilities','api_layer_interface','loader_core','loader_init_data','loader_instance','loader_logger','loader_logger_recorders','loader_properties','manifest_file','runtime_interface','xr_generated_loader') | ForEach-Object {"$sdk\src\loader\$_.cpp"}
    $files += @("$sdk\src\common\filesystem_utils.cpp","$sdk\src\common\object_info.cpp","$sdk\src\xr_generated_dispatch_table_core.c")
    $files += @('json_reader','json_value','json_writer') | ForEach-Object {"$sdk\src\external\jsoncpp\src\lib_json\$_.cpp"}
    $inc = @('include','src','src\common','src\loader','src\external\jsoncpp\include') | ForEach-Object { "/I$sdk\$_" }
    $defs = @('WIN32','_WINDOWS','NDEBUG','XR_CURRENT_API_MAJOR_VERSION=1','XR_CURRENT_API_MINOR_VERSION=1','XR_CURRENT_API_PATCH_VERSION=67','XR_USE_GRAPHICS_API_OPENGL','XR_OS_WINDOWS','NOMINMAX','XR_USE_PLATFORM_WIN32','XR_USE_GRAPHICS_API_D3D11','XR_USE_GRAPHICS_API_D3D12','XR_USE_TIMESPEC') | ForEach-Object { "/D$_" }
    cl.exe /nologo /MP3 /c /O2 /EHsc /std:c++17 /MT /FoBuildWork\library\ @inc @defs @files
    if ($LASTEXITCODE) { throw 'OpenXR compilation failed.' }
    $objects = $files | ForEach-Object { 'BuildWork\library\' + [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' }
    lib.exe /nologo /OUT:BuildWork\OpenXR.lib @objects
    if ($LASTEXITCODE) { throw 'Could not archive OpenXR.' }
    rc.exe /nologo /fo BuildWork\Game.res Desktop\Game.rc
    if ($LASTEXITCODE) { throw 'Resource compilation failed.' }
    cl.exe /nologo /TC /c /O2 /MT /DSTB_VORBIS_NO_STDIO /DSTB_VORBIS_NO_PUSHDATA_API /Fo:BuildWork\Vorbis.obj Desktop\External\stb\stb_vorbis.c
    if ($LASTEXITCODE) { throw 'Vorbis decoder compilation failed.' }
    cl.exe /nologo /O2 /EHsc /std:c++17 /MT /utf-8 /DUNICODE /D_UNICODE /W3 /ITorxHelix\Source\TorxHelix "/I$sdk\include" /Fo:BuildWork\Main.obj /Fe:Play\HelixRun.exe Desktop\Main.cpp /link /SUBSYSTEM:WINDOWS user32.lib ole32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib windowscodecs.lib d2d1.lib dwrite.lib xinput.lib xaudio2.lib advapi32.lib shlwapi.lib shell32.lib cfgmgr32.lib BuildWork\Game.res BuildWork\OpenXR.lib BuildWork\Vorbis.obj
    if ($LASTEXITCODE) { throw 'Windows game build failed.' }
    if ($RunTests) {
        foreach ($name in 'Rules','Geometry','Music') {
            $extra = @()
            if ($name -eq 'Music') { $extra += 'BuildWork\Vorbis.obj' }
            cl.exe /nologo /EHsc /O2 /std:c++17 /MT /W4 /ITorxHelix\Source\TorxHelix "/Fo:BuildWork\$name.obj" "/Fe:BuildWork\$name.exe" "Tests\$name.cpp" @extra
            if ($LASTEXITCODE) { throw "Test build failed for $name." }
            & ".\BuildWork\$name.exe"
            if ($LASTEXITCODE) { throw "Failed test in $name." }
        }
        $capture = Start-Process -FilePath (Resolve-Path 'Play\HelixRun.exe') -WorkingDirectory (Resolve-Path 'BuildWork\Captures') -WindowStyle Hidden -ArgumentList '-capture' -Wait -PassThru
        if ($capture.ExitCode) { throw 'The offscreen capture test failed.' }
        Write-Output 'PASS  Windowless Direct3D game states and input checks'
    }
} finally {
    Pop-Location
}
