param(
    [string]$OutputPath = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $root "build\native"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

if (-not $OutputPath) {
    $OutputPath = Join-Path $buildDir "MemoryOrb.exe"
}

# 1. Locate MSVC environment script (vcvars64.bat)
$vcvars = $null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsPath) {
        $candidate = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
        if (Test-Path $candidate) { $vcvars = $candidate }
    }
}
if (-not $vcvars) {
    $fallback = "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
    if (Test-Path $fallback) { $vcvars = $fallback }
}
if (-not $vcvars) { throw "MSVC vcvars64.bat not found. Please install Visual Studio with C++ x64 build tools." }

# 2. Locate or fetch WebView2 native SDK headers + static loader lib
$wv2Version = "1.0.4402.50"
$wv2Include = Join-Path $env:USERPROFILE ".nuget\packages\microsoft.web.webview2\$wv2Version\build\native\include"
$wv2Lib = Join-Path $env:USERPROFILE ".nuget\packages\microsoft.web.webview2\$wv2Version\build\native\x64\WebView2LoaderStatic.lib"

if (-not (Test-Path (Join-Path $wv2Include "WebView2.h")) -or -not (Test-Path $wv2Lib)) {
    $pkgDir = Join-Path $buildDir "wv2pkg"
    New-Item -ItemType Directory -Force -Path $pkgDir | Out-Null
    $zipPath = Join-Path $pkgDir "wv2.zip"
    if (-not (Test-Path $zipPath)) {
        Invoke-WebRequest -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$wv2Version/microsoft.web.webview2.$wv2Version.nupkg" -OutFile $zipPath -UseBasicParsing -TimeoutSec 120
    }
    Expand-Archive -Path $zipPath -DestinationPath $pkgDir -Force
    $wv2Include = Join-Path $pkgDir "build\native\include"
    $wv2Lib = Join-Path $pkgDir "build\native\x64\WebView2LoaderStatic.lib"
}

# 3. Generate .rc with icon, manifest, embedded HTML, version info
$slash = { param($p) ($p -replace "\\", "\\") }
$icoPath = & $slash (Join-Path $root "app.ico")
$manifestPath = & $slash (Join-Path $root "native\app.manifest")
$htmlPath = & $slash (Join-Path $root "web\index.html")

$rcText = @"
#include <windows.h>
#pragma code_page(65001)
1 ICON "$icoPath"
1 24 "$manifestPath"
101 RCDATA "$htmlPath"

1 VERSIONINFO
FILEVERSION 1,1,0,0
PRODUCTVERSION 1,1,0,0
FILEFLAGSMASK 0x3fL
FILEFLAGS 0x0L
FILEOS 0x40004L
FILETYPE 0x1L
FILESUBTYPE 0x0L
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "080404b0"
        BEGIN
            VALUE "CompanyName", "MemoryOrb"
            VALUE "FileDescription", "霞云内存球 - Memory Orb"
            VALUE "FileVersion", "1.1.0.0"
            VALUE "InternalName", "MemoryOrb"
            VALUE "OriginalFilename", "MemoryOrb.exe"
            VALUE "ProductName", "霞云内存球"
            VALUE "ProductVersion", "1.1.0.0"
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x0804, 1200
    END
END
"@
$rcFile = Join-Path $buildDir "native.rc"
[System.IO.File]::WriteAllText($rcFile, $rcText, [System.Text.UTF8Encoding]::new($true))

# 4. Write .bat for MSVC compilation
$mainCpp = Join-Path $root "native\main.cpp"
$resFile = Join-Path $buildDir "native.res"
$objFile = Join-Path $buildDir "main.obj"

$batText = @"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
rc.exe /nologo /fo"$resFile" "$rcFile"
if errorlevel 1 exit /b 2
cl.exe /nologo /O2 /Os /MT /EHsc /utf-8 /std:c++17 /DUNICODE /D_UNICODE /I"$wv2Include" /c "$mainCpp" /Fo"$objFile"
if errorlevel 1 exit /b 3
link.exe /nologo /RELEASE /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup "$objFile" "$resFile" "$wv2Lib" /out:"$OutputPath"
exit /b %errorlevel%
"@
$batFile = Join-Path $buildDir "build.bat"
[System.IO.File]::WriteAllText($batFile, $batText, [System.Text.Encoding]::ASCII)

Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -eq $OutputPath } | ForEach-Object {
    Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
}
Start-Sleep -Milliseconds 800

$out = & cmd.exe /c "`"$batFile`"" 2>&1 | Out-String
Write-Output $out
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $OutputPath)) {
    throw "Native build failed with exit code $LASTEXITCODE"
}

$f = Get-Item $OutputPath
Write-Output ("Built: " + $f.FullName + " Size=" + [math]::Round($f.Length / 1KB, 1) + " KB")
