$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    if (-not (Test-Path -LiteralPath 'BuildWork\Game.res')) { throw 'Build with Desktop/Build.ps1 first.' }
    cl.exe /nologo /O2 /EHsc /std:c++17 /MT /utf-8 /DUNICODE /D_UNICODE /W3 /ITorxHelix\Source\TorxHelix /Fo:BuildWork\Benchmark.obj /Fe:BuildWork\Benchmark.exe Tests\Benchmark.cpp /link user32.lib ole32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib windowscodecs.lib d2d1.lib dwrite.lib BuildWork\Game.res
    if ($LASTEXITCODE) { throw 'Benchmark build failed.' }
    & '.\BuildWork\Benchmark.exe' 3840
    & '.\BuildWork\Benchmark.exe' 3840 .5
    & '.\BuildWork\Benchmark.exe' 1920
    & '.\BuildWork\Benchmark.exe' 1280
} finally {
    Pop-Location
}
