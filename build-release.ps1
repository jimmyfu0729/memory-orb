param([switch]$SkipInstaller)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

# 1. Build native C++ single-file EXE (static CRT, embedded HTML, no .NET / VC++ Redist needed)
Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -like "$root\build\*" -and $_.Name -eq "MemoryOrb.exe" } | ForEach-Object {
    Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
}
Start-Sleep -Milliseconds 800
& (Join-Path $root "build-native.ps1") -OutputPath (Join-Path $root "build\native\MemoryOrb.exe")
if (-not (Test-Path (Join-Path $root "build\native\MemoryOrb.exe"))) { throw "Native build failed" }

# 2. Portable EXE
New-Item -ItemType Directory -Force -Path "dist" | Out-Null
$distDir = Join-Path $root "dist"
$portableOut = Join-Path $distDir "霞云内存球_便携版.exe"
Copy-Item -Force (Join-Path $root "build\native\MemoryOrb.exe") $portableOut

# 3. Installer via Inno Setup
if (-not $SkipInstaller) {
    $iscc = "C:\Program Files (x86)\Inno Setup 7\ISCC.exe"
    if (-not (Test-Path $iscc)) {
        $iscc = Get-ChildItem "${env:ProgramFiles(x86)}", "$env:ProgramFiles" -Filter "ISCC.exe" -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -like "*Inno Setup*" } | Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $iscc) { throw "Inno Setup ISCC.exe not found" }

    for ($i = 1; $i -le 5; $i++) {
        & $iscc (Join-Path $root "installer/MemoryOrb.iss")
        if ($LASTEXITCODE -eq 0) { break }
        Start-Sleep -Seconds 3
    }
    if ($LASTEXITCODE -ne 0) { throw "ISCC compile failed" }
}

Get-ChildItem $distDir -Filter "*.exe" | Sort-Object LastWriteTime -Descending | Select-Object -First 3 Name, @{N = "KB"; E = { [math]::Round($_.Length / 1KB, 1) } }
